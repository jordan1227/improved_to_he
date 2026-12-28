#include "stdafx.h"
#include "poltergeist.h"
#include "poltergeist_shell.h"
#include "poltergeist_fire.h"
#include "poltergeist_brain.h"
#include "poltergeist_strike.h"
#include "poltergeist_him.h"
#include "poltergeist_model.h"
#include "poltergeist_math.h"
#include "poltergeist_fx.h"
#include "poltergeist_tingle.h"
#include "../ai_monster_effector.h"
#include "../ai_monster_defs.h"
#include "../../../ActorEffector.h"
#include "../../../nlc_arcs.h"
#include "../../../nlc_flames.h"
#include "../../../nlc_aflame.h"
#include "../../../Level.h"
#include "../../../Actor.h"
#include "../../../ActorCondition.h"
#include "../../../hit.h"
#include "../../../PHStaticGeomShell.h"
#include "../../../PHCollideValidator.h"
#include "../../../PhysicsShellHolder.h"
#include "../../../PhysicsShell.h"
#include "../../../HangingLamp.h"
#include "../../../InventoryBox.h"
#include "../../../Level_Bullet_Manager.h"
#include "../../../ShootingObject.h"
#include "../../../ParticlesObject.h"
#include "../../../GamePersistent.h"
#include "../../../Explosive.h"
#include "../../../Grenade.h"
#include "../../../ExplosiveRocket.h"
#include "../../../../xr_3da/gamemtllib.h"
#include "../../../../xr_3da/bone.h"
#include "../../../../Include/xrRender/Kinematics.h"

using nlc_polter::chest;
using nlc_polter::free_static;
using nlc_polter::ray;
using nlc_polter::step;
using nlc_polter::to_m;
using nlc_polter::towards;

namespace
{
constexpr float see = 90.f, full_look = 25.f; // m, no model beyond; no grit, fewer arcs beyond
constexpr float shield_ahead = 1.f, shield_w = 0.8f, shield_h = 0.95f, shield_thick = 0.12f; // m, the last three are half sizes
constexpr float him_r = 0.35f; // m, the player's body
constexpr u32 most_slots = 26;
const Fcolor blue{0.45f, 0.65f, 1.f, 1.f};

xr_vector<CPolterShell*> s_shells;
const CPolterShell* s_grows{}; // one of them at a time
float s_grows_until{};

// x, y, z of a stone and back. Own ones: the pair in xrCore is not needed to agree with anything here
Fquaternion to_q(const Fvector& i, const Fvector& j, const Fvector& k)
{
    Fquaternion q;
    if (const float t = i.x + j.y + k.z; t > 0.f)
    {
        const float s = 0.5f / _sqrt(t + 1.f);
        q.set(0.25f / s, (j.z - k.y) * s, (k.x - i.z) * s, (i.y - j.x) * s);
    }
    else if (i.x > j.y && i.x > k.z)
    {
        const float s = 2.f * _sqrt(1.f + i.x - j.y - k.z);
        q.set((j.z - k.y) / s, 0.25f * s, (j.x + i.y) / s, (k.x + i.z) / s);
    }
    else if (j.y > k.z)
    {
        const float s = 2.f * _sqrt(1.f + j.y - i.x - k.z);
        q.set((k.x - i.z) / s, (j.x + i.y) / s, 0.25f * s, (k.y + j.z) / s);
    }
    else
    {
        const float s = 2.f * _sqrt(1.f + k.z - i.x - j.y);
        q.set((i.y - j.x) / s, (k.x + i.z) / s, (k.y + j.z) / s, 0.25f * s);
    }
    return q;
}
// where the stones of the shield stand, the middle ones first: a kite, broad on top with a point below
const xr_vector<Fvector2>& slots()
{
    static xr_vector<Fvector2> all;
    if (all.empty())
    {
        constexpr float rows[][3] = {{0.76f, 0.42f, 4}, {0.47f, 0.62f, 5}, {0.18f, 0.58f, 5}, {-0.11f, 0.45f, 4}, {-0.4f, 0.3f, 3}, {-0.66f, 0.15f, 2}, {-0.85f, 0.f, 1}};
        for (const auto& r : rows)
            for (int i = 0; i < int(r[2]); ++i)
                all.push_back({r[2] > 1.f ? r[1] * (2.f * float(i) / (r[2] - 1.f) - 1.f) : 0.f, r[0]});
        all.push_back({-0.15f, 0.32f}); // a second layer over the middle
        all.push_back({0.15f, 0.32f});
        std::stable_sort(all.begin(), all.end(), [](const Fvector2& a, const Fvector2& b) { return a.x * a.x + _sqr(a.y - 0.2f) < b.x * b.x + _sqr(b.y - 0.2f); });
        VERIFY(all.size() == most_slots);
    }
    return all;
}
} // namespace

//////////////////////////////////////////////////////////////////////////
// The solid box of the shield: for the player, grenades and rounds only. Everybody else walks through, no way is planned round it
//////////////////////////////////////////////////////////////////////////
class CShieldBox final : public CPHStaticGeomShell
{
    static CPolterShell* of(dxGeomUserData* D)
    {
        CPoltergeist* P = D ? smart_cast<CPoltergeist*>(D->ph_ref_object) : nullptr;
        return P ? P->nlc_shell() : nullptr;
    }
    static void contact(bool& collide, bool first, dContact& c, SGameMtl*, SGameMtl*)
    {
        dxGeomUserData* mine = retrieveGeomUserData(first ? c.geom.g1 : c.geom.g2);
        dxGeomUserData* other = retrieveGeomUserData(first ? c.geom.g2 : c.geom.g1);
        const CPolterShell* S = of(mine);
        if (!S || !other || !other->ph_ref_object)
        {
            collide = false;
            return;
        }
        const Fvector n{float(c.geom.normal[0]), float(c.geom.normal[1]), float(c.geom.normal[2])};
        const bool him = other->ph_ref_object == static_cast<CPhysicsShellHolder*>(Actor());
        if (him && !(other->ph_object && other->ph_object->CastType() == CPHObject::tpCharacter))
            collide = false; // tests of his body: standing up, the camera
        else if (!him && !smart_cast<CGrenade*>(other->ph_ref_object) && !smart_cast<CExplosiveRocket*>(other->ph_ref_object))
            collide = false;
        else if (S->shield_pass(n, float(c.geom.depth), him))
            collide = false;
    }

public:
    CShieldBox(CPoltergeist* owner, const Fvector& half, const Fmatrix& form)
    {
        Fobb box;
        box.xform_set(Fidentity);
        box.m_halfsize = half;
        add_Box(box);
        set_PhysicsRefObject(owner);
        Activate(form);
        set_PhysicsRefObject(owner);
        set_ObjectContactCallback(contact);
        CPHCollideValidator::SetNonDynamicObject(*this);
    }
    ~CShieldBox() override { Deactivate(); }
};

//////////////////////////////////////////////////////////////////////////
CPolterShell::CPolterShell(CPoltergeist* object) : m_object(object), m_slip(object) {}
CPolterShell::~CPolterShell() { on_destroy(); }

void CPolterShell::load(LPCSTR section)
{
    const auto f = [section](LPCSTR key, float def) { return READ_IF_EXISTS(pSettings, r_float, section, key, def); };
    const auto f2 = [section](LPCSTR key, float x, float y) { return READ_IF_EXISTS(pSettings, r_fvector2, section, key, (Fvector2{x, y})); };
    m_p.on = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_shell", true);
    m_p.on = m_p.on && nlc_polter::has_model(false);
    m_snd_arc.load(section, "nlc_shell_sound_hit", "anomaly\\nlc_electra\\arc");
    m_snd_big.load(section, "nlc_zap_sound_broken", "anomaly\\nlc_electra\\arc_big");
    m_snd_open.load(section, "nlc_shell_sound_open", "anomaly\\nlc_electra\\arc_big");
    m_snd_shield.load(section, "nlc_shield_sound", "anomaly\\nlc_electra\\arc_big");
    m_snd_juke.load(section, "nlc_juke_sound", "anomaly\\nlc_electra\\arc");
    m_snd_throw.load(section, "nlc_throw_sound", "monsters\\burer\\burer_tele_throw");
    m_snd_bang.load(section, "nlc_last_sound_bang", "anomaly\\nlc_electra\\arc_big");
    nlc_snd::create(m_snd_tell, section, "nlc_throw_sound_tell", "");
    nlc_snd::create(m_snd_last, section, "nlc_last_sound", "anomaly\\nlc_electra\\arc_big");
    m_p.slide = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_shell_slide", true);
    m_p.own = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_shell_throw", true);
    m_p.last = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_last", true);
    m_p.stone_hp = std::max(f("nlc_shell_stone_hp", 2.2f), 0.01f);
    m_p.core_radius = f("nlc_shell_core_radius", 0.25f);
    m_p.core_k = f("nlc_shell_core_k", 0.12f);
    // of the body: a core hit is a share of a bare one, a blast through the shell counts as on a hidden one
    LPCSTR bare = READ_IF_EXISTS(pSettings, r_string, section, "visible_immunities_sect", pSettings->r_string(section, "immunities_sect"));
    m_p.core_immunity = pSettings->r_float(bare, "fire_wound_immunity");
    m_p.blast_immunity = pSettings->r_float(pSettings->r_string(section, "immunities_sect"), "explosion_immunity");
    m_p.core_loss = f2("nlc_shell_core_loss", 2.f, 3.f);
    m_p.core_still = f("nlc_shell_core_still", 0.f);
    m_p.bare_from = std::clamp(f("nlc_shell_bare", 0.2f), 0.f, 0.9f);
    m_p.bare_time = f("nlc_shell_bare_time", 5.f);
    m_p.back = std::clamp(f("nlc_shell_back", 0.6f), 0.1f, 1.f);
    m_p.grow = std::max(f("nlc_shell_grow", 1.5f), 0.3f);
    m_p.interrupted = f("nlc_shell_interrupted", 2.f);
    m_p.front = std::clamp(f("nlc_shell_front", 0.35f), -0.6f, 0.7f);
    m_p.open = std::clamp(f("nlc_shell_open", -0.3f), -0.6f, 0.7f);
    m_p.open_small = std::clamp(f("nlc_shell_open_small", 0.f), -0.6f, 0.7f);
    m_p.throw_share = f("nlc_shell_throw_share", 0.33f);
    m_p.throw_speed = std::max(f("nlc_shell_throw_speed", 26.f), 5.f);
    m_p.throw_power = f("nlc_shell_throw_power", 0.35f);
    m_p.fuel_shell = std::max(f("nlc_fuel_shell", 14.f), 1.f);
    m_p.fuel_body = std::max(f("nlc_fuel_body", 11.f), 1.f);
    m_p.alight_units = f("nlc_alight_units", 8.f);
    m_p.alight_shell = std::max(f("nlc_alight_shell", 8.f), 0.5f);
    m_p.alight_time = std::max(f("nlc_alight_body", 10.f), 0.5f);
    m_p.alight_least = std::clamp(f("nlc_alight_least", 0.4f), 0.f, 1.f);
    m_p.flame_time = std::max(f("nlc_shell_flame_time", 5.f), 0.1f);
    m_p.blast_rocket = f("nlc_shell_blast_rocket", 2.5f);
    m_p.blast_all = f("nlc_shell_blast_all", 2.f);
    m_p.blast_half = f("nlc_shell_blast_half", 4.f);
    m_p.blast_k = f("nlc_shell_blast_k", 0.15f);
    m_p.shield_from = f("nlc_shield_from", 0.5f);
    m_p.shield_gone = f("nlc_shield_gone", 0.6f);
    m_p.shield_time = f2("nlc_shield_time", 4.f, 6.f);
    m_p.shield_pause = f("nlc_shield_pause", 15.f);
    m_p.shield_most = u32(std::max(f("nlc_shield_most", 2.f), 0.f));
    m_p.shield_left = std::clamp(f("nlc_shield_left", 0.3f), 0.f, 1.f);
    m_p.shield_gap = std::max(f("nlc_shield_gap", 0.6f), 0.2f);
    m_p.shield_form = std::max(f("nlc_shield_form", 0.25f), 0.05f);
    m_p.shield_home = std::clamp(f("nlc_shield_home", 0.4f), 0.f, 3.f);
    const Fvector2 open_ = f2("nlc_zap_open_angle", 53.f, 83.f);
    m_p.zap_angle.y = deg2rad(std::clamp(open_.y, 10.f, 170.f));
    m_p.zap_angle.x = std::clamp(deg2rad(open_.x), 0.f, m_p.zap_angle.y);
    m_p.zap_tight = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_zap_tight", true);
    m_p.zap_hole = deg2rad(std::clamp(f("nlc_zap_hole", 20.f), 0.f, 90.f));
    m_p.shield_turn = deg2rad(f("nlc_shield_turn", 150.f));
    m_p.shield_back = READ_IF_EXISTS(pSettings, r_fvector3, section, "nlc_shield_back", (Fvector{2.2f, 3.5f, 0.7f}));
    m_p.shield_things = u32(std::clamp(f("nlc_shield_things", 4.f), 0.f, 6.f));
    m_p.shield_reach = f("nlc_shield_things_reach", 6.f);
    m_p.shield_size = f2("nlc_shield_things_size", 0.15f, 0.6f);
    m_p.guard = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_guard", true);
    m_p.guard_late = std::clamp(f("nlc_guard_late", 0.35f), 0.f, 0.7f);
    m_p.guard_turn = deg2rad(f("nlc_guard_turn", 120.f));
    m_p.guard_near = f("nlc_guard_near", 0.9f);
    m_p.guard_far = f("nlc_guard_far", 40.f);
    m_p.guard_zap = f("nlc_guard_zap", 0.5f);
    m_p.guard_angle = tanf(deg2rad(std::clamp(f("nlc_guard_angle", 8.f), 0.f, 45.f)));
    m_p.guard_most = f("nlc_guard_near_most", 3.f);
    m_p.guard_calm = std::clamp(f("nlc_guard_calm", 0.3f), 0.f, 0.45f);
    m_p.guard_calm_from = f("nlc_guard_calm_from", 8.f);
    const Fvector many = READ_IF_EXISTS(pSettings, r_fvector3, section, "nlc_guard_stones", (Fvector{6.f, 4.f, 2.f}));
    m_p.guard_n[0] = u32(std::max(many.x, 0.f));
    m_p.guard_n[1] = u32(std::max(many.y, 0.f));
    m_p.guard_n[2] = u32(std::max(many.z, 0.f));
    m_p.guard_few = f2("nlc_guard_few", 20.f, 12.f);
    m_p.ground = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_shell_ground", true);
    m_p.rubble.life = f("nlc_shell_rubble", 25.f);
    m_p.rubble.reach = f("nlc_shell_rubble_reach", 6.f);
    const Fvector2 most = f2("nlc_shell_rubble_most", 60.f, 100.f);
    m_p.rubble.own = u32(std::max(most.x, 0.f));
    m_p.rubble.all = u32(std::max(most.y, 0.f));
    // armed after s, stays s, shock
    const auto mine = [&](nlc_polter::SMine& M, LPCSTR key, float a, float b, float c) {
        const Fvector v = READ_IF_EXISTS(pSettings, r_fvector3, section, key, (Fvector{a, b, c}));
        M.arm = std::max(v.x, 0.5f);
        M.stay = std::max(v.y, M.arm + 0.5f);
        M.power = v.z;
        const Fvector2 r = f2("nlc_mine_radius", 0.9f, 1.3f);
        M.near_ = r.x;
        M.reach = std::max(r.x, r.y);
        M.tell = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_mine_tell", true);
        M.shot = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_mine_shoot", true);
    };
    mine(m_p.mine, "nlc_mine", 0.9f, 8.f, 0.08f);
    mine(m_p.pair, "nlc_mine_back", 1.2f, 15.f, 0.12f);
    mine(m_p.camp, "nlc_camp_mine", 2.f, 6.f, 0.12f);
    m_p.camp.camp = m_p.camp.under = m_p.mine.under = true;
    m_p.camps = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_camp", true) && m_p.camp.power > 0.f;
    m_p.camp_radius = std::max(f("nlc_camp_radius", 2.f), 0.3f);
    m_p.camp_time = f("nlc_camp_time", 3.f);
    m_p.camp_again = f("nlc_camp_again", 1.5f);
    m_p.camp_burnt = f("nlc_camp_burnt", 20.f);
    m_p.camp_pause = std::max(f("nlc_camp_pause", 4.f), 0.5f);
    m_p.camp_dist = f("nlc_camp_dist", 25.f);
    m_p.clod = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_clod", true);
    m_p.clod_tell = std::max(f("nlc_clod_tell", 0.6f), 0.2f);
    m_p.pairs = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_mine_pairs", true);
    m_p.pair_gap = f("nlc_mine_back_gap", 2.5f);
    const Fvector2 mines = f2("nlc_mine_most", 4.f, 6.f);
    m_p.mine_own = u32(std::max(mines.x, 0.f));
    m_p.mine_all = u32(std::max(mines.y, 0.f));
    m_p.mine_dist = f("nlc_mine_dist", 12.f);
    m_p.mine_speed = f("nlc_mine_speed", 2.5f);
    m_p.mine_pause = f("nlc_mine_pause", 2.5f);
    m_p.last_health = f("nlc_last_health", 0.2f);
    m_p.last_warn = std::max(f("nlc_last_warn", 1.f), 0.2f);
    m_p.last_radius = std::max(f("nlc_last_radius", 3.f), 0.5f);
    m_p.last_power = f("nlc_last_power", 0.45f);
    m_p.last_dist = f("nlc_last_dist", 4.f);
    m_p.fire_holds = std::max(f("nlc_shell_fire_holds", 4.f), 0.f);
    m_p.open_hurt = std::clamp(f("nlc_fire_open_hurt", 0.25f), 0.f, 1.f);
    m_burnt.rate = std::max(f("nlc_fire_burn_rate", 0.08f), 0.f);
    m_slip.load(section);
}

