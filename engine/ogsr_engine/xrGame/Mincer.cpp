#include "stdafx.h"
#include "alife_space.h"
#include "hit.h"
#include "PHDestroyable.h"
#include "mincer.h"
#include "hudmanager.h"
#include "xrmessages.h"
#include "level.h"
#include "CustomZone.h"
#include "clsid_game.h"
#include "entity_alive.h"
#include "PHDestroyableNotificate.h"
#include "Bolt.h"
#include "PHWorld.h"
#include "clsid_game.h"
#include "../xr_3da/IGame_Persistent.h"
#include "ParticlesObject.h"
#include "PHSkeleton.h"
#include "fl_hook.h"
#include "nlc_whirl.h"
#include "Actor.h"
#include "ActorCondition.h"
#include "artifact.h"
#include "nlc_locomotion.h"
#include "xr_level_controller.h"
#include "../xr_3da/CameraBase.h"
#include "PhysicsCommon.h"
#include "script_engine.h"
#include "script_game_object.h"
#include "CharacterPhysicsSupport.h"
#include "PHMovementControl.h"
#include "movement_manager.h"
#include "detail_path_manager.h"
#include "ai/monsters/basemonster/base_monster.h"
#include "ai/monsters/control_direction.h"
#include "ai/monsters/anomaly_detector.h"
#include "ai/monsters/boar/boar.h"
#include "ai/monsters/chimera/chimera.h"
#include "ai/monsters/pseudogigant/pseudo_gigant.h"
#include "ai/monsters/poltergeist/poltergeist.h"

CMincer::CMincer(void) { m_fActorBlowoutRadiusPercent = 0.5f; }

CMincer::~CMincer(void) {}
void CMincer::OnStateSwitch(EZoneState new_state)
{
    if (m_eZoneState != eZoneStateBlowout && new_state == eZoneStateBlowout)
    {
        if (m_nlc_swarm) // before the bodies are aimed at its centre
        {
            nlc_swarm_place();
            nlc_tele_center(true);
        }
        OBJECT_INFO_VEC_IT it;
        for (it = m_ObjectInfoMap.begin(); m_ObjectInfoMap.end() != it; ++it)
        {
            CPhysicsShellHolder* GO = smart_cast<CPhysicsShellHolder*>((*it).object);
            if (GO && !nlc_zone_spares(GO))
                Telekinesis().activate(GO, m_nlc_swarm ? m_nlc_sw_pull : m_fThrowInImpulse, m_fTeleHeight, 100000);
        }
    }

    if (m_nlc_draws && new_state != eZoneStateBlowout) // also switched off by a script: it gets no updates any more
    {
        nlc_whirl_end();
        if (new_state == eZoneStateDisabled)
            GrassBenderRelease();
    }
    if (new_state == eZoneStateDisabled)
        nlc_whirl_grass_fade();
    if (m_eZoneState == eZoneStateBlowout && new_state != eZoneStateBlowout)
    {
        Telekinesis().clear_deactivate();
        if (m_nlc_swarm)
            nlc_tele_center(false);
    }
    inherited::OnStateSwitch(new_state);
}

