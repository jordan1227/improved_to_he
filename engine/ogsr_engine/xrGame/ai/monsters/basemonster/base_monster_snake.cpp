// NLC: the snake (weave) approach, shared by every monster since docs/CHIMERA_SNORK_REDESIGN.md 3.1 (moved unchanged from
// CTushkano, docs/TUSHKANO_REDESIGN_DESIGN.md 3.5, 18-19; W5 shape, W6 speed match, T1 run clip on bends). Off unless
// nlc_snake_chance > 0. Called from the AOM far and go-close branches and the plain attack run
// (nlc_approach_target); the log tag is [snake] (nlc_snake_debug_log).
#include "stdafx.h"
#include "base_monster.h"
#include "../control_manager.h"
#include "../control_manager_custom.h"
#include "../control_movement.h"
#include "../control_movement_base.h"
#include "../control_animation_base.h"
#include "../control_direction.h"
#include "../monster_home.h"
#include "../monster_velocity_space.h"
#include "../ai_monster_squad.h"
#include "../ai_monster_squad_manager.h"
#include "../../../actor.h"
#include "../../../ai_space.h"
#include "../../../ai_object_location.h"
#include "../../../movement_manager.h"
#include "../../../detail_path_manager.h"
#include "../../../restricted_object.h"
#include "level_graph.h"
#include "../../../../Include/xrRender/KinematicsAnimated.h"

void CBaseMonster::nlc_snake_load(LPCSTR section)
{
    m_nlc_snake_chance = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_snake_chance", 0.f), 0.f, 1.f);
    m_nlc_snake_amp = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_snake_amp", 0.8f), 0.f, 3.f);
    m_nlc_snake_wavelength = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_snake_wavelength", 8.f), 2.f, 40.f);
    m_nlc_snake_dist = READ_IF_EXISTS(pSettings, r_fvector2, section, "nlc_snake_dist", Fvector2().set(5.f, 30.f));
    if (m_nlc_snake_dist.y < m_nlc_snake_dist.x + 1.f)
        m_nlc_snake_dist.y = m_nlc_snake_dist.x + 1.f;
    m_nlc_snake_lookahead = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_snake_lookahead", 2.5f), 0.5f, 10.f);
    m_nlc_snake_actor_only = !!READ_IF_EXISTS(pSettings, r_bool, section, "nlc_snake_actor_only", true);
    m_nlc_snake_min_len = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_snake_min_len", 3.f), 1.f, 20.f);
    m_nlc_snake_hp_min = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_pos_hp_min", 0.f), 0.f, 1.f); // 15.4
    m_nlc_snake_hit_roll = !!READ_IF_EXISTS(pSettings, r_bool, section, "nlc_snake_hit_roll", false); // 15.3
    m_nlc_snake_turn_margin = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_snake_turn_margin", 1.2f), 1.f, 3.f);
    m_nlc_snake_min_amp = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_snake_min_amp", 0.35f), 0.f, 2.f);
    m_nlc_snake_speed_match = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_snake_speed_match", 0.f), 0.f, 1.f);
    m_nlc_snake_log = !!READ_IF_EXISTS(pSettings, r_bool, section, "nlc_snake_debug_log", false); // its own switch, not [monster_melee] debug_log
    m_nlc_snake_amp_rand = READ_IF_EXISTS(pSettings, r_fvector2, section, "nlc_snake_amp_rand", Fvector2().set(1.f, 1.f));
    m_nlc_snake_amp_rand.x = std::clamp(m_nlc_snake_amp_rand.x, 0.2f, 1.f);
    m_nlc_snake_amp_rand.y = std::clamp(m_nlc_snake_amp_rand.y, m_nlc_snake_amp_rand.x, 1.f);
    m_nlc_snake_pack_sides = !!READ_IF_EXISTS(pSettings, r_bool, section, "nlc_snake_pack_sides", false);
    m_nlc_snake_lobes = !!READ_IF_EXISTS(pSettings, r_bool, section, "nlc_snake_lobes", false);
    m_nlc_snake_lobe_len = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_snake_lobe_len", 9.f), 2.f, 30.f);
}