void CPolterShell::reinit()
{
    m_stones.clear();
    m_full = m_lost = m_lost_fire = 0;
    m_thrown = m_shields = 0;
    m_shield_used = m_dead = m_last_done = false;
    m_loaded = -1;
    m_front.set(0.f, 0.f, 0.f);
    m_lean = m_open_until = m_jolt = m_burns_until = m_burn_debt = 0.f;
    m_core_hit_at = m_blast_at = m_boom_at = m_shown_at = m_hid_at = -100.f;
    m_burnt.left = m_burnt.at = m_fire_until = m_held = 0.f;
    m_fuel.clear();
    m_fuel_debt = m_fuel_hot = m_alight = m_alight_body = m_alight_owed = m_alight_next = m_smokes = 0.f;
    m_fuel_who = u16(-1);
    m_last_killer = u16(-1);
    m_grown_at = m_grow_after = m_regrow_at = m_home_at = 0.f;
    m_regrow = 0;
    m_guard.set(0.f, 0.f, 0.f);
    m_aimed_at = -100.f;
    m_things.clear();
    m_next_arcs = 0.f;
    m_stroke_at = -100.f;
    m_shield_since = m_shield_until = m_shield_next = 0.f;
    m_aim_until = m_last_since = 0.f;
    std::fill(std::begin(m_lim), std::end(m_lim), 1.f);
    std::fill(std::begin(m_lim_ray), std::end(m_lim_ray), 1.f);
    m_mine_next = m_pair_next = m_him_speed = 0.f;
    m_camp.set(0.f, 0.f, 0.f);
    m_camp_since = m_camp_burnt = m_camp_next = 0.f;
    m_unseen_at = -100.f;
    m_camp_now = false;
    m_clod = {};
    m_clod_not = 0.f;
    m_ahead.set(0.f, 0.f, 0.f);
    m_pair_done = m_pair_now = false;
    m_slip.reinit();
    m_spread = m_apart = 0.f;
    m_broken_at = -100.f;
}

void CPolterShell::on_spawn()
{
    if (!on() || !m_object->g_Alive())
        return;
    if (std::find(s_shells.begin(), s_shells.end(), this) == s_shells.end())
        s_shells.push_back(this);
    m_rnd = CRandom(u32(m_object->ID()) * 7919u + 13u);
    m_c = m_k = m_object->nlc_brain().core();
    m_him_was = Actor() ? Actor()->Position() : m_c;

    ground_kind();
    constexpr u32 n = 50; // as the model
    m_stones.assign(n, {});
    for (u32 i = 0; i < n; ++i)
    {
        // even over a ball, then a little off
        const float y = 1.f - float(2 * i + 1) / float(n), a = float(i) * 2.39996f, w = _sqrt(1.f - y * y);
        SStone& S = m_stones[i];
        S.dir.set(_cos(a) * w, y, _sin(a) * w).mad(nlc_arcs::some_dir(m_rnd), 0.16f).normalize();
        S.far_ = m_rnd.randF(0.44f, 0.66f);
        S.phase = m_rnd.randF(0.f, PI_MUL_2);
        S.half.set(0.15f, 0.08f, 0.15f); // until the model is there
        Fvector other;
        Fvector::generate_orthonormal_basis(S.dir, S.side, other); // once: from here on it is carried along
    }
    // which of them are there does not matter, evenly spread they shall be
    const u32 there = m_loaded < 0 ? n : std::min(u32(m_loaded), n);
    if (m_loaded < 0)
        m_full = n;
    for (u32 k = 0; k < there; ++k)
    {
        SStone& S = m_stones[(k * 37u) % n];
        S.state = SStone::eShell;
        S.hp = m_p.stone_hp;
        shell_pose(S, 0.f, S.p, S.q);
        S.scale = 1.f;
    }
}

void CPolterShell::on_destroy()
{
    m_snd_tell.stop();
    m_snd_last.stop();
    const auto it = std::find(s_shells.begin(), s_shells.end(), this);
    if (it != s_shells.end())
        s_shells.erase(it);
    if (s_grows == this)
        s_grows = nullptr;
    if (m_box || m_shield_since > 0.f)
        m_object->nlc_brain().done(CPolterBrain::eShield);
    xr_delete(m_box);
    things_drop();
    m_shield_since = 0.f;
    if (on())
        nlc_polter::mines_drop(m_object->ID(), "its poltergeist is gone");
    xr_delete(m_model);
    xr_delete(m_clod_model);
    m_clod.state = SStone::eGone;
    if (m_light)
        m_light->set_active(false);
    m_light = nullptr;
    m_arcs.clear();
    if (!m_stones.empty())
        CBulletManager::nlc_held_set(m_object->ID(), {});
    m_stones.clear();
}

// the stones fall and crumble beside the body, then the model goes
void CPolterShell::on_die()
{
    m_snd_tell.stop();
    m_snd_last.stop();
    if (!on() || m_dead)
        return;
    const float now = Device.fTimeGlobal;
    if (m_shield_since > 0.f)
        shield_end(now, "it is dead");
    drop_all(now, "it is dead");
    if (m_clod.state == SStone::eAim)
        lose(m_clod, Fvector{0.f, 0.f, 0.f}, now);
    nlc_polter::mines_drop(m_object->ID(), "its poltergeist is dead");
    m_dead = true;
    m_last_since = 0.f;
    if (s_grows == this)
        s_grows = nullptr;
    m_grown_at = m_grow_after = 0.f;
}

void CPolterShell::save(NET_Packet& P) const
{
    P.w_u8(u8(on() && !m_stones.empty() ? std::max(alive(), m_regrow) : 255)); // 255: whole
    P.w_u8(u8(m_full));
    P.w_u8(u8(std::min(m_thrown, 255u)));
    P.w_u8(u8(std::min(m_shields, 255u)));
    P.w_u8(m_shield_used);
}

void CPolterShell::load(IReader& P)
{
    const u8 n = P.r_u8();
    m_full = P.r_u8();
    m_thrown = P.r_u8();
    m_shields = P.r_u8();
    m_shield_used = !!P.r_u8();
    m_loaded = n == 255 || !m_full ? -1 : int(n);
}

//////////////////////////////////////////////////////////////////////////
u32 CPolterShell::count(SStone::EState s) const
{
    return u32(std::count_if(m_stones.begin(), m_stones.end(), [s](const SStone& S) { return S.state == s; }));
}
u32 CPolterShell::alive() const { return count(SStone::eShell) + count(SStone::eShield) + count(SStone::eAim); }

// from where it is now to another way of moving
void CPolterShell::place(SStone& S, const Fvector& p, const Fquaternion& q, float now, float len)
{
    S.from_p = p;
    S.from_q = q;
    S.from_t = now;
    S.from_len = len;
    S.fresh = true;
}

// It falls and becomes rubble. Its way is short and checked once, so it never goes through a wall
void CPolterShell::lose(SStone& S, const Fvector& v, float now)
{
    if (S.state == SStone::eGone || S.state == SStone::eFalls)
        return;
    if (&S != &m_clod && (S.state == SStone::eShell || S.state == SStone::eShield || S.state == SStone::eAim))
        ++m_lost;
    S.state = SStone::eFalls;
    S.since = now;
    S.born = -1.f;
    S.v = v;
    S.from_len = 0.f;
    S.pull.set(0.f, 0.f, 0.f);
    S.pull_to.set(0.f, 0.f, 0.f);
    S.spin.mul(nlc_arcs::some_dir(m_rnd), m_rnd.randF(1.f, 5.f));
    Fvector d{v.x, 0.f, v.z};
    float at;
    if (const float s = d.magnitude(); s > 0.05f && ray(S.p, d.div(s), s * 0.9f + 0.2f, at))
    {
        const float k = std::max(at - 0.2f, 0.f) / (s * 0.9f);
        S.v.x *= k;
        S.v.z *= k;
    }
    Fvector end{S.p.x + S.v.x * 0.45f, S.p.y, S.p.z + S.v.z * 0.45f};
    const bool there = ray(end, Fvector{0.f, -1.f, 0.f}, 20.f, at);
    if (!there || S.scale < 0.05f) // nothing below it, or it has not come out of the ground yet
    {
        S.state = SStone::eGone;
        return;
    }
    S.floor = S.p.y - at + S.half.y * 0.8f;
    if (S.v.y > 0.f && ray(S.p, Fvector{0.f, 1.f, 0.f}, 1.f, at))
        S.v.y = std::min(S.v.y, std::max(at - 0.2f, 0.f) * 2.f);
}

void CPolterShell::lose_near(const Fvector& p, u32 n, float now, float push)
{
    for (; n; --n)
    {
        SStone* best = nullptr;
        float d = flt_max;
        for (SStone& S : m_stones)
            if (S.state == SStone::eShell)
                if (const float t = S.p.distance_to_sqr(p); t < d)
                {
                    d = t;
                    best = &S;
                }
        if (!best)
            return;
        Fvector v;
        v.sub(best->p, m_c).normalize_safe().mul(push * m_rnd.randF(0.6f, 1.2f));
        lose(*best, v, now);
    }
}

void CPolterShell::drop_all(float now, LPCSTR why)
{
    u32 n = 0;
    for (SStone& S : m_stones)
        if (S.state == SStone::eShell || S.state == SStone::eShield || S.state == SStone::eAim)
        {
            Fvector v;
            v.sub(S.p, m_c).normalize_safe().mul(m_rnd.randF(0.2f, 0.9f));
            lose(S, v, now);
            ++n;
        }
    if (n)
        POLTER_LOG(m_object, "%u stones fall: %s", n, why);
    m_aim_until = 0.f;
}

// the look of its stones, only while there is none
void CPolterShell::ground_kind()
{
    const bool soft = m_p.ground && nlc_polter::has_model(true) && nlc_polter::soft_ground(m_c);
    if (soft == m_soft)
        return;
    m_soft = soft;
    xr_delete(m_model);
}

// what lies about of its own comes back first, if the way is free; the rest breaks out of the ground right below it
void CPolterShell::grow(u32 n, float now, LPCSTR why)
{
    n = std::min(n, u32(m_stones.size()));
    u32 there = alive();
    if (there >= n)
    {
        m_grown_at = now + 0.05f;
        return;
    }
    if (count(SStone::eGone) == u32(m_stones.size()))
        ground_kind();
    s_grows = this;
    s_grows_until = now + m_p.grow + 0.5f;
    m_grown_at = now + m_p.grow;
    float at;
    const Fvector& c = m_c;
    const float floor = ray(c, Fvector{0.f, -1.f, 0.f}, 4.f, at) ? c.y - at : c.y - 1.5f;
    Fvector rnd_q;
    const u32 before = there;
    for (u32 i = 0; i < m_stones.size() && there < n; ++i)
    {
        const u32 k = (i * 37u + 11u) % u32(m_stones.size());
        SStone& S = m_stones[k];
        if (S.state != SStone::eGone || !nlc_polter::rubble_take(m_object->ID(), m_soft, u16(k), m_c, m_p.rubble.reach, S.p, S.q, S.scale))
            continue;
        ++there;
        S.state = SStone::eShell;
        S.hp = m_p.stone_hp;
        S.hot = 0.f;
        S.pull.set(0.f, 0.f, 0.f);
        S.pull_to.set(0.f, 0.f, 0.f);
        S.born = -1.f;
        place(S, S.p, S.q, now + m_rnd.randF(0.f, 0.45f) * m_p.grow, 0.55f * m_p.grow);
    }
    POLTER_LOG(m_object, "stones grow, %u to %u, %u of them from its rubble, %s: %s", before, n, there - before, m_soft ? "clods" : "concrete", why);
    for (u32 i = 0; i < m_stones.size() && there < n; ++i)
    {
        SStone& S = m_stones[(i * 37u + 11u) % m_stones.size()];
        if (S.state != SStone::eGone)
            continue;
        ++there;
        S.state = SStone::eShell;
        S.hp = m_p.stone_hp;
        S.hot = 0.f;
        S.pull.set(0.f, 0.f, 0.f);
        S.pull_to.set(0.f, 0.f, 0.f);
        S.born = now + m_rnd.randF(0.f, 0.45f) * m_p.grow;
        S.born_len = 0.5f * m_p.grow;
        const float a = m_rnd.randF(0.f, PI_MUL_2), r = m_rnd.randF(0.05f, 0.45f);
        Fvector p{c.x + _cos(a) * r, floor - 0.1f, c.z + _sin(a) * r};
        rnd_q = nlc_arcs::some_dir(m_rnd);
        Fquaternion q;
        q.rotation(rnd_q, m_rnd.randF(0.f, PI));
        place(S, p, q, S.born, 0.55f * m_p.grow);
        S.p = p;
        S.q = q;
        S.scale = 0.f;
    }
    if (there < n) // the rest still lies about
        POLTER_LOG(m_object, "%u stones are missing", n - there);
}

void CPolterShell::restore(LPCSTR why)
{
    const float now = Device.fTimeGlobal;
    for (SStone& S : m_stones)
        if (S.state == SStone::eFalls || S.state == SStone::eFlies)
            S.state = SStone::eGone;
    m_full = u32(m_stones.size());
    m_thrown = m_shields = m_lost = m_lost_fire = 0;
    m_shield_used = false;
    m_grow_after = 0.f;
    grow(m_full, now, why);
}

bool CPolterShell::rebuild(float now)
{
    if (!on() || m_dead || m_stones.empty())
        return true;
    if (m_grown_at > 0.f)
    {
        if (now < m_grown_at)
            return false;
        m_grown_at = 0.f;
        if (s_grows == this)
            s_grows = nullptr;
        return true;
    }
    if (alight()) // no stones while it burns
        return false;
    if (alive() >= u32(float(m_stones.size()) * m_p.back * 0.7f))
        return true;
    if (now < m_grow_after || (s_grows && s_grows != this && now < s_grows_until))
        return false;
    const u32 whole = std::max(u32(float(m_stones.size()) * m_p.back), 1u);
    if (count(SStone::eGone) + alive() < whole)
        return false; // the last ones still fall
    m_full = whole;
    m_thrown = m_lost = m_lost_fire = 0;
    m_shield_used = false;
    grow(m_full, now, "its time in the open is over, fire or a blast stops it");
    return false;
}

void CPolterShell::to_rebuild(float now)
{
    if (!on() || m_dead || growing())
        return;
    for (SStone& S : m_stones) // what is left of the shell and what lies about
        S.state = SStone::eGone;
    m_grow_after = m_last_since = 0.f;
}

//////////////////////////////////////////////////////////////////////////
// Hits
//////////////////////////////////////////////////////////////////////////
void CPolterShell::sound(nlc_snd::SSet& S, const Fvector& p, float vol, float pitch, float far_) { S.play(m_object, p, vol, pitch, Fvector2{far_ * 0.1f, far_}); }
void CPolterShell::jerked() { sound(m_snd_juke, m_k, 0.8f, 1.f); }
void CPolterShell::throw_sound()
{
    m_snd_tell.stop();
    sound(m_snd_throw, m_c, 1.f, 1.f, 50.f);
}

// what a bullet does to concrete or earth
void CPolterShell::stone_fx(const Fvector& p, const Fvector& dir, bool metal) const
{
    static const u16 bullet = GMLib.GetMaterialIdx(WEAPON_MATERIAL_NAME), stone = GMLib.GetMaterialIdx("materials\\concrete"), earth = GMLib.GetMaterialIdx("materials\\earth"), iron = GMLib.GetMaterialIdx("materials\\metal");
    SGameMtlPair* pair = GMLib.GetMaterialPair(bullet, metal ? iron : m_soft ? earth : stone);
    if (!pair)
        return;
    if (!pair->CollideSounds.empty())
    {
        ref_sound S;
        S.clone(pair->CollideSounds[::Random.randI(0, int(pair->CollideSounds.size()))], st_Effect, SOUND_TYPE_WEAPON_BULLET_HIT);
        Fvector at = p;
        S.play_no_feedback(m_object, 0, 0.f, &at);
    }
    if (!pair->CollideParticles.empty())
    {
        Fmatrix M;
        M.identity();
        M.k.invert(dir).normalize_safe();
        Fvector::generate_orthonormal_basis(M.k, M.j, M.i);
        M.c = p;
        CParticlesObject* ps = CParticlesObject::Create(*pair->CollideParticles[::Random.randI(0, int(pair->CollideParticles.size()))], TRUE);
        ps->UpdateParent(M, {});
        GamePersistent().ps_needtoplay.push_back(ps);
    }
}

