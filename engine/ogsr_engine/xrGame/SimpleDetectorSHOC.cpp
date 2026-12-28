#include "stdafx.h"
#include "SimpleDetectorSHOC.h"
#include "customzone.h"
#include "hudmanager.h"
#include "artifact.h"
#include "inventory.h"
#include "level.h"
#include "map_manager.h"
#include "cameraEffector.h"
#include "actor.h"
#include "ai_sounds.h"
#include "actorcondition.h"
#include "ActorEffector.h"
#include "radioactivezone.h" // NLC
#include "clsid_game.h"

ZONE_INFO_SHOC::ZONE_INFO_SHOC() { pParticle = NULL; }

ZONE_INFO_SHOC::~ZONE_INFO_SHOC()
{
    if (pParticle)
        CParticlesObject::Destroy(pParticle);
}

CCustomDetectorSHOC::CCustomDetectorSHOC(void)
{
    m_bWorking = false;
    m_detect_actor_radiation = false;
}

CCustomDetectorSHOC::~CCustomDetectorSHOC(void)
{
    ZONE_TYPE_MAP_IT it;
    for (it = m_ZoneTypeMap.begin(); m_ZoneTypeMap.end() != it; ++it)
        HUD_SOUND::DestroySound(it->second.detect_snds);
    //		it->second.detect_snd.destroy();

    m_ZoneInfoMap.clear();
}

BOOL CCustomDetectorSHOC::net_Spawn(CSE_Abstract* DC)
{
    m_pCurrentActor = NULL;
    m_pCurrentInvOwner = NULL;

    return (inherited::net_Spawn(DC));
}

void CCustomDetectorSHOC::Load(LPCSTR section)
{
    inherited::Load(section);

    m_fRadius = pSettings->r_float(section, "radius");

    if (pSettings->line_exist(section, "night_vision_particle"))
        m_nightvision_particle = pSettings->r_string(section, "night_vision_particle");

    u32 i = 1;
    string256 temp;

    //загрузить звуки для обозначения различных типов зон
    do
    {
        sprintf_s(temp, "zone_class_%d", i);
        if (pSettings->line_exist(section, temp))
        {
            LPCSTR z_Class = pSettings->r_string(section, temp);
            CLASS_ID zone_cls = TEXT2CLSID(pSettings->r_string(z_Class, "class"));

            m_ZoneTypeMap.insert(std::make_pair(zone_cls, ZONE_TYPE_SHOC()));
            ZONE_TYPE_SHOC& zone_type = m_ZoneTypeMap[zone_cls];
            sprintf_s(temp, "zone_min_freq_%d", i);
            zone_type.min_freq = pSettings->r_float(section, temp);
            sprintf_s(temp, "zone_max_freq_%d", i);
            zone_type.max_freq = pSettings->r_float(section, temp);
            R_ASSERT(zone_type.min_freq < zone_type.max_freq);
            sprintf_s(temp, "zone_sound_%d_", i);

            HUD_SOUND::LoadSound(section, temp, zone_type.detect_snds, SOUND_TYPE_ITEM);

            sprintf_s(temp, "zone_map_location_%d", i);

            if (pSettings->line_exist(section, temp))
                zone_type.zone_map_location = pSettings->r_string(section, temp);

            sprintf_s(temp, "zone_radius_%d", i);
            zone_type.m_fRadius = READ_IF_EXISTS(pSettings, r_float, section, temp, m_fRadius);

            ++i;
        }
        else
            break;
    } while (true);

    m_ef_detector_type = pSettings->r_u32(section, "ef_detector_type");
    m_detect_actor_radiation = READ_IF_EXISTS(pSettings, r_bool, section, "detect_actor_radiation", false);
    nlc_geiger_load(); // NLC
}

void CCustomDetectorSHOC::shedule_Update(u32 dt)
{
    inherited::shedule_Update(dt);

    if (!IsWorking())
        return;
    if (!H_Parent())
        return;

    Position().set(H_Parent()->Position());

    if (H_Parent() && H_Parent() == Level().CurrentViewEntity())
    {
        Fvector P;
        P.set(H_Parent()->Position());
        feel_touch_update(P, m_fRadius);
        UpdateNightVisionMode();
    }
}

void CCustomDetectorSHOC::StopAllSounds()
{
    ZONE_TYPE_MAP_IT it;
    for (it = m_ZoneTypeMap.begin(); m_ZoneTypeMap.end() != it; ++it)
    {
        ZONE_TYPE_SHOC& zone_type = (*it).second;
        HUD_SOUND::StopSound(zone_type.detect_snds);
        //		zone_type.detect_snd.stop();
    }
}