// NLC CHIMERA_SNORK_REDESIGN.md 13.1: nlc_blend_fix = clip, rate, clip, rate ... (commas only)
void CBaseMonster::nlc_blend_fix_load(LPCSTR section)
{
    m_nlc_blend_fix_names.clear();
    m_nlc_blend_fix.clear();
    m_nlc_blend_fix_resolved = false;
    if (!pSettings->line_exist(section, "nlc_blend_fix"))
        return;
    LPCSTR s = pSettings->r_string(section, "nlc_blend_fix");
    const int n = _GetItemCount(s);
    string128 name, rate;
    for (int i = 0; i + 1 < n; i += 2)
    {
        _GetItem(s, i, name);
        _GetItem(s, i + 1, rate);
        const float r = std::clamp(float(atof(rate)), 1.f, 60.f);
        if (name[0])
            m_nlc_blend_fix_names.emplace_back(shared_str(name), r);
    }
}

float CBaseMonster::nlc_blend_fix_rate(MotionID motion)
{
    if (m_nlc_fly.at && m_nlc_fly.blend > 0.f && motion.valid()) // thrown by the Springboard
        return m_nlc_fly.blend;
    if (m_nlc_blend_fix_names.empty() || !motion.valid())
        return 0.f;
    if (!m_nlc_blend_fix_resolved)
    {
        m_nlc_blend_fix_resolved = true;
        m_nlc_blend_fix.clear();
        if (IKinematicsAnimated* ka = smart_cast<IKinematicsAnimated*>(Visual()))
        {
            for (const auto& [name, rate] : m_nlc_blend_fix_names)
            {
                const MotionID id = ka->ID_Cycle_Safe(name);
                if (id.valid())
                {
                    m_nlc_blend_fix.emplace_back(id, rate);
                    if (nlc_pos_log())
                        Msg("~ [blend_fix] [%s]: %s blends at %.1f per s (motion def accrue %.1f, falloff %.1f)", cName().c_str(), name.c_str(), rate,
                            ka->LL_GetMotionDef(id)->Accrue(), ka->LL_GetMotionDef(id)->Falloff());
                }
                else
                    Msg("! [blend_fix] [%s]: no clip %s in the visual", cName().c_str(), name.c_str());
            }
        }
    }
    for (const auto& [id, rate] : m_nlc_blend_fix)
        if (id == motion)
            return rate;
    return 0.f;
}

// NLC W1: an attack-on-move pass closes in again: a new approach rolls the snake afresh (a weave in progress keeps on)
void CBaseMonster::nlc_approach_reset()
{
    if (!m_nlc_snake.active)
        m_nlc_snake.rolled = false;
}