void CPolterShell::dust(const Fvector& p, float size, float k) const
{
    if (k <= 0.01f)
        return;
    const Fcolor c = nlc_polter::dust_color(m_soft);
    nlc_fx().sprites.push_back({p, size, size, p.x * 7.f + p.z * 3.f, color_rgba_f(c.r, c.g, c.b, std::min(k, 1.f) * 0.35f), SNlcFxSprite::smoke, 0, false});
}

// the nearest ones go to where it was hit
void CPolterShell::slide(const Fvector& at, float now)
{
    if (!m_p.slide)
        return;
    Fvector d;
    d.sub(at, m_c).normalize_safe();
    for (SStone& S : m_stones)
    {
        if (S.state != SStone::eShell)
            continue;
        Fvector u;
        u.sub(S.p, m_c).normalize_safe();
        const float near_ = u.dotproduct(d);
        if (near_ < 0.35f)
            continue;
        S.pull_to.sub(d, u).mul(0.75f * step(0.35f, 0.7f, near_));
        S.pull_until = now + 1.5f;
    }
}

void CPolterShell::bullet(u16 part, u16 shooter, u16 weapon, const Fvector& point, const Fvector& dir, float power, ALife::EHitType type)
{
    if (!on() || m_dead)
        return;
    const float now = Device.fTimeGlobal;
    if (const CGameObject* W = smart_cast<CGameObject*>(Level().Objects.net_Find(weapon)); W && smart_cast<const CExplosive*>(W))
        return; // splinters: the blast has its own rule
    CActor* A = Actor();
    if (A && shooter == A->ID() && m_object->is_hidden())
        m_object->nlc_felt();
    if (type == ALife::eHitTypeBurn)
    {
        m_burns_until = now + 0.35f; // stones(): they glow and drop
        if (m_held < m_p.fire_holds) // as bare_hit()
            interrupt("fire", now);
        return;
    }
    if (type != ALife::eHitTypeFireWound) // a knife
    {
        lose_near(point, 1, now, 1.f);
        return;
    }
    if (part == core_part)
    {
        core_hit(point, shooter, power, now);
        return;
    }
    if (part >= thing_part && part < thing_part + m_things.size())
    {
        stone_fx(point, dir, true);
        return;
    }
    if (part == gap_part) // the nearest one jerks into the way
    {
        SStone* best = nullptr;
        for (SStone& S : m_stones)
            if (S.state == SStone::eShield && (!best || S.p.distance_to_sqr(point) < best->p.distance_to_sqr(point)))
                best = &S;
        if (!best)
            return;
        best->pull_to.sub(point, best->p).add(best->pull);
        if (const float far_ = best->pull_to.magnitude(); far_ > 0.6f)
            best->pull_to.mul(0.6f / far_);
        best->pull.lerp(Fvector(best->pull), best->pull_to, 0.6f);
        best->pull_until = now + 0.18f;
        part = u16(best - &m_stones.front());
    }
    if (part >= m_stones.size())
        return;
    SStone& S = m_stones[part];
    if (S.state != SStone::eShell && S.state != SStone::eShield && S.state != SStone::eAim)
        return;
    stone_fx(point, dir);
    S.hp -= power;
    if (S.hp > 0.f)
    {
        if (S.state == SStone::eShell)
            slide(point, now);
        return;
    }
    Fvector v;
    v.mul(dir, 1.1f).mad(nlc_arcs::some_dir(m_rnd), 0.6f);
    if (S.state == SStone::eShell)
        slide(point, now);
    else if (S.state == SStone::eAim)
        m_aim_until = 0.f;
    lose(S, v, now);
}

void CPolterShell::core_hit(const Fvector& p, u16 shooter, float power, float now)
{
    if (!m_object->is_hidden() || !m_object->g_Alive())
        return;
    // it does not die inside of its shell: at the end that breaks
    constexpr float floor = 0.05f;
    const float had = m_object->GetfHealth() + m_object->conditions().nlc_pending_health(); // all the pellets of one shot come before it counts them
    const float hurt = std::min(power * m_p.core_immunity * m_object->conditions().nlc_health_hit_part(ALife::eHitTypeFireWound) * m_p.core_k,
        std::max(had - floor, 0.f));
    if (hurt > 0.f)
        m_object->conditions().ChangeHealth(-hurt);
    if (had - hurt <= floor + 0.001f && !m_object->nlc_brain().bare())
    {
        if (m_shield_since > 0.f)
            shield_end(now, "its core gives in");
        drop_all(now, "its core gives in");
        m_grown_at = 0.f;
        m_object->nlc_brain().exposed("its core gives in", m_p.bare_time, true);
        return;
    }
    if (CPolterStrike* Z = m_object->nlc_strike(); Z && Actor() && shooter == Actor()->ID()) // his hits only
        Z->core_hit(now);
    if (Actor() && shooter == Actor()->ID())
        m_slip.core_hit(now);
    if (now - m_core_hit_at < 0.4f)
        return;
    m_core_hit_at = now;
    m_jolt = 1.f;
    if (m_p.core_still > 0.f)
        m_object->nlc_brain().still(m_p.core_still);
    const u32 n = u32(m_rnd.randI(int(m_p.core_loss.x), int(m_p.core_loss.y) + 1));
    lose_near(p, n, now, 1.4f);
    sound(m_snd_arc, m_c, 0.8f, m_rnd.randF(1.1f, 1.3f));
    POLTER_LOG(m_object, "core hit, health %.2f to %.2f, %u stones left of %u", had, had - hurt, alive(), m_full);
}

void CPolterShell::blast(const Fvector& pos, float radius, bool rocket)
{
    if (!on() || m_dead || m_stones.empty() || radius < 1.f)
        return;
    const float now = Device.fTimeGlobal;
    const float all = rocket ? m_p.blast_rocket : std::min(m_p.blast_all, radius * 0.35f), half = rocket ? all : std::max(std::min(m_p.blast_half, radius * 0.6f), all);
    if (pos.distance_to(m_c) > half + 1.2f && !(m_shield_since > 0.f && pos.distance_to(m_s) <= half + 1.2f))
        return;
    Fvector up = pos;
    up.y += 0.1f;
    // the shield takes what comes from his side
    const bool shield = m_shield_since > 0.f, spared = shield && Fvector().sub(pos, m_s).dotproduct(m_s_dir) > -0.1f;
    const bool open_c = !spared && free_static(up, m_c), open_s = shield && free_static(up, m_s);
    u32 n = 0;
    for (SStone& S : m_stones)
    {
        const bool in_shield = S.state == SStone::eShield;
        if ((S.state != SStone::eShell && S.state != SStone::eAim && !in_shield) || !(in_shield ? open_s : open_c))
            continue;
        const float d = S.p.distance_to(pos);
        if (d > half || (d > all && m_rnd.randF() < 0.5f))
            continue;
        if (S.state == SStone::eAim)
            m_aim_until = 0.f;
        Fvector v;
        v.sub(S.p, pos).normalize_safe().mul(m_rnd.randF(1.5f, 3.5f));
        v.y = std::min(v.y + 0.5f, 2.f);
        lose(S, v, now);
        ++n;
    }
    if (!n && !open_c)
        return;
    POLTER_LOG(m_object, "%s, %.1f m from the core: %u stones off, %u left", rocket ? "a launcher round" : "a blast", pos.distance_to(m_c), n, alive());
    if (!open_c)
        return;
    if (m_object->is_hidden())
        m_blast_at = now; // its wave comes a moment later and shall not meet a body that this very blast has laid open
    else
        interrupt("a blast", now);
}

void CPolterShell::interrupt(LPCSTR why, float now)
{
    if (m_grown_at <= 0.f || !m_object->nlc_brain().bare())
        return;
    m_grown_at = 0.f;
    m_grow_after = now + m_p.interrupted;
    if (s_grows == this)
        s_grows = nullptr;
    drop_all(now, why);
    POLTER_LOG(m_object, "%s stops it from growing its stones, again in %.1f s", why, m_p.interrupted);
}

// Two ways: a steady stream takes the stones one by one and then the body, or so many units within 2 s set it alight and the rest goes by itself
void CPolterShell::fuel(float units, float strength, u16 who)
{
    if (m_dead)
        return;
    const float now = Device.fTimeGlobal;
    m_fuel_who = who;
    if (m_object->is_hidden())
    {
        m_burns_until = now + 0.35f;
        m_fuel_hot = now + 0.35f;
        m_fuel_debt = std::min(m_fuel_debt + units * strength * float(std::max(m_full, 1u)) * (1.f - m_p.bare_from) / m_p.fuel_shell, 0.5f * float(m_stones.size()));
    }
    else
    {
        m_fire_until = now + 0.25f;
        interrupt("fire", now);
        m_object->conditions().ChangeHealth(-units * strength / m_p.fuel_body);
    }
    if (m_p.alight_units <= 0.f)
        return;
    if (alight())
    {
        if (!m_object->is_hidden())
            m_alight_body = std::min(m_alight_body + units / m_p.alight_units * m_p.alight_time, m_p.alight_time);
        return;
    }
    // as low as the burn takes it: it does not catch fire again, the stream and bullets do the rest
    if (!m_object->is_hidden() && m_object->GetfHealth() + m_object->conditions().nlc_pending_health() <= m_p.alight_least + 0.01f)
        return;
    m_fuel.push_back({now, units});
    m_fuel.erase(std::remove_if(m_fuel.begin(), m_fuel.end(), [now](const SFuel& F) { return now - F.at > 2.f || F.at > now; }), m_fuel.end());
    float sum = 0.f;
    for (const SFuel& F : m_fuel)
        sum += F.units;
    if (sum < m_p.alight_units - 0.01f)
        return;
    m_fuel.clear();
    m_alight = std::max(now, 0.01f);
    m_alight_body = m_p.alight_time;
    m_alight_owed = 0.f;
    m_alight_next = now;
    POLTER_LOG(m_object, "it is alight");
}

void CPolterShell::alight_out(LPCSTR why)
{
    if (alight())
        POLTER_LOG(m_object, "it burns no longer: %s, health %.2f", why, m_object->GetfHealth());
    m_alight = m_alight_owed = 0.f;
}

void CPolterShell::alight_frame(float now, float dt)
{
    if (now < m_smokes && now > m_smokes - 5.f && !m_dead && !m_object->is_hidden())
        nlc_aflame::smoke(m_object, 0.3f);
    if (!alight() || dt <= 0.f)
        return;
    if (m_dead || m_last_since > 0.f || now < m_alight)
    {
        alight_out("it dies");
        return;
    }
    if (m_object->is_hidden())
    {
        if (now - m_alight > 3.f * m_p.alight_shell) // its stones do not come off
        {
            alight_out("too long");
            return;
        }
        m_burns_until = now + 0.35f;
        m_fuel_debt += dt * float(std::max(m_full, 1u)) * (1.f - m_p.bare_from) / m_p.alight_shell;
        return;
    }
    nlc_aflame::show(m_object, 0.9f);
    interrupt("fire", now); // no stones while it burns
    m_alight_body -= dt;
    m_alight_owed += dt * (1.f - m_p.alight_least) / m_p.alight_time;
    if (now >= m_alight_next)
    {
        m_alight_next = now + 0.2f;
        const float has = m_object->GetfHealth() + m_object->conditions().nlc_pending_health(), takes = std::min(m_alight_owed, has - m_p.alight_least);
        m_alight_owed = 0.f;
        if (takes > 0.f)
        {
            if (CObject* W = m_fuel_who == u16(-1) ? nullptr : Level().Objects.net_Find(m_fuel_who))
                m_object->conditions().nlc_blame(W);
            m_object->conditions().ChangeHealth(-takes);
        }
        if (has - std::max(takes, 0.f) <= m_p.alight_least + 0.005f) // flames always mean that it loses health
        {
            m_smokes = now + 4.f;
            alight_out("as low as the burn takes it");
            return;
        }
    }
    if (m_alight_body <= 0.f)
        alight_out("it has burnt out");
}

bool CPolterShell::bare_hit(SHit& H)
{
    if (!on() || m_dead)
        return false;
    const float now = Device.fTimeGlobal;
    if (H.hit_type == ALife::eHitTypeBurn)
    {
        m_fire_until = now + 0.25f; // frame(): as long as it burns its time in the open does not run
        if (m_held < m_p.fire_holds)
            interrupt("fire", now);
        return m_burnt.takes(m_object, H, now);
    }
    if (H.hit_type == ALife::eHitTypeExplosion && now - m_blast_at < 0.6f) // the blast that has laid it open
    {
        const float k = m_object->conditions().GetHitImmunity(H.hit_type), part = m_object->conditions().nlc_health_hit_part(H.hit_type);
        if (k * part > EPS)
            H.power = std::min(H.power * m_p.blast_k * m_p.blast_immunity / k, std::max(m_object->GetfHealth() + m_object->conditions().nlc_pending_health() - 0.05f, 0.f) / (k * part));
    }
    return false;
}

void CPolterShell::on_show()
{
    if (!on() || m_dead)
        return;
    const float now = Device.fTimeGlobal;
    m_shown_at = now;
    m_held = 0.f;
    if (m_shield_since > 0.f)
        shield_end(now, "it is in the open");
    drop_all(now, "it is in the open");
    m_lost = m_lost_fire = 0;
    nlc_polter::flash(m_c, 1.1f, 0.35f, Fcolor{0.85f, 0.93f, 1.f, 1.f});
    nlc_polter::ring(m_c, 0.6f, 8.f, 0.3f);
    nlc_polter::sparks(m_c, 26, 3.5f, 0.5f, m_object->nlc_elec().c, 0.5f);
    sound(m_snd_open, m_c, 1.f, 1.f, 70.f);
}

void CPolterShell::on_hide()
{
    if (!on() || m_dead)
        return;
    m_hid_at = Device.fTimeGlobal;
    nlc_polter::flash(m_c, 0.7f, 0.12f, Fcolor{0.8f, 0.9f, 1.f, 1.f});
    sound(m_snd_arc, m_c, 0.8f, 1.4f);
}

bool CPolterShell::takes(SHit& H)
{
    if (!on() || m_dead || !m_object->is_hidden())
        return false;
    const float now = Device.fTimeGlobal;
    switch (H.hit_type)
    {
    case ALife::eHitTypeBurn: m_burns_until = now + 0.35f; return true; // stones(): they glow and drop
    case ALife::eHitTypeFireWound: return true; // bullets have their own way
    case ALife::eHitTypeWound:
    case ALife::eHitTypeWound_2:
    {
        const CObject* who = H.who;
        lose_near(who ? who->Position() : m_c, 1, now, 1.f); // a knife
        return true;
    }
    case ALife::eHitTypeExplosion:
    {
        H.power *= m_p.blast_k;
        const float k = m_object->conditions().GetHitImmunity(H.hit_type) * m_object->conditions().nlc_health_hit_part(H.hit_type);
        if (k > EPS)
            H.power = std::min(H.power, std::max(m_object->GetfHealth() + m_object->conditions().nlc_pending_health() - 0.05f, 0.f) / k);
        return H.power < 0.0001f;
    }
    default: return false;
    }
}

bool CPolterShell::in_way(const Fvector& from, const Fvector& to, Fvector& at) const
{
    if (!on() || m_dead || m_stones.empty())
        return false;
    Fvector d;
    d.sub(to, from);
    const float len = d.magnitude();
    if (len < EPS_L || len > 15.f)
        return false;
    d.div(len);
    float best = len;
    bool found = false;
    const auto ball = [&](const Fvector& c, float r) {
        Fvector m;
        m.sub(c, from);
        const float b = m.dotproduct(d), h = m.square_magnitude() - b * b;
        if (h > r * r)
            return;
        const float t = b - _sqrt(r * r - h);
        if (t < best && b > 0.f)
        {
            best = std::max(t, 0.f);
            found = true;
        }
    };
    for (const SStone& S : m_stones)
        if (S.state == SStone::eShell || S.state == SStone::eShield || S.state == SStone::eAim)
            ball(S.p, std::max(S.half.x, S.half.z) * S.scale + 0.06f);
    if (m_object->is_hidden())
        ball(m_k, m_p.core_radius);
    if (!found)
        return false;
    at.mad(from, d, best);
    return free_static(from, at); // not through a wall
}

