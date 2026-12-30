#include "stdafx.h"
#include "nlc_view_lock.h"
#include "Actor.h"
#include "level.h"
#include "../xr_3da/CameraBase.h"
#include "../xr_3da/CameraDefs.h"
#include "../Include/xrRender/Kinematics.h"

// NLC: animation view lock (docs/ANIM_VIEW_LOCK_DESIGN.md 3-4).

ENGINE_API extern float psHUD_FOV;

namespace nlc_view_lock
{
namespace
{
struct Profile
{
    shared_str name;
    float yaw_limit{}; // rad, either side
    float pitch_up{}; // rad, negative offsets
    float pitch_down{}; // rad, positive offsets
    float soft_start{0.55f}; // share of the limit where resistance begins
    float look_k{0.65f};
    u32 acquire_ms{500};
    float recenter_rate{}; // 1/s, 0 = off
    u32 recenter_delay_ms{900};
    float hud_anchor{1.f}; // 1 = hands stay on the anchor
    u32 hud_in_ms{150};
    u32 hud_out_ms{250};
};

enum ETarget : u8
{
    eNone,
    ePoint,
    eBone
};

struct Blend
{
    float from{}, to{}, cur{};
    u32 t0{}, ms{};
};

struct State
{
    bool active{};
    u16 actor_id{u16(-1)};
    Profile p;

    float anchor_yaw{}, anchor_pitch{};
    float off_yaw{}, off_pitch{};
    float cam_yaw{}, cam_pitch{}; // camera angles of the last frame (HUD basis during the blend-out)

    bool acq{};
    u32 acq_t0{}, acq_ms{};
    float acq_yaw0{}, acq_pitch0{};
    float acq_k{1.f}; // input weight while the anchor eases (3.4)
    ETarget target{eNone};
    Fvector point{};
    u16 obj_id{u16(-1)};
    u16 bone_id{BI_NONE};
    float pitch_offset{};

    u32 last_input{};

