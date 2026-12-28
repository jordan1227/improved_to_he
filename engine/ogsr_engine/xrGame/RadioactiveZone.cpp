#include "stdafx.h"
#include "radioactivezone.h"
#include "hudmanager.h"
#include "level.h"
#include "xrmessages.h"
#include "clsid_game.h"
#include "game_base_space.h"
#include "Hit.h"
#include "../xr_3da/bone.h"

CRadioactiveZone::CRadioactiveZone(void) {}

// NLC: every radioactive zone that is online, for nlc_rad::field
static xr_vector<CRadioactiveZone*> nlc_rad_zones;

static void nlc_rad_forget(CRadioactiveZone* zone) { nlc_rad_zones.erase(std::remove(nlc_rad_zones.begin(), nlc_rad_zones.end(), zone), nlc_rad_zones.end()); }

CRadioactiveZone::~CRadioactiveZone(void) { nlc_rad_forget(this); }

BOOL CRadioactiveZone::net_Spawn(CSE_Abstract* DC)
{
    if (!inherited::net_Spawn(DC))
        return FALSE;
    nlc_rad_forget(this);
    nlc_rad_zones.push_back(this);
    return TRUE;
}

void CRadioactiveZone::net_Destroy()
{
    nlc_rad_forget(this);
    inherited::net_Destroy();
}

void CRadioactiveZone::Load(LPCSTR section) { inherited::Load(section); }

bool CRadioactiveZone::BlowoutState()
{
    bool result = inherited::BlowoutState();
    if (!result)
        UpdateBlowout();
    return result;
}

void CRadioactiveZone::Affect(SZoneObjectInfo* O)
{
    // вермя срабатывания не чаще, чем заданный период
    if (m_dwDeltaTime < m_dwPeriod)
        return;
    //.	m_dwDeltaTime = 0;

    CGameObject* GO = O->object;

    if (GO)
    {
        Fvector pos;
        XFORM().transform_tiny(pos, CFORM()->getSphere().P);

#ifdef DEBUG
        char pow[255];
        sprintf_s(pow, "zone hit. %.3f", Power(GO->Position().distance_to(pos)));
        if (bDebug)
            Msg("%s %s", *GO->cName(), pow);
#endif

        Fvector dir;
        dir.set(0, 0, 0);

        Fvector position_in_bone_space;
        float power = Power(GO->Position().distance_to(pos));
        float impulse = 0.f;
        if (power > EPS)
        {
            //.			m_dwDeltaTime = 0;
            position_in_bone_space.set(0.f, 0.f, 0.f);

            CreateHit(GO->ID(), ID(), dir, power, BI_NONE, position_in_bone_space, impulse, ALife::eHitTypeRadiation);
        }
    }
}

void CRadioactiveZone::feel_touch_new(CObject* O) { inherited::feel_touch_new(O); }

#include "actor.h"
BOOL CRadioactiveZone::feel_touch_contact(CObject* O)
{
    CActor* A = smart_cast<CActor*>(O);
    if (A)
    {
        if (!((CCF_Shape*)CFORM())->Contact(O))
            return FALSE;
        return A->feel_touch_on_contact(this);
    }
    else
        return FALSE;
}

void CRadioactiveZone::UpdateWorkload(u32 dt) { inherited::UpdateWorkload(dt); }

namespace nlc_rad
{
static float s_expose, s_seconds, s_carry;
static u32 s_exposed_at;

static float exposure()
{
    if (s_expose <= 0.f)
        return 0.f;
    const float t = float(Device.dwTimeGlobal - s_exposed_at) / (1000.f * s_seconds); // a clock that went back gives a huge t
    if (t >= 1.f)
    {
        s_expose = 0.f;
        return 0.f;
    }
    return s_expose * std::min(1.f, 2.f * (1.f - t));
}

void expose(float power, float seconds)
{
    if (!_valid(power) || !_valid(seconds) || power <= 0.f || seconds <= 0.f || power < exposure())
        return;
    s_expose = std::min(power, 1.f);
    s_seconds = std::clamp(seconds, 0.1f, 600.f);
    s_exposed_at = Device.dwTimeGlobal;
}

void carry(float power) { s_carry = _valid(power) ? std::clamp(power, 0.f, 1.f) : 0.f; }

void reset() { s_expose = s_carry = 0.f; }

static float zones(Fvector P)
{
    static const float half = std::max(0.1f, READ_IF_EXISTS(pSettings, r_float, "nlc_geiger", "falloff", 2.f)); // m outside the edge: half the field
    static const float reach = std::max(0.f, READ_IF_EXISTS(pSettings, r_float, "nlc_geiger", "reach", 20.f));

    float sum = 0.f;
    for (CRadioactiveZone* zone : nlc_rad_zones)
    {
        if (!zone->IsEnabled() || !zone->CFORM())
            continue;
        // the distance to a box is never shorter than the one to the sphere around it
        Fvector center;
        zone->XFORM().transform_tiny(center, zone->CFORM()->getSphere().P);
        const float r = center.distance_to(P);
        if (r > zone->Radius() + reach)
            continue;
        const float out = std::max(0.f, zone->distance_to(P));
        if (out > reach)
            continue;
        const float power = zone->Power(std::min(r, zone->effective_radius() * 0.999f)); // as in Affect; outside: the one at the edge
        sum += power / (1.f + (out / half) * (out / half));
    }
    return sum;
}

float field()
{
    static float value;
    static u32 at;
    if (!g_pGameLevel || !Actor())
        return 0.f;
    if (const u32 now = Device.dwTimeGlobal; now - at >= 100)
    {
        at = now;
        value = zones(Actor()->Position());
    }
    return value + exposure() + s_carry;
}
} // namespace nlc_rad