// every stone and the core, for the bullets of the next update
void CPolterShell::arm()
{
    static xr_vector<CBulletManager::SNlcHeld> list;
    list.clear();
    const u32 now = Device.dwTimeGlobal;
    const u16 id = m_object->ID();
    if (!m_dead && m_object->g_Alive())
    {
        for (u16 i = 0; i < u16(m_stones.size()); ++i)
        {
            const SStone& S = m_stones[i];
            if ((S.state != SStone::eShell && S.state != SStone::eShield && S.state != SStone::eAim) || S.scale < 0.6f)
                continue;
            Fmatrix M;
            to_m(S.q, M);
            const float r = std::max(S.half.x, S.half.z) * S.scale * 0.95f;
            list.push_back({id, id, S.p, r, std::clamp(S.half.y * S.scale / std::max(r, 0.01f), 0.25f, 1.f), now, i, M.j});
        }
        if (m_shield_since > 0.f && Device.fTimeGlobal - m_shield_since > m_p.shield_form && count(SStone::eShield))
        {
            // closed: flat discs a little behind the stones fill its outline
            constexpr float discs[][3] = {{-0.25f, 0.5f, 0.38f}, {0.25f, 0.5f, 0.38f}, {-0.2f, 0.08f, 0.42f}, {0.2f, 0.08f, 0.42f}, {0.f, -0.35f, 0.34f}, {0.f, -0.7f, 0.2f}};
            const Fvector right{m_s_dir.z, 0.f, -m_s_dir.x};
            for (const auto& D : discs)
            {
                const float k = std::min((D[0] < 0.f ? m_s_wide.x : D[0] > 0.f ? m_s_wide.y : std::min(m_s_wide.x, m_s_wide.y)) / shield_w, 1.f);
                Fvector c;
                c.mad(m_s, right, D[0] * k).mad(m_s_dir, -0.1f);
                c.y += D[1];
                list.push_back({id, id, c, D[2] * std::max(k, 0.5f), 0.1f, now, gap_part, m_s_dir});
            }
            for (u16 i = 0; i < u16(m_things.size()); ++i)
                if (m_things[i].r > 0.f)
                    list.push_back({id, id, m_things[i].p, m_things[i].r, 1.f, now, u16(thing_part + i), {0.f, 1.f, 0.f}});
        }
        if (m_object->is_hidden())
            list.push_back({id, id, m_k, m_p.core_radius, 1.f, now, core_part, {0.f, 1.f, 0.f}});
    }
    CBulletManager::nlc_held_set(id, list);
}

//////////////////////////////////////////////////////////////////////////
// Motion
//////////////////////////////////////////////////////////////////////////
// how far a wall is, two rays a frame
void CPolterShell::walls(float dt)
{
    for (u32 n = 0; n < 2; ++n)
    {
        const u32 i = m_next_ray++ % 10;
        Fvector d{0.f, i == 8 ? 1.f : -1.f, 0.f};
        if (i < 8)
            d.set(_cos(PI_DIV_4 * float(i)), 0.f, _sin(PI_DIV_4 * float(i)));
        float at;
        m_lim_ray[i] = ray(m_c, d, 1.f, at) ? at : 1.f;
    }
    for (u32 i = 0; i < 10; ++i)
        m_lim[i] = towards(m_lim[i], m_lim_ray[i], m_lim_ray[i] < m_lim[i] ? 18.f : 4.f, dt);
}

Fvector CPolterShell::turned(const Fvector& v) const
{
    const float c = _cos(m_turn), s = _sin(m_turn);
    return Fvector().set(v.x * c + v.z * s, v.y, -v.x * s + v.z * c);
}

// The nearest stones stand where he aims, also without a shot. They follow late and not too fast: a quick change of aim finds the open spot
void CPolterShell::guard(float now, float dt)
{
    const CPolterBrain& B = m_object->nlc_brain();
    u32 n = 0;
    Fvector eye, dir;
    const CPolterStrike* Z = m_object->nlc_strike();
    const bool wide = (now < m_open_until && m_open_to <= m_p.open) || (Z && Z->opens()); // the gap through which it throws stays
    if (m_p.guard && !m_slip.guard_waits() && !m_dead && B.fighting() && B.line() && m_object->is_hidden() && m_shield_since <= 0.f && !wide && nlc_polter::he_has_a_gun() &&
        nlc_polter::his_aim(m_p.guard_late, eye, dir, m_c.distance_to(Device.vCameraPosition) > m_p.guard_calm_from ? m_p.guard_calm : 0.f))
    {
        // where the line of his aim meets the ball of stones; beside it: the nearest point of it
        Fvector to = Fvector().sub(m_c, eye), miss, want;
        const float along = to.dotproduct(dir);
        miss.mul(dir, along).sub(to); // from the core to his line
        const float d2 = miss.square_magnitude();
        // from afar an angle counts: nobody holds a sight within a hand's width of it there
        const float wide_ = std::max(m_p.guard_near, std::min(along * m_p.guard_angle, m_p.guard_most));
        if (along > 0.3f && along < m_p.guard_far && d2 < _sqr(wide_))
        {
            constexpr float ball = 0.55f;
            want.mad(miss, dir, -_sqrt(std::max(ball * ball - d2, 0.f))).normalize_safe();
            // well beside it: they wait on the side that faces him
            if (const float beside = step(ball, wide_, _sqrt(d2)) * step(m_p.guard_near, m_p.guard_near + 0.4f, wide_); beside > 0.f)
                want.lerp(Fvector(want), Fvector().invert(dir), beside).normalize_safe();
            if (now - m_aimed_at > 1.5f || m_guard.square_magnitude() < 0.5f)
                m_guard = m_front.square_magnitude() > 0.01f ? Fvector(m_front).normalize() : want;
            m_aimed_at = now;
            if (now >= m_open_until)
            {
                const float angle = acosf(std::clamp(m_guard.dotproduct(want), -1.f, 1.f));
                const float most = m_p.guard_turn * dt * (Z && Z->charging() ? m_p.guard_zap : 1.f);
                if (angle > 0.001f)
                    m_guard.lerp(Fvector(m_guard), want, std::min(most / angle, 1.f)).normalize_safe();
            }
        }
        if (now - m_aimed_at < 0.5f)
        {
            const float there = float(count(SStone::eShell));
            n = m_p.guard_n[there >= m_p.guard_few.x ? 0 : there >= m_p.guard_few.y ? 1 : 2];
        }
    }
    // who stands there: those that do, then the nearest. The shell turns on, so one hands over to the next
    u32 has = 0;
    for (SStone& S : m_stones)
        if (S.guards && (S.state != SStone::eShell || S.from_len > 0.f || S.guard_slot >= n || turned(S.dir).dotproduct(m_guard) < 0.35f))
            S.guards = false;
        else if (S.guards)
            ++has;
    for (; has < n; ++has)
    {
        SStone* best = nullptr;
        float near_ = 0.45f;
        for (SStone& S : m_stones)
            if (S.state == SStone::eShell && !S.guards && S.from_len <= 0.f)
                if (const float k = turned(S.dir).dotproduct(m_guard); k > near_)
                {
                    near_ = k;
                    best = &S;
                }
        if (!best)
            break;
        best->guards = true;
        for (best->guard_slot = 0; std::any_of(m_stones.begin(), m_stones.end(), [best](const SStone& S) { return &S != best && S.guards && S.guard_slot == best->guard_slot; });)
            ++best->guard_slot;
    }
    Fvector a, b;
    if (has) // the ring is carried along with his aim, it does not swirl
    {
        m_guard_a.mad(m_guard, -m_guard_a.dotproduct(m_guard));
        if (m_guard_a.square_magnitude() < 0.05f)
            Fvector::generate_orthonormal_basis(m_guard, m_guard_a, b);
        a = m_guard_a.normalize();
        b.crossproduct(m_guard, a);
    }
    for (SStone& S : m_stones)
    {
        S.guard = towards(S.guard, S.guards ? 1.f : 0.f, S.guards ? 11.f : 3.f, dt);
        if (S.guard < 0.01f && !S.guards)
            S.guard = 0.f;
        if (!S.guards)
            continue;
        // one in the middle, the others round it, a little behind
        Fvector to = m_guard;
        if (S.guard_slot)
        {
            const float w = PI_MUL_2 * float(S.guard_slot) / float(std::max(n - 1, 1u)) + now * 0.3f;
            to.mul(0.62f).mad(a, 0.19f * _cos(w)).mad(b, 0.19f * _sin(w));
        }
        else
            to.mul(0.56f);
        const float r = to.magnitude();
        to.div(r);
        if (S.guard < 0.05f)
        {
            S.guard_to = to;
            S.guard_r = r;
        }
        S.guard_to.lerp(Fvector(S.guard_to), to, 1.f - std::exp(-dt * 14.f)).normalize_safe();
        S.guard_r = towards(S.guard_r, r, 14.f, dt);
    }
}

// round the core, more of them towards him. The motion of the test shell, which the user has accepted: nothing in it may jump
void CPolterShell::shell_pose(const SStone& S, float t, Fvector& p, Fquaternion& q) const
{
    const Fvector u = turned(S.dir), side = turned(S.side);
    Fvector off, d;
    off.mul(m_front, m_lean * (1.f - step(0.f, 1.f, m_spread))).add(S.pull); // open: no lean, or a stone would jump where the opening ends
    if (const float m = off.magnitude(); m > 0.88f) // below 1, or u and d could be opposite
        off.mul(0.88f / m);
    if (S.guard > 0.f) // to its place before his aim
        if (const float w = u.dotproduct(S.guard_to); w > 0.25f)
            off.lerp(Fvector(off), Fvector().mul(S.guard_to, w).sub(u), S.guard * step(0.25f, 0.4f, w));
    if (m_spread > 0.f && m_p.zap_tight) // all of them crowd to his side, round a small hole
    {
        Fvector out;
        const float w = u.dotproduct(m_ahead), a0 = acosf(std::clamp(w, -1.f, 1.f));
        out.mad(u, m_ahead, -w);
        if (out.square_magnitude() < 1e-6f)
            out.crossproduct(m_ahead, side);
        out.normalize_safe();
        float a1 = m_p.zap_hole + _sqr(a0 / PI) * std::max(2.35f - m_p.zap_hole, 0.f);
        if (std::max(S.half.x, S.half.z) > 0.16f) // a big one would close it
            a1 = std::max(a1, m_p.zap_hole + 0.25f);
        out.mul(_sin(a1)).mad(m_ahead, _cos(a1)).sub(u);
        off.lerp(Fvector(off), out, step(0.f, 1.f, m_spread));
    }
    else if (m_spread > 0.f) // out of the way of its zap: those before him move aside, none turns round
        if (const float f = m_front.magnitude(); f > 0.05f)
        {
            Fvector ahead, out;
            ahead.div(m_front, f);
            const float w = u.dotproduct(ahead), a0 = acosf(std::clamp(w, -1.f, 1.f));
            const float to_ = m_p.zap_angle.x, from_ = m_p.zap_angle.y; // rad: nobody nearer to his way than that; who stands farther away stays
            if (a0 < from_)
            {
                out.mad(u, ahead, -w);
                if (out.square_magnitude() < 1e-6f)
                    out.crossproduct(ahead, side);
                out.normalize_safe();
                const float a1 = to_ + (from_ - to_) * a0 / from_;
                out.mul(_sin(a1)).mad(ahead, _cos(a1)).sub(u);
                off.lerp(Fvector(off), out, step(0.f, 1.f, m_spread));
            }
        }
    d.add(u, off).normalize_safe();
    const float r = S.far_ + (S.guard_r - S.far_) * S.guard + 0.07f * _sin(t * 1.3f + S.phase) + 0.05f * m_jolt + 0.25f * m_apart + (m_p.zap_tight ? 0.f : 0.08f) * step(0.f, 1.f, m_spread), a = S.phase + t * 0.25f;
    // the axes turn with the shell and then the shortest way from u to d, never built from world up: that snaps near the pole
    Fvector n, x;
    n.crossproduct(u, d);
    x.mul(side, u.dotproduct(d)).add(Fvector().crossproduct(n, side)).mad(n, n.dotproduct(side) / (1.f + u.dotproduct(d)));
    const Fvector i0 = x.normalize_safe(), k0 = Fvector().crossproduct(i0, d);
    Fvector i, k;
    i.mul(i0, _cos(a)).mad(k0, _sin(a));
    k.crossproduct(i, d); // the flat side out
    q = to_q(i, d, k);

    p.set(d.x * r, d.y * r * 1.08f, d.z * r);
    // walls, floor and ceiling press them in
    const float h = _sqrt(p.x * p.x + p.z * p.z);
    if (h > 0.01f)
    {
        const float w = (atan2f(p.z, p.x) + PI_MUL_2) / PI_DIV_4, f = w - std::floor(w);
        const u32 i0_ = u32(w) % 8u;
        const float free = std::max((m_lim[i0_] * (1.f - f) + m_lim[(i0_ + 1) % 8] * f) - 0.13f, 0.1f);
        if (h > free)
        {
            p.x *= free / h;
            p.z *= free / h;
        }
    }
    p.y = std::clamp(p.y, -std::max(m_lim[9] - 0.12f, 0.05f), std::max(m_lim[8] - 0.12f, 0.05f));
    p.add(m_c);
}

Fvector CPolterShell::slot_place(u8 slot) const
{
    const bool second = slot >= most_slots; // the rest of the stones, a row behind
    Fvector2 w = slots()[second ? slot - most_slots : slot];
    if (second)
        w = {w.x * 0.9f + 0.1f, w.y * 0.9f - 0.06f};
    const float k = std::min((w.x < 0.f ? m_s_wide.x : m_s_wide.y) / shield_w, 1.f);
    Fvector p;
    p.mad(m_s, Fvector{m_s_dir.z, 0.f, -m_s_dir.x}, w.x * k);
    p.y += w.y;
    return second ? p.mad(m_s_dir, -0.27f) : p;
}

void CPolterShell::shield_pose(const SStone& S, float t, Fvector& p, Fquaternion& q) const
{
    Fvector right;
    right.crossproduct(Fvector{0.f, 1.f, 0.f}, m_s_dir).normalize_safe();
    p = slot_place(S.slot);
    p.mad(right, 0.02f * _sin(t * 1.7f + S.phase));
    p.y += 0.02f * _sin(t * 1.3f + S.phase * 2.f);
    p.mad(m_s_dir, 0.05f * _sin(S.phase * 5.f)); // not all in one plane: they overlap
    p.add(S.pull); // into the way of a bullet
    const float a = S.phase;
    Fvector i, kk, up{0.f, 1.f, 0.f};
    i.mul(right, _cos(a)).mad(up, _sin(a));
    kk.crossproduct(i, m_s_dir).normalize_safe();
    q = to_q(i, m_s_dir, kk);
}

void CPolterShell::fly(SStone& S, float now, float dt)
{
    if (dt <= 0.f)
        return;
    const float age = now - S.since;
    Fquaternion turn, was = S.q;
    Fvector axis = S.spin;
    const float w = axis.magnitude();
    if (w > 0.01f)
    {
        axis.div(w);
        turn.rotation(axis, w * dt);
        S.q.mul(turn, was);
        S.q.normalize();
    }
    if (S.state == SStone::eFlies)
    {
        S.v.y -= 4.f * dt;
        Fvector to, d;
        to.mad(S.p, S.v, dt);
        d.sub(to, S.p);
        const float len = d.magnitude();
        if (len < EPS_L)
            return;
        d.div(len);
        collide::rq_result R;
        const bool hit = !!Level().ObjectSpace.RayPick(S.p, d, len + 0.08f, collide::rqtBoth, R, m_object);
        if (!hit && age < 3.f)
        {
            S.p = to;
            dust(S.p, 0.12f, 0.5f);
            return;
        }
        if (hit)
            S.p.mad(d, std::max(R.range - 0.12f, 0.f));
        if (CActor* A = Actor(); hit && A && R.O == A)
        {
            SHit H;
            H.GenHeader(GE_HIT, A->ID());
            H.whoID = H.weaponID = m_object->ID();
            H.dir = d;
            H.power = m_p.throw_power * S.half.magnitude() / 0.2f;
            H.boneID = 0; // a strike there goes to the torso
            H.p_in_bone_space.set(0.f, 0.f, 0.f);
            H.impulse = 60.f;
            H.hit_type = ALife::eHitTypeStrike;
            NET_Packet P;
            H.Write_Packet(P);
            CGameObject::u_EventSend(P);
            POLTER_LOG(m_object, "%s hits him, %.2f", &S == &m_clod ? "the piece of the ground" : "its stone", H.power);
        }
        else if (hit)
            stone_fx(S.p, d);
        Fvector v;
        v.mul(S.v, -0.06f);
        lose(S, v, now);
        return;
    }
    // it falls. Once it lies it is rubble
    S.v.y -= 9.8f * dt;
    S.p.mad(S.v, dt);
    if (S.p.y <= S.floor)
    {
        S.p.y = S.floor;
        S.state = SStone::eGone;
        dust(S.p, 0.3f, 1.f);
        if (&S == &m_clod)
            nlc_polter::rubble_add(m_object->ID(), m_clod_soft, m_clod_bone, S.p, S.q, S.scale, m_p.rubble);
        else
            nlc_polter::rubble_add(m_object->ID(), m_soft, u16(&S - m_stones.data()), S.p, S.q, S.scale, m_p.rubble);
    }
    else if (age > 4.f)
        S.state = SStone::eGone;
}