// NLC E9: a smooth sine around the line to the enemy (docs/TUSHKANO_REDESIGN_DESIGN.md 3.5): rolled once per approach;
// the target is a look-ahead point on the wave, refreshed with every path rebuild (150 ms)
bool CBaseMonster::nlc_approach_target(Fvector& pos, u32& node)
{
    if (m_nlc_snake_chance <= 0.f)
        return false;
    SNlcSnake& s = m_nlc_snake;
    const u32 now = Device.dwTimeGlobal;
    const CEntityAlive* enemy = EnemyMan.get_enemy();
    const bool fresh = !enemy || now > s.last_call + 2000 || enemy->ID() != s.enemy_id;
    s.last_call = now;
    if (!enemy || !enemy->g_Alive())
    {
        s.rolled = false;
        return false;
    }
    if (m_nlc_snake_actor_only && !smart_cast<const CActor*>(enemy))
        return false;

    const Fvector me = Position();
    Fvector to;
    to.sub(enemy->Position(), me);
    to.y = 0.f;
    const float d = to.magnitude();

    if (fresh || !s.rolled)
    {
        s = SNlcSnake();
        s.last_call = now;
        s.rolled = true;
        s.enemy_id = enemy->ID();
        s.on = ::Random.randF() < m_nlc_snake_chance;
        if (m_nlc_snake_log) Msg("~ [snake] [%s]: approach at %.1f m: snake %s (chance %.2f)", cName().c_str(), d, s.on ? "yes" : "no", m_nlc_snake_chance);
    }
    // 15.3: a hit in the reaction window turns a "no" approach on while there is room for a weave
    if (!s.on && m_nlc_snake_hit_roll && now < m_nlc_pos.hit_until && d > m_nlc_snake_dist.x + m_nlc_snake_min_len && d <= m_nlc_snake_dist.y)
    {
        s.on = true;
        if (m_nlc_snake_log) Msg("~ [snake] [%s]: hit at %.1f m: snake on", cName().c_str(), d);
    }
    if (!s.on)
        return false;
    // W3: the weave's speed boost ends with the weave (nlc_set_dodge would otherwise lapse 300 ms later)
    const auto stop_boost = [&]() {
        if (s.boosted)
        {
            s.boosted = false;
            nlc_clear_dodge();
        }
    };

    if (EnemyMan.see_enemy_now())
        s.seen_until = now + 1000;
    const float end = m_nlc_snake_dist.x;
    LPCSTR why = nullptr;
    if (com_man().is_jumping())
        why = "jumping";
    else if (m_bDamaged)
        why = "wounded";
    else if (conditions().GetHealth() < m_nlc_snake_hp_min)
        why = "low health"; // 15.4
    else if (nlc_siege_active())
        why = "siege";
    else if (now >= s.seen_until)
        why = "enemy not seen";
    else if (d < std::max(end - 1.f, 1.5f))
        why = "close"; // the enemy closed in faster than the curve ran out
    else if (d > m_nlc_snake_dist.y)
        why = "far";
    if (why)
    {
        if (s.active)
        {
            s.active = false;
            stop_boost();
            if (m_nlc_snake_log) Msg("~ [snake] [%s]: straight (%s, %.1f m)", cName().c_str(), why, d);
        }
        return false;
    }
    if (d < EPS_L)
        return false;

    Fvector cur = to;
    cur.div(d);
    // D10: the weave is fitted to the run left to the end distance: a whole number of waves near nlc_snake_wavelength,
    // so it always completes its curves and meets the straight line at the end distance.
    // D11: no curve tighter than the run can turn: the sharpest bend of a sine (at its peaks) has the radius
    // wave^2 / (4 pi^2 amp), the run turns on v / w (Velocity_RunFwdNormal linear / path angular) times
    // nlc_snake_turn_margin; a tighter path dropped to the walk velocity and circled in place (.612.12)
    const auto fit = [&](LPCSTR what) -> bool {
        const float len = d - end;
        if (len < m_nlc_snake_min_len)
            return false;
        const SVelocityParam& run = move().get_velocity(MonsterMovement::eVelocityParameterRunNormal);
        const float r = (run.velocity.angular_path > EPS_L ? run.velocity.linear / run.velocity.angular_path : 1.f) * m_nlc_snake_turn_margin;
        const float k = 4.f * PI * PI * r; // amp * k <= wave^2
        const float wave_min = _sqrt(m_nlc_snake_amp * k);
        int loops;
        float wave;
        if (m_nlc_snake_lobes)
        {
            // 12.2: n lobes (half waves): wave = 2 len / n in the same formula; n = 1 is sin^2, a single C-swerve to one
            // side, tangent to the line at both ends; n = 2 is one whole loop (an S)
            loops = std::max(1, iFloor(len / std::max(m_nlc_snake_lobe_len, 0.5f * wave_min) + 0.5f));
            while (loops > 1 && 2.f * len / float(loops) < wave_min)
                --loops;
            wave = 2.f * len / float(loops);
        }
        else
        {
            loops = std::max(1, iFloor(len / std::max(m_nlc_snake_wavelength, wave_min) + 0.5f));
            while (loops > 1 && len / float(loops) < wave_min)
                --loops;
            wave = len / float(loops);
        }
        // W5: the weave is amp * sin(pi x / len) * sin(2 pi x / wave): it leaves and meets the line heading at the enemy
        // and one loop is an even left-right S. Its sharpest bend is found numerically (|y''| per metre of amplitude,
        // an upper bound on the curvature) and the amplitude lowered to keep it at least r
        float bend = 0.f;
        {
            const float a = PI / len, b = PI_MUL_2 / wave;
            for (int i = 0; i <= 64; ++i)
            {
                const float x = len * float(i) / 64.f;
                const float y2 = -(a * a + b * b) * _sin(a * x) * _sin(b * x) + 2.f * a * b * _cos(a * x) * _cos(b * x);
                bend = std::max(bend, _abs(y2));
            }
        }
        bend *= 1.03f; // the 65-sample grid can miss the peak by about 2 % at 3-4 loops
        const float amp_want = m_nlc_snake_amp * s.amp_share; // S-A: this weave's rolled share (1 = the tushkano)
        const float amp = (bend > EPS_L && r > EPS_L) ? std::min(amp_want, 1.f / (bend * r)) : amp_want;
        if (amp < m_nlc_snake_min_amp)
        {
            if (now >= s.log_next)
            {
                s.log_next = now + 1000;
                if (m_nlc_snake_log) Msg("~ [snake] [%s]: no weave at %.1f m: %.1f m of run allows amp %.2f (turn radius %.2f m)", cName().c_str(), d, len, amp, r);
            }
            return false;
        }
        // W6: the speed factor follows the local slope (see nlc_snake_slope_k below), so the progress toward the enemy
        // matches a straight run; here only its largest value, for the log
        s.speed_max = 1.f;
        for (int i = 0; i <= 32; ++i)
            s.speed_max = std::max(s.speed_max, nlc_snake_slope_k(amp, len, wave, len * float(i) / 32.f));
        s.speed_k = 1.f;
        s.loops = loops;
        s.wave = wave;
        s.amp = amp;
        s.turn_r = r;
        s.run_v = run.velocity.linear;
        s.end_prog = len;
        s.origin = me;
        s.axis = cur;
        if (what[0] == 's' || now >= s.log_next) // an enemy circling close may refit often
        {
            s.log_next = now + 1000;
            if (m_nlc_snake_log) Msg("~ [snake] [%s]: weave %s at %.1f m: %d %s of %.1f m, amp %.2f (turn radius %.2f m), speed up to x%.2f", cName().c_str(), what, d,
                s.loops, m_nlc_snake_lobes ? "lobe(s)" : "loop(s)", m_nlc_snake_lobes ? 0.5f * s.wave : s.wave, s.amp, r, s.speed_max);
        }
        return true;
    };
    if (!s.active)
    {
        // P1: no weave while the body still turns back to the enemy after an AOM run-off: the first weave point is about
        // 1.2 m ahead, a U-turn inside the run turn circle, and the path dropped to a walk there (.612.15: 74 of 105
        // weaves slowed in their first second); the stock target (the enemy) runs the same turn. The pass roll stays.
        {
            Fvector h = Direction();
            h.y = 0.f;
            h.normalize_safe();
            const float facing = h.dotproduct(cur);
            if (facing < 0.707f) // 45 deg
            {
                if (now >= s.log_next)
                {
                    s.log_next = now + 1000;
                    if (m_nlc_snake_log) Msg("~ [snake] [%s]: weave waits for the turn at %.1f m (%.0f deg off)", cName().c_str(), d,
                        rad2deg(acosf(std::clamp(facing, -1.f, 1.f))));
                }
                return false;
            }
        }
        s.amp_share = m_nlc_snake_amp_rand.y > m_nlc_snake_amp_rand.x ? ::Random.randF(m_nlc_snake_amp_rand.x, m_nlc_snake_amp_rand.y) : m_nlc_snake_amp_rand.x;
        if (!fit("start"))
            return false; // too little run left for a whole curve: straight
        // D12: the first swing goes to the side the body already heads to (after an AOM run-off it is mid-turn); a
        // random side only when it runs nearly straight at the enemy (under 10 deg)
        Fvector h = Direction();
        h.y = 0.f;
        h.normalize_safe();
        const float side = h.dotproduct(Fvector().set(-cur.z, 0.f, cur.x));
        s.phase = side > 0.174f ? 0.f : (side < -0.174f ? PI : (::Random.randI(2) ? 0.f : PI)); // starts at zero offset
        // S-A pack sides: running nearly straight, the first bend's side alternates through the squad (sorted by ID), so a
        // pack fans out instead of weaving in step; the body-heading rule above still wins (no U-turn)
        if (m_nlc_snake_pack_sides && _abs(side) <= 0.174f)
        {
            if (CMonsterSquad* squad = monster_squad().get_squad(this))
            {
                xr_vector<CEntity*> members;
                squad->nlc_members(members);
                // live members only (review): a dead or offline goal-holder would shift the parity
                members.erase(std::remove_if(members.begin(), members.end(), [](const CEntity* e) { return !e || !e->g_Alive(); }), members.end());
                if (members.size() > 1)
                {
                    std::sort(members.begin(), members.end(), [](const CEntity* x, const CEntity* y) { return x->ID() < y->ID(); });
                    const auto it = std::find(members.begin(), members.end(), static_cast<CEntity*>(this));
                    if (it != members.end())
                        s.phase = (std::distance(members.begin(), it) % 2) ? PI : 0.f;
                }
            }
        }
        s.active = true;
        s.hold_logged = false;
        s.slow_since = 0;
        s.slow_logged = false;
        s.reached = false;
        s.turn_kept = 0;
        s.turn_max = 0.f;
        s.meas_pos = me;
        s.meas_t = now;
        s.v_meas = -1.f;
    }
    else
    {
        const float sp = Fvector().sub(me, s.origin).dotproduct(s.axis);
        if (sp >= s.end_prog - 0.1f)
        {
            s.active = false;
            stop_boost();
            if (m_nlc_snake_log) Msg("~ [snake] [%s]: weave done at %.1f m (%d %s), stand turn held off for %u frame(s) (max lag %.0f deg)", cName().c_str(), d, s.loops,
                m_nlc_snake_lobes ? "lobe(s)" : "loop(s)",
                s.turn_kept, s.turn_max);
            return false;
        }
        Fvector from_origin;
        from_origin.sub(enemy->Position(), s.origin);
        from_origin.y = 0.f;
        const float fo = from_origin.magnitude();
        Fvector axis = cur;
        if (fo > EPS_L)
            axis.div(from_origin, fo);
        if (axis.dotproduct(s.axis) < 0.866f) // the enemy moved off the line more than 30 deg: refit from here
        {
            // keep the side the body is swinging to: the new wave starts at zero offset heading the same way
            const float slope = _cos(PI_MUL_2 * sp / s.wave + s.phase);
            if (!fit("refit"))
            {
                s.active = false;
                stop_boost();
                if (m_nlc_snake_log) Msg("~ [snake] [%s]: straight (enemy moved, %.1f m left)", cName().c_str(), d);
                return false;
            }
            s.phase = slope >= 0.f ? 0.f : PI;
        }
        else
            s.axis = axis;
    }

    const Fvector& u = s.axis;
    const Fvector n = Fvector().set(-u.z, 0.f, u.x);
    const Fvector rel = Fvector().sub(me, s.origin);
    const float prog = rel.dotproduct(u);
    s.lateral = rel.dotproduct(n);
    const float total = Fvector().sub(enemy->Position(), s.origin).dotproduct(u);
    // the look-ahead stays within a third of a wave, or the path cuts across the curves
    // D11: and never inside the turning circle (the monster orbits a point it cannot turn into)
    const float ahead = std::max(std::min(s.wave * 0.3f, m_nlc_snake_lookahead), std::max(1.5f * s.turn_r / m_nlc_snake_turn_margin, 1.f));
    float st = std::min(prog + ahead, s.end_prog);
    if (st > total - 0.5f)
        st = total - 0.5f;
    // W5 (replaces the W2/D12 end fade, which started every weave about 45 deg off the line - a snap - and made one
    // loop a lopsided swerve): a sine under a half-sine window over the whole weave, tangent to the line at both ends
    // (the running bite needs under 30 deg at the end)
    const float fade = _sin(PI * std::clamp(st / s.end_prog, 0.f, 1.f)); // the window at the steering point (log)
    const float off = s.amp * fade * _sin(PI_MUL_2 * st / s.wave + s.phase);
    // W6: the speed factor at the body's own place on the curve
    s.speed_k = nlc_snake_slope_k(s.amp, s.end_prog, s.wave, std::clamp(prog, 0.f, s.end_prog));

    const u32 mine = ai_location().level_vertex_id();
    if (!ai().level_graph().valid_vertex_id(mine))
        return false;
    for (int attempt = 0; attempt < 2; ++attempt)
    {
        Fvector cand;
        cand.mad(s.origin, u, st).mad(n, attempt ? off * 0.5f : off);
        cand.y = me.y;
        if (!ai().level_graph().valid_vertex_position(cand))
            continue;
        const u32 cnode = ai().level_graph().vertex_id(cand);
        if (!ai().level_graph().valid_vertex_id(cnode))
            continue;
        cand = ai().level_graph().vertex_position(cnode);
        if (_abs(cand.y - me.y) > 3.f)
            continue;
        if (!movement().restrictions().accessible(cand) || !Home->at_home(cand))
            continue;
        if (!ai().level_graph().valid_vertex_id(ai().level_graph().check_position_in_direction(mine, me, cand)))
            continue;
        pos = cand;
        node = cnode;
        // D12: a weave running under 70 % of its speed for 0.2 s logs once where on the curve that happens. P2: only
        // after it ran at 90 % once (the speed-up from the AOM turnaround is not the curve)
        // W7: the speed is measured from the ground covered (movement().speed() averages the path speed with the
        // physics speed, so a blocked body read as half speed)
        if (now >= s.meas_t + 200)
        {
            Fvector dm = Fvector().sub(me, s.meas_pos);
            dm.y = 0.f;
            s.v_meas = dm.magnitude() * 1000.f / float(now - s.meas_t);
            s.meas_pos = me;
            s.meas_t = now;
        }
        const float v_expected = s.run_v * s.speed_k;
        const float v_now = s.v_meas;
        if (v_now >= 0.f && v_now >= 0.9f * v_expected) // v_now -1: no window yet
            s.reached = true;
        if (v_now >= 0.f && s.reached && v_expected > EPS_L && v_now < 0.7f * v_expected)
        {
            if (!s.slow_since)
                s.slow_since = now;
            else if (!s.slow_logged && now > s.slow_since + 200)
            {
                s.slow_logged = true;
                Fvector to_pt = Fvector().sub(cand, me);
                to_pt.y = 0.f;
                Fvector h = Direction();
                h.y = 0.f;
                const float turn = (to_pt.magnitude() > EPS_L && h.magnitude() > EPS_L) ? rad2deg(angle_between_vectors(h, to_pt)) : 0.f;
                float yaw_current, yaw_target;
                control().direction().get_heading(yaw_current, yaw_target);
                // P2: the speed the path asks for at its current point (walk = the path builder found the turn too
                // tight) and the run left to the path end (near 0 = it ran out of path before the 150 ms rebuild)
                float path_v = -1.f, path_left = -1.f;
                const CDetailPathManager& dp = movement().detail();
                if (!dp.path().empty())
                {
                    const u32 i = std::min(dp.curr_travel_point_index(), u32(dp.path().size() - 1));
                    path_v = _abs(dp.velocity(dp.path()[i].velocity).linear_velocity);
                    if (fis_zero(path_v) && i + 1 < dp.path().size())
                        path_v = _abs(dp.velocity(dp.path()[i + 1].velocity).linear_velocity);
                    path_left = Fvector().sub(dp.path().back().position, me).magnitude();
                }
                if (m_nlc_snake_log) Msg("~ [snake] [%s]: slow weave at %.1f m: %.1f of %.1f m/s measured (given %.1f, path asks %.1f, %.1f m of path left), wave %.2f of %d, "
                    "off the line %.2f m, heading %.0f deg off the point, yaw lag %.0f deg, window %.2f",
                    cName().c_str(), d, v_now, v_expected, control().movement().velocity_current() * nlc_move_speed_k(), path_v, path_left, prog / (m_nlc_snake_lobes ? 0.5f * s.wave : s.wave), s.loops, s.lateral, turn, rad2deg(angle_difference(yaw_target, yaw_current)), fade);
            }
        }
        else
            s.slow_since = 0;
        if (m_nlc_snake_speed_match > 0.f) // W6: also at x1 on the straight parts, so a factor from a slope does not linger
        {
            nlc_set_dodge(s.speed_k, 300); // W3: refreshed every call while the weave steers
            s.boosted = true;
        }
        return true;
    }
    if (now >= s.log_next)
    {
        s.log_next = now + 1000;
        if (m_nlc_snake_log) Msg("~ [snake] [%s]: wave point blocked at %.1f m, straight", cName().c_str(), d);
    }
    return false;
}

