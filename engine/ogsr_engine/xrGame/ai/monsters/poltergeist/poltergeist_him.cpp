#include "stdafx.h"
#include "poltergeist_him.h"
#include "../../../Actor.h"
#include "../../../Inventory.h"
#include "../../../Level.h"
#include "../../../WeaponBinoculars.h"
#include "../../../WeaponKnife.h"
#include "../../../WeaponMagazined.h"
#include "../../../../xr_3da/cameraBase.h"

namespace
{
constexpr float kept = 1.2f, speed_over = 0.25f; // s
constexpr float own_room = 0.35f; // m, he is that wide
struct SMoment
{
    float at;
    Fvector p, eye, dir;
};
xr_vector<SMoment> s_was; // the oldest first
float s_fired{-100.f};
} // namespace

void nlc_polter::him_clear()
{
    s_was.clear();
    s_fired = -100.f;
}
float nlc_polter::his_last_shot() { return s_fired > Device.fTimeGlobal ? 100.f : Device.fTimeGlobal - s_fired; }

void nlc_polter::him_frame(float now)
{
    CActor* A = Actor();
    if (!A || !A->g_Alive() || !A->cam_Active())
    {
        s_was.clear();
        return;
    }
    if (!s_was.empty())
    {
        const SMoment& L = s_was.back();
        if (now == L.at)
            return;
        if (now < L.at || now - L.at > kept || A->Position().distance_to(L.p) > 2.f + 15.f * (now - L.at)) // a load, a teleport
            s_was.clear();
    }
    if (he_has_a_gun())
        if (const u32 st = smart_cast<CWeapon*>(A->inventory().ActiveItem())->GetState(); st == CWeapon::eFire || st == CWeapon::eFire2)
            s_fired = now;
    s_was.push_back({now, A->Position(), A->cam_Active()->vPosition, A->cam_Active()->vDirection});
    u32 old = 0;
    while (old + 1 < s_was.size() && now - s_was[old + 1].at >= kept)
        ++old;
    s_was.erase(s_was.begin(), s_was.begin() + old);
}

Fvector nlc_polter::his_speed()
{
    Fvector v{};
    if (s_was.size() < 2)
        return v;
    const SMoment& L = s_was.back();
    const SMoment* F = &s_was.front();
    for (const SMoment& M : s_was)
        if (L.at - M.at >= speed_over)
            F = &M;
    const float t = L.at - F->at;
    if (t < 0.05f)
        return v;
    v.sub(L.p, F->p).div(t);
    v.y = 0.f;
    return v;
}

bool nlc_polter::his_aim(float ago, Fvector& from, Fvector& dir, float over)
{
    if (s_was.empty())
        return false;
    const SMoment* F = &s_was.front();
    for (const SMoment& M : s_was)
        if (s_was.back().at - M.at >= ago)
            F = &M;
    from = F->eye;
    dir = F->dir;
    if (over > 0.f)
    {
        Fvector sum = dir;
        for (const SMoment& M : s_was)
            if (M.at < F->at && F->at - M.at <= over)
                sum.add(M.dir);
        if (sum.square_magnitude() > EPS)
            dir = sum.normalize();
    }
    return true;
}

bool nlc_polter::he_has_a_gun()
{
    CActor* A = Actor();
    PIItem I = A ? A->inventory().ActiveItem() : nullptr;
    return I && smart_cast<CWeapon*>(I) && !smart_cast<CWeaponKnife*>(I) && !smart_cast<CWeaponBinoculars*>(I);
}

Fvector nlc_polter::ahead_of_him(const CObject* thing, const Fvector& from, const Fvector& at, float speed, const Fvector2& lead)
{
    Fvector v = his_speed();
    const float runs = v.magnitude();
    if (runs < 0.5f || lead.x <= 0.f || speed < 1.f)
        return at;
    v.div(runs);
    float far_ = 0.f;
    Fvector to = at;
    for (u32 n = 0; n < 2; ++n) // the flight gets longer or shorter by it
    {
        far_ = std::min(runs * lead.x * from.distance_to(to) / speed, lead.y);
        to.mad(at, v, far_);
    }
    collide::rq_result R;
    if (Level().ObjectSpace.RayPick(at, v, far_ + own_room, collide::rqtStatic, R, Actor()))
        far_ = std::min(far_, std::max(R.range - own_room, 0.f));
    for (float k = 1.f; k > 0.3f; k -= 0.35f)
    {
        to.mad(at, v, far_ * k);
        Fvector d = Fvector().sub(to, from);
        const float len = d.magnitude();
        if (len > 0.1f && !Level().ObjectSpace.RayPick(from, d.div(len), len, collide::rqtStatic, R, const_cast<CObject*>(thing)))
            return to;
    }
    return at;
}