void CPolterShell::stones(float now, float dt)
{
    const float t = now;
    // fire: they glow, then they drop, all of them within nlc_shell_flame_time
    const bool burns = now < m_burns_until;
    if (burns)
    {
        const bool fuel = now < m_fuel_hot || alight();
        if (!fuel) // any other fire
            m_burn_debt += dt * float(m_stones.size()) / m_p.flame_time;
        for (; m_burn_debt >= 1.f; m_burn_debt -= 1.f)
        {
            SStone* hot = nullptr;
            for (SStone& S : m_stones)
                if ((S.state == SStone::eShell || S.state == SStone::eShield) && (!hot || S.hot > hot->hot))
                    hot = &S;
            if (hot && hot->hot > 0.6f)
            {
                lose(*hot, Fvector{0.f, 0.f, 0.f}, now);
                ++m_lost_fire;
            }
        }
        while (m_fuel_debt >= 1.f)
        {
            SStone* hot = nullptr;
            for (SStone& S : m_stones)
                if ((S.state == SStone::eShell || S.state == SStone::eShield) && (!hot || S.hot > hot->hot))
                    hot = &S;
            if (!hot || hot->hot < 0.3f) // it stays owed until one glows
                break;
            m_fuel_debt -= 1.f;
            lose(*hot, Fvector{0.f, 0.f, 0.f}, now);
            ++m_lost_fire;
        }
    }
    else
        m_fuel_debt = 0.f;
    float far_ = 1.f;
    for (SStone& S : m_stones)
    {
        if (S.state == SStone::eGone)
            continue;
        S.hot = std::clamp(S.hot + (burns && S.state != SStone::eFalls ? dt * (0.5f + 0.5f * _sin(S.phase)) + dt * (now < m_fuel_hot ? 2.2f : 0.4f) : -dt * 0.4f), 0.f, 1.f);
        if (alight() && S.hot > 0.5f && S.state == SStone::eShell && u32(&S - m_stones.data()) % 11u == 0u)
            nlc_flames::tongues(S.p, 0.34f, 0.85f * S.hot * S.scale, u32(m_object->ID()) * 97u + u32(&S - m_stones.data()), 0.2f, now);
        if (S.hot > 0.15f && S.scale > 0.3f)
        {
            const float g = S.hot * S.scale;
            nlc_fx().sprites.push_back({S.p, 0.34f, 0.34f, S.phase, color_rgba_f(g, 0.35f * g, 0.08f * g, 1.f), SNlcFxSprite::spark, 0, false});
        }
        if (S.state == SStone::eFalls || S.state == SStone::eFlies)
            fly(S, now, dt);
        else
        {
            if (now >= S.pull_until)
                S.pull_to.set(0.f, 0.f, 0.f);
            Fvector way;
            way.sub(S.pull_to, S.pull);
            S.pull.mad(way, 1.f - std::exp(-dt * (S.state == SStone::eShield ? (now < S.pull_until ? 45.f : 8.f) : now < S.pull_until ? 9.f : 2.5f)));
            Fvector p;
            Fquaternion q;
            if (S.state == SStone::eShield)
                shield_pose(S, t, p, q);
            else
            {
                shell_pose(S, m_clock, p, q);
                if (S.state == SStone::eAim) // out in front of it
                    p.mad(m_front, 0.45f);
            }
            if (S.from_len > 0.f)
            {
                const float k = std::clamp((now - S.from_t) / S.from_len, 0.f, 1.f), e = step(0.f, 1.f, k);
                if (k >= 1.f)
                    S.from_len = 0.f;
                p.lerp(Fvector(S.from_p), Fvector(p), e);
                // the way round is chosen once: where it goes turns on, and the shorter way may become the longer one
                const Fquaternion& like = std::exchange(S.fresh, false) ? S.from_q : S.to_q_;
                if (q.x * like.x + q.y * like.y + q.z * like.z + q.w * like.w < 0.f)
                    q.set(-q.w, -q.x, -q.y, -q.z);
                S.to_q_ = q;
                const float cos_ = std::clamp(S.from_q.x * q.x + S.from_q.y * q.y + S.from_q.z * q.z + S.from_q.w * q.w, -1.f, 1.f), w = acosf(cos_), s = _sin(w);
                const float ka = s > 0.01f ? _sin((1.f - e) * w) / s : 1.f - e, kb = s > 0.01f ? _sin(e * w) / s : e;
                q.set(S.from_q.w * ka + q.w * kb, S.from_q.x * ka + q.x * kb, S.from_q.y * ka + q.y * kb, S.from_q.z * ka + q.z * kb);
            }
            S.p = p;
            S.q = q;
            float size = S.state == SStone::eShield ? 1.2f : 1.f;
            if (S.born >= 0.f)
            {
                const float k = (now - S.born) / S.born_len;
                size *= step(0.f, 1.f, k);
                if (k > 0.f && k < 0.5f)
                    dust(S.p, 0.35f, 0.8f * _sin(PI_MUL_2 * k));
                if (k >= 1.f)
                    S.born = -1.f;
                S.scale = size;
            }
            else
                S.scale = towards(S.scale, size, 8.f, dt);
        }
        far_ = std::max(far_, S.p.distance_to(m_c) + 0.4f);
    }

    const bool near_ = m_c.distance_to(Device.vCameraPosition) < see;
    const bool any = std::any_of(m_stones.begin(), m_stones.end(), [](const SStone& S) { return S.state != SStone::eGone; });
    if (!near_ || !any)
    {
        if (m_model && (!near_ || m_dead))
            xr_delete(m_model);
        if (!m_model)
            return;
    }
    else if (!m_model)
    {
        m_model = xr_new<CShellModel>(m_c, m_soft);
        for (u16 i = 0; i < u16(std::min(m_stones.size(), m_model->at.size())); ++i)
            m_stones[i].half = m_model->half(i);
    }
    for (size_t i = 0; i < std::min(m_stones.size(), m_model->at.size()); ++i)
    {
        const SStone& S = m_stones[i];
        if (S.state == SStone::eGone || S.scale < 0.01f)
            m_model->hide(u16(i));
        else
            m_model->put(u16(i), Fvector().sub(S.p, m_c), S.q, S.scale);
    }
    m_model->nlc_no_shadow = nlc_polter::g_quality < 2 || m_c.distance_to(Device.vCameraPosition) > full_look;
    m_model->moved(m_c, far_);
}

void CPolterShell::frame(float now, float dt)
{
    boom(now);
    if (m_stones.empty())
        return;
    CPolterBrain& B = m_object->nlc_brain();
    if (!m_dead)
    {
        m_slip.frame(now, dt);
        const Fvector core = B.core(), stones_ = m_slip.on() ? Fvector().sub(core, m_slip.lag(now)) : core;
        if (stones_.distance_to(m_c) > 3.f)
            m_c = stones_;
        else
            m_c.lerp(Fvector(m_c), stones_, 1.f - std::exp(-dt * 22.f));
        if (core.distance_to(m_k) > 5.f)
            m_k = core;
        else
            m_k.lerp(Fvector(m_k), core, 1.f - std::exp(-dt * (m_slip.on() ? 60.f : 22.f)));
    }
    const float eye = m_c.distance_to(Device.vCameraPosition);
    if (eye < see && !m_dead)
        walls(dt);
    if (!m_dead && now < m_fire_until && dt > 0.f && m_last_since <= 0.f && m_held < m_p.fire_holds && B.bare() && !B.fading() && !B.bare_for_good())
    {
        if (m_held <= 0.f)
            POLTER_LOG(m_object, "fire holds it in the open, %.0f s at most", m_p.fire_holds);
        m_held += dt;
        B.hold(dt);
    }
    alight_frame(now, dt);

    // it turns faster in a fight, leans to him when it feels him, opens when it throws
    const float feels = B.busy() ? 1.f : std::clamp(B.senses(), 0.f, 1.f);
    m_rate = towards(m_rate, 0.3f + 0.58f * feels, 1.5f, dt);
    // a zap charges: they stand still and open towards him ( 11.17 b )
    const CPolterStrike* Z = m_object->nlc_strike();
    const bool opens = Z && Z->opens() && !m_dead && m_shield_since <= 0.f;
    m_spread = std::clamp(m_spread + (opens ? dt / (m_p.zap_tight ? 0.28f : 0.3f) : now - m_broken_at < 0.5f ? -dt / 0.2f : -dt / 0.4f), 0.f, 1.f);
    if (CActor* A = Actor()) // the hole is where he looks from, not where the stones lean to
    {
        Fvector to = B.him();
        to.y += B.knows() ? A->CameraHeight() : 1.5f;
        to.sub(m_c).normalize_safe();
        if (m_spread <= 0.f || m_ahead.square_magnitude() < 0.5f)
            m_ahead = to;
        else if (Fvector was = m_ahead; was.lerp(m_ahead, to, 1.f - std::exp(-dt * 9.f)).square_magnitude() > 0.01f)
            m_ahead = was.normalize();
        if (m_ahead.square_magnitude() < 0.5f)
            m_ahead.set(0.f, 0.f, 1.f);
    }
    m_apart = std::max(m_apart - dt * 1.8f, 0.f);
    const float moves = 1.f - step(0.f, 0.6f, m_spread);
    m_clock += dt * moves;
    m_turn += m_rate * dt * moves;
    if (m_turn > PI_MUL_2)
        m_turn -= PI_MUL_2;
    const float lean = now < m_open_until ? m_open_to : m_p.front * feels * (m_slip.guard_waits() ? 0.2f : 1.f);
    m_lean = towards(m_lean, lean, now < m_open_until ? 9.f : 4.f, dt);
    Fvector front;
    front.sub(B.him(), m_c);
    front.y = (front.y + 1.2f) * 0.3f;
    front.normalize_safe().sub(m_front);
    m_front.mad(front, 1.f - std::exp(-dt * 6.f));
    m_jolt = std::max(m_jolt - dt * 3.f, 0.f);

    if (CActor* A = Actor(); A && dt > 0.f)
    {
        const float d = A->Position().distance_to(m_him_was);
        m_him_was = A->Position();
        m_him_speed = towards(m_him_speed, d / dt > 20.f ? 0.f : d / dt, 5.f, dt);
    }

    if (m_shield_since > 0.f)
        shield_frame(now, dt);
    if (dt > 0.f)
        guard(now, dt);
    if (dt > 0.f || !m_model)
        stones(now, dt);
    clod_frame(now, dt);
    arm();
    if (m_dead)
    {
        if (m_light && m_light->get_active() && now - m_boom_at > 0.5f)
            m_light->set_active(false);
        if (count(SStone::eGone) == u32(m_stones.size()) && m_clod.state == SStone::eGone && now - m_boom_at > 0.6f) // all of them are rubble
        {
            xr_delete(m_model);
            m_stones.clear();
        }
        return;
    }
    last_frame(now);
    arcs(now);
}

//////////////////////////////////////////////////////////////////////////
// What is seen of the current
//////////////////////////////////////////////////////////////////////////
void CPolterShell::arcs(float now)
{
    const float eye = m_c.distance_to(Device.vCameraPosition);
    const CPolterBrain& B = m_object->nlc_brain();
    const bool bare = B.bare() || !m_object->is_hidden();
    const nlc_polter::SElecLook& L = m_object->nlc_elec();
    if (eye > 60.f)
    {
        m_arcs.clear();
        if (m_light && m_light->get_active())
            m_light->set_active(false);
        return;
    }
    const float feels = B.busy() ? 1.f : std::clamp(B.senses(), 0.f, 1.f);
    const CPolterStrike* zap = m_object->nlc_strike();
    const bool charges = zap && zap->opens() && zap->charging(); // then its core is drawn there
    if (now >= m_next_arcs || now < m_next_arcs - 1.f)
    {
        m_next_arcs = now + 0.04f;
        m_arcs.clear();
        const float width = std::max(0.035f, eye * 0.0065f);
        const u32 few = eye > full_look ? 2 : 1;
        if (bare)
        {
            // a body of lightning
            IKinematics* K = smart_cast<IKinematics*>(m_object->Visual());
            const u16 bones = K ? K->LL_BoneCount() : 0;
            const auto spot = [&](Fvector& p) {
                K->LL_GetTransform(u16(m_rnd.randI(int(bones)))).transform_tiny(p, Fvector{0.f, 0.f, 0.f});
                m_object->XFORM().transform_tiny(p);
                p.mad(nlc_arcs::some_dir(m_rnd), 0.09f);
            };
            // more of them right after it fell out of the light; when it hides they run together into its chest
            const float k = m_last_since > 0.f ? 1.f + 1.5f * std::clamp((now - m_last_since) / m_p.last_warn, 0.f, 1.f) : 1.f + 1.2f * std::exp(-std::max(now - m_shown_at, 0.f) * 1.2f);
            if (const float z = m_object->nlc_goes_now() ? m_object->nlc_gone() : 0.f; z > 0.f && K)
            {
                const u16 chest_ = K->LL_BoneID("bip01_spine1");
                const auto at = [&](u16 b, Fvector& p) {
                    K->LL_GetTransform(b).transform_tiny(p, Fvector{0.f, 0.f, 0.f});
                    m_object->XFORM().transform_tiny(p);
                };
                if (chest_ != BI_NONE)
                {
                    Fvector to;
                    at(chest_, to);
                    for (LPCSTR name : {"bip01_l_hand", "bip01_r_hand", "bip01_head", "bip01_pelvis", "bip01_l_forearm", "bip01_r_forearm"})
                        if (const u16 b = K->LL_BoneID(name); b != BI_NONE && m_rnd.randF() < 0.75f)
                        {
                            Fvector p;
                            at(b, p);
                            p.lerp(Fvector(p), to, 0.8f * z);
                            nlc_arcs::arc(m_arcs, m_rnd, blue, p, to, 0.35f, width * (1.f + 0.6f * z), std::min(0.6f + 0.6f * z, 1.f), 4, 1);
                        }
                }
            }
            else
            for (u32 i = 0; bones && i < u32(11.f * k) / few; ++i)
            {
                Fvector a, b;
                spot(a);
                spot(b);
                if (a.distance_to(b) < 1.3f)
                    nlc_arcs::arc(m_arcs, m_rnd, blue, a, b, 0.35f, width, m_rnd.randF(0.6f, 1.f), 4, 1);
            }
        }
        else
        {
            const bool quiet = zap && zap->opens();
            const u32 n = quiet ? 0 : (2 + u32(6.f * feels)) / few;
            if (const float b = now - m_broken_at; b >= 0.f && b < 0.5f) // its charge has broken off
                for (u32 i = 0; i < 1 + u32(m_rnd.randF(5.f) * (1.f - 2.f * b)); ++i)
                {
                    Fvector a, c;
                    a.mad(m_k, nlc_arcs::some_dir(m_rnd), 0.1f);
                    c.mad(m_k, nlc_arcs::some_dir(m_rnd), 0.6f * (1.f - b));
                    nlc_arcs::arc(m_arcs, m_rnd, blue, a, c, 0.3f, width, 1.f - 1.6f * b, 4, 1);
                }
            for (u32 i = 0; i < n; ++i)
            {
                Fvector a, b;
                a.mad(m_k, nlc_arcs::some_dir(m_rnd), 0.1f);
                const SStone& S = m_stones[size_t(m_rnd.randI(int(m_stones.size())))];
                if (S.state == SStone::eShell)
                    b = S.p;
                else
                {
                    Fvector d = nlc_arcs::some_dir(m_rnd);
                    b.mad(m_c, d.mad(m_front, 0.7f * feels).normalize_safe(), m_rnd.randF(0.25f, 0.8f)); // they lean to him
                }
                nlc_arcs::arc(m_arcs, m_rnd, blue, a, b, 0.4f, width, m_rnd.randF(0.45f, 0.75f) + 0.25f * feels, 4, 1);
            }
            if (L.white) // from stone to stone, and strokes into the ground, more of them right before a zap
            {
                for (u32 i = 0; i < 5 / few; ++i)
                {
                    const SStone& S = m_stones[size_t(m_rnd.randI(int(m_stones.size())))];
                    const SStone* to = nullptr;
                    float d = _sqr(0.7f);
                    for (const SStone& T : m_stones)
                        if (const float e = S.p.distance_to_sqr(T.p); &T != &S && T.state == SStone::eShell && e < d)
                        {
                            d = e;
                            to = &T;
                        }
                    if (S.state == SStone::eShell && to)
                        nlc_arcs::arc(m_arcs, m_rnd, blue, S.p, to->p, 0.22f, width * 0.6f, 0.55f, 3, 0);
                }
                float floor;
                Fvector q = m_c;
                if (m_rnd.randF() < 0.04f * L.strokes * (zap && zap->charge_k() > 0.7f ? 3.f : 1.f))
                {
                    q.x += m_rnd.randF(-0.9f, 0.9f);
                    q.z += m_rnd.randF(-0.9f, 0.9f);
                    if (ray(q, Fvector{0.f, -1.f, 0.f}, 4.f, floor) && floor > 0.3f)
                    {
                        q.y += 0.02f - floor;
                        nlc_arcs::arc(m_arcs, m_rnd, blue, Fvector{m_k.x, m_k.y - 0.2f, m_k.z}, q, 0.22f, width * 1.3f, 1.f, 5, 2);
                        nlc_polter::sparks(q, 8, 2.4f, 1.6f, L.c, 0.35f);
                        nlc_polter::flash(q, 0.4f, 0.1f, L.c);
                        m_stroke_at = now;
                        m_next_arcs = now + 0.08f; // seen a little longer
                    }
                }
            }
            if (m_shield_since > 0.f)
                for (u32 i = 0; i < 4 / few; ++i)
                {
                    const SStone &S = m_stones[size_t(m_rnd.randI(int(m_stones.size())))], &T = m_stones[size_t(m_rnd.randI(int(m_stones.size())))];
                    if (S.state == SStone::eShield && T.state == SStone::eShield && &S != &T)
                        nlc_arcs::arc(m_arcs, m_rnd, blue, S.p, T.p, 0.3f, width, 0.8f, 4, 0);
                }
            for (const SStone& S : m_stones)
                if (S.state == SStone::eAim)
                    for (u32 i = 0; i < 2; ++i)
                        nlc_arcs::arc(m_arcs, m_rnd, blue, m_k, S.p, 0.3f, width * 1.4f, 1.f, 4, 1);
            // out of its stones: back to where it was, after a hop to the stones that come after it
            if (const float b = m_slip.since(); b < (m_slip.hopped() ? 0.5f : 0.3f))
                for (u32 i = 0; i < (m_slip.hopped() ? 4u : 3u) / few; ++i)
                {
                    Fvector to;
                    if (m_slip.hopped())
                        to.mad(m_c, nlc_arcs::some_dir(m_rnd), 0.3f).y -= 0.4f * m_rnd.randF();
                    else
                        to.sub(m_slip.was(0.12f), m_slip.was(0.f)).add(m_k).mad(nlc_arcs::some_dir(m_rnd), 0.15f);
                    nlc_arcs::arc(m_arcs, m_rnd, blue, m_k, to, 0.2f, width * 1.3f, std::exp(-b * (m_slip.hopped() ? 3.f : 4.f)), 4, 1);
                }
        }
    }
    SNlcFx& fx = nlc_fx();
    nlc_polter::arcs_out(m_arcs, m_object->nlc_elec());
    const float goes = m_object->nlc_goes_now() ? m_object->nlc_gone() : 0.f;
    if (goes > 0.f) // the core shines through
    {
        const float s = 0.1f + 0.45f * goes;
        fx.sprites.push_back({m_c, s, s, now, color_rgba_f(0.8f * goes, 0.9f * goes, goes, 1.f), SNlcFxSprite::spark, 0, false});
    }
    if (!bare)
    {
        // the core, so that he sees what he has to hit
        const float beside = step(0.15f, 0.4f, m_k.distance_to(m_c)); // of its stones: a clear target
        const float k = (0.35f + 0.35f * feels) * (0.8f + 0.2f * _sin(now * 31.f)) + 0.5f * m_jolt + 0.3f * beside, s = 0.45f + 0.1f * _sin(now * 7.f) + 0.25f * m_jolt;
        if (!charges && beside > 0.f)
            fx.sprites.push_back({m_k, 0.2f, 0.2f, now, color_rgba_f(0.8f * beside, 0.9f * beside, beside, 1.f), SNlcFxSprite::spark, 0, false});
        if (!charges)
            fx.sprites.push_back({m_k, s, s, now, color_rgba_f(std::min(L.c.r * k, 1.f), std::min(L.c.g * k, 1.f), std::min(k, 1.f), 1.f), SNlcFxSprite::spark, 0, false});
        if (eye < full_look && alive() > 5) // grit between the stones
            for (u32 i = 0; i < 14; ++i)
            {
                const SStone& S = m_stones[(i * 7u) % m_stones.size()];
                const float a = m_turn * 2.f + S.phase, r = 0.4f + 0.3f * _abs(_sin(S.phase * 3.f));
                Fvector p{m_c.x + _cos(a) * r, m_c.y + 0.45f * _sin(S.phase * 2.f + now * 0.6f), m_c.z + _sin(a) * r};
                fx.sprites.push_back({p, 0.05f, 0.05f, S.phase, color_rgba_f(0.35f, 0.33f, 0.3f, 0.5f), SNlcFxSprite::smoke, 0, false});
            }
    }

    if (eye > 40.f || charges || (!nlc_polter::g_quality && m_last_since <= 0.f && nlc_polter::zap_lit()))
    {
        nlc_polter::light_off(m_light);
        return;
    }
    float k = (bare ? 1.3f : 0.45f + 0.6f * feels) * (0.75f + 0.25f * _sin(now * 35.7f) + 0.18f * _sin(now * 90.f + 1.f)) + m_jolt;
    if (m_last_since > 0.f)
        k += 4.f * _sqr(std::clamp((now - m_last_since) / m_p.last_warn, 0.f, 1.f));
    // m_c glides between body and core, so the light on the ground does too
    const float shown = std::exp(-std::max(now - m_shown_at, 0.f) * 9.f), hid = now - m_hid_at < 0.12f && now >= m_hid_at ? 1.f - (now - m_hid_at) / 0.12f : 0.f;
    k += 9.f * shown + 5.f * hid + 2.5f * goes * goes;
    if (const float b = m_slip.since(); !bare && b < 1.f)
        k += m_slip.hopped() ? 4.f * std::exp(-7.f * b) : 2.6f * std::exp(-9.f * b);
    if (const float b = now - m_broken_at; b >= 0.f && b < 1.f)
        k += 4.f * std::exp(-6.f * b);
    if (const float b = now - m_stroke_at; !bare && b >= 0.f && b < 0.5f)
        k += 2.5f * std::exp(-14.f * b);
    nlc_polter::set_light(m_light, bare ? m_c : m_k, std::max(m_last_since > 0.f ? 9.f : 6.f, 6.f + 5.f * shown), Fvector{L.light.r * k, L.light.g * k, L.light.b * k}, eye);
}