void CMincer::Load(LPCSTR section)
{
    inherited::Load(section);

    m_telekinetics.set_destroing_particles(shared_str(pSettings->r_string(section, "tearing_particles")));
    m_telekinetics.set_throw_power(pSettings->r_float(section, "throw_out_impulse"));
    m_telekinetics.set_nlc_pull(std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_pull_min", 0.f), 0.f, 50.f),
                                std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_pull_drag", 0.f), 0.f, 10.f));
    m_torn_particles = pSettings->r_string(section, "torn_particles");
    m_tearing_sound.create(pSettings->r_string(section, "body_tearing_sound"), st_Effect, sg_SourceType);
    m_fActorBlowoutRadiusPercent = pSettings->r_float(section, "actor_blowout_radius_percent");
    // bak
    m_fArtefactSpawnProbabilityTorn = READ_IF_EXISTS(pSettings, r_float, section, "birth_on_torn_probability", 1.0f);
    m_nlc_tear = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_tear", true);
    nlc_sound_shape(m_tearing_sound);
    if (LPCSTR list = READ_IF_EXISTS(pSettings, r_string, section, "nlc_tear_particles", nullptr); list && _GetItemCount(list) == 3)
    {
        string256 one;
        for (int i = 0; i < 3; ++i)
            m_nlc_tear_ptcl[i] = _GetItem(list, i, one);
        m_nlc_tear_pool = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_tear_pool", 0.f), 0.f, 2.5f);
    }
    m_nlc_skeleton_ms = 1000 * READ_IF_EXISTS(pSettings, r_u32, section, "nlc_skeleton_time", 0);

    m_nlc_sw_height = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_swarm_height", 0.f), 0.f, 20.f);
    m_nlc_swarm = m_nlc_sw_height > 0.f;
    if (m_nlc_swarm)
    {
        if (pSettings->line_exist(section, "nlc_swarm_pace"))
            m_nlc_sw_pace = pSettings->r_fvector3(section, "nlc_swarm_pace");
        m_nlc_sw_lurch = std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_swarm_lurch", 0.f), 0.f);
        m_nlc_sw_gather = std::max(READ_IF_EXISTS(pSettings, r_u32, section, "nlc_swarm_gather", 2000), 1u);
        m_nlc_sw_lap = std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_swarm_sound_lap", 4.f), 0.f);
        m_nlc_carry_time = std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_carry_time", 0.f), 0.f);
        m_nlc_carry_height = READ_IF_EXISTS(pSettings, r_float, section, "nlc_carry_height", 2.f);
        m_nlc_carry_turn = READ_IF_EXISTS(pSettings, r_float, section, "nlc_carry_turn", 1.f);
        m_nlc_carry_fling = READ_IF_EXISTS(pSettings, r_float, section, "nlc_carry_fling", 0.f);
        m_nlc_sw_burst = READ_IF_EXISTS(pSettings, r_string, section, "nlc_swarm_burst_particles", "");
        m_nlc_sw_streak = READ_IF_EXISTS(pSettings, r_string, section, "nlc_swarm_streak_particles", "");
        m_nlc_sw_streak_wait = std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_swarm_streak_wait", 5.f), 1.f);
    }

    if (LPCSTR name = READ_IF_EXISTS(pSettings, r_string, section, "nlc_whirl", nullptr))
        m_nlc_whirl = nlc_whirl(name);

    // pSettings->r_fvector3(section,whirlwind_center);
}

BOOL CMincer::net_Spawn(CSE_Abstract* DC)
{
    BOOL result = inherited::net_Spawn(DC);
    nlc_tele_center(false);
    m_telekinetics.SetOwnerObject(smart_cast<CGameObject*>(this));
    m_nlc_drawn.clear();
    m_nlc_draws = m_nlc_actor_near = false;
    m_nlc_air = {};
    m_nlc_guarded = false;
    m_nlc_hurled.clear();
    m_nlc_doomed.clear();
    m_nlc_look_next = m_nlc_live_next = 0;
    if (m_nlc_swarm)
    {
        m_nlc_sw = {};
        m_nlc_sw.time = float(ID() % 97); // neighbours move differently
        m_nlc_sw_done = m_nlc_sw_pulling = false;
        m_nlc_sw_lurching = 0.f;
        m_nlc_sw_next = m_nlc_sw_streak_wait * ::Random.randF(0.3f, 1.f);
        m_nlc_sw_angle = float(ID() % 63) * 0.1f;
        m_nlc_sw_sway = 1.f;
        m_nlc_sw_sink = 0.f;
    }
    return result;
}
void CMincer::net_Destroy()
{
    nlc_whirl_grass_release();
    inherited::net_Destroy();
    m_telekinetics.clear_impacts();
}
void CMincer::feel_touch_new(CObject* O)
{
    inherited::feel_touch_new(O);
    if (m_eZoneState == eZoneStateBlowout && (m_dwBlowoutExplosionTime > (u32)m_iStateTime) && !nlc_zone_spares(O))
    {
        CPhysicsShellHolder* GO = smart_cast<CPhysicsShellHolder*>(O);
        Telekinesis().activate(GO, m_nlc_swarm ? m_nlc_sw_pull : m_fThrowInImpulse, m_fTeleHeight, 100000);
    }
}
BOOL CMincer::feel_touch_contact(CObject* O) { return inherited::feel_touch_contact(O) && smart_cast<CPhysicsShellHolder*>(O); }

void CMincer::AffectThrow(SZoneObjectInfo* O, CPhysicsShellHolder* GO, const Fvector& throw_in_dir, float dist)
{
    if ((m_nlc_air.state == eNlcAirUp || m_nlc_air.state == eNlcAirHurled) && GO->CLS_ID == CLSID_OBJECT_ACTOR) // nlc_air_burst does it
        return;
    if (std::find(m_nlc_hurled.begin(), m_nlc_hurled.end(), GO->ID()) != m_nlc_hurled.end() ||
        std::any_of(m_nlc_drawn.begin(), m_nlc_drawn.end(), [GO](const SNlcDrawn& d) { return d.id == GO->ID() && d.up == SNlcDrawn::eUp; })) // nlc_mob_burst
        return;
    if (GO->CLS_ID == CLSID_OBJECT_ACTOR && m_nlc_air.state == eNlcAirFree && m_nlc_air.loose && Device.dwTimeGlobal < m_nlc_air.free_at + 1200)
        return; // he has just broken loose between walls and has paid for it
    if (GO->CLS_ID == CLSID_OBJECT_ACTOR && m_nlc_tear && !nlc_will_tear(GO->ID())) // on the ground: if it kills him
        m_nlc_doomed.push_back({GO->ID(), Device.dwTimeGlobal + 1000});
    if (m_nlc_whirl && m_nlc_tear && GO->cast_stalker() && smart_cast<CEntityAlive*>(GO)->g_Alive() && !nlc_will_tear(GO->ID())) // 5.28: the pull does not kill them any more
        m_nlc_doomed.push_back({GO->ID(), Device.dwTimeGlobal + 1600});
    inherited::AffectThrow(O, GO, throw_in_dir, dist);
}

// NLC ( docs/ANOMALY_VISUALS_DESIGN.md 5.26, 5.27 ): whoever is still near the middle when it takes hold leaves the ground and is carried round. He cannot
// steer up there; changing the movement key over and over and tearing the mouse about is struggling. It fills a bar, and the fuller it is, the farther out he circles.
// The whole bar: the weak and the average one let go of him; with less than a fifth the burst has him for good
bool CMincer::nlc_air_start(CActor* A, const Fvector& C)
{
    const SNlcWhirl& W = *m_nlc_whirl;
    if (W.lift <= 0.f || m_nlc_air.state != eNlcAirNone || float(m_iStateTime) < W.lift_from * 1000.f || m_iStateTime + 700 > s32(m_dwBlowoutExplosionTime))
        return false;
    CCharacterPhysicsSupport* cps = A->character_physics_support();
    CPHMovementControl* mc = cps ? cps->movement() : nullptr;
    if (!mc || !mc->CharacterExist() || !ph_world || mc->nlc_launched() || A->IsTalking() || A->Position().distance_to_xz(C) > W.lift_in * Radius() ||
        _abs(A->Position().y - nlc_fx_xform().c.y) > 1.7f) // on another floor
        return false;
    const float ground = std::min(A->Position().y, nlc_fx_xform().c.y + 0.5f), room = nlc_room_above(W.lift + 3.2f) - (ground - nlc_fx_xform().c.y);
    const float height = std::min(W.lift, room - 2.6f); // his 1.9 m, what the way sways, and some for the burst
    if (height < 0.6f)
    {
        m_nlc_air.state = eNlcAirPinned;
        nlc_zone_msg("~ [whirl] %s: the player is not lifted: only %.1f m under the ceiling", cName().c_str(), room);
        return false;
    }
    m_nlc_air = {};
    m_nlc_air.state = eNlcAirUp;
    m_nlc_air.angle = atan2f(A->Position().z - C.z, A->Position().x - C.x);
    m_nlc_air.radius = A->Position().distance_to_xz(C);
    m_nlc_air.limit = Radius();
    m_nlc_air.ground = ground;
    m_nlc_air.height = height;
    m_nlc_air.counts = A->m_nlc_mouse;
    m_nlc_air.keys_seen = m_nlc_air.keys_first = A->m_nlc_key_changes;
    m_nlc_air.turned = A->m_nlc_mouse_turn;
    m_nlc_air.power = A->conditions().GetPower();
    luabind::functor<bool> view;
    m_nlc_air.view = !ai().script_engine().functor("sivol_anom_effects.whirl_view", view) || view();
    nlc_zone_msg("~ [whirl] %s: the player is lifted after %.1f s, %.2f of its radius from the middle, %.1f m up; stamina %.2f, view %d", cName().c_str(), float(m_iStateTime) * 0.001f,
                 m_nlc_air.radius / Radius(), height, m_nlc_air.power, m_nlc_air.view);
    return true;
}

float CMincer::nlc_fuse() const { return std::min(float(m_iStateTime) / float(std::max(m_dwBlowoutExplosionTime, 1u)), 1.f); }

void CMincer::nlc_air_update(CActor* A, const Fvector& C, float dt)
{
    CCharacterPhysicsSupport* cps = A->character_physics_support();
    CPHMovementControl* mc = cps ? cps->movement() : nullptr;
    if (!mc || !mc->CharacterExist() || !ph_world || A->Holder())
    {
        nlc_air_free(A, "taken away", false);
        return;
    }
    if (dt < 0.0005f)
        return;
    const SNlcWhirl& W = *m_nlc_whirl;
    auto& a = m_nlc_air;
    const float real = dt, R = Radius(), hold = W.hold * R, fuse = nlc_fuse();
    dt = std::min(dt, 0.1f);
    auto smooth = [](float k) { return k = std::clamp(k, 0.f, 1.f), k * k * (3.f - 2.f * k); };
    auto way = [&] {
        const float up = smooth(a.t / W.lift_time);
        return Fvector{C.x + _cos(a.angle) * a.radius, a.ground + a.height * up + 0.08f * up * _sin(a.t * 2.7f), C.z + _sin(a.angle) * a.radius};
    };
    const Fvector from = way();
    Fvector off;
    off.sub(from, A->Position());
    if (off.square_magnitude() > 6.25f) // teleported, or it hangs somewhere
    {
        nlc_air_free(A, "lost", false);
        return;
    }

    // his struggle: the mouse counts by how far it turns the view, so it is the same with every mouse, and worth less the slower the view follows
    a.mouse += (float(A->m_nlc_mouse - a.counts) / real - a.mouse) * std::min(real / 0.35f, 1.f);
    a.counts = A->m_nlc_mouse;
    a.mouse_most = std::max(a.mouse_most, a.mouse);
    a.swing += (float(A->m_nlc_mouse_turn - a.turned) / real - a.swing) * std::min(real / 0.35f, 1.f);
    a.turned = A->m_nlc_mouse_turn;
    a.swing_most = std::max(a.swing_most, a.swing);
    const float breath = std::clamp(A->conditions().GetPower() * 8.f, 0.f, 1.f), ease = std::min(dt * 6.f, 1.f);
    // the keys: only another one than the last counts as a tug, holding one is worth little
    constexpr float fades = 0.4f; // s
    a.tugs = a.tugs * expf(-real / fades) + float(A->m_nlc_key_changes - a.keys_seen);
    a.keys_seen = A->m_nlc_key_changes;
    const float pulls = std::max(std::min(a.tugs / (W.tugs * fades), 1.f), A->m_nlc_keys_held ? W.holds : 0.f);
    a.by_keys += (W.keys * pulls * breath - a.by_keys) * ease;
    a.by_mouse += ((1.f - W.keys) * std::min(a.swing / W.mouse, 1.f) * breath - a.by_mouse) * ease;
    const float effort = std::min(a.by_keys + a.by_mouse, 1.f);
    a.work_keys += a.by_keys * dt;
    a.work_mouse += a.by_mouse * dt;
    if (!GodMode())
        A->conditions().ChangePower(-W.breath * effort * dt);

    const float before = a.bar;
    a.bar += (effort / W.need / std::max(A->nlc_spring_artefact() ? W.ruby : 1.f, 0.1f) - W.sag * std::max(1.f - effort * 5.f, 0.f)) * dt;
    clamp(a.bar, 0.f, 1.f);
    if (before < W.enough && a.bar >= W.enough) // he feels it give
    {
        if (!a.gave && a.view)
            A->nlc_air_jolt();
        a.gave = true;
    }

    a.t += dt;
    const float astray = _sqrt(off.x * off.x + off.z * off.z);
    const float wall = std::clamp((astray - 0.3f) / 0.3f, 0.f, 1.f); // a wall holds him: a smaller round, and the way hardly runs on without him
    if (wall > 0.f)
        a.limit = std::max(std::min(a.limit, a.radius) - 3.f * wall * dt, std::min(0.3f, hold));
    else
        a.limit = std::min(a.limit + 0.6f * dt, R);
    if (wall > 0.5f)
        a.stuck += dt;
    const float to_radius = std::min(hold + (R - hold) * a.bar, a.limit);
    a.radius += std::clamp(to_radius - a.radius, -(wall > 0.f ? 4.f : 2.f) * dt, 2.f * dt);
    a.full = a.bar >= 1.f ? a.full + dt : 0.f;
    if (W.breaks && a.full > 0.f && (a.radius > 0.92f * R || a.full > 0.6f)) // between walls he does not get that far out
    {
        nlc_air_free(A, "broke loose", true);
        return;
    }
    a.turn = std::min(PI_MUL_2 / W.turn * (1.f + 0.6f * fuse * fuse) * smooth(a.t / 0.8f), 6.f / std::max(a.radius, 0.1f));
    a.turn *= 1.f - 0.85f * wall;
    a.angle += a.turn * dt;
    nlc_carry_on(mc, way(), from, off, real, dt);

    const Fvector to = Fvector{C.x - A->Position().x, 0.f, C.z - A->Position().z}.normalize_safe(), look = Device.vCameraDirection;
    const float right = Fvector{look.z, 0.f, -look.x}.normalize_safe().dotproduct(to); // the middle is on his right: he leans that way
    const float shake = (W.shake.x + (W.shake.y - W.shake.x) * fuse * _sqrt(fuse)) * (0.75f + 0.5f * effort);
    A->nlc_air_view(W.look_at(fuse), a.view ? -deg2rad(W.lean) * right * smooth(a.t) : 0.f, a.view ? deg2rad(shake) * smooth(a.t / W.lift_time) : 0.f);
    if (const float yaw = W.drag * a.turn * dt; a.view && yaw > 0.00001f)
        A->cam_Active()->Move(kLEFT, yaw);
}

// One frame along the way: its own speed and a soft correction
void CMincer::nlc_carry_on(CPHMovementControl* mc, const Fvector& to, const Fvector& from, const Fvector& off, float real, float dt)
{
    Fvector v;
    v.sub(to, from).div(dt);
    v.mad(off, std::min(5.f, 0.5f / dt));
    v.y += ph_world->Gravity() * std::min(real, 0.05f) * 0.5f;
    if (const float l = v.magnitude(); l > 11.f)
        v.mul(11.f / l);
    mc->nlc_launch(v, u32(real * 1000.f) + 60);
    mc->BlockDamageSet(u64(ceilf((real + 0.1f) / float(fixed_step))));
}

// He falls. landing: it costs him something
void CMincer::nlc_air_free(CActor* A, LPCSTR why, bool landing)
{
    auto& a = m_nlc_air;
    a.state = eNlcAirFree;
    a.free_at = Device.dwTimeGlobal;
    a.loose = landing;
    nlc_zone_msg("~ [whirl] %s: the player is let go ( %s ) after %.1f s in the air, %.2f of its radius from the middle, %.1f m up; %s", cName().c_str(), why, a.t, a.radius / Radius(),
                 A->Position().y - a.ground, nlc_air_told(A).c_str());
    CCharacterPhysicsSupport* cps = A->character_physics_support();
    if (!landing || !cps || !cps->movement() || !cps->movement()->CharacterExist())
        return;
    const float s = _sin(a.angle), c = _cos(a.angle), along = a.turn * a.radius * 0.4f, high = std::max(A->Position().y - a.ground, 0.f);
    cps->movement()->nlc_launch(Fvector{c * 2.5f - s * along, 0.f, s * 2.5f + c * along}, 100);
    cps->movement()->BlockDamageSet(u64(ceilf((_sqrt(2.f * high / ph_world->Gravity()) + 0.5f) / float(fixed_step)))); // the landing is dealt by nlc_flight_update
    m_nlc_flight.tag = "whirl";
    m_nlc_flight.at = std::max(Device.dwTimeGlobal, 1u);
    m_nlc_flight.power = m_fMaxPower * m_nlc_whirl->land_free;
    m_nlc_flight.y = a.ground;
    m_nlc_flight.top = A->Position().y;
    m_nlc_flight.health = A->GetfHealth();
    m_nlc_flight.report = m_nlc_flight.at + 400;
    if (const float power = m_fMaxPower * m_nlc_whirl->loose; power > 0.001f) // nobody gets out of it without a scratch
    {
        nlc_zone_msg("~ [whirl] %s: it costs him %.2f of damage now and %.2f at the landing; health %.2f", cName().c_str(), power, m_nlc_flight.power, m_nlc_flight.health);
        m_nlc_guarded = true;
        CreateHit(A->ID(), ID(), Fvector{0.f, 1.f, 0.f}, power, 0, Fvector{0.f, 0.f, 0.f}, 0.f, m_eHitTypeBlowout);
    }
}

// How he struggled, for the log
xr_string CMincer::nlc_air_told(CActor* A) const
{
    const auto& a = m_nlc_air;
    return xr_string(make_string("bar %.0f %% ( %.1f s of full effort: keys %.1f ( %u changes, %.1f per s ), mouse %.1f; at most %.0f degrees/s, %.0f counts/s ), %.1f s against a wall, stamina %.2f -> %.2f", a.bar * 100.f,
                                 a.work_keys + a.work_mouse, a.work_keys, a.keys_seen - a.keys_first, float(a.keys_seen - a.keys_first) / std::max(a.t, 0.1f), a.work_mouse, a.swing_most, a.mouse_most, a.stuck, a.power, A->conditions().GetPower())
                         .c_str());
}

// Off along the circle and a little outwards; else more or less to the side, where there is room
bool CMincer::nlc_hurl_plan(const Fvector& from, float angle, float body, bool mutant, float slow_fall, float hangs, SNlcFlight& F)
{
    const Fvector out{_cos(angle), 0.f, _sin(angle)};
    bool flies = false;
    for (const float turn : {0.f, -0.7f, 0.7f, -1.4f, 1.4f})
    {
        const float at = angle + 1.22f + turn;
        flies = nlc_flight_plan(from, Fvector{_cos(at) * m_nlc_whirl->hurl, 0.f, _sin(at) * m_nlc_whirl->hurl}, out, 0.5f, body, mutant, slow_fall, 1.f, F, hangs);
        if (!flies || (F.why && strstr(F.why, "carried on")))
            break;
    }
    return flies;
}

// The burst while he is up there: less, the harder he has struggled; and off along the circle
void CMincer::nlc_air_burst(CActor* A)
{
    const SNlcWhirl& W = *m_nlc_whirl;
    auto& a = m_nlc_air;
    Fvector C;
    Center(C);
    if (A->Holder() || A->Position().distance_to(C) > Radius() + W.lift + 2.5f) // in the last frame
    {
        nlc_air_free(A, "lost", false);
        return;
    }
    a.state = eNlcAirHurled;
    CCharacterPhysicsSupport* cps = A->character_physics_support();
    CPHMovementControl* mc = cps ? cps->movement() : nullptr;
    const bool little = a.bar < W.enough, dies = little && W.deadly && !GodMode();
    const float share = little ? W.burst.x : W.burst.y + (W.burst.z - W.burst.y) * (a.bar - W.enough) / std::max(1.f - W.enough, 0.01f);
    const float power = dies ? 1000.f : m_fMaxPower * share; // no suit helps
    m_nlc_guarded = !little;
    if (m_nlc_tear)
        m_nlc_doomed.push_back({A->ID(), Device.dwTimeGlobal + 1000}); // before the hit: his death asks for it
    SNlcFlight F;
    if (dies) // he is torn right here
        mc ? mc->nlc_launch(Fvector{0.f, 0.f, 0.f}, 100) : void();
    else if (mc && mc->CharacterExist() && ph_world)
    {
        const CArtefact* slow = A->nlc_slow_fall_artefact();
        if (nlc_hurl_plan(A->Position(), a.angle, 1.9f, false, slow ? slow->m_nlc_slow_fall : 0.f, std::max(A->Position().y - a.ground, 0.f), F))
        {
            mc->nlc_launch(F.v, 200);
            mc->BlockDamageSet(u64(ceilf((F.time + 0.4f) / float(fixed_step))));
        }
        else // he drops: the landing is dealt by nlc_flight_update
            mc->BlockDamageSet(u64(ceilf((_sqrt(2.f * std::max(A->Position().y - a.ground, 0.f) / ph_world->Gravity()) + 0.5f) / float(fixed_step))));
        m_nlc_flight.tag = "whirl";
        m_nlc_flight.at = std::max(Device.dwTimeGlobal, 1u);
        m_nlc_flight.power = m_fMaxPower * W.land;
        m_nlc_flight.y = a.ground;
        m_nlc_flight.top = A->Position().y;
        m_nlc_flight.health = A->GetfHealth();
        m_nlc_flight.report = m_nlc_flight.at + 400;
    }
    nlc_zone_msg("~ [whirl] %s: the burst has the player in the air after %.1f s, %.2f of its radius from the middle, %.1f m up: %s, %.0f %% of its power, %.2f; %s", cName().c_str(), a.t,
                 a.radius / Radius(), A->Position().y - a.ground, dies ? "he dies" : little ? "all of it" : "he has struggled", share * 100.f, power, nlc_air_told(A).c_str());
    if (!dies)
        nlc_zone_msg("~ [whirl] %s: he is hurled %.1f m aside in %.1f s ( %s ), %.2f of damage waits for the landing; health %.2f", cName().c_str(), F.aside, F.time, F.why ? F.why : "-",
                     m_nlc_flight.power, A->GetfHealth());
    CreateHit(A->ID(), ID(), Fvector{0.f, 1.f, 0.f}, power, 0, Fvector{0.f, 0.f, 0.f}, 0.f, m_eHitTypeBlowout); // no shove: he flies as planned
    PlayHitParticles(A);
}

// key nlc_whirl_lift of a creature: false = too heavy, it is only held on the ground
static bool nlc_whirl_lifts(CBaseMonster* M) { return READ_IF_EXISTS(pSettings, r_bool, M->cNameSect(), "nlc_whirl_lift", true); }

static bool nlc_whirl_jumps(CBaseMonster* M) // in the air by a jump of its own
{
    CControlJump* jump = M->nlc_thrown() ? nullptr : M->com_man().get_jump_control();
    return jump && jump->nlc_in_flight();
}

static float nlc_smooth(float k)
{
    clamp(k, 0.f, 1.f);
    return k * k * (3.f - 2.f * k);
}

Fvector CMincer::nlc_mob_way(const SNlcDrawn& d, const Fvector& C) const
{
    const float up = nlc_smooth(d.t / m_nlc_whirl->lift_time);
    return {C.x + _cos(d.angle) * d.radius, d.ground + d.start + (d.height - d.start) * up + 0.12f * up * _sin(d.t * 2.3f + float(d.id % 7)), C.z + _sin(d.angle) * d.radius};
}

float CMincer::nlc_mob_step(SNlcDrawn& d, const Fvector& C, const Fvector& off, float dt)
{
    const SNlcWhirl& W = *m_nlc_whirl;
    if (d.own.square_magnitude() > 0.01f) // the speed it came with carries it on for a moment
    {
        const float x = _cos(d.angle) * d.radius + d.own.x * dt, z = _sin(d.angle) * d.radius + d.own.z * dt;
        d.radius = std::min(_sqrt(x * x + z * z), Radius());
        if (d.radius > 0.05f)
            d.angle = atan2f(z, x);
        d.own.mul(expf(-dt * 5.f));
    }
    d.t += dt;
    const float wall = std::clamp((_sqrt(off.x * off.x + off.z * off.z) - 0.3f) / 0.3f, 0.f, 1.f);
    if (wall > 0.f)
        d.rests = std::max(std::min(d.rests, d.radius) - 3.f * wall * dt, 0.3f);
    d.stuck += wall > 0.5f ? dt : 0.f;
    d.radius += std::clamp(d.rests - d.radius, -(wall > 0.f ? 4.f : 2.f) * dt, 2.f * dt);
    const float fuse = nlc_fuse(), turn = std::min(PI_MUL_2 / W.turn * (1.f + 0.6f * fuse * fuse) * nlc_smooth(d.t / 0.8f), 6.f / std::max(d.radius, 0.1f)) * (1.f - 0.85f * wall);
    d.angle += turn * dt;
    return turn;
}

// Dead up there: its body goes on along the same way, limp. The burst tears it or, in a weak one, flings it out whole
void CMincer::nlc_mob_limp(CBaseMonster* M, SNlcDrawn& d, const Fvector& C, float dt)
{
    CPhysicsShell* shell = M->PPhysicsShell();
    if (!shell || !shell->isActive() || dt < 0.0005f)
        return;
    CTeleWhirlwindObject* body = smart_cast<CTeleWhirlwindObject*>(m_telekinetics.find_object(M));
    const bool fresh = d.up == SNlcDrawn::eUp;
    if (fresh)
    {
        d.up = SNlcDrawn::eLimp;
        if (body) // from when it was alive: it knows nothing of the body
            m_telekinetics.remove_object(M);
        body = smart_cast<CTeleWhirlwindObject*>(m_telekinetics.activate(M, m_nlc_swarm ? m_nlc_sw_pull : m_fThrowInImpulse, m_fTeleHeight, 100000));
        nlc_zone_msg("~ [whirl] %s: [%s] is dead after %.1f s in the air, raised by %.1f m, %.2f of its radius from the middle%s", cName().c_str(), M->cName().c_str(), d.t,
                     M->Position().y - d.ground - d.start, M->Position().distance_to_xz(C) / Radius(), body ? "" : "; it cannot carry the body");
    }
    if (!body || (!fresh && !body->nlc_led()))
        return;
    const float real = dt;
    dt = std::min(dt, 0.1f);
    Fvector from = nlc_mob_way(d, C), at, speed, off, v;
    if (!body->nlc_mass_center(at, speed)) // not Position(): that is at its feet and swings round it when it tumbles
        return;
    if (fresh)
        d.body = std::clamp(at.y - from.y, 0.f, 1.5f);
    from.y += d.body;
    off.sub(from, at);
    if (off.square_magnitude() > 6.25f)
    {
        body->nlc_lead_end(); // from now on it is drawn in like any other body
        nlc_zone_msg("~ [whirl] %s: the body of [%s] is %.1f m off its way, it is only drawn in", cName().c_str(), M->cName().c_str(), off.magnitude());
        return;
    }
    const float turn = nlc_mob_step(d, C, Fvector{off.x * 0.3f, 0.f, off.z * 0.3f}, dt); // limp it swings: a wall only from 1 m off its way
    Fvector to = nlc_mob_way(d, C);
    to.y += d.body;
    v.sub(to, from).div(dt);
    if (const float l = v.magnitude(); l > 11.f)
        v.mul(11.f / l);
    const float round = -std::min(turn * turn, 40.f);
    body->nlc_lead(to, v, Fvector{(to.x - C.x) * round, 0.f, (to.z - C.z) * round}, turn * 0.8f);
    if (fresh)
        shell->set_LinearVel(v);
    if (Device.dwTimeGlobal >= d.live)
    {
        d.live = Device.dwTimeGlobal + 500;
        nlc_zone_msg("~ [whirl_live] %s: the body of [%s] %.1f s: %.2f of its radius from the middle ( way %.2f ), %.2f m up, frame %.0f ms", cName().c_str(), M->cName().c_str(), d.t,
                     at.distance_to_xz(C) / Radius(), d.radius / Radius(), at.y - d.ground, real * 1000.f);
    }
}

// One line for everything that came within reach: what became of it
void CMincer::nlc_mob_told(const SNlcDrawn& d, bool burst)
{
    CBaseMonster* M = smart_cast<CBaseMonster*>(Level().Objects.net_Find(d.id));
    if (d.since < 0.f)
        return;
    const bool alive = M && !M->getDestroy() && M->g_Alive();
    LPCSTR what = d.k <= 0.f ? "not drawn at all" : d.up == SNlcDrawn::eLimp ? "lifted, dead up there" : d.up == SNlcDrawn::eLetGo || d.up == SNlcDrawn::eUp ? "lifted alive" :
        !alive ? "died on the ground" : d.gone ? "got away" : burst ? ( d.stays ? "held on the ground until the burst" : "within reach until the burst" ) : "within reach until it was switched off";
    nlc_zone_msg("~ [whirl] %s and [%s]: %s; within reach from %.1f s to %.1f s, lifted at %.1f s, at the nearest %.2f of its radius from the middle, at the end %.2f; up to %.1f m/s, share of the pull %.2f, jumped %d",
                 cName().c_str(), M ? M->cName().c_str() : "?", what, d.since, d.until, d.lifted, d.nearest, d.at, d.fastest, d.k, d.jumped);
}

// Living mutants go up as well ( 5.27, 5.28 ), except those with nlc_whirl_lift = false. They do not struggle, and up there they die.
// true = it is up there, nothing else may move it
bool CMincer::nlc_mob_update(CBaseMonster* M, SNlcDrawn& d, const Fvector& C, float dt)
{
    const SNlcWhirl& W = *m_nlc_whirl;
    CCharacterPhysicsSupport* cps = M->character_physics_support();
    CPHMovementControl* mc = cps ? cps->movement() : nullptr;
    if (d.up == SNlcDrawn::eLetGo || !mc || !mc->CharacterExist() || !ph_world)
        return false;
    const float R = Radius();
    if (d.up == SNlcDrawn::eGround)
    {
        const u32 now = Device.dwTimeGlobal;
        const bool jumps = nlc_whirl_jumps(M) || M->com_man().is_jumping(); // over the middle it is snatched out of its jump
        if (W.lift <= 0.f || d.stays || float(m_iStateTime) < W.lift_from_mutants * 1000.f || m_iStateTime + 900 > s32(m_dwBlowoutExplosionTime) || now < d.ask ||
            M->Position().distance_to_xz(C) > W.lift_in * R || _abs(M->Position().y - nlc_fx_xform().c.y) > (jumps ? 2.8f : 1.7f))
            return false;
        d.ask = now + (jumps ? 50 : 200);
        Fvector speed;
        mc->GetCharacterVelocity(speed);
        const float own = float((u32(M->ID()) * 2654435761u) >> 16 & 0xffff) / 65536.f, tall = std::clamp(mc->Box().max.y, 0.5f, 2.2f); // each at its own place
        d.ground = std::min(M->Position().y, nlc_fx_xform().c.y + 0.5f);
        d.start = std::max(M->Position().y - d.ground, 0.f);
        const float room = nlc_room_above(W.lift + 5.f) - (d.ground - nlc_fx_xform().c.y) - tall - 0.7f;
        d.height = std::min(std::max(W.lift * (0.75f + 0.25f * own), d.start + 1.f), room);
        const bool low = d.height - d.start < 0.6f;
        LPCSTR no = low ? "no room above it" : M->nlc_throw_refused(ID(), true);
        d.stays = no && ((low && d.start < 0.5f) || !strcmp(no, "never thrown") || !strcmp(no, "in a scene")); // else it is only busy
        if (!no && !M->nlc_throw(Fvector{0.f, 1.f, 0.f}, float(m_dwBlowoutExplosionTime - u32(m_iStateTime)) * 0.001f + 1.2f, ID(), "whirl", true))
        {
            no = M->nlc_throw_refused(ID(), true); // its own jump or charge has just been cut short, perhaps it is only busy
            if (!no)
                no = "it has no clip for it", d.stays = true;
        }
        if (no)
        {
            if (!d.told)
                nlc_zone_msg("~ [whirl] %s: [%s], %.0f kg, is not lifted after %.1f s: %s", cName().c_str(), M->cName().c_str(), mc->GetMass(), float(m_iStateTime) * 0.001f, no);
            d.told = true;
            return false;
        }
        d.up = SNlcDrawn::eUp;
        d.t = 0.f;
        d.lifted = float(m_iStateTime) * 0.001f;
        d.dies_at = std::min(1.f, 0.8f * (d.height - d.start));
        d.own.set(speed.x, 0.f, speed.z);
        if (const float l = d.own.magnitude(); l > 9.f)
            d.own.mul(9.f / l);
        d.angle = atan2f(M->Position().z - C.z, M->Position().x - C.x);
        d.radius = M->Position().distance_to_xz(C);
        d.rests = R * (0.28f + 0.27f * own);
        nlc_zone_msg("~ [whirl] %s: [%s], %.0f kg, is lifted after %.1f s, %.2f of its radius from the middle, %.1f m up, from %.1f m%s, at %.1f m/s; health %.2f", cName().c_str(), M->cName().c_str(), mc->GetMass(),
                     float(m_iStateTime) * 0.001f, d.radius / R, d.height, d.start, jumps ? " in a jump" : "", speed.magnitude(), M->GetfHealth());
    }
    if (!M->nlc_thrown()) // something else has ended it
    {
        d.up = SNlcDrawn::eLetGo;
        nlc_zone_msg("~ [whirl] %s: [%s] is let go after %.1f s in the air: its flight was ended", cName().c_str(), M->cName().c_str(), d.t);
        return false;
    }
    if (dt < 0.0005f)
        return true;
    const float real = dt;
    dt = std::min(dt, 0.1f);
    const Fvector from = nlc_mob_way(d, C);
    Fvector off;
    off.sub(from, M->Position());
    if (off.square_magnitude() > 6.25f)
    {
        d.up = SNlcDrawn::eLetGo;
        nlc_zone_msg("~ [whirl] %s: [%s] is let go after %.1f s in the air: %.1f m off its way", cName().c_str(), M->cName().c_str(), d.t, off.magnitude());
        return false;
    }
    const float turn = nlc_mob_step(d, C, off, dt);
    nlc_carry_on(mc, nlc_mob_way(d, C), from, off, real, dt);
    float now, target; // and it turns with the leaves
    M->control().direction().get_heading(now, target);
    M->control().direction().nlc_force_heading(angle_normalize(now - 0.8f * turn * dt));
    // only what the Whirligig itself has raised it by counts, no jump and no slope; the hit is dealt a frame later ( nlc_mob_limp )
    if (!d.killed && M->Position().y - d.ground - d.start >= d.dies_at)
    {
        d.killed = std::max(Device.dwTimeGlobal, 1u);
        CreateHit(M->ID(), ID(), Fvector{0.f, 1.f, 0.f}, 1000.f, 0, Fvector{0.f, 0.f, 0.f}, 0.f, m_eHitTypeBlowout);
    }
    else if (d.killed > 1 && Device.dwTimeGlobal > d.killed + 700)
    {
        d.killed = 1;
        nlc_zone_msg("! [whirl] %s: [%s] should be dead, health %.2f", cName().c_str(), M->cName().c_str(), M->GetfHealth());
    }
    return true;
}

void CMincer::nlc_mob_burst(CBaseMonster* M, SNlcDrawn& d)
{
    CPHMovementControl* mc = M->character_physics_support()->movement();
    d.up = SNlcDrawn::eLetGo;
    m_nlc_hurled.push_back(M->ID()); // no other hit
    SNlcFlight F;
    if (nlc_hurl_plan(M->Position(), d.angle, std::clamp(mc->Box().max.y, 0.6f, 2.2f), true, 0.f, std::max(M->Position().y - d.ground, 0.f), F))
        M->nlc_throw_on(F.v, F.time);
    M->anomaly_detector().nlc_lift(); // it comes down where the anomalies it avoids do not let it walk
    if (m_nlc_tear)
        m_nlc_doomed.push_back({M->ID(), Device.dwTimeGlobal + 1000});
    const float share = m_nlc_whirl->burst_mutants; // of its health: the immunities of the kinds are meant for the many small hits on the ground
    nlc_zone_msg("~ [whirl] %s: the burst has [%s] after %.1f s in the air, %.1f m up, %.1f s against a wall: %.2f of its full health, hurled %.1f m aside ( %s ); health %.2f", cName().c_str(),
                 M->cName().c_str(), d.t, M->Position().y - d.ground, d.stuck, share, F.aside, F.why ? F.why : "-", M->GetfHealth());
    CreateHit(M->ID(), ID(), Fvector{0.f, 1.f, 0.f}, share >= 1.f ? 1000.f : nlc_share_power(M, share), 0, Fvector{0.f, 0.f, 0.f}, 0.f, m_eHitTypeBlowout);
}

// Whom the burst has killed is torn where he is, as soon as he has a body that can be: the hit is dealt a frame later
void CMincer::nlc_tear_update()
{
    for (auto it = m_nlc_doomed.begin(); it != m_nlc_doomed.end();)
    {
        CPhysicsShellHolder* O = smart_cast<CPhysicsShellHolder*>(Level().Objects.net_Find(it->id));
        CEntityAlive* E = smart_cast<CEntityAlive*>(O);
        if (!E || O->getDestroy() || Device.dwTimeGlobal > it->until)
        {
            if (E && !E->g_Alive())
                nlc_zone_msg("! [whirl] %s: [%s] is dead but was not torn", cName().c_str(), E->cName().c_str());
            it = m_nlc_doomed.erase(it);
            continue;
        }
        CPHDestroyable* D = O->ph_destroyable();
        if (E->g_Alive() || !O->PPhysicsShell() || !O->PPhysicsShell()->isActive() || !D || !D->CanDestroy() ||
            (O->cast_stalker() && Device.dwTimeGlobal < E->GetLevelDeathTime() + 400)) // what the scripts put into him at his death has to arrive first
        {
            ++it;
            continue;
        }
        Fvector dir;
        dir.sub(O->Position(), m_telekinetics.Center());
        if (dir.magnitude() < 0.1f)
            dir.random_dir();
        const bool torn = m_telekinetics.nlc_tear(O, dir.normalize(), m_telekinetics.nlc_throw_power() * 100.f);
        nlc_zone_msg("~ [whirl] %s: [%s] was killed by the burst, torn at once: %d", cName().c_str(), E->cName().c_str(), torn);
        it = m_nlc_doomed.erase(it);
    }
}

bool CMincer::BlowoutState()
{
    bool ret = inherited::BlowoutState();

    // xr_set<CObject*>::iterator it=m_inZone.begin(),e=m_inZone.end();
    // for(;e!=it;++it)
    //{
    //	CEntityAlive * EA = smart_cast<CEntityAlive *>(*it);
    //	if(!EA)continue;
    //	CPhysicsShellHolder * GO = smart_cast<CPhysicsShellHolder *>(*it);
    //	Telekinesis().activate(GO,m_fThrowInImpulse, m_fTeleHeight, 100000);

    //}

    if (m_dwBlowoutExplosionTime < (u32)m_iPreviousStateTime || m_dwBlowoutExplosionTime >= (u32)m_iStateTime)
        return ret;
    Telekinesis().deactivate();
    return ret;
}
void CMincer ::ThrowInCenter(Fvector& C)
{
    C.set(m_telekinetics.Center());
    C.y = Position().y;
}

void CMincer ::Center(Fvector& C) const { C.set(Position()); }

void CMincer::NotificateDestroy(CPHDestroyableNotificate* dn)
{
    Fvector dir = {0, 0, 0};
    float impulse = 0;
    // if(!m_telekinetics.has_impacts()) return;

    // CObject* obj=Level().Objects.net_Find(id);
    CPhysicsShellHolder* obj = dn->PPhysicsShellHolder();
    m_telekinetics.draw_out_impact(dir, impulse);
    CParticlesPlayer* PP = smart_cast<CParticlesPlayer*>(obj);
    if (PP && *m_torn_particles && !m_nlc_tear_ptcl[0].size())
    {
        PP->StartParticles(m_torn_particles, Fvector().set(0, 1, 0), ID());
    }
    m_tearing_sound.play_at_pos(0, m_telekinetics.Center());
    if (m_nlc_skeleton_ms)
        if (CPHSkeleton* bones = obj->PHSkeleton())
            bones->nlc_remove_unseen(m_nlc_skeleton_ms); // NLC

    Fvector position_in_bone_space, throw_in_dir;
    position_in_bone_space.set(0.0f, 0.0f, 0.0f);
    throw_in_dir.set(1.0f, 0.0f, 1.0f);
    CreateHit(obj->ID(), ID(), throw_in_dir, 0.0f, 0, position_in_bone_space, impulse, ALife::eHitTypeExplosion);
    // bak
    if (::Random.randF(0.f, 1.f) < m_fArtefactSpawnProbabilityTorn)
        BornArtefact(true);
}

// NLC: torn without a skeleton
void CMincer::nlc_torn_small(const Fvector& at, bool flesh)
{
    if (flesh)
    {
        if (*m_torn_particles && !m_nlc_tear_ptcl[0].size())
            CParticlesObject::Create(*m_torn_particles, TRUE)->play_at_pos(at);
        m_tearing_sound.play_at_pos(0, m_telekinetics.Center());
    }
    if (::Random.randF(0.f, 1.f) < m_fArtefactSpawnProbabilityTorn)
        BornArtefact(true);
}

bool CMincer::nlc_tear_show(CPhysicsShellHolder* obj)
{
    if (!m_nlc_tear_ptcl[0].size())
        return false;
    if (!smart_cast<CEntityAlive*>(obj)) // a broken crate does not bleed
        return true;
    const float r = obj->Radius();
    const int size = r < 0.75f ? 0 : r < 1.6f ? 1 : 2;
    Fvector at;
    obj->Center(at);
    Fmatrix M;
    M.rotateY(::Random.randF(0.f, PI_MUL_2));
    M.c.set(at);
    CParticlesObject* p = CParticlesObject::Create(*m_nlc_tear_ptcl[size], TRUE);
    if (m_nlc_room_light)
    {
        nlc_room_measure();
        p->nlc_set_shade(m_nlc_shade);
    }
    p->UpdateParent(M, {});
    p->Play(false);
    const float pool = m_nlc_tear_pool * (size == 0 ? 0.55f : size == 1 ? 1.f : 1.5f) * ::Random.randF(0.85f, 1.15f);
    const bool wet = pool > 0.05f && fl_hook::blood_pool(at, 9.f, pool, 900.f, 7.f);
    Msg("~ [tear] %s: [%s] torn, radius %.2f, blood %d, pool %s", cName().c_str(), obj->cName().c_str(), r, size, wet ? "yes" : "no");
    return true;
}

// The pull hurts in every frame, a dog would be dead long before it could be lifted: whom it can lift it leaves alone until the burst
bool CMincer::nlc_spared_by_pull(CEntityAlive* EA)
{
    CBaseMonster* M = m_nlc_whirl && m_nlc_whirl->lift > 0.f ? smart_cast<CBaseMonster*>(EA) : nullptr;
    if (!M)
        return false;
    const auto it = std::find_if(m_nlc_drawn.begin(), m_nlc_drawn.end(), [M](const SNlcDrawn& d) { return d.id == M->ID(); });
    if (it != m_nlc_drawn.end() && it->up == SNlcDrawn::eUp)
        return true;
    // not in the list: only since a moment ago ( nlc_whirl_look )
    if (it != m_nlc_drawn.end() && (it->k <= 0.f || it->gone || it->stays || it->up == SNlcDrawn::eLetGo))
        return false;
    return nlc_whirl_lifts(M) && m_iStateTime + 900 <= s32(m_dwBlowoutExplosionTime) &&
        _abs(M->Position().y - nlc_fx_xform().c.y) <= 1.7f;
}

void CMincer::AffectPullAlife(CEntityAlive* EA, const Fvector& throw_in_dir, float dist)
{
    if (m_nlc_whirl && EA->cast_stalker()) // 5.28: people are neither drawn nor hurt by the pull; the burst has whoever stands in the middle
        return;
    float power = Power(dist);
    // Fvector dir;
    // dir.random_dir(throw_in_dir,2.f*M_PI);
    if (EA->CLS_ID != CLSID_OBJECT_ACTOR && !nlc_spared_by_pull(EA))
    {
        Fvector pos_in_bone_space;
        pos_in_bone_space.set(0, 0, 0);
        CreateHit(EA->ID(), ID(), throw_in_dir, power, 0, pos_in_bone_space, 0.0f, m_eHitTypeBlowout);
    }
    if (m_nlc_whirl) // nlc_whirl_update draws the player and the mutants
        if (EA->CLS_ID == CLSID_OBJECT_ACTOR || std::any_of(m_nlc_drawn.begin(), m_nlc_drawn.end(), [EA](const SNlcDrawn& d) { return d.id == EA->ID() && !d.gone; }))
            return;
    inherited::AffectPullAlife(EA, throw_in_dir, dist);
}

float CMincer::BlowoutRadiusPercent(CPhysicsShellHolder* GO) { return (GO->CLS_ID != CLSID_OBJECT_ACTOR ? m_fBlowoutRadiusPercent : m_fActorBlowoutRadiusPercent); }

// NLC: how it draws in ( docs/ANOMALY_VISUALS_DESIGN.md 5.16, 5.18; nlc_whirl.h )
static xr_map<xr_string, SNlcWhirl>& nlc_whirls()
{
    static xr_map<xr_string, SNlcWhirl> all;
    return all;
}

void SNlcWhirl::load(CInifile& ini, LPCSTR section)
{
    const auto text = [&](LPCSTR key) { // a line without a value counts as none: the file is edited while the game runs
        LPCSTR s = ini.line_exist(section, key) ? ini.r_string(section, key) : nullptr;
        return s && *s ? s : nullptr;
    };
    const auto num = [&](LPCSTR key, float usual, float lo, float hi) {
        LPCSTR s = text(key);
        return std::clamp(s ? float(atof(s)) : usual, lo, hi);
    };
    core = num("core", 0.f, 0.f, 20.f);
    edge = num("edge", 0.4f, 0.f, 1.f);
    grow = num("grow", 1.f, 0.f, 5.f);
    mutants.set(core, edge, grow);
    if (LPCSTR s = text("mutants"); s && sscanf(s, "%f,%f,%f", &mutants.x, &mutants.y, &mutants.z) != 3)
    {
        Msg("! [whirl] [%s]: mutants needs three numbers", section);
        mutants.set(core, edge, grow);
    }
    mutants.set(std::clamp(mutants.x, 0.f, 20.f), std::clamp(mutants.y, 0.f, 1.f), std::clamp(mutants.z, 0.f, 5.f));
    lift = num("lift", 0.f, 0.f, 6.f);
    lift_from = num("lift_from", 3.f, 0.f, 20.f);
    lift_in = num("lift_in", 0.6f, 0.f, 1.f);
    lift_time = num("lift_time", 0.8f, 0.3f, 5.f);
    lift_from_mutants = num("lift_from_mutants", lift_from, 0.f, 20.f);
    turn = num("turn", 2.f, 0.7f, 20.f);
    hold = num("hold", 0.2f, 0.f, 0.9f);
    need = num("struggle_time", 3.f, 0.1f, 60.f);
    sag = num("struggle_sag", 0.f, 0.f, 10.f);
    keys = num("struggle_keys", 0.5f, 0.f, 1.f);
    tugs = num("struggle_tugs", 4.f, 0.1f, 30.f);
    holds = num("struggle_hold", 0.25f, 0.f, 1.f);
    mouse = num("struggle_mouse", 600.f, 1.f, 100000.f);
    breath = num("struggle_stamina", 0.f, 0.f, 2.f);
    enough = num("enough", 0.2f, 0.f, 0.95f);
    deadly = num("deadly", 0.f, 0.f, 1.f) > 0.5f;
    breaks = num("breaks_loose", 0.f, 0.f, 1.f) > 0.5f;
    burst.set(1.f, 1.f, 1.f);
    if (LPCSTR s = text("burst"); s && sscanf(s, "%f,%f,%f", &burst.x, &burst.y, &burst.z) != 3)
    {
        Msg("! [whirl] [%s]: burst needs three numbers", section);
        burst.set(1.f, 1.f, 1.f);
    }
    burst.set(std::clamp(burst.x, 0.f, 5.f), std::clamp(burst.y, 0.f, 5.f), std::clamp(burst.z, 0.f, 5.f));
    loose = num("loose", 0.f, 0.f, 5.f);
    look = num("look", 1.f, 1.f, 20.f);
    burst_mutants = num("burst_mutants", 1.f, 0.f, 1.f);
    lean = num("lean", 0.f, 0.f, 45.f);
    drag = num("drag", 0.f, 0.f, 1.f);
    shake.set(0.f, 0.f);
    if (LPCSTR s = text("shake"); s && sscanf(s, "%f,%f", &shake.x, &shake.y) != 2)
    {
        Msg("! [whirl] [%s]: shake needs two numbers", section);
        shake.set(0.f, 0.f);
    }
    shake.set(std::clamp(shake.x, 0.f, 15.f), std::clamp(shake.y, 0.f, 15.f));
    hurl = num("hurl", 0.f, 0.f, 15.f);
    land = num("land", 0.f, 0.f, 2.f);
    land_free = num("land_free", 0.f, 0.f, 2.f);
    reach = num("reach", 1.f, 1.f, 4.f);
    out = num("outside", 0.f, 0.f, 1.f);
    out_player = num("outside_player", 0.f, 0.f, 1.f);
    surge.set(1.f, 0.f);
    if (LPCSTR s = text("surge"); s && sscanf(s, "%f,%f", &surge.x, &surge.y) != 2)
    {
        Msg("! [whirl] [%s]: surge needs two numbers", section);
        surge.set(1.f, 0.f);
    }
    surge.set(std::clamp(surge.x, 0.1f, 10.f), std::clamp(surge.y, 0.f, 10.f));
    slack = num("slack", 1.f, 0.f, 1.f);
    ease = std::min(num("ease", 0.15f, 0.01f, 1.f), 0.5f * (surge.y > 0.f ? std::min(surge.x, std::max(surge.y, 0.02f)) : surge.x));
    air = num("air", 0.f, 0.f, 5.f);
    stamina = num("stamina", 1.f, 1.f, 10.f);
    heavy = num("heavy", 1.f, 0.f, 1.f);
    giant = num("giant", 1.f, 0.f, 1.f);
    rest = num("rest", 14.f, 0.f, 60.f);
    ruby = num("ruby", 1.f, 0.f, 1.f);
}

float SNlcWhirl::surge_at(float t) const
{
    if (surge.y <= 0.f)
        return 1.f;
    const float p = fmodf(std::max(t, 0.f), surge.x + surge.y);
    const float s = std::clamp(p < surge.x ? p / ease : 1.f - (p - surge.x) / ease, 0.f, 1.f);
    return s * s * (3.f - 2.f * s);
}

float SNlcWhirl::pull(float x, float s, float fuse, bool player) const
{
    const float core = player ? this->core : mutants.x, edge = player ? this->edge : mutants.y, grow = player ? this->grow : mutants.z;
    const float beyond = reach > 1.f ? core * out * (player ? out_player : 1.f) * std::clamp(1.f - (x - 1.f) / (reach - 1.f), 0.f, 1.f) : 0.f;
    float v = beyond;
    if (x < 1.f)
    {
        v = core * (1.f - (1.f - edge) * x) * (1.f + (grow - 1.f) * fuse * fuse);
        if (x > 0.9f) // no jolt at the edge itself
            v += (beyond - v) * (x - 0.9f) * 10.f;
    }
    return v * (slack + (1.f - slack) * s);
}

float SNlcWhirl::held() const
{
    for (int i = 50; i > 0; --i)
        if (pull(float(i) * 0.02f, 1.f, 0.f, true) > 5.2f)
            return float(i) * 0.02f;
    return 0.f;
}

const SNlcWhirl* nlc_whirl(LPCSTR section)
{
    if (!section || !*section)
        return nullptr;
    auto& all = nlc_whirls();
    if (const auto it = all.find(section); it != all.end())
        return &it->second;
    if (!pSettings->section_exist(section))
    {
        Msg("! [whirl] there is no section [%s] in misc\\nlc_whirl.ltx", section);
        return nullptr;
    }
    SNlcWhirl& W = all[section]; // stays where it is, the zones keep the address
    W.load(*pSettings, section);
    return &W;
}

int nlc_whirls_reload()
{
    string_path name;
    FS.update_path(name, "$game_config$", "misc\\nlc_whirl.ltx");
    if (!FS.exist(name))
    {
        Msg("! [whirl] %s is missing", name);
        return 0;
    }
    CInifile ini(name, TRUE, TRUE, FALSE);
    int n = 0;
    for (const auto& [section, lines] : ini.sections())
        if (strstr(section.c_str(), "nlc_whirl_") == section.c_str())
        {
            nlc_whirls()[section.c_str()].load(ini, section.c_str());
            ++n;
        }
    return n;
}

float CMincer::nlc_surge() const { return m_nlc_whirl->surge_at(float(m_iStateTime) * 0.001f); }

// The share of the pull a mutant feels. Whom a story or a task needs is not drawn at all
float CMincer::nlc_weight(CBaseMonster* M) const
{
    if (smart_cast<CPoltergeist*>(M))
        return 0.f;
    const float k = smart_cast<CPseudoGigant*>(M) ? m_nlc_whirl->giant : smart_cast<CChimera*>(M) || smart_cast<CAI_Boar*>(M) ? m_nlc_whirl->heavy : 1.f;
    if (k <= 0.f)
        return 0.f;
    luabind::functor<LPCSTR> ask;
    if (!ai().script_engine().functor("sivol_anom_effects.why_not_frozen", ask))
        return 0.f;
    LPCSTR why = ask(M->lua_game_object());
    return why && *why ? 0.f : k;
}

// Who is within reach: a few times a second. Beyond the edge only whom it sees, so nobody is dragged against a wall
void CMincer::nlc_whirl_look()
{
    Fvector C;
    Center(C);
    const float R = Radius(), far_away = R * m_nlc_whirl->reach;
    const Fvector from = Fvector{0.f, 0.6f, 0.f}.add(nlc_fx_xform().c);
    xr_vector<CObject*> near_by;
    Level().ObjectSpace.GetNearest(near_by, C, far_away + 1.f, this);
    xr_vector<SNlcDrawn> now;
    m_nlc_actor_near = false;
    for (const SNlcDrawn& d : m_nlc_drawn) // up in the air it is above the reach
        if (d.up == SNlcDrawn::eUp || d.up == SNlcDrawn::eLimp)
            now.push_back(d);
    for (CObject* O : near_by)
    {
        CEntityAlive* E = smart_cast<CEntityAlive*>(O);
        if (!E || E->getDestroy() || !E->g_Alive() || nlc_visible_body(E) || !E->IsVisibleForZones() || nlc_zone_spares(E) ||
            std::any_of(now.begin(), now.end(), [E](const SNlcDrawn& d) { return d.id == E->ID(); }))
            continue;
        const bool player = E->CLS_ID == CLSID_OBJECT_ACTOR;
        CBaseMonster* M = player ? nullptr : smart_cast<CBaseMonster*>(E);
        const float x = E->Position().distance_to_xz(C) / R;
        if ((!player && !M) || x > m_nlc_whirl->reach || _abs(E->Position().y - C.y) > R)
            continue;
        if (std::none_of(m_ObjectInfoMap.begin(), m_ObjectInfoMap.end(), [E](const SZoneObjectInfo& io) { return io.object == E; }))
        {
            Fvector to;
            E->Center(to);
            to.sub(from);
            const float dist = to.magnitude();
            collide::rq_result rq;
            if (dist > 0.3f && Level().ObjectSpace.RayPick(from, to.div(dist), dist - 0.2f, collide::rqtStatic, rq, nullptr))
                continue;
        }
        if (player)
        {
            m_nlc_actor_near = true;
            continue;
        }
        const auto known = std::find_if(m_nlc_drawn.begin(), m_nlc_drawn.end(), [M](const SNlcDrawn& d) { return d.id == M->ID(); });
        now.push_back(known != m_nlc_drawn.end() ? *known : SNlcDrawn{M->ID(), nlc_weight(M), x > 1.f, false});
        if (known == m_nlc_drawn.end())
            now.back().stays = !nlc_whirl_lifts(M);
        now.back().gone = false;
    }
    // who has died or got away is remembered for the log, and whom it has had in the air
    for (SNlcDrawn& d : m_nlc_drawn)
        if (std::none_of(now.begin(), now.end(), [&d](const SNlcDrawn& n) { return n.id == d.id; }))
        {
            now.push_back(d);
            now.back().gone = true;
        }
    m_nlc_drawn.swap(now);
}

void CMincer::nlc_whirl_update(float dt)
{
    if (!IsEnabled() || getDestroy() || Device.dwPrecacheFrame || !nlc_draws_in())
    {
        if (m_nlc_draws)
            nlc_whirl_end();
        return;
    }
    if (!m_nlc_draws)
    {
        m_nlc_draws = true;
        m_nlc_drawn.clear();
        m_nlc_look_next = 0;
        m_nlc_air = {};
        m_nlc_guarded = false;
        m_nlc_hurled.clear();
        m_nlc_actor_time = m_nlc_actor_at = m_nlc_actor_out = m_nlc_actor_own = 0.f;
    }
    if (Device.dwTimeGlobal >= m_nlc_look_next)
    {
        m_nlc_look_next = Device.dwTimeGlobal + 250;
        nlc_whirl_look();
    }

    const float surge = nlc_surge(), R = Radius(), fuse = nlc_fuse();
    Fvector C;
    Center(C);
    const auto draw = [&](CEntityAlive* E, float s, float k, bool player) { // returns the speed
        CPHMovementControl* mc = E->character_physics_support() ? E->character_physics_support()->movement() : nullptr;
        if (!mc || !mc->CharacterExist())
            return 0.f;
        Fvector to = {C.x - E->Position().x, 0.f, C.z - E->Position().z};
        const float d = to.magnitude(), v = k * m_nlc_whirl->pull(d / R, s, fuse, player) * std::min(d * 2.f, 1.f); // not to and fro in the middle
        if (d > 0.01f && v > 0.01f)
            mc->nlc_pull(to.mul(v / d), player ? m_nlc_whirl->air : 0.f);
        return v;
    };

    if (CActor* A = Actor(); A && !A->g_Alive() && m_nlc_air.state == eNlcAirUp)
    {
        nlc_zone_msg("~ [whirl] %s: the player died in the air", cName().c_str());
        m_nlc_air.state = eNlcAirFree;
    }
    else if (A && m_nlc_air.state == eNlcAirUp && A->Holder())
        nlc_air_free(A, "taken away", false);
    else if (A && (m_nlc_actor_near || m_nlc_air.state == eNlcAirUp) && A->g_Alive() && !A->Holder())
    {
        const float x = A->Position().distance_to_xz(C) / R;
        float pull = 0.f;
        if (m_nlc_air.state == eNlcAirUp || nlc_air_start(A, C))
            nlc_air_update(A, C, dt);
        else if (m_nlc_air.state != eNlcAirFree || Device.dwTimeGlobal > m_nlc_air.free_at + 1200) // who broke loose gets away
        {
            pull = draw(A, surge, A->nlc_spring_artefact() ? m_nlc_whirl->ruby : 1.f, true);
            if (x <= 1.f && !A->character_physics_support()->movement()->nlc_launched()) // the nearer the burst, the harder it is to look round for a way out
                A->nlc_air_view(m_nlc_whirl->look_at(fuse), 0.f, 0.f);
        }
        if (pull > 0.4f && surge > 0.5f)
            A->nlc_strain(m_nlc_whirl->stamina);
        Fvector v{};
        if (CCharacterPhysicsSupport* cps = A->character_physics_support(); cps && cps->movement())
            cps->movement()->GetCharacterVelocity(v);
        const Fvector away = Fvector{A->Position().x - C.x, 0.f, A->Position().z - C.z}.normalize_safe();
        const float out = v.dotproduct(away), own = A->m_nlc_own.magnitude();
        if (x <= 1.f)
        {
            if (m_nlc_actor_time <= 0.f) // what his speed is made of
            {
                luabind::functor<LPCSTR> terms;
                LPCSTR told = ai().script_engine().functor("params.speed_line", terms) ? terms() : nullptr;
                nlc_zone_msg("~ [whirl] %s has the player after %.1f s at %.1f m/s, god mode %d; %s", cName().c_str(), float(m_iStateTime) * 0.001f, _sqrt(v.x * v.x + v.z * v.z), !!GodMode(),
                             told ? told : "-");
            }
            m_nlc_actor_time += dt;
            m_nlc_actor_out = std::max(m_nlc_actor_out, out);
            m_nlc_actor_own = std::max(m_nlc_actor_own, own);
        }
        if (Device.dwTimeGlobal >= m_nlc_live_next)
        {
            m_nlc_live_next = Device.dwTimeGlobal + 200;
            nlc_zone_msg("~ [whirl_live] %s %.1f s: at %.2f of its radius, surge %.2f, pull %.1f m/s; real %.1f, outwards %+.1f; keys %.1f, legs %.1f, legs outwards %+.1f; stamina %.2f, g_nlc_loco %d",
                         cName().c_str(), float(m_iStateTime) * 0.001f, x, surge, pull, _sqrt(v.x * v.x + v.z * v.z), out, A->m_nlc_wish.magnitude(), own, A->m_nlc_own.dotproduct(away),
                         A->conditions().GetPower(), g_nlc_loco);
            if (m_nlc_air.state == eNlcAirUp)
                nlc_zone_msg("~ [whirl_live] %s in the air %.1f s: bar %.0f %%, keys %.2f, mouse %.2f of all his might ( %.0f degrees/s, %.0f counts/s, slowed x%.1f ); way at %.2f of its radius, %.2f m up, "
                             "%.2f of its radius off it, round %.0f degrees/s; speed %.1f m/s",
                             cName().c_str(), m_nlc_air.t, m_nlc_air.bar * 100.f, m_nlc_air.by_keys, m_nlc_air.by_mouse, m_nlc_air.swing, m_nlc_air.mouse, m_nlc_whirl->look_at(fuse),
                             m_nlc_air.radius / R, A->Position().y - m_nlc_air.ground, _abs(x - m_nlc_air.radius / R), rad2deg(m_nlc_air.turn), v.magnitude());
        }
        m_nlc_actor_at = x;
    }
    for (SNlcDrawn& d : m_nlc_drawn)
    {
        CBaseMonster* M = d.gone ? nullptr : smart_cast<CBaseMonster*>(Level().Objects.net_Find(d.id));
        if (!M || M->getDestroy())
            continue;
        if (!M->g_Alive())
        {
            if (d.up == SNlcDrawn::eUp || d.up == SNlcDrawn::eLimp) // also whom something else has killed up there
                nlc_mob_limp(M, d, C, dt);
            continue;
        }
        {
            Fvector v{};
            if (CCharacterPhysicsSupport* cps = M->character_physics_support(); cps && cps->movement() && cps->movement()->CharacterExist())
                cps->movement()->GetCharacterVelocity(v);
            d.until = float(m_iStateTime) * 0.001f;
            if (d.since < 0.f)
                d.since = d.until;
            d.at = M->Position().distance_to_xz(C) / R;
            d.nearest = std::min(d.nearest, d.at);
            if (d.up == SNlcDrawn::eGround)
                d.fastest = std::max(d.fastest, _sqrt(v.x * v.x + v.z * v.z));
            d.jumped |= d.up == SNlcDrawn::eGround && nlc_whirl_jumps(M);
        }
        if (d.k <= 0.f)
            continue;
        if (nlc_mob_update(M, d, C, dt))
        {
            if (Device.dwTimeGlobal >= d.live)
            {
                d.live = Device.dwTimeGlobal + 500;
                nlc_zone_msg("~ [whirl_live] %s: [%s] in the air %.1f s: %.2f of its radius from the middle ( way %.2f ), %.2f m up", cName().c_str(), M->cName().c_str(), d.t,
                             M->Position().distance_to_xz(C) / R, d.radius / R, M->Position().y - d.ground);
            }
            continue;
        }
        if (M->nlc_jump_in_flight() || nlc_whirl_jumps(M)) // over the outer part its jump is only bent a little
        {
            const float x = M->Position().distance_to_xz(C);
            if (!M->nlc_thrown() && x > 0.3f)
                M->character_physics_support()->movement()->nlc_sway(
                    Fvector{C.x - M->Position().x, 0.f, C.z - M->Position().z}.mul(0.3f * d.k * m_nlc_whirl->pull(x / R, 1.f, fuse, false) * std::min(dt, 0.05f) / x));
            continue;
        }
        draw(M, 1.f, d.k, false); // evenly: they do not learn to wait for the slack
        if (d.outside && !d.in && M->Position().distance_to_xz(C) < R)
        {
            d.in = true;
            nlc_zone_msg("~ [whirl] %s has drawn in [%s] from beyond its edge after %.1f s", cName().c_str(), M->cName().c_str(), float(m_iStateTime) * 0.001f);
        }
    }

    nlc_whirl_grass(surge);
    if (m_blowout_sound._feedback())
        m_blowout_sound.set_volume((0.55f + 0.45f * surge) * m_nlc_rustle);
}

// The grass lies along a slow, uneven swirl, as far out as it draws; flat where it holds him: the point of no return. The shape is made in benders_map.cs,
// the gusts run faster in a surge, they do not pump
void CMincer::nlc_whirl_grass(float surge)
{
    const float dt = std::min(Device.fTimeDelta, 0.1f), fuse = nlc_fuse();
    m_nlc_ring_after = -1.f;
    m_nlc_ring_turn += dt * (1.1f + 1.7f * surge) * (0.7f + 0.6f * fuse);
    const u16 id = u16(ID() ^ 0x8000);
    const float radius = std::max(Radius() * m_nlc_whirl->reach, 0.5f) * (1.f + 0.15f * m_nlc_ring_calm);
    g_pGamePersistent->GrassBendersUpdate(id, m_nlc_ring_id, m_nlc_ring_frame, Position(), radius, 0.f);
    if (auto* ring = g_pGamePersistent->GrassBenderFind(m_nlc_ring_id, id))
    {
        ring->anim = IGame_Persistent::BENDER_ANIM_DEFAULT;
        ring->radius_cur = radius;
        m_nlc_ring_held += (m_nlc_whirl->held() - m_nlc_ring_held) * std::min(dt * 3.f, 1.f);
        m_nlc_ring_calm = std::max(m_nlc_ring_calm - dt * 1.5f, 0.f);
        ring->dir.set(m_nlc_ring_turn, -20.f - 30.f * Radius() / radius, floorf(m_nlc_ring_calm * 32.f) + std::min(m_nlc_ring_held * Radius() / radius, 0.98f));
        const float to = (0.8f + 0.2f * surge) * (0.75f + 0.25f * fuse);
        ring->str += (to - ring->str) * std::min(dt * 2.5f, 1.f);
        ring->str_target = ring->str;
    }
}

// At rest the grass is combed into a swirl: most in the inner half, less and less to a little beyond the reach of its pull ( 5.30 ); slow gusts go round in it.
// It comes back together with the leaves after a burst
void CMincer::nlc_whirl_grass_rest(float dt)
{
    dt = std::min(dt, 0.5f);
    m_nlc_ring_turn += dt * 0.36f;
    const u16 id = u16(ID() ^ 0x8000);
    m_nlc_ring_calm = std::min(m_nlc_ring_calm + dt * 0.7f, 1.f);
    const float radius = std::max(Radius() * m_nlc_whirl->reach, 0.5f) * (1.f + 0.15f * m_nlc_ring_calm);
    g_pGamePersistent->GrassBendersUpdate(id, m_nlc_ring_id, m_nlc_ring_frame, Position(), radius, 0.f);
    auto* ring = g_pGamePersistent->GrassBenderFind(m_nlc_ring_id, id);
    if (!ring)
        return;
    ring->anim = IGame_Persistent::BENDER_ANIM_DEFAULT;
    ring->radius_cur = radius;
    m_nlc_ring_held = 0.f;
    ring->dir.set(m_nlc_ring_turn, -20.f - 30.f * Radius() / radius, floorf(m_nlc_ring_calm * 32.f));
    const float to = deg2rad(m_nlc_whirl->rest) / 1.13f * (m_nlc_swarm ? m_nlc_sw.fill : 1.f); // 1.13: the most the shader leans it by
    ring->str += (to - ring->str) * std::min(dt * 0.8f, 1.f);
    ring->str_target = ring->str;
}

// The burst presses it outwards once, then it gets up again, not everywhere at the same time
void CMincer::nlc_whirl_grass_after(float dt)
{
    m_nlc_ring_after += dt;
    const u16 id = u16(ID() ^ 0x8000);
    auto* ring = g_pGamePersistent->GrassBenderFind(m_nlc_ring_id, id);
    if (!ring || m_nlc_ring_after >= 2.f)
    {
        if (ring)
            ring->str = ring->str_target = 0.f; // it stands again, nlc_whirl_grass_rest goes on from here
        m_nlc_ring_after = -1.f;
        return;
    }
    ring->dir.z = -std::max(m_nlc_ring_after * 0.5f, 0.001f);
    ring->str = ring->str_target = 1.f;
}

// Switched off: it rises by itself ( BENDER_ANIM_DEFAULT ), the entry stays for the next time
void CMincer::nlc_whirl_grass_fade()
{
    if (auto* ring = g_pGamePersistent->GrassBenderFind(m_nlc_ring_id, u16(ID() ^ 0x8000)))
        ring->str_target = 0.f;
    m_nlc_ring_after = -1.f;
}

void CMincer::nlc_whirl_grass_release()
{
    if (g_pGamePersistent->GrassBenderFind(m_nlc_ring_id, u16(ID() ^ 0x8000)))
        g_pGamePersistent->GrassBendersRemoveByIndex(m_nlc_ring_id);
    m_nlc_ring_id = 0;
    m_nlc_ring_after = -1.f;
    m_nlc_ring_held = 0.f;
}

void CMincer::nlc_whirl_end()
{
    m_nlc_draws = false;
    const bool burst = m_eZoneState == eZoneStateBlowout && m_iStateTime >= s32(m_dwBlowoutExplosionTime);
    CActor* A = Actor();
    if (m_nlc_air.state == eNlcAirUp)
    {
        if (!A || !A->g_Alive())
            m_nlc_air.state = eNlcAirFree;
        else if (burst)
            nlc_air_burst(A);
        else
            nlc_air_free(A, "it was switched off", false);
    }
    if (burst)
        for (SNlcDrawn& d : m_nlc_drawn)
            if (d.up == SNlcDrawn::eUp)
                if (CBaseMonster* M = smart_cast<CBaseMonster*>(Level().Objects.net_Find(d.id));
                    M && !M->getDestroy() && M->g_Alive() && M->character_physics_support() && M->character_physics_support()->movement() && M->character_physics_support()->movement()->CharacterExist())
                    nlc_mob_burst(M, d);
    if (A && burst) // for the camera: also from far off
    {
        luabind::functor<void> rock;
        if (ai().script_engine().functor("sivol_anom_effects.whirl_burst", rock))
            rock(int(ID()), A->Position().distance_to(Position()), Radius());
    }
    if (burst && m_nlc_ring_id)
        m_nlc_ring_after = 0.f;
    else
        nlc_whirl_grass_fade();
    if (m_blowout_sound._feedback())
        m_blowout_sound.set_volume(1.f);
    const auto in = std::count_if(m_nlc_drawn.begin(), m_nlc_drawn.end(), [](const SNlcDrawn& d) { return d.in; });
    if (m_nlc_actor_time > 0.f)
        nlc_zone_msg("~ [whirl] %s had the player for %.1f s, at the end at %.2f of its radius: %s; inside at most %.1f m/s outwards, legs up to %.1f, g_nlc_loco %d", cName().c_str(),
                     m_nlc_actor_time, m_nlc_actor_at, m_nlc_air.state == eNlcAirHurled || (burst && m_nlc_actor_at <= m_fActorBlowoutRadiusPercent) ? "caught" : m_nlc_air.state == eNlcAirFree ? "lifted, but free" : "got away", m_nlc_actor_out, m_nlc_actor_own, g_nlc_loco);
    if (in)
        nlc_zone_msg("~ [whirl] %s has drawn in %d mutants from beyond its edge", cName().c_str(), int(in));
    for (const SNlcDrawn& d : m_nlc_drawn)
        nlc_mob_told(d, burst);
    for (const SNlcDrawn& d : m_nlc_drawn) // who is still alive looks for a new way: it is not where its old one was
        if (CBaseMonster* M = d.k > 0.f && (!d.gone || d.in || d.up == SNlcDrawn::eLetGo) ? smart_cast<CBaseMonster*>(Level().Objects.net_Find(d.id)) : nullptr; M && !M->getDestroy() && M->g_Alive())
            M->movement().detail().make_inactual();
    m_nlc_drawn.clear();
    m_nlc_actor_near = false;
}

// NLC swarm ( docs/ANOMALY_VISUALS_DESIGN.md 5.5f ): its height under the ceiling, once per position
void CMincer::nlc_swarm_place()
{
    const Fvector C = Position();
    if (m_nlc_sw_done && m_nlc_sw_at.distance_to_sqr(C) < 0.0025f)
        return;
    m_nlc_sw_done = true;
    m_nlc_sw_at = C;
    m_nlc_sw_sink = 0.f;
    nlc_ground_measure();
    m_nlc_rustle = m_nlc_ground_kind == eNlcGroundHard || m_nlc_ground_kind == eNlcGroundAsphalt ? 0.5f : 1.f;

    const float free = m_nlc_sw_height + 1.2f, room = nlc_room_above(free); // round it needs a metre above its middle
    m_nlc_sw.height = std::max(std::min(m_nlc_sw_height, room - 0.7f), 1.f);
    m_nlc_sw.flat = std::clamp(0.38f + 0.62f * (room - 3.2f) / std::max(free - 3.2f, 0.1f), 0.38f, 1.f);
    m_nlc_sw.ceiling = room < free ? room : 1000.f;
    m_nlc_sw_center.set(nlc_fx_xform().c);
    m_nlc_sw_center.y += m_nlc_sw.height;

    // bodies and artifacts go up to the same place. The pull falls with the cube of the distance: weaker for a shorter way, so it takes as long as before
    m_fArtefactSpawnHeight = m_nlc_sw_center.y - C.y;
    m_nlc_sw_pull = m_fThrowInImpulse * _sqr((_sqr(m_nlc_sw.height) + 4.f) / (_sqr(m_fTeleHeight) + 4.f));
    if (room < free)
        Msg("~ [swarm] %s: %.1f m of room, it hangs at %.1f m", cName().c_str(), room, m_nlc_sw.height);
}

// At rest things are let go every few seconds ( IdleState ): with the centre near them they would be torn or shot away without a burst
void CMincer::nlc_tele_center(bool swarm)
{
    Fvector C;
    Center(C);
    C.y += m_fTeleHeight;
    m_telekinetics.SetCenter(swarm ? m_nlc_sw_center : C);
}

void CMincer::nlc_swarm_show(const shared_str& particles, bool turned)
{
    Fmatrix M;
    if (turned)
        M.rotateY(::Random.randF(0.f, PI_MUL_2));
    else
        M.identity();
    M.c.set(m_nlc_sw_center);
    string256 buf;
    CParticlesObject* p = CParticlesObject::Create(turned ? *particles : nlc_ground_ptcl(particles, buf), TRUE); // the streaks up there are the same everywhere
    p->nlc_set_shade(m_nlc_shade);
    p->UpdateParent(M, {});
    p->Play(false);
}

void CMincer::UpdateWorkload(u32 dt)
{
    inherited::UpdateWorkload(dt);
    if (m_nlc_whirl)
        nlc_whirl_update(float(dt) * 0.001f);
    if (m_nlc_ring_after >= 0.f && !m_nlc_draws)
        nlc_whirl_grass_after(float(dt) * 0.001f);
    else if (m_nlc_whirl && !m_nlc_draws && (IsEnabled() || m_nlc_sleep > 0.02f) && !getDestroy() && !Device.dwPrecacheFrame)
        nlc_whirl_grass_rest(float(dt) * 0.001f);
    else if (m_nlc_whirl && nlc_asleep())
        nlc_whirl_grass_fade(); // what is left of the swirl gets up
    if (m_nlc_flight.at || m_nlc_flight.report)
        nlc_flight_update();
    if (!m_nlc_doomed.empty())
        nlc_tear_update();
    if (!m_nlc_swarm || !IsEnabled() || getDestroy())
        return;
    nlc_swarm_place();
    nlc_swarm_update(float(dt) * 0.001f);
    if (m_nlc_carry_time > 0.f)
        nlc_carry_update(float(dt) * 0.001f);
}

// Asleep all of it lies on the ground; waking, the leaves go up one after the other
void CMincer::nlc_sleep_update(u32 dt)
{
    inherited::nlc_sleep_update(dt);
    if (!m_nlc_swarm)
        return;
    nlc_swarm_place();
    if (m_nlc_sw_sink > 0.f) // it had somebody in the air
    {
        m_nlc_sw.height += m_nlc_sw_sink;
        m_nlc_sw_center.y += m_nlc_sw_sink;
        m_nlc_sw_sink = 0.f;
    }
    m_nlc_sw_pulling = false;
    IParticleCustom::SNlcSwarmState& S = m_nlc_sw;
    const float s = std::min(float(dt) * 0.001f, 1.f);
    S.asleep = S.rest = true;
    S.draw = S.tight = S.wide = S.surge = 0.f;
    S.fill = std::clamp(m_nlc_sleep * 1.1f - 0.05f, 0.f, 1.f);
    S.pace += (m_nlc_sw_pace.x * (0.5f + 0.5f * m_nlc_sleep) - S.pace) * std::min(s * 4.f, 1.f);
    S.time += s * S.pace;
    if (m_pIdleParticles)
        m_pIdleParticles->nlc_swarm(S);
    if (m_idle_sound._feedback())
    {
        m_idle_sound.set_position(m_nlc_sw_center);
        m_idle_sound.set_volume(m_nlc_hum * m_nlc_rustle);
    }
}

void CMincer::nlc_swarm_update(float dt)
{
    IParticleCustom::SNlcSwarmState& S = m_nlc_sw;
    const s32 blast = s32(m_dwBlowoutExplosionTime);
    const bool pulling = m_eZoneState == eZoneStateBlowout && m_iStateTime < blast;
    const bool spent = (m_eZoneState == eZoneStateBlowout && !pulling) || m_eZoneState == eZoneStateAccumulate;

    if (m_nlc_sw_pulling && !pulling && spent)
    {
        ++S.bursts;
        if (m_nlc_sw_burst.size())
            nlc_swarm_show(m_nlc_sw_burst, false);
    }
    if (m_nlc_sw_pulling && !pulling && !m_nlc_spent) // else nlc_spent_update sets the volume
        m_idle_sound.set_volume(1.f);
    m_nlc_sw_pulling = pulling;

    // whom it lifts hangs in the middle of the leaves: they sink to him, and go up again after the burst
    {
        const float high = m_nlc_sw.height + m_nlc_sw_sink, foot = m_nlc_sw_center.y - m_nlc_sw.height;
        float want = 0.f;
        if (pulling && m_nlc_air.state == eNlcAirUp)
            want = high - (m_nlc_air.ground + m_nlc_air.height + 1.f - foot);
        else if (pulling)
            for (const SNlcDrawn& d : m_nlc_drawn)
                if (d.up == SNlcDrawn::eUp || d.up == SNlcDrawn::eLimp)
                {
                    want = high - (d.ground + d.height + 0.4f - foot);
                    break;
                }
        want = std::clamp(want, 0.f, high - 1.f);
        if (const float go = std::clamp(want - m_nlc_sw_sink, -1.2f * dt, 2.5f * dt); go != 0.f)
        {
            m_nlc_sw_sink += go;
            m_nlc_sw.height -= go;
            m_nlc_sw_center.y -= go;
            if (pulling)
                nlc_tele_center(true);
        }
    }

    S.asleep = false;
    S.rest = !pulling && !spent;
    S.draw = 0.f;
    S.tight = 0.f;
    S.fill = 1.f;
    S.wide = S.surge = 0.f;
    if (pulling)
    {
        const float k = float(m_iStateTime) / float(std::max(blast, 1)); // 0 .. 1
        S.pace = 1.f + powf(k, 1.5f);
        S.tight = std::clamp((k - 0.70f) / 0.27f, 0.f, 1.f);
        S.tight = S.tight * S.tight * (3.f - 2.f * S.tight);
        S.draw = k < 0.78f ? std::min(k * 7.5f, 1.f) : 0.f;
        if (m_nlc_whirl) // it swells and sags with the surges
        {
            S.surge = nlc_surge();
            S.pace *= 0.7f + 0.55f * S.surge;
            S.draw *= 0.35f + 0.65f * S.surge;
            S.tight = std::max(S.tight, 0.2f * S.surge * std::min(k * 6.f, 1.f));
            S.wide = Radius() * m_nlc_whirl->reach * 0.95f;
        }
        m_nlc_sw_lurching = 0.f;
    }
    else if (spent)
    {
        s32 left = m_StateTime[eZoneStateAccumulate] - m_iStateTime;
        if (m_eZoneState == eZoneStateBlowout)
            left += m_StateTime[eZoneStateBlowout];
        const float all = float(m_nlc_sw_gather); // full early enough for the last leaves to get up there from the ground
        S.fill = std::clamp(1.f - (float(left) - 0.4f * all) / (0.6f * all), 0.f, 1.f);
        S.pace = 1.f;
    }
    else // a restless clock: it slackens and lurches
    {
        const float n = 0.5f + 0.5f * _sin(S.time * 0.9f) * _cos(S.time * 0.41f + float(ID() % 7));
        if (m_nlc_sw_lurch > 0.f && ::Random.randF() < m_nlc_sw_lurch * dt)
        {
            m_nlc_sw_lurching = 1.f;
            ++S.tears;
        }
        m_nlc_sw_lurching = std::max(m_nlc_sw_lurching - dt / 0.7f, 0.f);
        S.pace += (m_nlc_sw_pace.x + m_nlc_sw_pace.y * n + m_nlc_sw_pace.z * m_nlc_sw_lurching - S.pace) * std::min(dt * 4.f, 1.f);

        if (m_nlc_sw_streak.size() && o_fastmode)
        {
            m_nlc_sw_next -= dt;
            if (m_nlc_sw_next <= 0.f)
            {
                m_nlc_sw_next = m_nlc_sw_streak_wait * ::Random.randF(0.8f, 1.2f);
                nlc_swarm_show(m_nlc_sw_streak, true);
            }
        }
    }
    S.time += dt * S.pace;
    if (m_pIdleParticles)
        m_pIdleParticles->nlc_swarm(S);

    // the rustling goes round overhead, and the camera sways with it; both faster towards the burst
    if (m_nlc_sw_lap > 0.f)
    {
        m_nlc_sw_angle += PI_MUL_2 / m_nlc_sw_lap * (pulling ? 0.7f + 1.6f * (S.pace - 1.f) : 1.f) * dt;
        if (m_nlc_sw_angle > PI_MUL_2)
        {
            m_nlc_sw_angle -= PI_MUL_2 * float(iFloor(m_nlc_sw_angle / PI_MUL_2));
            m_nlc_sw_sway = 1.f;
        }
        else
            m_nlc_sw_sway = 1.f - m_nlc_sw_angle / PI_MUL_2;
        const Fvector at = {m_nlc_sw_center.x + _cos(m_nlc_sw_angle) * 1.8f, m_nlc_sw_center.y, m_nlc_sw_center.z + _sin(m_nlc_sw_angle) * 1.8f};
        if (m_idle_sound._feedback())
        {
            m_idle_sound.set_position(at);
            if (pulling) // the build-up has its own rustling; nlc_spent_update takes over at the burst
                m_idle_sound.set_volume(std::max(1.f - float(m_iStateTime) / 800.f, m_nlc_whirl ? 0.12f + 0.33f * S.surge : 0.25f) * m_nlc_rustle);
            else if (m_nlc_rustle < 1.f)
                m_idle_sound.set_volume(m_nlc_hum * m_nlc_rustle);
        }
    }
}

// for the camera: level.nlc_zone_tug
float CMincer::nlc_tug_state() const
{
    if (!m_nlc_swarm)
        return inherited::nlc_tug_state();
    if (m_eZoneState == eZoneStateBlowout && m_iStateTime < s32(m_dwBlowoutExplosionTime))
        return 1.f + float(m_iStateTime) / float(m_dwBlowoutExplosionTime);
    return m_eZoneState == eZoneStateIdle ? m_nlc_sw_sway : 0.f;
}

// Bolts are carried by nlc_carry_update or simply fly through
bool CMincer::nlc_skip_tele(CObject* O) const { return m_nlc_swarm && smart_cast<CBolt*>(O); }

// A bolt is lifted, carried round and let go, without a sound. Only at rest: no answer means the zone is spent. Loot stays where it is
void CMincer::nlc_carry_update(float dt)
{
    if (m_eZoneState != eZoneStateIdle || !o_fastmode || dt > 0.2f || dt < 0.001f)
        return;
    const Fvector foot = nlc_fx_xform().c;
    auto speed = [](CPhysicsShell* shell, const Fvector& v) {
        shell->Enable();
        for (u16 i = 0, n = shell->get_ElementsNumber(); i < n; ++i)
            shell->get_ElementByStoreOrder(i)->set_LinearVel(v);
    };

    for (const SZoneObjectInfo& io : m_ObjectInfoMap)
    {
        CBolt* bolt = io.object && !io.object->getDestroy() ? smart_cast<CBolt*>(io.object) : nullptr;
        if (!bolt || bolt->H_Parent() || !bolt->PPhysicsShell() || !bolt->PPhysicsShell()->isActive())
            continue;
        if (std::any_of(m_nlc_carried.begin(), m_nlc_carried.end(), [&](const SNlcCarried& c) { return c.id == bolt->ID(); }))
            continue;
        const float x = bolt->Position().x - foot.x, z = bolt->Position().z - foot.z, r = _sqrt(x * x + z * z);
        Fvector v;
        bolt->PHGetLinearVell(v);
        if (r > 1.5f && v.square_magnitude() > 1.f) // still on its way in; one that comes to lie farther out is caught there
            continue;
        m_nlc_carried.push_back({bolt->ID(), 0.f, atan2f(z, x), r, bolt->Position().y - foot.y});
    }

    const float g = ph_world ? ph_world->Gravity() : 19.62f;
    for (auto it = m_nlc_carried.begin(); it != m_nlc_carried.end();)
    {
        SNlcCarried& c = *it;
        CBolt* bolt = smart_cast<CBolt*>(Level().Objects.net_Find(c.id));
        if (!bolt || bolt->getDestroy())
        {
            it = m_nlc_carried.erase(it);
            continue;
        }
        ++it;
        CPhysicsShell* shell = bolt->PPhysicsShell();
        if (c.t >= m_nlc_carry_time || !shell || !shell->isActive() || bolt->H_Parent()) // once per throw
            continue;

        const float top = std::max(std::min(m_nlc_carry_height, m_nlc_sw.height - 0.2f), c.height);
        auto way = [&](float t, float& a, float& r) {
            const float e = std::min(t / m_nlc_carry_time, 1.f);
            a = c.angle + m_nlc_carry_turn * powf(e, 1.5f);
            r = c.radius + (1.15f - c.radius) * std::min(e * 2.f, 1.f);
            return Fvector{foot.x + _cos(a) * r, foot.y + c.height + (top - c.height) * e * e * (3.f - 2.f * e), foot.z + _sin(a) * r};
        };
        float a, r;
        const Fvector from = way(c.t, a, r);
        c.t += dt;
        const Fvector to = way(c.t, a, r);
        Fmatrix M;
        shell->GetGlobalTransformDynamic(&M); // Position() may be a frame old
        Fvector off, v;
        off.sub(from, M.c);
        if (off.square_magnitude() > 4.f) // it hangs somewhere
        {
            c.t = m_nlc_carry_time;
            continue;
        }
        // the speed of the way itself and a soft correction: the whole error in one frame would shake it
        v.sub(to, from).mul(1.f / dt);
        v.mad(off, std::min(7.f, 0.5f / dt));
        v.y += g * dt * 0.5f;
        if (const float l = v.magnitude(); l > 12.f)
            v.mul(12.f / l);
        if (c.t >= m_nlc_carry_time) // let go: on along the circle, and outwards
        {
            const float w = m_nlc_carry_turn * 1.5f / m_nlc_carry_time * r * 0.6f;
            v.set(-_sin(a) * w + _cos(a) * m_nlc_carry_fling, 0.f, _cos(a) * w + _sin(a) * m_nlc_carry_fling);
        }
        speed(shell, v);
    }
}