void CCustomDetectorSHOC::UpdateCL()
{
    inherited::UpdateCL();

    if (!IsWorking())
        return;

    if (!H_Parent())
        return;

    if (!m_pCurrentActor)
        return;

    ZONE_INFO_MAP_IT it;
    for (it = m_ZoneInfoMap.begin(); m_ZoneInfoMap.end() != it; ++it)
    {
        CCustomZone* pZone = it->first;
        ZONE_INFO_SHOC& zone_info = it->second;

        //такой тип зон не обнаруживается
        if (m_ZoneTypeMap.find(pZone->CLS_ID) == m_ZoneTypeMap.end() || !pZone->VisibleByDetector())
            continue;

        ZONE_TYPE_SHOC& zone_type = m_ZoneTypeMap[pZone->CLS_ID];

        if (xr_strlen(zone_type.zone_map_location))
        {
            if (pZone->IsEnabled())
            {
                if (!Level().MapManager().HasMapLocation(*zone_type.zone_map_location, pZone->ID()))
                    Level().MapManager().AddMapLocation(*zone_type.zone_map_location, pZone->ID());
            }
            else
            {
                if (Level().MapManager().HasMapLocation(*zone_type.zone_map_location, pZone->ID()))
                    Level().MapManager().RemoveMapLocation(*zone_type.zone_map_location, pZone->ID());
            }
        }

        if (!pZone->IsEnabled())
            continue;
        if (pZone->CLS_ID == CLSID_Z_RADIO) // NLC: nlc_geiger_update
            continue;

        CSpaceRestrictor* pSR = smart_cast<CSpaceRestrictor*>(pZone);
        float dist_to_zone = pSR->distance_to(H_Parent()->Position()); // H_Parent()->Position().distance_to(pZone->Position()) - 0.8f*pZone->Radius();
        if (dist_to_zone > zone_type.m_fRadius)
            continue;

        if (dist_to_zone < 0)
            dist_to_zone = 0;

        float fRelPow = 1.f - dist_to_zone / zone_type.m_fRadius;
        clamp(fRelPow, 0.f, 1.f);

        //определить текущую частоту срабатывания сигнала
        zone_info.cur_freq = zone_type.min_freq + (zone_type.max_freq - zone_type.min_freq) * fRelPow * fRelPow * fRelPow * fRelPow;
        // NLC: a sated Kisel is harmless but it wakes up again: a quarter of the beeps, more and more during the last 10 s
        if (pZone->nlc_quiet())
            zone_info.cur_freq *= 1.f - 0.75f * std::clamp(pZone->nlc_quiet_left() / 10.f, 0.f, 1.f);

        float current_snd_time = 1000.f * 1.f / zone_info.cur_freq;

        if ((float)zone_info.snd_time > current_snd_time)
        {
            zone_info.snd_time = 0;
            HUD_SOUND::PlaySound(zone_type.detect_snds, Fvector().set(0, 0, 0), this, true, false);
        }
        else
            zone_info.snd_time += Device.dwTimeDelta;
    }

    nlc_geiger_update(); // NLC
}

void CCustomDetectorSHOC::feel_touch_new(CObject* O)
{
    CCustomZone* pZone = smart_cast<CCustomZone*>(O);
    if (pZone)
    {
        m_ZoneInfoMap[pZone].snd_time = 0;

        AddRemoveMapSpot(pZone, true);
    }
}

void CCustomDetectorSHOC::feel_touch_delete(CObject* O)
{
    CCustomZone* pZone = smart_cast<CCustomZone*>(O);
    if (pZone)
    {
        m_ZoneInfoMap.erase(pZone);
        AddRemoveMapSpot(pZone, false);
    }
}

BOOL CCustomDetectorSHOC::feel_touch_contact(CObject* O) { return (NULL != smart_cast<CCustomZone*>(O)); }

void CCustomDetectorSHOC::OnH_A_Chield()
{
    m_pCurrentActor = smart_cast<CActor*>(H_Parent());
    m_pCurrentInvOwner = smart_cast<CInventoryOwner*>(H_Parent());
    inherited::OnH_A_Chield();
}

void CCustomDetectorSHOC::OnH_B_Independent(bool just_before_destroy)
{
    inherited::OnH_B_Independent(just_before_destroy);

    m_pCurrentActor = NULL;
    m_pCurrentInvOwner = NULL;

    StopAllSounds();

    m_ZoneInfoMap.clear();
    Feel::Touch::feel_touch.clear();
}

u32 CCustomDetectorSHOC::ef_detector_type() const { return (m_ef_detector_type); }