//////////////////////////////////////////////////////////////////////////
// Its own stones as missiles
//////////////////////////////////////////////////////////////////////////
void CPolterShell::open(float s, bool wide)
{
    m_open_until = Device.fTimeGlobal + s;
    m_open_to = wide ? m_p.open : m_p.open_small;
}

bool CPolterShell::can_throw() const
{
    return on() && !m_dead && m_p.own && m_shield_since <= 0.f && !growing() && !m_regrow && !returns() && m_thrown < u32(float(m_full) * m_p.throw_share) &&
        count(SStone::eShell) > u32(float(m_full) * m_p.bare_from) + 4;
}

bool CPolterShell::throw_tell(float now, float tell, const Fvector& at)
{
    Fvector d;
    d.sub(at, m_c).normalize_safe();
    SStone* best = nullptr;
    float most = -flt_max;
    for (SStone& S : m_stones)
        if (S.state == SStone::eShell && S.from_len <= 0.f)
        {
            Fvector u;
            u.sub(S.p, m_c).normalize_safe();
            if (const float w = u.dotproduct(d) + 4.f * S.half.magnitude(); w > most) // a big one from the front
            {
                most = w;
                best = &S;
            }
        }
    if (!best)
        return false;
    best->state = SStone::eAim;
    place(*best, best->p, best->q, now, std::max(tell * 0.8f, 0.1f));
    m_aim_until = now + tell + 0.5f;
    open(tell + 0.75f, true);
    nlc_snd::starts(m_snd_tell, m_object, m_c, 0.9f, 1.f, Fvector2{4.f, 40.f});
    return true;
}

Fvector CPolterShell::aims_from() const
{
    if (m_clod.state == SStone::eAim)
        return m_clod.p;
    for (const SStone& S : m_stones)
        if (S.state == SStone::eAim)
            return S.p;
    return m_c;
}

// Nothing lies about: it tears a piece out of the ground beside it and throws that, its own stones stay where they are
bool CPolterShell::clod_ready() const
{
    return on() && !m_dead && m_p.clod && (Device.fTimeGlobal >= m_clod_not || m_clod_not > Device.fTimeGlobal + 5.f) && m_clod.state == SStone::eGone && m_shield_since <= 0.f && nlc_polter::has_model(false) && m_c.distance_to(Device.vCameraPosition) < see;
}

bool CPolterShell::clod_starts(float now, const Fvector& at)
{
    if (!clod_ready())
        return false;
    Fvector d;
    d.sub(at, m_c);
    const float yaw = d.getH();
    for (u32 n = 0; n < 8; ++n)
    {
        Fvector dir, p;
        dir.setHP(yaw + m_rnd.randF(-1.3f, 1.3f), 0.f);
        p.mad(m_c, dir, m_rnd.randF(0.9f, 2.2f));
        float down;
        if (!free_static(m_c, p) || !ray(p, Fvector{0.f, -1.f, 0.f}, 4.f, down))
            continue;
        const float floor = p.y - down;
        p.y = std::min(p.y, floor + 1.35f);
        if (p.y < floor + 0.5f || !free_static(p, at))
            continue;
        m_clod_soft = m_p.ground && nlc_polter::has_model(true) && nlc_polter::soft_ground(Fvector{p.x, floor + 0.3f, p.z});
        xr_delete(m_clod_model);
        m_clod_model = xr_new<CShellModel>(Fvector{p.x, floor, p.z}, m_clod_soft);
        const u16 bones = u16(m_clod_model->at.size());
        m_clod = {};
        for (u32 i = 0; i < 6; ++i) // a big one
            if (const u16 b = u16(m_rnd.randI(int(bones))); m_clod_model->half(b).magnitude() > m_clod.half.magnitude())
            {
                m_clod_bone = b;
                m_clod.half = m_clod_model->half(b);
            }
        m_clod.state = SStone::eAim;
        m_clod.since = now;
        m_clod.p.set(p.x, floor - 0.15f, p.z);
        m_clod.phase = m_rnd.randF(PI_MUL_2);
        m_clod.spin.mul(nlc_arcs::some_dir(m_rnd), 2.5f);
        Fvector axis = nlc_arcs::some_dir(m_rnd);
        m_clod.q.rotation(axis, m_rnd.randF(PI));
        m_clod_at = p;
        m_clod_floor = floor;
        m_clod_len = m_p.clod_tell;
        m_aim_until = now + m_p.clod_tell + 0.5f;
        open(m_p.clod_tell + 0.2f, false);
        const Fcolor c = nlc_polter::dust_color(m_clod_soft);
        const Fvector low{p.x, floor + 0.05f, p.z};
        nlc_polter::grit(low, 40, 2.2f, 2.4f, {c.r * 1.5f, c.g * 1.5f, c.b * 1.5f, 1.f}, 0.8f, 0.022f);
        for (u32 i = 0; i < 5; ++i)
        {
            const float w = PI_MUL_2 * float(i) / 5.f + m_rnd.randF(0.5f);
            nlc_polter::puff(Fvector{low.x + 0.15f * _cos(w), low.y, low.z + 0.15f * _sin(w)}, Fvector{0.6f * _cos(w), 0.7f, 0.6f * _sin(w)}, 0.35f, 0.9f, 1.f, {c.r, c.g, c.b, 0.4f});
        }
        nlc_snd::starts(m_snd_tell, m_object, low, 1.f, 0.85f, Fvector2{4.f, 40.f});
        return true;
    }
    m_clod_not = now + 1.5f;
    return false;
}

void CPolterShell::clod_frame(float now, float dt)
{
    SStone& S = m_clod;
    if (S.state == SStone::eGone)
    {
        xr_delete(m_clod_model);
        return;
    }
    if (S.state == SStone::eAim)
    {
        if (m_shield_since > 0.f || !m_object->is_hidden())
            lose(S, Fvector{0.f, 0.f, 0.f}, now);
        else
        {
            const float age = now - S.since, k = step(0.f, 0.8f, age / m_clod_len);
            S.p.set(m_clod_at.x, m_clod_floor - 0.15f + (m_clod_at.y - m_clod_floor + 0.15f) * k + 0.03f * _sin(now * 7.f + S.phase), m_clod_at.z);
            S.scale = 1.15f * step(0.f, 0.3f, age / m_clod_len);
            Fquaternion turn, was = S.q;
            Fvector axis = S.spin;
            if (const float w = axis.magnitude(); w > 0.01f)
            {
                turn.rotation(axis.div(w), w * dt);
                S.q.mul(turn, was);
                S.q.normalize();
            }
            dust(S.p, 0.25f, 0.6f * (1.f - k));
            // the thread that holds it
            static xr_vector<SNlcFxRibbon> list;
            list.clear();
            CRandom one(u32(now * 22.f) * 977u + m_object->ID());
            (void)one.randF();
            const float width = std::max(0.03f, S.p.distance_to(Device.vCameraPosition) * 0.005f);
            nlc_arcs::arc(list, one, blue, m_k, S.p, 0.16f, width, 0.35f + 0.6f * k, 4, 1);
            for (u32 i = 0; i < 2; ++i)
                nlc_arcs::arc(list, one, blue, S.p, Fvector().mad(S.p, nlc_arcs::some_dir(one), 0.3f), 0.35f, width, 0.4f + 0.5f * k, 3, 0);
            nlc_polter::arcs_out(list, m_object->nlc_elec());
        }
    }
    else
        fly(S, now, dt);
    if (S.state == SStone::eGone || !m_clod_model || m_clod_bone >= m_clod_model->at.size())
    {
        xr_delete(m_clod_model);
        S.state = SStone::eGone;
        return;
    }
    m_clod_model->put(m_clod_bone, Fvector{0.f, 0.f, 0.f}, S.q, S.scale);
    m_clod_model->nlc_no_shadow = nlc_polter::g_quality < 2 || S.p.distance_to(Device.vCameraPosition) > full_look;
    m_clod_model->moved(S.p, 0.5f);
}

float CPolterShell::throw_now(const Fvector& at)
{
    m_aim_until = 0.f;
    if (m_clod.state == SStone::eAim)
    {
        Fvector d;
        d.sub(at, m_clod.p);
        const float len = d.magnitude(), flight = len / m_p.throw_speed;
        if (len > 0.3f)
        {
            m_clod.state = SStone::eFlies;
            m_clod.since = Device.fTimeGlobal;
            m_clod.v.mul(d, m_p.throw_speed / len);
            m_clod.v.y += 2.f * flight;
            m_clod.spin.mul(nlc_arcs::some_dir(m_rnd), 9.f);
            return std::max(flight, 0.01f);
        }
    }
    for (SStone& S : m_stones)
        if (S.state == SStone::eAim)
        {
            Fvector d;
            d.sub(at, S.p);
            const float len = d.magnitude(), flight = len / m_p.throw_speed;
            if (len < 0.3f)
                break;
            S.state = SStone::eFlies;
            S.since = Device.fTimeGlobal;
            S.from_len = 0.f;
            S.v.mul(d, m_p.throw_speed / len);
            S.v.y += 2.f * flight; // half of the 4 m/s2 it falls with
            S.spin.mul(nlc_arcs::some_dir(m_rnd), 9.f);
            ++m_thrown;
            return std::max(flight, 0.01f);
        }
    throw_cancel();
    return 0.f;
}

void CPolterShell::throw_cancel()
{
    m_aim_until = 0.f;
    m_snd_tell.stop();
    if (m_clod.state == SStone::eAim)
        lose(m_clod, Fvector{0.f, 0.f, 0.f}, Device.fTimeGlobal);
    for (SStone& S : m_stones)
        if (S.state == SStone::eAim)
        {
            S.state = SStone::eShell;
            place(S, S.p, S.q, Device.fTimeGlobal, 0.4f);
        }
}

//////////////////////////////////////////////////////////////////////////
// Shield
//////////////////////////////////////////////////////////////////////////
float CPolterShell::shield_gap(const Fvector& centre, const Fvector& dir) const
{
    const CActor* A = Actor();
    if (!A)
        return 100.f;
    const Fvector d = Fvector().sub(A->Position(), centre);
    if (d.y > shield_h + 0.1f || d.y < -shield_h - 2.f)
        return 100.f; // above or below it
    const Fvector right{dir.z, 0.f, -dir.x};
    const float x = std::max(_abs(d.dotproduct(right)) - shield_w, 0.f), z = std::max(_abs(d.x * dir.x + d.z * dir.z) - shield_thick, 0.f);
    return _sqrt(x * x + z * z) - him_r;
}

bool CPolterShell::wants_shield(float now) const
{
    if (!on() || m_dead || !m_object->is_hidden() || m_shield_since > 0.f || growing() || m_regrow || m_shield_used || m_shields >= m_p.shield_most || now < m_shield_next)
        return false;
    const CPolterBrain& B = m_object->nlc_brain();
    if (!B.knows() || !B.line() || count(SStone::eShell) < 8)
        return false;
    return alive() <= u32(float(m_full) * m_p.shield_from) || now - m_core_hit_at < 4.f;
}

void CPolterShell::shield_start(float now)
{
    CPolterBrain& B = m_object->nlc_brain();
    Fvector dir;
    dir.sub(B.him(), m_c).y = 0.f;
    if (dir.magnitude() < shield_ahead + shield_thick + him_r + m_p.shield_gap)
    {
        m_shield_next = now + 2.f; // no room for it: never on top of him
        return;
    }
    dir.normalize();
    Fvector s;
    s.mad(m_c, dir, shield_ahead);
    float at;
    if (!free_static(m_c, s))
    {
        m_shield_next = now + 2.f;
        return;
    }
    if (ray(s, Fvector{0.f, -1.f, 0.f}, 3.f, at))
        s.y = std::max(s.y, m_s_floor = s.y - at + shield_h + 0.05f);
    else
        m_s_floor = s.y;
    if (shield_gap(s, dir) < m_p.shield_gap)
    {
        m_shield_next = now + 2.f;
        return;
    }
    string64 how;
    xr_sprintf(how, "%u of %u stones, no. %u", alive(), m_full, m_shields + 1);
    B.take(CPolterBrain::eShield, how);
    m_s = s;
    m_s_dir = dir;
    m_s_wide.set(shield_w, shield_w);
    m_s_free = m_s_wide;
    m_s_ray = 0.f;
    m_shield_since = now;
    m_shield_until = now + m_rnd.randF(m_p.shield_time.x, m_p.shield_time.y);
    m_shield_used = true;
    ++m_shields;
    throw_cancel();

    things_take(now);
    const u32 n = std::min(count(SStone::eShell), 2 * most_slots - u32(m_things.size()));
    for (u32 i = 0, place_ = 0; i < n; ++i, ++place_) // the nearest stone for each place, the first row before the second
    {
        while (std::any_of(m_things.begin(), m_things.end(), [&](const SThing& T) { return T.slot == place_; }))
            ++place_;
        SStone* best = nullptr;
        float d = flt_max;
        for (SStone& S : m_stones)
            if (S.state == SStone::eShell)
            {
                const u8 was = std::exchange(S.slot, u8(place_));
                Fvector p;
                Fquaternion q;
                shield_pose(S, now, p, q);
                S.slot = was;
                if (const float t = S.p.distance_to_sqr(p); t < d)
                {
                    d = t;
                    best = &S;
                }
            }
        best->slot = u8(place_);
        best->guards = false;
        best->pull.set(0.f, 0.f, 0.f);
        best->pull_to.set(0.f, 0.f, 0.f);
        best->state = SStone::eShield;
        best->born = -1.f;
        place(*best, best->p, best->q, now, m_p.shield_form);
    }
    m_shield_n = n;
    sound(m_snd_shield, m_c, 0.9f, 1.f, 50.f);
    B.behind_shield();
}