    Blend hud; // HUD anchor weight
    Blend fov{1.f, 1.f, 1.f, 0, 0}; // transient HUD FOV multiplier
} s;

float smooth01(float t)
{
    clamp(t, 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

void blend_start(Blend& b, float to, u32 ms)
{
    b.from = b.cur;
    b.to = to;
    b.t0 = Device.dwTimeGlobal;
    b.ms = ms;
    if (!ms)
        b.cur = to;
}

void blend_update(Blend& b)
{
    if (b.cur == b.to)
        return;
    const float t = b.ms ? float(Device.dwTimeGlobal - b.t0) / float(b.ms) : 1.f;
    b.cur = t >= 1.f ? b.to : b.from + (b.to - b.from) * smooth01(t);
}

// The first-eye camera's basis for these angles (CCameraFirstEye::Update without noise): rows i (right), j (up), k (dir)
void basis(float yaw, float pitch, Fmatrix& M)
{
    Fquaternion Q;
    Q.rotationYawPitchRoll(0.f, yaw, pitch);
    M.rotation(Q);
    M.transpose();
}

void angles_to(const Fvector& from, const Fvector& to, float& yaw, float& pitch)
{
    Fvector d;
    d.sub(to, from);
    if (d.square_magnitude() < EPS_S)
        return;
    yaw = -d.getH();
    pitch = -d.getP();
}

float deg(LPCSTR sect, LPCSTR key, float def) { return deg2rad(READ_IF_EXISTS(pSettings, r_float, sect, key, def)); }

void read_profile(LPCSTR sect, Profile& p)
{
    p = Profile{};
    p.name = sect;
    p.yaw_limit = deg(sect, "yaw_limit", 40.f);
    p.pitch_up = deg(sect, "pitch_up", 12.f);
    p.pitch_down = deg(sect, "pitch_down", 15.f);
    p.soft_start = std::clamp(READ_IF_EXISTS(pSettings, r_float, sect, "soft_start", 0.55f), 0.f, 0.99f);
    p.look_k = std::clamp(READ_IF_EXISTS(pSettings, r_float, sect, "look_k", 0.65f), 0.f, 2.f);
    p.acquire_ms = READ_IF_EXISTS(pSettings, r_u32, sect, "acquire_ms", 500);
    p.recenter_rate = _max(READ_IF_EXISTS(pSettings, r_float, sect, "recenter_rate", 0.f), 0.f);
    p.recenter_delay_ms = READ_IF_EXISTS(pSettings, r_u32, sect, "recenter_delay_ms", 900);
    p.hud_anchor = std::clamp(READ_IF_EXISTS(pSettings, r_float, sect, "hud_anchor", 1.f), 0.f, 1.f);
    p.hud_in_ms = READ_IF_EXISTS(pSettings, r_u32, sect, "hud_in_ms", 150);
    p.hud_out_ms = READ_IF_EXISTS(pSettings, r_u32, sect, "hud_out_ms", 250);
}

// One axis of the soft limit (3.1): outward steps slow down past soft_start and stop at the limit; steps back are free.
// neg / pos: limits for negative / positive offsets.
float apply_axis(float o, float d, float neg, float pos, float soft)
{
    if (d == 0.f)
        return o;
    const bool outward = (d > 0.f && o >= 0.f) || (d < 0.f && o <= 0.f);
    if (outward)
    {
        const float L = d > 0.f ? pos : neg;
        if (L <= 0.f)
            return o;
        const float k = 1.f - (soft >= 1.f ? 0.f : smooth01((_abs(o) / L - soft) / (1.f - soft)));
        o += d * k;
    }
    else
        o += d;
    clamp(o, -neg, pos);
    return o;
}

bool target_point(Fvector& out)
{
    if (s.target == eBone)
    {
        CObject* O = Level().Objects.net_Find(s.obj_id);
        IKinematics* K = O ? smart_cast<IKinematics*>(O->Visual()) : nullptr;
        if (!K || s.bone_id == BI_NONE || s.bone_id >= K->LL_BoneCount())
        {
            Msg("~ [view_lock] bone target lost (object %u), keeping the last point", u32(s.obj_id));
            s.target = ePoint;
        }
        else
        {
            K->CalculateBones(TRUE); // a culled model keeps stale bone matrices
            Fmatrix M;
            M.mul_43(O->XFORM(), K->LL_GetBoneInstance(s.bone_id).mTransform);
            s.point = M.c;
        }
    }
    if (s.target == eNone)
        return false;
    out = s.point;
    return true;
}

void start_acquire(u32 ms, float pitch_offset_deg)
{
    s.acq = true;
    s.acq_t0 = Device.dwTimeGlobal;
    s.acq_ms = ms ? ms : s.p.acquire_ms;
    s.acq_yaw0 = s.anchor_yaw;
    s.acq_pitch0 = s.anchor_pitch;
    s.acq_k = s.acq_ms ? 0.f : 1.f;
    s.pitch_offset = deg2rad(pitch_offset_deg);
}

bool can_lock(CActor* A, LPCSTR& why)
{
    why = nullptr;
    if (!A)
        why = "no actor";
    else if (!A->g_Alive())
        why = "actor dead";
    else if (A->active_cam() != eacFirstEye)
        why = "camera not first eye";
    else if (A->Holder())
        why = "holder attached";
    else if (A->input_external_handler_installed())
        why = "external input handler";
    else if (A->MovingState() & mcClimb)
        why = "climbing"; // camUpdateLadder steers the yaw after frame()
    return !why;
}
} // namespace

bool begin(LPCSTR profile)
{
    CActor* A = Actor();
    LPCSTR why;
    if (!can_lock(A, why))
    {
        Msg("~ [view_lock] begin %s refused: %s", profile ? profile : "<nil>", why);
        return false;
    }
    if (!profile || !pSettings->section_exist(profile))
    {
        Msg("! [view_lock] begin: profile section [%s] not found", profile ? profile : "<nil>");
        return false;
    }
    if (s.active)
        Msg("~ [view_lock] begin %s replaces %s", profile, s.p.name.c_str());

    // A lock that replaces a running one, or starts while the last one's hands still blend out, keeps that anchor
    // (offset clamped to the new limits, the excess moves the anchor): the camera stays, the hands do not pop.
    const bool carry = s.active || s.hud.cur > 0.f;
    read_profile(profile, s.p);
    CCameraBase* C = A->cam_FirstEye();
    s.active = true;
    s.actor_id = A->ID();
    if (carry)
    {
        s.off_yaw = angle_normalize_signed(C->yaw - s.anchor_yaw);
        s.off_pitch = angle_normalize_signed(C->pitch - s.anchor_pitch);
        clamp(s.off_yaw, -s.p.yaw_limit, s.p.yaw_limit);
        clamp(s.off_pitch, -s.p.pitch_up, s.p.pitch_down);
        s.anchor_yaw = C->yaw - s.off_yaw;
        s.anchor_pitch = C->pitch - s.off_pitch;
    }
    else
    {
        s.anchor_yaw = C->yaw;
        s.anchor_pitch = C->pitch;
        s.off_yaw = s.off_pitch = 0.f;
    }
    s.cam_yaw = C->yaw;
    s.cam_pitch = C->pitch;
    s.acq = false;
    s.acq_k = 1.f;
    s.target = eNone;
    s.last_input = Device.dwTimeGlobal;
    blend_start(s.hud, s.p.hud_anchor, s.p.hud_in_ms);
    Msg("[view_lock] begin profile=%s yaw_limit=%.0f pitch=+%.0f/-%.0f look_k=%.2f hud_anchor=%.2f", profile, rad2deg(s.p.yaw_limit), rad2deg(s.p.pitch_up),
        rad2deg(s.p.pitch_down), s.p.look_k, s.p.hud_anchor);
    return true;
}

void look_at(const Fvector& point, u32 ms, float pitch_offset_deg)
{
    if (!s.active)
    {
        Msg("~ [view_lock] look_at ignored: no lock");
        return;
    }
    s.target = ePoint;
    s.point = point;
    start_acquire(ms, pitch_offset_deg);
}

bool look_at_bone(u16 object_id, LPCSTR bone, u32 ms, float pitch_offset_deg)
{
    if (!s.active)
    {
        Msg("~ [view_lock] look_at_bone ignored: no lock");
        return false;
    }
    CObject* O = Level().Objects.net_Find(object_id);
    IKinematics* K = O ? smart_cast<IKinematics*>(O->Visual()) : nullptr;
    const u16 id = (K && bone && *bone) ? K->LL_BoneID(bone) : BI_NONE;
    if (id == BI_NONE)
    {
        Msg("~ [view_lock] look_at_bone: object %u has no bone [%s]", u32(object_id), bone ? bone : "<nil>");
        return false;
    }
    s.target = eBone;
    s.obj_id = object_id;
    s.bone_id = id;
    target_point(s.point);
    start_acquire(ms, pitch_offset_deg);
    return true;
}

LPCSTR look_at_part(u16 object_id, LPCSTR tokens, u32 ms, float pitch_offset_deg)
{
    if (!s.active)
    {
        Msg("~ [view_lock] look_at_part ignored: no lock");
        return "";
    }
    CActor* A = Actor();
    CObject* O = Level().Objects.net_Find(object_id);
    IKinematics* K = O ? smart_cast<IKinematics*>(O->Visual()) : nullptr;
    if (!A || !K || !tokens || !*tokens)
        return "";

    xr_vector<xr_string> list;
    {
        string256 tok;
        const int n = _GetItemCount(tokens);
        for (int i = 0; i < n; ++i)
        {
            _GetItem(tokens, i, tok);
            xr_strlwr(tok);
            if (tok[0])
                list.emplace_back(tok);
        }
    }

    const CCameraBase* C = A->cam_FirstEye();
    const Fvector eye = C->vPosition;
    Fvector view = C->vDirection;
    view.normalize_safe();

    K->CalculateBones(TRUE); // a culled model keeps stale bone matrices
    u16 best = BI_NONE;
    float best_cos = -2.f;
    for (u16 i = 0, cnt = K->LL_BoneCount(); i < cnt; ++i)
    {
        if (!K->LL_GetBoneVisible(i)) // cut off already
            continue;
        string256 name;
        xr_strcpy(name, K->LL_BoneName(i));
        xr_strlwr(name);
        bool hit = false;
        for (const auto& t : list)
            if (strstr(name, t.c_str()))
            {
                hit = true;
                break;
            }
        if (!hit)
            continue;
        Fmatrix M;
        M.mul_43(O->XFORM(), K->LL_GetBoneInstance(i).mTransform);
        Fvector d;
        d.sub(M.c, eye);
        const float dist = d.magnitude();
        if (dist < EPS_L || dist > 4.f)
            continue;
        d.div(dist);
        const float c = d.dotproduct(view);
        if (c > best_cos)
        {
            best_cos = c;
            best = i;
        }
    }
    if (best == BI_NONE)
    {
        Msg("~ [view_lock] look_at_part: object %u has no bone matching [%s] within 4 m", u32(object_id), tokens);
        return "";
    }
    s.target = eBone;
    s.obj_id = object_id;
    s.bone_id = best;
    target_point(s.point);
    start_acquire(ms, pitch_offset_deg);
    return K->LL_BoneName(best);
}

void end(LPCSTR reason)
{
    if (!s.active)
        return;
    s.active = false;
    s.acq = false;
    s.target = eNone;
    blend_start(s.hud, 0.f, s.p.hud_out_ms);
    Msg("[view_lock] end profile=%s reason=%s offset yaw=%.1f pitch=%.1f", s.p.name.c_str(), reason ? reason : "-", rad2deg(s.off_yaw), rad2deg(s.off_pitch));
}

bool active() { return s.active; }

float offset_angle() { return s.active ? _sqrt(s.off_yaw * s.off_yaw + s.off_pitch * s.off_pitch) : 0.f; }

Fvector anchor_dir()
{
    Fmatrix M;
    basis(s.active ? s.anchor_yaw : s.cam_yaw, 0.f, M);
    Fvector d{M.k.x, 0.f, M.k.z};
    d.normalize_safe();
    return d;
}

void set_hud_fov_k(float k, u32 ms)
{
    if (!_valid(k))
        k = 1.f;
    blend_start(s.fov, std::clamp(k, 0.3f, 1.5f), ms);
}

bool allows_look() { return s.active; }

void on_look(float yaw_delta, float pitch_delta)
{
    if (!s.active)
        return;
    const float k = s.p.look_k * s.acq_k;
    s.off_yaw = apply_axis(s.off_yaw, yaw_delta * k, s.p.yaw_limit, s.p.yaw_limit, s.p.soft_start);
    s.off_pitch = apply_axis(s.off_pitch, pitch_delta * k, s.p.pitch_up, s.p.pitch_down, s.p.soft_start);
    if (yaw_delta != 0.f || pitch_delta != 0.f)
        s.last_input = Device.dwTimeGlobal;
}

float hud_look_share() { return s.active ? 1.f - s.hud.cur : 1.f; }

void frame(CActor* A)
{
    blend_update(s.fov);
    blend_update(s.hud);
    if (!A)
        return;

    if (s.active)
    {
        LPCSTR why;
        if (A->ID() != s.actor_id)
            end("actor changed");
        else if (!can_lock(A, why))
            end(why);
    }

    CCameraBase* C = A->cam_FirstEye();
    if (!C)
        return;

    if (s.active)
    {
        if (s.acq)
        {
            const float t = s.acq_ms ? float(Device.dwTimeGlobal - s.acq_t0) / float(s.acq_ms) : 1.f;
            const float k = smooth01(t);
            Fvector P;
            if (target_point(P))
            {
                // re-aimed from the current eye every frame: the crouch lowers it while the anchor eases (design 1.1.2)
                float ty = s.acq_yaw0, tp = s.acq_pitch0;
                angles_to(C->vPosition, P, ty, tp);
                tp += s.pitch_offset;
                const float dy = angle_normalize_signed(ty - s.acq_yaw0);
                const float dp = angle_normalize_signed(tp - s.acq_pitch0);
                s.anchor_yaw = s.acq_yaw0 + dy * k;
                s.anchor_pitch = s.acq_pitch0 + dp * k;
            }
            s.acq_k = k;
            if (t >= 1.f)
            {
                s.acq = false;
                s.acq_k = 1.f;
                Msg("[view_lock] acquired profile=%s anchor pitch=%.1f (aim offset %.1f) dist=%.2f", s.p.name.c_str(), rad2deg(s.anchor_pitch),
                    rad2deg(s.pitch_offset), s.point.distance_to(C->vPosition));
            }
        }

        if (s.p.recenter_rate > 0.f && Device.dwTimeGlobal - s.last_input > s.p.recenter_delay_ms)
        {
            const float decay = std::exp(-Device.fTimeDelta * s.p.recenter_rate);
            s.off_yaw *= decay;
            s.off_pitch *= decay;
        }

        C->yaw = s.anchor_yaw + s.off_yaw;
        C->pitch = s.anchor_pitch + s.off_pitch;
        if (C->bClampPitch)
        {
            clamp(C->pitch, C->lim_pitch[0], C->lim_pitch[1]);
            s.off_pitch = C->pitch - s.anchor_pitch;
        }
    }

    s.cam_yaw = C->yaw;
    s.cam_pitch = C->pitch;
}

float hud_fov_k() { return s.fov.cur; }

void hud_basis(SCamEffectorInfo& hud, float cam_fov_deg)
{
    const float k = s.hud.cur;
    if (k <= 0.f || cam_fov_deg <= 1.f)
        return;

    // HUD and world use different FOVs: turn the HUD back by the angle that puts the anchor on the same pixel (3.2)
    const float ratio = std::tan(deg2rad(psHUD_FOV * 67.5f) * 0.5f) / std::tan(deg2rad(cam_fov_deg) * 0.5f);
    float dy = angle_normalize_signed(s.cam_yaw - s.anchor_yaw);
    float dp = angle_normalize_signed(s.cam_pitch - s.anchor_pitch);
    clamp(dy, -1.4f, 1.4f);
    clamp(dp, -1.4f, 1.4f);
    const float py = std::atan(std::tan(dy) * ratio);
    const float pp = std::atan(std::tan(dp) * ratio);

    Fmatrix A, B;
    basis(s.cam_yaw, s.cam_pitch, A);
    basis(s.cam_yaw - py * k, s.cam_pitch - pp * k, B);
    auto turn = [&](Fvector& v) {
        const float x = v.dotproduct(A.i), y = v.dotproduct(A.j), z = v.dotproduct(A.k);
        Fvector r;
        r.mul(B.i, x).mad(B.j, y).mad(B.k, z);
        v = r;
    };
    turn(hud.d);
    turn(hud.n);
    turn(hud.r);
}

void reset(LPCSTR reason)
{
    if (s.active)
        Msg("[view_lock] end profile=%s reason=%s", s.p.name.c_str(), reason);
    s = State{};
}
} // namespace nlc_view_lock