float CBaseMonster::nlc_snake_slope_k(float amp, float len, float wave, float x) const
{
    if (len < EPS_L || wave < EPS_L)
        return 1.f;
    const float a = PI / len, b = PI_MUL_2 / wave;
    const float y1 = amp * (a * _cos(a * x) * _sin(b * x) + b * _sin(a * x) * _cos(b * x));
    return std::min(1.f + (_sqrt(1.f + y1 * y1) - 1.f) * m_nlc_snake_speed_match, 1.4f);
}

// T1: the stock SetTurnAnimation plays the standing turn (Velocity_Stand, linear 0: the body stops dead and pivots) whenever a
// running monster's yaw lags its path target by more than 30 deg. A weave bend near the run turn radius does that, and the
// tushkano stopped, snapped round and re-accelerated (.612.16: path asking a run, body at 1-3 m/s). In a weave the run clip
// stays up to 90 deg of lag and the heading turns at the run rate; beyond that (a real turnaround) the stock turn plays.
bool CBaseMonster::nlc_snake_keep_run_turn()
{
    SNlcSnake& s = m_nlc_snake;
    if (s.active && control().movement().velocity_current() > 1.f)
    {
        float yaw_current, yaw_target;
        control().direction().get_heading(yaw_current, yaw_target);
        const float lag = rad2deg(angle_difference(yaw_target, yaw_current));
        if (lag <= 90.f)
        {
            if (!s.turn_kept)
                if (m_nlc_snake_log) Msg("~ [snake] [%s]: turn clip kept on the run at %.0f deg of lag", cName().c_str(), lag);
            ++s.turn_kept;
            s.turn_max = std::max(s.turn_max, lag);
            return true;
        }
    }
    return false;
}