void CPolterShell::shield_frame(float now, float dt)
{
    CPolterBrain& B = m_object->nlc_brain();
    const u32 stand = count(SStone::eShield);
    if (now > m_shield_until || float(m_shield_n - std::min(stand, m_shield_n)) >= float(std::min(m_shield_n, most_slots)) * m_p.shield_gone)
    {
        const bool over = now > m_shield_until;
        shield_end(now, over ? "its time is over" : "too many of its stones are gone", over);
        return;
    }
    const Fvector right{m_s_dir.z, 0.f, -m_s_dir.x};
    if (now >= m_s_ray) // it does not stick in walls
    {
        m_s_ray = now + 0.25f;
        float l, r, d;
        if (ray(m_s, Fvector{0.f, -1.f, 0.f}, 3.f, d)) // it backs off over slopes and stairs
            m_s_floor = m_s.y - d + shield_h + 0.05f;
        m_s_free.x = ray(m_s, Fvector().invert(right), shield_w + 0.15f, l) ? std::max(l - 0.15f, 0.2f) : shield_w;
        m_s_free.y = ray(m_s, right, shield_w + 0.15f, r) ? std::max(r - 0.15f, 0.2f) : shield_w;
    }
    m_s_wide.x = towards(m_s_wide.x, m_s_free.x, 10.f, dt);
    m_s_wide.y = towards(m_s_wide.y, m_s_free.y, 10.f, dt);
    // it sinks to the core, which comes down behind it, but not into the ground
    m_s.y = towards(m_s.y, std::max(std::min(m_c.y, m_s.y), m_s_floor), 3.f, dt);
    const float gap = shield_gap(m_s, m_s_dir);
    const auto fine = [&](float g) { return g >= m_p.shield_gap || g >= gap; }; // it never comes nearer to him than that
    // it faces him
    Fvector to;
    to.sub(B.him(), m_s).y = 0.f;
    if (to.magnitude() > 0.5f)
    {
        to.normalize();
        const float turn = std::clamp(angle_normalize_signed(to.getH() - m_s_dir.getH()), -dt * m_p.shield_turn, dt * m_p.shield_turn);
        Fvector d;
        d.setHP(m_s_dir.getH() + turn, 0.f);
        if (fine(shield_gap(m_s, d)))
            m_s_dir = d;
    }
    // no place to hide: it backs off and the shield goes with it
    if (B.backs_off())
    {
        Fvector want, d;
        want.mad(m_c, m_s_dir, shield_ahead);
        d.sub(want, m_s).y = 0.f;
        const float len = d.magnitude();
        if (len > 0.05f)
        {
            Fvector p;
            p.mad(m_s, d, std::min(back_speed() * 1.05f * dt / len, 1.f));
            if (fine(shield_gap(p, m_s_dir)) && free_static(m_s, p))
                m_s = p;
        }
    }
    Fmatrix form;
    form.identity();
    form.k = m_s_dir;
    form.i.set(m_s_dir.z, 0.f, -m_s_dir.x);
    form.c = m_s;
    if (m_box)
        m_box->nlc_move(form);
    else if (now - m_shield_since > m_p.shield_form && gap > 0.25f)
        m_box = xr_new<CShieldBox>(m_object, Fvector{shield_w, shield_h, shield_thick}, form); // its ends may stick in walls
    things_hold(dt);
}

float CPolterShell::back_speed() const { return m_shield_since > 0.f && Device.fTimeGlobal - m_shield_since < m_p.shield_back.z ? m_p.shield_back.y : m_p.shield_back.x; }

// Small things that lie about, chosen by size, never by weight: a bucket, a canister, a fire extinguisher. A bullet stops at the same ball a stone has
void CPolterShell::things_take(float now)
{
    things_drop();
    if (!m_p.shield_things)
        return;
    static xr_vector<CObject*> near_;
    near_.clear();
    Level().ObjectSpace.GetNearest(near_, m_c, m_p.shield_reach, m_object);
    constexpr u8 places[]{4, 7, 10, 13, 2, 16}; // not all in the middle
    for (CObject* it : near_)
    {
        if (m_things.size() >= std::min(size_t(m_p.shield_things), std::size(places)))
            break;
        CPhysicsShellHolder* O = smart_cast<CPhysicsShellHolder*>(it);
        CPhysicsShell* S = O && !O->getDestroy() && O->Visual() ? O->PPhysicsShell() : nullptr;
        if (!S || !S->isActive() || !S->get_ApplyByGravity() || m_object->CTelekinesis::is_active_object(O) || O->get_collision_hit_callback() || S->get_JointsNumber() || O->hasFixedBones() || O->H_Parent() || O->story_id() != ALife::_STORY_ID(-1))
            continue;
        if (smart_cast<CEntityAlive*>(O) || smart_cast<CInventoryItem*>(O) || smart_cast<CExplosive*>(O) || smart_cast<IInventoryBox*>(O) || O->ph_destroyable() ||
            smart_cast<CHangingLamp*>(O))
            continue;
        const LPCSTR sect = O->cNameSect().c_str();
        if (READ_IF_EXISTS(pSettings, r_bool, sect, "ph_heavy", false) || READ_IF_EXISTS(pSettings, r_bool, sect, "quest_item", false) ||
            (O->spawn_ini() && O->spawn_ini()->section_exist("ph_heavy")))
            continue;
        Fvector size, c;
        O->BoundingBox().getsize(size);
        const float longest = std::max({size.x, size.y, size.z});
        O->Center(c);
        if (longest < m_p.shield_size.x || longest > m_p.shield_size.y || !free_static(m_c, c))
            continue;
        CTelekineticObject* T = m_hands.activate(O, 3.f, 0.5f, 60000, false);
        if (!T)
            continue;
        T->m_nlc_steer = true;
        T->m_nlc_max_speed = 9.f;
        T->m_nlc_max_accel = 60.f;
        T->m_nlc_gain = 7.f;
        T->m_nlc_target = O->Position();
        T->m_nlc_spin.mul(nlc_arcs::some_dir(m_rnd), 0.6f);
        m_things.push_back({O->ID(), places[m_things.size()], 0.f, c, Fvector{}});
        POLTER_LOG(m_object, "takes %s ( %.2f m ) into its shield", sect, longest);
    }
}

void CPolterShell::things_hold(float dt)
{
    for (SThing& G : m_things)
    {
        CPhysicsShellHolder* O = smart_cast<CPhysicsShellHolder*>(Level().Objects.net_Find(G.id));
        CTelekineticObject* T = O && !O->getDestroy() ? m_hands.find_object(O) : nullptr;
        if (!T)
        {
            G.r = 0.f; // gone, its place stays empty
            continue;
        }
        const Fvector to = slot_place(G.slot);
        Fvector size;
        O->BoundingBox().getsize(size);
        O->Center(G.p);
        // it stops bullets once it is there
        G.r = G.p.distance_to(to) < 0.35f ? std::clamp((size.x + size.y + size.z) / 6.f, 0.1f, 0.25f) : 0.f;
        T->m_nlc_target.sub(to, Fvector().sub(G.p, O->Position()));
        // it follows with a lag of its speed / gain: aim that much ahead
        if (G.was.square_magnitude() > 0.f && dt > 0.f)
        {
            Fvector v;
            v.sub(to, G.was).div(dt);
            const float s = v.magnitude();
            T->m_nlc_target.mad(v, (s > 5.f ? 5.f / s : 1.f) / T->m_nlc_gain);
        }
        G.was = to;
    }
}

void CPolterShell::things_drop()
{
    if (m_things.empty())
        return;
    m_things.clear();
    m_hands.deactivate();
}

// The one who stands in it or on it is not held, and nobody is lifted
bool CPolterShell::shield_pass(const Fvector& normal, float depth, bool actor) const
{
    if (m_shield_since <= 0.f || m_dead)
        return true;
    return actor && (_abs(normal.y) > 0.6f || depth > 0.22f);
}

bool CPolterShell::returns() const
{
    const float left = m_home_at - Device.fTimeGlobal;
    return left > 0.f && left <= m_p.shield_home; // else the time has jumped
}

void CPolterShell::shield_end(float now, LPCSTR why, bool home)
{
    if (m_shield_since <= 0.f)
        return;
    home = home && m_p.shield_home > 0.f;
    const u32 stand = count(SStone::eShield), shell = count(SStone::eShell);
    for (SStone& S : m_stones)
        if (S.state == SStone::eShield)
        {
            if (home)
            {
                S.state = SStone::eShell;
                S.pull.set(0.f, 0.f, 0.f);
                S.pull_to.set(0.f, 0.f, 0.f);
                place(S, S.p, S.q, now, m_p.shield_home);
            }
            else
                lose(S, Fvector().mul(nlc_arcs::some_dir(m_rnd), 0.4f), now);
        }
    if (home)
        m_home_at = now + m_p.shield_home;
    xr_delete(m_box);
    things_drop();
    m_shield_since = 0.f;
    m_shield_next = now + m_p.shield_pause;
    const u32 back = std::min(shell + std::max(stand, u32(float(m_full) * m_p.shield_left)), std::max(m_full, shell));
    m_regrow = back > alive() ? back : 0;
    m_regrow_at = now;
    m_object->nlc_brain().done(CPolterBrain::eShield);
    POLTER_LOG(m_object, "shield down, %u of %u stones stood%s: %s", stand, m_shield_n, home ? " and fly back round it" : "", why);
}

//////////////////////////////////////////////////////////////////////////
// Mines ( 11.7 ): where he runs, and across his way when it retreats
//////////////////////////////////////////////////////////////////////////
bool CPolterShell::mine_ready(float now) const
{
    const CActor* A = Actor();
    return on() && !m_dead && m_p.mine.power > 0.f && now >= m_mine_next && A && m_him_speed > m_p.mine_speed && A->Position().distance_to(m_c) < m_p.mine_dist &&
        _abs(A->Position().y - m_c.y) < 3.f && // not on another floor
        nlc_polter::mine_count(m_object->ID()) < m_p.mine_own && nlc_polter::mine_count(u16(-1)) < m_p.mine_all;
}

void CPolterShell::mine_under(float now)
{
    CPolterBrain& B = m_object->nlc_brain();
    const Fvector p = Actor()->Position();
    const float hit = now + m_p.mine.arm;
    float at;
    if (!nlc_polter::lands_free(hit, B.params().gap) || !nlc_polter::ground_under(Fvector{p.x, p.y + 0.5f, p.z}, 1.7f, at))
        return; // the next update tries again, also while he is high in the air
    nlc_polter::SMine M = m_p.mine;
    M.booked = true;
    M.hit = hit;
    if (!nlc_polter::mine_lay(m_object, Fvector{p.x, p.y + 0.5f - at, p.z}, M))
        return;
    nlc_polter::lands(hit);
    string64 how;
    xr_sprintf(how, "under his feet, he runs %.1f m/s", m_him_speed);
    B.take(CPolterBrain::eMine, how);
    B.done(CPolterBrain::eMine);
    m_mine_next = now + m_p.mine_pause;
}

// He keeps to one place and lets it see him now and then at most: a mine under him. Beside the budget, but its hit is booked like any other. The place is
// burnt for a while: when he comes back, or settles in the next one, it does not wait so long
void CPolterShell::camper(float now)
{
    CPolterBrain& B = m_object->nlc_brain();
    CActor* A = Actor();
    if (!A)
        return;
    const bool forced = m_camp_now, fights = B.mode() == CPolterBrain::eFight;
    const Fvector p = B.knows() || forced ? A->Position() : B.him(); // out of its sight: where it had him last, his cover is no safe place
    if (m_camp_since > now || p.distance_to_xz(m_camp) > m_p.camp_radius || _abs(p.y - m_camp.y) > 1.5f)
    {
        m_camp = p;
        m_camp_since = now;
    }
    if (!fights)
    {
        m_camp_since = now;
        if (!forced)
            return;
    }
    else if (!B.line() || m_unseen_at > now)
        m_unseen_at = now;
    if (m_camp_burnt > now + 600.f || m_camp_next > now + 600.f) // the time has jumped
        m_camp_burnt = m_camp_next = 0.f;
    const bool burnt = now < m_camp_burnt;
    if (!forced &&
        (!m_p.camps || now < m_camp_next || now - m_unseen_at > m_p.camp_time || now - m_camp_since < (burnt ? m_p.camp_again : m_p.camp_time) || !B.allowed(CPolterBrain::eMine) ||
            !B.can_attack() || !B.he_is_inside() || p.distance_to(m_c) > m_p.camp_dist || nlc_polter::mine_near(p, m_p.camp_radius)))
        return;
    const float hit = now + m_p.camp.arm;
    float at;
    if (!nlc_polter::lands_free(hit, B.params().gap) || !nlc_polter::ground_under(Fvector{p.x, p.y + 0.5f, p.z}, 1.7f, at))
        return; // the next update tries again, also while he is high in the air
    m_camp_now = false;
    nlc_polter::SMine M = m_p.camp;
    M.booked = true;
    M.hit = hit;
    if (!nlc_polter::mine_lay(m_object, Fvector{p.x, p.y + 0.5f - at, p.z}, M))
        return;
    nlc_polter::lands(hit);
    POLTER_LOG(m_object, "a mine where he hides, %.1f m away, he is there for %.1f s%s", p.distance_to(m_c), now - m_camp_since, forced ? ", console" : burnt ? ", not his first place" : "");
    m_camp_since = now;
    m_camp_burnt = now + m_p.camp_burnt;
    m_camp_next = now + m_p.camp_pause;
}

void CPolterShell::mine_pair(float now)
{
    CPolterBrain& B = m_object->nlc_brain();
    const bool forced = m_pair_now;
    if (!B.retreats())
        m_pair_done = false;
    if (!forced &&
        (!m_p.pairs || m_p.pair.power <= 0.f || m_pair_done || !B.retreats() || now < m_pair_next || !B.can_pay(CPolterBrain::eMine) ||
            nlc_polter::mine_count(m_object->ID()) + 2 > m_p.mine_own || nlc_polter::mine_count(u16(-1)) + 2 > m_p.mine_all))
        return;
    m_pair_now = false;
    m_pair_next = now + 0.5f; // no place: another look then
    const Fvector him = forced && Actor() ? Actor()->Position() : B.him();
    Fvector to = Fvector().sub(him, m_c);
    to.y = 0.f;
    const float dist = to.magnitude();
    if (dist < 4.5f) // never before his feet
    {
        if (forced)
            POLTER_LOG(m_object, "no mines, he is %.1f m away, it takes 4.5", dist);
        return;
    }
    to.div(dist);
    const float off = std::clamp(dist * 0.35f, 1.7f, 3.5f); // before its shield
    u32 laid = 0;
    for (const float side : {-0.5f, 0.5f})
    {
        Fvector p;
        p.mad(m_c, to, off).mad(Fvector{to.z, 0.f, -to.x}, side * m_p.pair_gap);
        float at;
        if (free_static(m_c, p) && nlc_polter::ground_under(p, 4.f, at) && nlc_polter::mine_lay(m_object, Fvector{p.x, p.y - at, p.z}, m_p.pair))
            ++laid;
    }
    if (!laid)
    {
        if (forced)
            POLTER_LOG(m_object, "no mines, no free ground before it");
        return;
    }
    m_pair_done = true;
    m_pair_next = now + 6.f;
    string64 how;
    xr_sprintf(how, "%u across his way, %s", laid, forced ? "console" : B.backs_off() ? "behind its shield" : "it takes cover");
    if (forced)
        POLTER_LOG(m_object, "mines: %s", how);
    else
    {
        B.take(CPolterBrain::eMine, how);
        B.done(CPolterBrain::eMine);
    }
}