void CCustomDetectorSHOC::OnMoveToRuck(EItemPlace prevPlace)
{
    inherited::OnMoveToRuck(prevPlace);
    TurnOff();
}

void CCustomDetectorSHOC::OnMoveToSlot()
{
    inherited::OnMoveToSlot();
    TurnOn();
}

void CCustomDetectorSHOC::OnMoveToBelt()
{
    inherited::OnMoveToBelt();
    TurnOn();
}

void CCustomDetectorSHOC::TurnOn()
{
    m_bWorking = true;
    UpdateMapLocations();
    UpdateNightVisionMode();
}

void CCustomDetectorSHOC::TurnOff()
{
    m_bWorking = false;
    UpdateMapLocations();
    UpdateNightVisionMode();
}

void CCustomDetectorSHOC::AddRemoveMapSpot(CCustomZone* pZone, bool bAdd)
{
    if (m_ZoneTypeMap.find(pZone->CLS_ID) == m_ZoneTypeMap.end())
        return;

    if (bAdd && !pZone->VisibleByDetector())
        return;

    ZONE_TYPE_SHOC& zone_type = m_ZoneTypeMap[pZone->CLS_ID];

    if (xr_strlen(zone_type.zone_map_location))
    {
        if (bAdd && pZone->IsEnabled())
        {
            if (!Level().MapManager().HasMapLocation(*zone_type.zone_map_location, pZone->ID()))
                Level().MapManager().AddMapLocation(*zone_type.zone_map_location, pZone->ID());
        }
        else 
        {
            if (Level().MapManager().HasMapLocation(*zone_type.zone_map_location, pZone->ID()))
                Level().MapManager().RemoveMapLocation(*zone_type.zone_map_location, pZone->ID());
        }
    }
}

void CCustomDetectorSHOC::UpdateMapLocations() // called on turn on/off only
{
    ZONE_INFO_MAP_IT it;
    for (it = m_ZoneInfoMap.begin(); it != m_ZoneInfoMap.end(); ++it)
        AddRemoveMapSpot(it->first, IsWorking());
}

#include "clsid_game.h"

void CCustomDetectorSHOC::UpdateNightVisionMode()
{
    bool bNightVision = Actor()->Cameras().GetPPEffector(EEffectorPPType(effNightvision)) != NULL;

    bool bOn = bNightVision && m_pCurrentActor && m_pCurrentActor == Level().CurrentViewEntity() && IsWorking() && m_nightvision_particle.size();

    ZONE_INFO_MAP_IT it;
    for (it = m_ZoneInfoMap.begin(); m_ZoneInfoMap.end() != it; ++it)
    {
        CCustomZone* pZone = it->first;
        ZONE_INFO_SHOC& zone_info = it->second;

        if (bOn && pZone->IsEnabled())
        {
            Fvector zero_vector;
            zero_vector.set(0.f, 0.f, 0.f);

            if (!zone_info.pParticle)
                zone_info.pParticle = CParticlesObject::Create(*m_nightvision_particle, FALSE);

            zone_info.pParticle->UpdateParent(pZone->XFORM(), zero_vector);

            if (!zone_info.pParticle->IsPlaying())
                zone_info.pParticle->Play(false);
        }
        else
        {
            if (zone_info.pParticle)
            {
                zone_info.pParticle->Stop();
                CParticlesObject::Destroy(zone_info.pParticle);
            }
        }
    }
}

// NLC Geiger counter (docs/PLAYER_FEEDBACK_DESIGN.md 5.4). Single clicks at random moments, as real decay: the rate follows the
// field around the player (nlc_rad::field), no longer the distance to each zone or the dose. The dose has a beep of its own.
struct nlc_geiger_cfg
{
    float background, per_power, max_rate, background_volume;
    Fvector2 volume, pitch;
    float beep_volume, beep_gap, dose_hysteresis;
    xr_vector<float> doses;

