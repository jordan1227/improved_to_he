#include "stdafx.h"
#include "EffectorBobbing.h"

#include "actor.h"
#include "actor_defs.h"
#include "nlc_gait.h" // NLC: gait clock (docs/GAIT_CLOCK_DESIGN.md 3.6)
#include "player_hud.h" // NLC pass 3: exhaustion breathing (script layers)

#define BOBBING_SECT "bobbing_effector"

#define CROUCH_FACTOR 0.75f
#define SPEED_REMINDER 5.f

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

CEffectorBobbing::CEffectorBobbing() : CEffectorCam(eCEBobbing, 10000.f)
{
    fTime = 0;
    fReminderFactor = 0;
    is_limping = false;

    m_fAmplitudeRun = pSettings->r_float(BOBBING_SECT, "run_amplitude");
    m_fAmplitudeWalk = pSettings->r_float(BOBBING_SECT, "walk_amplitude");
    m_fAmplitudeLimp = pSettings->r_float(BOBBING_SECT, "limp_amplitude");

    m_fSpeedRun = pSettings->r_float(BOBBING_SECT, "run_speed");
    m_fSpeedWalk = pSettings->r_float(BOBBING_SECT, "walk_speed");
    m_fSpeedLimp = pSettings->r_float(BOBBING_SECT, "limp_speed");
}

CEffectorBobbing::~CEffectorBobbing() {}

void CEffectorBobbing::SetState(u32 mstate, bool limping, bool ZoomMode)
{
    dwMState = mstate;
    is_limping = limping;
    m_bZoomMode = ZoomMode;
}

// NLC (docs/GAIT_CLOCK_DESIGN.md 3.6, 3.6b): the bob follows the gait clock. Height is 0 (the dip) at each foot contact
// and peaks mid-step; the roll/yaw sway leans toward the planted foot. Amplitude per gait, scaled by the speed ratio,
// cam_bob_k and, on a limp, a deeper dip / lean on the hurt side (cam_bob_limp_k).
BOOL CEffectorBobbing::nlc_process_clock(SCamEffectorInfo& info)
{
    const auto& G = nlc_gait::state();
    const auto& B = nlc_gait::bob_config();
    const bool moving = G.moving; // pass 4 (design 13.6): fades from the release while the stride settles
    if (moving)
        fReminderFactor = std::min(1.f, fReminderFactor + SPEED_REMINDER * Device.fTimeDelta);
    else
        fReminderFactor = std::max(0.f, fReminderFactor - SPEED_REMINDER * Device.fTimeDelta);
    if (g_nlc_cam_bob_k <= 0.f)
        return TRUE;

    float y = 0.f, s = 0.f;
    if (!fsimilar(fReminderFactor, 0))
    {
        nlc_gait::SBobShape sh;
        nlc_gait::bob_shape(sh, g_nlc_cam_bob_limp_k);
        // pass 4 (13.2, 13.5): walk -> run -> sprint and crouch blended over bob_amp_smooth instead of switched
        float A = sh.gait_w <= 1.f ? B.amp_walk + (B.amp_run - B.amp_walk) * sh.gait_w
                                   : B.amp_run + (B.amp_sprint - B.amp_run) * std::min(sh.gait_w - 1.f, 1.f);
        A *= 1.f + (B.crouch_k - 1.f) * sh.crouch_w;
        A *= sh.speed_k * sh.exh_k * g_nlc_cam_bob_k * fReminderFactor; // pass 3: exhaustion (design 12.2 E)
        y = sh.height * A;
        s = sh.sway * A;
    }

    // pass 3 (design 12.2 E): exhausted and standing, the camera takes a share of the hands' breathing clip
    // (sivol_weapon_inertia.script), so both breathe in one rhythm; it gives way as the walking bob fades in
    float breath = 0.f;
    if (G.exh > 0.f && B.exh_breath_k > 0.f && B.exh_breath_anm.size() && g_player_hud)
        for (script_layer* L : g_player_hud->m_script_layers)
            if (L && L->active && L->m_name == B.exh_breath_anm)
            {
                float h, p, b;
                L->XFORM().getHPB(h, p, b);
                // the clip's own power already grows with fatigue (script); exhaustion only fades the share in
                breath = p * B.exh_breath_k * std::min(1.f, G.exh * 4.f) * (1.f - fReminderFactor) * g_nlc_cam_bob_k;
                break;
            }
    // pass 4 (design 13.3): landing dip (the weapon has its own landing kick)
    const float land_y = G.land_y * g_nlc_cam_bob_k;
    const float land_p = B.land_depth > EPS ? land_y / B.land_depth * B.land_pitch : 0.f;
    if (fsimilar(y, 0.f) && fsimilar(s, 0.f) && fsimilar(breath, 0.f) && fsimilar(land_y, 0.f))
        return TRUE;

    Fmatrix M;
    M.identity();
    M.j.set(info.n);
    M.k.set(info.d);
    M.i.crossproduct(info.n, info.d);
    M.c.set(info.p);

    info.p.y += y + land_y;
    Fmatrix R;
    R.setHPB(s, y + breath + land_p, s);
    Fmatrix mR;
    mR.mul(M, R);
    info.d.set(mR.k);
    info.n.set(mR.j);
    return TRUE;
}

BOOL CEffectorBobbing::ProcessCam(SCamEffectorInfo& info)
{
    fTime += Device.fTimeDelta;
    if (nlc_gait::enabled())
        return nlc_process_clock(info);
    if (dwMState & ACTOR_DEFS::mcAnyMove)
    {
        if (fReminderFactor < 1.f)
            fReminderFactor += SPEED_REMINDER * Device.fTimeDelta;
        else
            fReminderFactor = 1.f;
    }
    else
    {
        if (fReminderFactor > 0.f)
            fReminderFactor -= SPEED_REMINDER * Device.fTimeDelta;
        else
            fReminderFactor = 0.f;
    }
    if (!fsimilar(fReminderFactor, 0))
    {
        Fmatrix M;
        M.identity();
        M.j.set(info.n);
        M.k.set(info.d);
        M.i.crossproduct(info.n, info.d);
        M.c.set(info.p);

        // apply footstep bobbing effect
        Fvector dangle;
        float k = ((dwMState & ACTOR_DEFS::mcCrouch) ? CROUCH_FACTOR : 1.f);

        float A, ST;

        if (isActorAccelerated(dwMState, m_bZoomMode))
        {
            A = m_fAmplitudeRun * k;
            ST = m_fSpeedRun * fTime * k;
        }
        else if (is_limping)
        {
            A = m_fAmplitudeLimp * k;
            ST = m_fSpeedLimp * fTime * k;
        }
        else
        {
            A = m_fAmplitudeWalk * k;
            ST = m_fSpeedWalk * fTime * k;
        }

        A *= g_nlc_cam_bob_k; // NLC: headbob strength (legacy path, gait clock off)
        float _sinA = _abs(_sin(ST) * A) * fReminderFactor;
        float _cosA = _cos(ST) * A * fReminderFactor;

        info.p.y += _sinA;
        dangle.x = _cosA;
        dangle.z = _cosA;
        dangle.y = _sinA;

        Fmatrix R;
        R.setHPB(dangle.x, dangle.y, dangle.z);

        Fmatrix mR;
        mR.mul(M, R);

        info.d.set(mR.k);
        info.n.set(mR.j);
    }
    //	else{
    //		fTime		= 0;
    //	}
    return TRUE;
}