//////////////////////////////////////////////////////////////////////////
// The last discharge: laid bare for good, nearly dead, no way out ( 2c 6 )
//////////////////////////////////////////////////////////////////////////
void CPolterShell::last_frame(float now)
{
    CActor* A = Actor();
    CPolterBrain& B = m_object->nlc_brain();
    if (m_last_since <= 0.f)
    {
        if (!m_p.last || m_last_done || !A || !A->g_Alive() || m_object->get_actor_ignore())
            return;
        const float dist = A->Position().distance_to(m_object->Position());
        const bool blown = m_object->GetfHealth() < 0.011f && B.bare() && !B.fading() && dist < m_p.last_dist; // saved in the middle of the warning
        if (!blown && (!B.bare_for_good() || m_object->GetfHealth() > m_p.last_health || dist > m_p.last_radius * 1.3f || !B.line() || !B.cornered()))
            return;
        m_last_killer = A->ID();
        last_starts(now);
    }
    const float k = std::clamp((now - m_last_since) / m_p.last_warn, 0.f, 1.f);
    nlc_snd::moves(m_snd_last, m_c);
    // a ring on the ground shows how far it will reach
    static xr_vector<SNlcFxRibbon> list;
    list.clear();
    const Fvector foot = Fvector().mad(m_object->Position(), Fvector{0.f, 1.f, 0.f}, 0.1f);
    const float width = std::max(0.04f, foot.distance_to(Device.vCameraPosition) * 0.0065f), r = m_p.last_radius * step(0.f, 0.7f, k);
    const u32 parts = 10;
    const float from = m_rnd.randF(0.f, PI_MUL_2);
    const auto on_ring = [&](u32 i) {
        const float a = from + PI_MUL_2 * float(i % parts) / float(parts);
        return Fvector{foot.x + _cos(a) * r, foot.y, foot.z + _sin(a) * r};
    };
    for (u32 i = 0; i < parts; ++i)
    {
        nlc_arcs::arc(list, m_rnd, blue, on_ring(i), on_ring(i + 1), 0.2f, width, 0.5f + 0.5f * k, 3, 0);
        if (i % 2)
            nlc_arcs::arc(list, m_rnd, blue, m_c, on_ring(i), 0.25f, width, 0.35f + 0.65f * k, 4, 1);
    }
    nlc_polter::arcs_out(list, m_object->nlc_elec());
    if (k < 1.f)
        return;

    m_last_since = 0.f;
    m_last_done = true;
    m_snd_last.stop();
    m_boom_at = now;
    m_boom = m_c;
    nlc_polter::wave(m_c, 1.f, nlc_polter::dust_color(m_soft));
    nlc_polter::flash(m_c, 2.4f, 0.4f, Fcolor{0.85f, 0.93f, 1.f, 1.f});
    nlc_polter::sparks(m_c, 70, 7.f, 1.5f, m_object->nlc_elec().c, 0.7f);
    if (A && A->Position().distance_to(m_c) < 15.f)
        A->Cameras().AddCamEffector(xr_new<CMonsterEffectorHit>(0.5f, 4.f * (1.f - A->Position().distance_to(m_c) / 15.f), 6.f, 1.f));
    sound(m_snd_bang, m_c, 1.f, 1.f, 110.f);
    const float dist = A ? A->Position().distance_to(m_object->Position()) : 100.f;
    float power = 0.f;
    if (A && A->g_Alive() && dist < m_p.last_radius && nlc_polter::free_line(m_object, m_c, chest(A)))
    {
        power = m_p.last_power * (1.f - 0.5f * std::clamp((dist - 1.f) / std::max(m_p.last_radius - 1.f, 0.1f), 0.f, 1.f));
        // whatever the difficulty does with it: less than all of a whole man
        const float times = A->conditions().GetHitImmunity(ALife::eHitTypeShock) * A->conditions().nlc_health_hit_part(ALife::eHitTypeShock);
        power = std::min(power, 0.8f / std::max(times, 0.1f));
        nlc_polter::lands(now);
        nlc_polter::shock(m_object, m_c, power);
    }
    POLTER_LOG(m_object, "last discharge, he is %.1f m away, %.2f. It dies of it", dist, power);
    m_object->KillEntity(m_last_killer != u16(-1) ? m_last_killer : m_object->ID()); // his kill: he drove it to that
}

void CPolterShell::last_starts(float now)
{
    CPolterBrain& B = m_object->nlc_brain();
    m_last_since = now;
    if (m_grown_at > 0.f)
    {
        m_grown_at = 0.f;
        if (s_grows == this)
            s_grows = nullptr;
    }
    B.dies(m_p.last_warn + 0.5f);
    nlc_polter::lands(now + m_p.last_warn); // the others keep away from that moment
    drop_all(now, "its last discharge");
    m_object->nlc_clip(eAnimThreaten, 1.f / m_p.last_warn); // the claw goes up, at 1 s it strikes down
    const CActor* A = Actor();
    POLTER_LOG(m_object, "last discharge in %.1f s, health %.2f, he is %.1f m away", m_p.last_warn, m_object->GetfHealth(), A ? A->Position().distance_to(m_object->Position()) : 0.f);
    nlc_snd::starts(m_snd_last, m_object, m_c, 1.f, nlc_snd::pitch_for(m_snd_last, m_p.last_warn), Fvector2{6.f, 70.f});
}

// A blow that would kill its body with him right before it: one more second ( 11.9 )
bool CPolterShell::last_blow(u16 killer)
{
    if (!on() || m_dead || m_last_done || m_object->is_hidden())
        return false;
    if (m_last_since <= 0.f)
    {
        const CActor* A = Actor();
        if (!m_p.last || !m_object->nlc_brain().bare() || !A || !A->g_Alive() || m_object->get_actor_ignore() || A->Position().distance_to(m_object->Position()) > m_p.last_dist)
            return false;
        last_starts(Device.fTimeGlobal);
    }
    m_last_killer = killer;
    m_object->SetfHealth(0.01f);
    return true;
}

// what is seen of it goes on after its death
void CPolterShell::boom(float now)
{
    const float a = now - m_boom_at;
    if (a < 0.f || a > 0.5f)
        return;
    const float eye = m_boom.distance_to(Device.vCameraPosition), k = 1.f - std::min(a / 0.4f, 1.f), far_ = 1.f + (m_p.last_radius + 0.2f) * std::min(a * 6.f, 1.f), width = std::max(0.05f, eye * 0.008f);
    static xr_vector<SNlcFxRibbon> list;
    list.clear();
    for (u32 i = 0; eye < 60.f && i < u32(14.f * k); ++i)
    {
        const float w = m_rnd.randF(0.f, PI_MUL_2), d = far_ * m_rnd.randF(0.5f, 1.f);
        const Fvector to{m_boom.x + _cos(w) * d, m_boom.y + (m_rnd.randF() < 0.7f ? -1.f : m_rnd.randF(-0.5f, 1.f)), m_boom.z + _sin(w) * d};
        nlc_arcs::arc(list, m_rnd, blue, m_boom, to, 0.25f, width, 0.4f + 0.6f * k, 5, 2);
    }
    nlc_polter::arcs_out(list, m_object->nlc_elec());
    const float light = 16.f * std::exp(-9.f * a);
    const nlc_polter::SElecLook& L = m_object->nlc_elec();
    if (eye < 60.f)
        nlc_polter::set_light(m_light, m_boom, 14.f, Fvector{L.light.r * light, L.light.g * light, L.light.b * light}, eye);
}

//////////////////////////////////////////////////////////////////////////
void CPolterShell::update(float now)
{
    if (!on() || m_dead || m_stones.empty() || !m_object->g_Alive())
        return;
    m_hands.schedule_update();
    CPolterBrain& B = m_object->nlc_brain();
    if (B.bare())
    {
        if (m_shield_since > 0.f)
            shield_end(now, "it is in the open");
        m_regrow = 0;
        if (!growing() && !B.fading() && alive()) // while it fades it has them all again
            drop_all(now, "it is in the open");
        return;
    }
    if (m_aim_until > 0.f && now > m_aim_until)
        throw_cancel();
    if (m_grown_at > 0.f && now >= m_grown_at)
    {
        m_grown_at = 0.f;
        if (s_grows == this)
            s_grows = nullptr;
        POLTER_LOG(m_object, "%u stones round it again", alive());
    }
    const u32 n = alive();
    if (m_shield_since <= 0.f && !growing())
    {
        if (alight())
            m_regrow = 0;
        if (m_regrow)
        {
            const bool room = count(SStone::eGone) + n >= m_regrow && now > m_regrow_at + 0.6f;
            if ((room || now > m_regrow_at + 5.f) && (!s_grows || s_grows == this || now > s_grows_until))
            {
                B.still(m_p.grow);
                grow(m_regrow, now, "after the shield");
                m_regrow = 0;
            }
        }
        else if (float(n) <= float(m_full) * m_p.bare_from)
        {
            if (m_lost_fire)
                nlc_polter::open_hurts(m_object, m_p.open_hurt * float(m_lost_fire) / float(std::max(m_lost, m_lost_fire)));
            drop_all(now, "too few to hold");
            B.exposed("its shell is gone", m_p.bare_time, true);
            return;
        }
        else if (n < m_stones.size() && B.mode() == CPolterBrain::eCalm && B.calm_for() > B.params().calm && !alight() && (!s_grows || now > s_grows_until))
            restore("it has been calm");
    }
    const CPolterStrike* Z = m_object->nlc_strike();
    if (!(Z && Z->opens()) && B.may(CPolterBrain::eShield) && !alight() && wants_shield(now)) // not while a zap charges: hits on its core then are his reward
        shield_start(now);
    if (B.may(CPolterBrain::eMine) && mine_ready(now))
        mine_under(now);
    mine_pair(now);
    camper(now);
    const bool light = m_object->is_hidden() && B.fighting() && B.knows() && !B.rests() && m_shield_since <= 0.f && !growing() && !m_regrow && !returns() && !(Z && Z->zaps()) &&
        m_object->is_ability_enabled() && !m_object->get_actor_ignore();
    const bool free = light && !B.acting() && m_aim_until <= 0.f && now >= m_open_until;
    m_slip.update(now, free, free || (light && m_slip.acts()));
}

void CPolterShell::zap_waited(float now)
{
    if (m_slip.after_zap() > 0.f)
        m_slip.ask(now + m_slip.after_zap());
}

// Hits on the open core: the stones jump apart, a few of them fall
void CPolterShell::zap_broken(u32 falls, float now)
{
    if (!on() || m_dead || m_stones.empty())
        return;
    m_broken_at = now;
    m_apart = 1.f;
    m_slip.ask(now);
    nlc_polter::sparks(m_k, 46, 4.f, 0.6f, m_object->nlc_elec().c, 0.7f);
    sound(m_snd_big, m_k, 0.9f, 1.3f);
    for (; falls && count(SStone::eShell); --falls)
    {
        SStone* S = nullptr;
        for (u32 i = 0; i < 40 && !S; ++i)
            if (SStone& T = m_stones[size_t(m_rnd.randI(int(m_stones.size())))]; T.state == SStone::eShell)
                S = &T;
        if (!S)
            break;
        Fvector v;
        v.sub(S->p, m_k).mul(2.5f);
        lose(*S, v, now);
    }
}

// What it leaves behind: a crackle that harms nobody, sometimes a mine
void CPolterShell::hopped(const Fvector& from, bool mine)
{
    const Fvector was = m_k;
    nlc_polter::ring(was, 0.5f, 6.f, 0.3f, 0.3f);
    nlc_polter::sparks(was, 22, 3.f, 0.5f, m_object->nlc_elec().c, 0.45f);
    sound(m_snd_juke, was, 1.f, 0.85f);
    CPolterBrain& B = m_object->nlc_brain();
    if (!mine || m_p.pair.power <= 0.f || !B.can_pay(CPolterBrain::eMine) || nlc_polter::mine_count(m_object->ID()) >= m_p.mine_own || nlc_polter::mine_count(u16(-1)) >= m_p.mine_all)
        return;
    float at;
    if (ray(Fvector{from.x, from.y + 0.5f, from.z}, Fvector{0.f, -1.f, 0.f}, 1.5f, at) && nlc_polter::mine_lay(m_object, Fvector{from.x, from.y + 0.5f - at, from.z}, m_p.pair))
    {
        B.take(CPolterBrain::eMine, "where it hopped away");
        B.done(CPolterBrain::eMine);
    }
}

void CPolterShell::command(LPCSTR what, int n)
{
    if (!on() || m_stones.empty())
    {
        Msg("! [polter] it has no shell");
        return;
    }
    const float now = Device.fTimeGlobal;
    if (!xr_strcmp(what, "do_shield"))
    {
        m_shield_used = false;
        m_shields = 0;
        m_shield_next = 0.f;
        m_core_hit_at = now;
        m_object->nlc_brain().force(CPolterBrain::eShield);
    }
    else if (!xr_strcmp(what, "do_zap"))
    {
        if (CPolterStrike* Z = m_object->nlc_strike())
            Z->do_zap();
        m_object->nlc_brain().force(CPolterBrain::eZap);
    }
    else if (!xr_strcmp(what, "do_mine"))
    {
        m_mine_next = 0.f;
        m_him_speed = 10.f;
        m_object->nlc_brain().force(CPolterBrain::eMine);
    }
    else if (!xr_strcmp(what, "do_last"))
    {
        CPolterBrain& B = m_object->nlc_brain();
        if (!B.bare())
            B.exposed("console", 12.f, false);
        if (Actor())
            m_last_killer = Actor()->ID();
        if (m_last_since <= 0.f)
            last_starts(now);
    }
    else if (!xr_strcmp(what, "do_mines"))
        m_pair_now = true;
    else if (!xr_strcmp(what, "do_camp"))
        m_camp_now = true;
    else if (!xr_strcmp(what, "camp"))
    {
        m_p.camps = n >= 0 ? !!n : !m_p.camps;
        Msg("~ [polter] mines where you hide: %s", m_p.camps ? "on" : "off");
    }
    else if (!xr_strcmp(what, "clod"))
    {
        m_p.clod = n >= 0 ? !!n : !m_p.clod;
        Msg("~ [polter] pieces of the ground: %s", m_p.clod ? "on" : "off");
    }
    else if (!xr_strcmp(what, "tight"))
    {
        m_p.zap_tight = n >= 0 ? !!n : !m_p.zap_tight;
        Msg("~ [polter] during a zap its stones %s", m_p.zap_tight ? "close up" : "open");
    }
    else if (!xr_strcmp(what, "hold"))
    {
        if (CPolterStrike* Z = m_object->nlc_strike())
            Z->hold_command(n);
    }
    else if (!xr_strcmp(what, "spot"))
    {
        if (CPolterStrike* Z = m_object->nlc_strike())
            Z->spot_command(n);
    }
    else if (!xr_strcmp(what, "sparks"))
        nlc_polter::tingle_command(n);
    else if (!xr_strcmp(what, "do_throw"))
        m_object->nlc_brain().force(CPolterBrain::eThrow);
    else if (!xr_strcmp(what, "stones"))
    {
        const u32 want = u32(std::clamp(n, 0, int(m_stones.size())));
        while (count(SStone::eShell) > want)
            lose_near(m_c, 1, now, 1.f);
    }
    if (!xr_strcmp(what, "guard"))
    {
        m_p.guard = n >= 0 ? !!n : !m_p.guard;
        Msg("~ [polter] its stones %s where you aim", m_p.guard ? "watch" : "do not watch");
    }
    m_slip.command(what, n);
    Msg("~ [polter] %u stones guard its core, %u things in its shield", u32(std::count_if(m_stones.begin(), m_stones.end(), [](const SStone& S) { return S.guards; })), u32(m_things.size()));
    Msg("~ [polter] made of %s, %u pieces of rubble, %u mines", m_soft ? "clods and field stones" : "concrete", nlc_polter::rubble_count(m_object->ID()), nlc_polter::mine_count(m_object->ID()));
    Msg("~ [polter] %u stones of %u, %u thrown, %u shields%s%s%s", alive(), m_full, m_thrown, m_shields, shield_up() ? ", shield stands" : "", growing() ? ", stones grow" : "",
        m_last_since > 0.f ? ", last discharge" : "");
}

//////////////////////////////////////////////////////////////////////////
void nlc_polter::shells_frame(float now, float dt)
{
    for (CPolterShell* S : s_shells)
        S->frame(now, dt);
}

void nlc_polter::shells_clear()
{
    s_shells.clear(); // each one has cleaned up when its poltergeist went
    s_grows = nullptr;
}

void nlc_polter::shell_bullet(u16 id, u16 part, u16 shooter, u16 weapon, const Fvector& point, const Fvector& dir, float power, ALife::EHitType type)
{
    if (part == mine_part)
    {
        mine_shot(id);
        return;
    }
    CPoltergeist* P = smart_cast<CPoltergeist*>(Level().Objects.net_Find(id));
    if (P && P->nlc_shell())
        P->nlc_shell()->bullet(part, shooter, weapon, point, dir, power, type);
    else if (P && P->nlc_fire() && type == ALife::eHitTypeBurn)
        P->nlc_fire()->feed(shooter);
    else if (P && P->nlc_fire())
        P->nlc_fire()->passed(point, dir);
}

void nlc_polter::blast(const Fvector& pos, float radius, bool rocket)
{
    for (CPolterShell* S : s_shells)
        S->blast(pos, radius, rocket);
    fires_blast(pos, radius, rocket);
}

bool nlc_polter::stone_in_way(const Fvector& from, const Fvector& to, Fvector& at)
{
    return std::any_of(s_shells.begin(), s_shells.end(), [&](const CPolterShell* S) { return S->in_way(from, to, at); });
}