    nlc_geiger_cfg()
    {
        constexpr LPCSTR S = "nlc_geiger";
        background = READ_IF_EXISTS(pSettings, r_float, S, "background", 0.2f);
        per_power = READ_IF_EXISTS(pSettings, r_float, S, "per_power", 600.f);
        max_rate = std::clamp(READ_IF_EXISTS(pSettings, r_float, S, "max_rate", 45.f), 0.f, 100.f);
        background_volume = READ_IF_EXISTS(pSettings, r_float, S, "background_volume", 0.35f);
        volume = READ_IF_EXISTS(pSettings, r_fvector2, S, "volume", (Fvector2{0.75f, 1.f}));
        pitch = READ_IF_EXISTS(pSettings, r_fvector2, S, "pitch", (Fvector2{0.96f, 1.04f}));
        beep_volume = READ_IF_EXISTS(pSettings, r_float, S, "beep_volume", 0.8f);
        beep_gap = READ_IF_EXISTS(pSettings, r_float, S, "beep_gap", 0.22f);
        dose_hysteresis = READ_IF_EXISTS(pSettings, r_float, S, "dose_hysteresis", 0.03f);
        LPCSTR list = READ_IF_EXISTS(pSettings, r_string, S, "doses", "0.25,0.55");
        string64 item;
        for (int i = 0, n = _GetItemCount(list); i < n; ++i)
            doses.push_back(float(atof(_GetItem(list, i, item))));
    }
};

static const nlc_geiger_cfg& nlc_geiger()
{
    static const nlc_geiger_cfg cfg;
    return cfg;
}

void CCustomDetectorSHOC::nlc_geiger_load()
{
    if (!m_detect_actor_radiation || m_ZoneTypeMap.find(CLSID_Z_RADIO) == m_ZoneTypeMap.end())
        return;
    if (!pSettings->section_exist("nlc_geiger") || !pSettings->line_exist("nlc_geiger", "clicks"))
    {
        Msg("! [geiger] no [nlc_geiger] clicks (misc\\nlc_geiger.ltx): %s stays silent", cNameSect().c_str());
        return;
    }
    // type 0: neither mutants nor NPCs hear them
    LPCSTR list = pSettings->r_string("nlc_geiger", "clicks");
    string_path item;
    for (int i = 0, n = _GetItemCount(list); i < n; ++i)
    {
        m_nlc_clicks.emplace_back();
        m_nlc_clicks.back().create(_GetItem(list, i, item), st_Effect, 0);
    }
    if (pSettings->line_exist("nlc_geiger", "beep"))
        m_nlc_beep.create(pSettings->r_string("nlc_geiger", "beep"), st_Effect, 0);
}

void CCustomDetectorSHOC::nlc_geiger_update()
{
    if (m_nlc_clicks.empty() || GetCondition() <= 0.002f || !m_pCurrentActor->g_Alive() || m_pCurrentActor != Level().CurrentViewEntity())
        return;

    // several counters in the slots: one counts
    static u32 counted;
    if (counted == Device.dwFrame)
        return;
    counted = Device.dwFrame;

    const nlc_geiger_cfg& cfg = nlc_geiger();
    const float dt = std::min(Device.fTimeDelta, 0.1f);
    const float field = nlc_rad::field();
    const float rate = std::min(cfg.background + cfg.per_power * field, cfg.max_rate);
    if (rate > 0.f && dt > 0.f)
    {
        // how many this frame (Poisson), each at its own moment of the frame
        const float none = expf(-rate * dt);
        for (float p = ::Random.randF(); p > none; p *= ::Random.randF())
        {
            float volume = ::Random.randF(cfg.volume.x, cfg.volume.y);
            if (::Random.randF() * rate < cfg.background)
                volume *= cfg.background_volume;
            float pitch = ::Random.randF(cfg.pitch.x, cfg.pitch.y);
            m_nlc_clicks[::Random.randI(int(m_nlc_clicks.size()))].play_no_feedback(nullptr, sm_2D, ::Random.randF() * dt, nullptr, &volume, &pitch);
        }
    }

    // the dose rose past a mark. Just put on, or just loaded: only take note
    const float dose = m_pCurrentActor->conditions().GetRadiation();
    int band = 0;
    while (band < int(cfg.doses.size()) && dose >= cfg.doses[band])
        ++band;
    const bool fresh = Device.dwFrame - m_nlc_frame > 1;
    m_nlc_frame = Device.dwFrame;
    if (fresh)
        m_nlc_dose_band = band;
    else if (band > m_nlc_dose_band)
    {
        m_nlc_dose_band = band;
        if (m_nlc_beep._handle())
        {
            float volume = cfg.beep_volume;
            m_nlc_beep.play_no_feedback(nullptr, sm_2D, 0.f, nullptr, &volume);
            m_nlc_beep.play_no_feedback(nullptr, sm_2D, cfg.beep_gap, nullptr, &volume);
        }
    }
    else if (band < m_nlc_dose_band && dose < cfg.doses[m_nlc_dose_band - 1] - cfg.dose_hysteresis)
        m_nlc_dose_band = band;
}

CSimpleDetectorSHOC::CSimpleDetectorSHOC()
{
    m_weight = .5f;
    // m_belt = true;
}

CSimpleDetectorSHOC::~CSimpleDetectorSHOC() {}