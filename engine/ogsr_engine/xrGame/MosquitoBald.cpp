#include "stdafx.h"
#include "mosquitobald.h"
#include "hudmanager.h"
#include "ParticlesObject.h"
#include "level.h"
#include "physicsshellholder.h"
#include "actor.h"
#include "ActorCondition.h"
#include "CustomOutfit.h"
#include "artifact.h"
#include "Bolt.h"
#include "PhysicsShell.h"
#include "PHWorld.h"
#include "PHMovementControl.h"
#include "PHCapture.h"
#include "CharacterPhysicsSupport.h"
#include "PhysicsCommon.h"
#include "ai_space.h"
#include "script_engine.h"
#include "script_game_object.h"
#include "level_graph.h"
#include "ai_object_location.h"
#include "../xr_3da/gamemtllib.h"
#include "../xr_3da/Environment.h"
#include "../Include/xrRender/Kinematics.h"
#include "ai/monsters/basemonster/base_monster.h"
#include "ai/monsters/anomaly_detector.h"
#include "movement_manager.h"
#include "restricted_object.h"
#include "UIGameSP.h"
#include "ui/UICarBodyWnd.h"
#include "Explosive.h"
#include "Weapon.h"
#include "WeaponAmmo.h"
#include "PhysicsSkeletonObject.h"
#include "alife_simulator.h"
#include "alife_object_registry.h"

constexpr u32 NLC_FIRE_TAIL = 500; // ms the last flames still burn after the foot is out
constexpr s32 NLC_FIRE_TICK = 400;

#include "nlc_acid.h"
#include "../xr_3da/nlc_prints.h"

static xr_map<xr_string, std::pair<ENlcPrint, float>> s_nlc_print_shapes; // species: which foot, m long

static bool s_nlc_prints_read = false;

static void nlc_prints_load(CInifile& ini)
{
    s_nlc_prints_read = true;
    static constexpr LPCSTR S = "nlc_prints";
    SNlcPrintsCfg cfg;
    s_nlc_print_shapes.clear();
    if (!ini.section_exist(S))
        Msg("! [acid] there is no section [%s] in misc\\nlc_acids.ltx", S);
    else
    {
        const auto text = [&](LPCSTR key) {
            LPCSTR s = ini.line_exist(S, key) ? ini.r_string(S, key) : nullptr;
            return s && *s ? s : nullptr;
        };
        const auto num = [&](LPCSTR key, float usual, float lo, float hi) {
            LPCSTR s = text(key);
            return std::clamp(s ? float(atof(s)) : usual, lo, hi);
        };
        cfg.most = u32(num("most", float(cfg.most), 0.f, 512.f));
        cfg.dry = num("dry", cfg.dry, 1.f, 300.f);
        cfg.glow = num("glow", cfg.glow, 0.f, 5.f);
        cfg.glow_time = num("glow_time", cfg.glow_time, 0.1f, 300.f);
        cfg.flare = num("flare", cfg.flare, 0.f, 5.f);
        cfg.flare_time = num("flare_time", cfg.flare_time, 0.05f, 30.f);
        cfg.torch = num("torch", cfg.torch, 0.f, 5.f);
        cfg.gone = num("far", cfg.gone, 5.f, 40.f);
        if (LPCSTR s = text("torch_film"))
        {
            Fvector k;
            if (sscanf(s, "%f,%f,%f", &k.x, &k.y, &k.z) == 3)
                cfg.torch_film.set(std::clamp(k.x, 0.f, 5.f), std::clamp(k.y, 0.f, 5.f), std::clamp(k.z, 0.f, 5.f));
            else
                Msg("! [acid] [%s]: torch_film needs three numbers", S);
        }
        static constexpr LPCSTR KIND[] = {"boot", "paw", "hoof"};
        for (const auto& item : ini.r_section(S).Data)
        {
            if (strstr(item.first.c_str(), "foot_") != item.first.c_str() || !item.second.size())
                continue;
            string64 kind;
            float size = 0.f;
            const int n = sscanf(item.second.c_str(), "%63[^,],%f", kind, &size);
            const auto it = std::find_if(std::begin(KIND), std::end(KIND), [&](LPCSTR k) { return n == 2 && !xr_strcmp(k, kind); });
            if (it == std::end(KIND))
                Msg("! [acid] [%s]: %s needs boot, paw or hoof and its length", S, item.first.c_str());
            else
                s_nlc_print_shapes[item.first.c_str() + 5] = {ENlcPrint(it - std::begin(KIND)), std::clamp(size, 0.f, 1.5f)};
        }
    }
    nlc_prints_cfg() = cfg;
}

static void nlc_prints_start()
{
    if (!s_nlc_prints_read)
        nlc_prints_load(*pSettings);
}

void nlc_print_step(CEntityAlive* who, const Fvector& foot, bool left_foot, float film)
{
    nlc_prints_start();
    if (!nlc_prints_cfg().most || foot.distance_to(Device.vCameraPosition) > nlc_prints_cfg().gone + 10.f)
        return;
    SNlcPrint P;
    P.kind = eNlcPrintBoot;
    P.size = 0.3f;
    if (!smart_cast<CActor*>(who))
    {
        const auto it = s_nlc_print_shapes.find(READ_IF_EXISTS(pSettings, r_string, who->cNameSect(), "species", ""));
        if (it == s_nlc_print_shapes.end())
            return;
        P.kind = it->second.first;
        P.size = it->second.second;
        if (P.size < 0.02f)
            return;
    }
    collide::rq_result rq;
    if (!Level().ObjectSpace.RayPick(Fvector{foot.x, foot.y + 0.4f, foot.z}, Fvector{0.f, -1.f, 0.f}, 0.9f, collide::rqtStatic, rq, who))
        return;
    const CDB::TRI* tri = Level().ObjectSpace.GetStaticTris() + rq.element;
    const SGameMtl* mtl = GMLib.GetMaterialByIdx(tri->material);
    if (mtl && mtl->Flags.test(SGameMtl::flPassable)) // water, leaves
        return;
    const Fvector* V = Level().ObjectSpace.GetStaticVerts();
    P.up.mknormal(V[tri->verts[0]], V[tri->verts[1]], V[tri->verts[2]]);
    if (P.up.y < 0.f)
        P.up.invert();
    if (!_valid(P.up) || P.up.y < 0.5f)
        return;
    P.p.set(foot.x, foot.y + 0.4f - rq.range, foot.z);
    P.dir = who->XFORM().k;
    P.dir.y = 0.f;
    P.dir.mad(P.up, -P.dir.dotproduct(P.up));
    if (P.dir.square_magnitude() < 0.01f)
        return;
    P.dir.normalize();
    P.side = left_foot ? -1.f : 1.f;
    P.left = std::clamp(film, 0.f, 1.f);
    P.at = Device.fTimeGlobal;
    nlc_print_add(P);
}

extern void nlc_grass_eat(u32 id, const Fvector& at, float radius, float strength); // DetailManager_CACHE.cpp
extern void nlc_grass_frost(u32 id, const Fvector& at, float radius, float strength, float fuse, float gone, float back);

static xr_vector<CMosquitoBald*> s_nlc_baths; // the online ones with a section of nlc_acids.ltx

static xr_map<xr_string, SNlcAcid>& nlc_acids()
{
    static xr_map<xr_string, SNlcAcid> all;
    return all;
}

void SNlcAcid::load(CInifile& ini, LPCSTR section)
{
    const auto text = [&](LPCSTR key) { // a line without a value counts as none: the file is edited while the game runs
        LPCSTR s = ini.line_exist(section, key) ? ini.r_string(section, key) : nullptr;
        return s && *s ? s : nullptr;
    };
    const auto num = [&](LPCSTR key, float usual, float lo, float hi) {
        LPCSTR s = text(key);
        return std::clamp(s ? float(atof(s)) : usual, lo, hi);
    };
    speed.set(1.f, 1.f, 1.f);
    if (LPCSTR s = text("speed"); s && sscanf(s, "%f,%f,%f", &speed.x, &speed.y, &speed.z) != 3)
    {
        Msg("! [acid] [%s]: speed needs three numbers", section);
        speed.set(1.f, 1.f, 1.f);
    }
    for (float* s : {&speed.x, &speed.y, &speed.z})
        *s = std::clamp(*s, 0.2f, 1.f);
    fill = num("fill", 0.f, 0.f, 60.f);
    stick = num("stick", 0.f, 0.f, 300.f);
    burn = num("burn", 0.f, 0.f, 10.f);
    wound = num("wound", 0.f, 0.f, 10.f);
    wound_from = num("wound_from", 0.f, 0.f, 2.f);
    suit = num("suit", 0.f, 0.f, 20.f);
    outside.set(num("burn_outside", 0.f, 0.f, 1.f), num("wound_outside", 0.f, 0.f, 1.f));
    sprint = num("no_sprint", 2.f, 0.f, 2.f);
    splash = num("splash", 0.f, 0.f, 10.f);
    mobs = !text("mobs_carry") || !!ini.r_bool(section, "mobs_carry");
    look = num("look", 0.f, 0.f, 1.f);
    mobs_bite = num("mobs_bite", 1.f, 0.f, 5.f);
    blast_reach = num("blast_reach", 0.f, 0.f, 15.f);
    blast_burn = num("blast_burn", 0.f, 0.f, 10.f);
    blast_wound = num("blast_wound", 0.f, 0.f, 10.f);
    blast_mobs = num("blast_mobs", 0.f, 0.f, 1.f);
    blast_people = num("blast_people", 0.f, 0.f, 20.f);
    blast_empty = num("blast_empty", 0.f, 0.f, 600.f);
}

const SNlcAcid* nlc_acid(LPCSTR section)
{
    if (!section || !*section)
        return nullptr;
    auto& all = nlc_acids();
    if (const auto it = all.find(section); it != all.end())
        return &it->second;
    if (!pSettings->section_exist(section))
    {
        Msg("! [acid] there is no section [%s] in misc\\nlc_acids.ltx", section);
        return nullptr;
    }
    SNlcAcid& A = all[section]; // stays where it is, the zones keep the address
    A.load(*pSettings, section);
    return &A;
}

int nlc_acids_reload()
{
    string_path name;
    FS.update_path(name, "$game_config$", "misc\\nlc_acids.ltx");
    if (!FS.exist(name))
    {
        Msg("! [acid] %s is missing", name);
        return 0;
    }
    CInifile ini(name, TRUE, TRUE, FALSE);
    nlc_prints_load(ini);
    int n = 0;
    for (const auto& [section, lines] : ini.sections())
        if (strstr(section.c_str(), "nlc_acid_") == section.c_str())
        {
            nlc_acids()[section.c_str()].load(ini, section.c_str()); // also those no zone has asked for yet
            ++n;
        }
    return n;
}

void nlc_acid_blast(const Fvector& at, CObject* who)
{
    for (CMosquitoBald* Z : s_nlc_baths)
        if (at.distance_to_xz(Z->Position()) < 20.f)
            Z->nlc_blast(at, who);
}

bool nlc_acid_blast_test()
{
    CMosquitoBald* best = nullptr;
    const Fvector& eye = Device.vCameraPosition;
    for (CMosquitoBald* Z : s_nlc_baths)
        if (Z->m_nlc_acid->blast_reach > 0.f && Z->IsEnabled() && !Z->nlc_quiet() && Z->Position().distance_to(eye) < (best ? best->Position().distance_to(eye) : 30.f))
            best = Z;
    if (best)
        best->nlc_blast(best->nlc_fx_xform().c, Actor());
    return best != nullptr;
}

CMosquitoBald::CMosquitoBald(void)
{
    m_dwDeltaTime = 0;
    m_fHitImpulseScale = 1.f;

    m_bLastBlowoutUpdate = false;
}

CMosquitoBald::~CMosquitoBald(void) {}

void CMosquitoBald::Load(LPCSTR section)
{
    inherited::Load(section);

    m_nlc_launch = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_launch_height", 0.f), 0.f, 10.f);
    m_nlc_launch_mob = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_launch_height_mob", 0.f), 0.f, 10.f);
    m_nlc_throw_body = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_throw_height_body", m_nlc_throw), 0.f, 10.f);
    m_nlc_launch_land = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_launch_land", 0.f), 0.f, 0.9f);
    m_nlc_launch_again = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_launch_again", 4000);
    m_nlc_launch_wear = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_launch_art_wear", 0.f), 0.f, 0.05f);
    m_nlc_throw_lean = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_throw_lean", 0.f), 0.f, 2.f);
    m_nlc_launch_carry = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_launch_carry", 0.f), 0.f, 1.f);
    m_nlc_bolt_melt = u32(std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_bolt_melt_time", 0.f), 0.f, 60.f) * 1000.f);
    m_nlc_bolt_melt_ptcl = READ_IF_EXISTS(pSettings, r_string, section, "nlc_bolt_melt_particles", "");
    if (LPCSTR snd = READ_IF_EXISTS(pSettings, r_string, section, "nlc_bolt_melt_sound", nullptr); snd && *snd)
    {
        m_nlc_bolt_melt_snd.create(snd, st_Effect, sg_Undefined);
        nlc_sound_shape(m_nlc_bolt_melt_snd);
    }

    m_nlc_acid = nlc_acid(READ_IF_EXISTS(pSettings, r_string, section, "nlc_acid", ""));
    m_nlc_blast_ptcl = READ_IF_EXISTS(pSettings, r_string, section, "nlc_blast_particles", "");
    if (LPCSTR snd = READ_IF_EXISTS(pSettings, r_string, section, "nlc_blast_sound", nullptr); snd && *snd)
    {
        m_nlc_blast_snd.create(snd, st_Effect, sg_Undefined);
        nlc_sound_shape(m_nlc_blast_snd);
    }
    m_nlc_feed_time = std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_feed_time", 0.f), 0.f);
    m_nlc_eat_player = std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_eat_player", 7.f), 1.f);
    m_nlc_feed_sated = std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_feed_sated", 60.f), 0.f);
    m_nlc_feed_ptcl = READ_IF_EXISTS(pSettings, r_string, section, "nlc_feed_particles", "");

    m_nlc_wave = READ_IF_EXISTS(pSettings, r_string, section, "nlc_touch_wave_particles", "");
    m_nlc_touch = READ_IF_EXISTS(pSettings, r_string, section, "nlc_touch_particles", "");
    m_nlc_touch_light_range = std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_touch_light_range", 0.f), 0.f);
    if (pSettings->line_exist(section, "nlc_touch_light_color"))
        m_nlc_touch_light_color = pSettings->r_fvector3(section, "nlc_touch_light_color");
    m_nlc_items = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_dissolve_items", false);

    m_nlc_ice = READ_IF_EXISTS(pSettings, r_float, section, "nlc_ice", -1.f);
    if (m_nlc_ice >= 0.f)
    {
        m_nlc_ice = std::min(m_nlc_ice, 1.f);
        m_nlc_ice_ground = READ_IF_EXISTS(pSettings, r_string, section, "nlc_ice_ground_particles", "");
        m_nlc_ice_ground_soft = READ_IF_EXISTS(pSettings, r_string, section, "nlc_ice_ground_soft_particles", "");
        nlc_ice_sound_load(section, "nlc_ice_crack_sound", m_nlc_ice_crack);
        nlc_ice_sound_load(section, "nlc_ice_crack_mob_sound", m_nlc_ice_crack_mob);
        nlc_ice_sound_load(section, "nlc_ice_grow_sound", m_nlc_ice_grow);
        m_nlc_ice_chill = std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_ice_chill", 30.f), 0.f);
        m_nlc_ice_first = std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_ice_first", 0.f), 0.f);
        m_nlc_ice_again = std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_ice_again", 0.f), 0.f);
        m_nlc_ice_rain = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_ice_rain", 1.f), 0.f, 5.f);
        m_nlc_ice_rain_cold = std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_ice_rain_cold", 0.f), 0.f);
        m_nlc_ice_cold = std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_ice_cold", 1.f), 0.f);
        if (pSettings->line_exist(section, "nlc_ice_fog"))
            m_nlc_ice_fog = pSettings->r_fvector4(section, "nlc_ice_fog");
        m_nlc_ice_fog_time = std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_ice_fog_time", 4.5f), 0.5f);
        m_nlc_ice_slow = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_ice_slow", 8000);
        m_nlc_ice_fuse_mob = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_ice_fuse_mob", 600);
        m_nlc_ice_grip = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_ice_grip", 0.6f), 0.f, 0.9f);
        m_nlc_ice_catch_time = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_ice_catch_time", 800);
        m_nlc_ice_tear = std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_ice_tear", 1.1f), 0.1f);
        m_nlc_ice_reach = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_ice_reach", 1.f), 1.f, 2.f);
        m_nlc_ice_sneak = READ_IF_EXISTS(pSettings, r_s32, section, "nlc_ice_sneak", 0);
        m_nlc_ice_creep = std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_ice_creep", 6.f), 0.5f);
        nlc_ice_sound_load(section, "nlc_ice_step_sound", m_nlc_ice_step);
        if (pSettings->line_exist(section, "nlc_ice_statue_warns"))
            m_nlc_ice_warns = pSettings->r_fvector2(section, "nlc_ice_statue_warns");
    }

    m_nlc_fire = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_fire_time", 0);
    m_nlc_fire_first = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_fire_first", 0.6f), 0.f, 1.f);
    m_nlc_fire_bolt = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_fire_bolt", false);
    m_nlc_fire_rest = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_fire_rest_heat", 0.3f), 0.f, 1.f);
    m_nlc_fire_ground = READ_IF_EXISTS(pSettings, r_string, section, "nlc_fire_ground_particles", "");
    m_nlc_fire_hot = READ_IF_EXISTS(pSettings, r_string, section, "nlc_fire_hot_particles", "");
    m_nlc_fire_lick = READ_IF_EXISTS(pSettings, r_string, section, "nlc_fire_lick_particles", "");
    if (LPCSTR snd = READ_IF_EXISTS(pSettings, r_string, section, "nlc_fire_lick_sound", nullptr); snd && *snd)
    {
        m_nlc_fire_lick_snd.create(snd, st_Effect, sg_Undefined);
        nlc_sound_shape(m_nlc_fire_lick_snd);
    }
    m_nlc_fire_ground_grass = READ_IF_EXISTS(pSettings, r_string, section, "nlc_fire_ground_grass_particles", "");
    m_nlc_breath = std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_fire_breath", 0.f), 0.f);
    m_nlc_fire_light_range = std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_fire_light_range", 0.f), 0.f);
    if (pSettings->line_exist(section, "nlc_fire_light_color"))
        m_nlc_fire_light_color = pSettings->r_fvector3(section, "nlc_fire_light_color");
    if (m_nlc_fire && m_nlc_fire + NLC_FIRE_TAIL + m_dwBlowoutExplosionTime > (u32)m_StateTime[eZoneStateBlowout])
    {
        Msg("! [burner] section [%s]: nlc_fire_time does not fit into blowout_time", section);
        m_nlc_fire = 0;
    }
}

BOOL CMosquitoBald::net_Spawn(CSE_Abstract* DC)
{
    m_nlc_dying.clear();
    m_nlc_launch_last = 0;
    m_nlc_burnt.clear();
    m_nlc_fire_over = false;
    m_nlc_ice_fuse_end = m_StateTime[eZoneStateAwaking];
    m_nlc_ice_fuse = 0.f;
    m_nlc_ice_glaze = -1.f;
    m_nlc_ice_fog_wet = 0.f;
    m_nlc_lick_next = 0;
    m_nlc_heat = m_nlc_fire_rest;
    m_nlc_sated = 0;
    m_nlc_blast_at = 0;
    m_nlc_gas_glow = 1.f;
    m_nlc_meal = u16(-1);
    m_nlc_feed_next = 0;
    m_nlc_refused.clear();
    m_nlc_touching.clear();
    m_nlc_loose.clear();
    m_nlc_waves.fill(0);
    m_nlc_touch_light_left = 0.f;
    m_nlc_acid_seen = m_nlc_acid_hiss = 0;
    m_nlc_acid_air = false;
    m_nlc_ice_caught.clear();
    m_nlc_frost_on = false;
    if (!inherited::net_Spawn(DC))
        return FALSE;
    m_nlc_breath_at = float(ID() % 97) / 97.f; // neighbours do not breathe together ( the id is only set by the base class )
    if (m_nlc_acid)
        s_nlc_baths.push_back(this);
    return TRUE;
}

void CMosquitoBald::net_Destroy()
{
    s_nlc_baths.erase(std::remove(s_nlc_baths.begin(), s_nlc_baths.end(), this), s_nlc_baths.end());
    nlc_feed_stop(true);
    nlc_items_stop();
    nlc_frost_off();
    CParticlesObject::Destroy(m_nlc_feed_obj);
    CParticlesObject::Destroy(m_nlc_ground_obj);
    m_nlc_ice_crack.stop();
    m_nlc_ice_crack_mob.stop();
    m_nlc_ice_grow.stop();
    m_nlc_ice_cracks = 0;
    m_nlc_ice_grows = false;
    m_nlc_ice_doomed.clear();
    m_nlc_fire_light.destroy();
    m_nlc_touch_light.destroy();
    inherited::net_Destroy();
}

// The burnt patch with its glowing seams stays the same effect all the time; its colour is the heat: faint at rest, brighter with each swell,
// white hot in the fire, then it cools until shortly before the zone is armed again
void CMosquitoBald::nlc_fire_ground_update(u32 dt)
{
    if (!IsEnabled() && !nlc_asleep())
    {
        if (m_nlc_ground_obj)
            CParticlesObject::SoftRelease(m_nlc_ground_obj, 100);
        nlc_fire_light_update(0.f);
        return;
    }

    const float s = std::min(float(dt) * 0.001f, 1.f);
    float rest = m_nlc_fire_rest * (1.f + 0.9f * m_nlc_tug);
    if (m_nlc_breath > 0.f)
    {
        const float was = m_nlc_breath_at;
        m_nlc_breath_at += s / m_nlc_breath;
        if (was < 0.42f && m_nlc_breath_at >= 0.42f)
            m_nlc_beat_wait = 0; // the hot air lets go with the crest
        m_nlc_breath_at -= floorf(m_nlc_breath_at);
        float b = 0.5f - 0.5f * _cos(PI_MUL_2 * m_nlc_breath_at);
        b = b * b * (3.f - 2.f * b);
        rest = m_nlc_fire_rest * (0.55f + 0.9f * b);
    }
    float want = rest, rate = 4.f;
    if (nlc_fire_state() >= 1.f)
        want = 1.f, rate = 9.f;
    else if (m_eZoneState == eZoneStateBlowout && m_iStateTime > s32(m_dwBlowoutExplosionTime))
        want = 0.f, rate = 0.9f;
    else if (m_eZoneState == eZoneStateAccumulate)
    {
        const bool warm = m_StateTime[eZoneStateAccumulate] - m_iStateTime < s32(m_nlc_spent_warn);
        want = !warm ? 0.f : m_nlc_breath > 0.f ? rest : m_nlc_fire_rest * 1.2f;
        rate = !warm ? 0.9f : m_nlc_breath > 0.f ? 1.5f : 5.f;
    }
    if (nlc_asleep())
        want = rest * m_nlc_sleep, rate = 1.5f;
    else if (m_nlc_lick_next > Device.dwTimeGlobal)
        want = std::max(want, 0.7f);
    m_nlc_heat += (want - m_nlc_heat) * std::min(rate * s, 1.f);

    if (!m_nlc_ground_obj)
    {
        nlc_ground_measure();
        m_nlc_ground_obj = CParticlesObject::Create(*(m_nlc_ground_kind == eNlcGroundSoft && m_nlc_fire_ground_grass.size() ? m_nlc_fire_ground_grass : m_nlc_fire_ground), FALSE);
        nlc_fx_place(m_nlc_ground_obj);
        m_nlc_ground_obj->Play(false);
    }
    const float h = m_nlc_heat * (1.f - 0.4f * m_nlc_wet);
    m_nlc_ground_obj->nlc_set_color(h, h * _sqrt(h), h * h * _sqrt(h), 1.f); // dark red, orange, yellow
    nlc_fire_light_update(h);
}

void CMosquitoBald::nlc_fire_light_update(float heat)
{
    if (m_nlc_fire_light_range <= 0.f)
        return;
    const bool on = heat > 0.01f && Device.vCameraPosition.distance_to(Position()) < 60.f;
    if (!on)
    {
        if (m_nlc_fire_light && m_nlc_fire_light->get_active())
            m_nlc_fire_light->set_active(false);
        return;
    }
    if (!m_nlc_fire_light)
    {
        m_nlc_fire_light = ::Render->light_create();
        m_nlc_fire_light->set_shadow(false);
        m_nlc_fire_light->set_range(m_nlc_fire_light_range);
        m_nlc_fire_light->set_position(Fvector{0.f, 0.3f, 0.f}.add(nlc_fx_xform().c));
    }
    const Fvector& c = m_nlc_fire_light_color;
    m_nlc_fire_light->set_color(c.x * heat, c.y * heat, c.z * heat);
    m_nlc_fire_light->set_active(true);
}

// The Burner and a bolt: weaker ones go off, a strong one only answers with a small flame. Always the same, so it can be learned
void CMosquitoBald::feel_touch_new(CObject* O)
{
    inherited::feel_touch_new(O);

    const bool ice = m_nlc_ice >= 0.f;
    if ((!m_nlc_fire && !ice) || IgnoreAny || !IsEnabled() || m_eZoneState != eZoneStateIdle)
        return;
    CBolt* bolt = smart_cast<CBolt*>(O);
    if (!bolt || bolt->H_Parent())
        return;
    if (m_nlc_fire_bolt || ice)
    {
        SwitchZoneState(eZoneStateAwaking);
        m_nlc_by_bolt = ice;
    }
    else if (m_nlc_fire_lick.size() && Device.dwTimeGlobal >= m_nlc_lick_next)
    {
        m_nlc_lick_next = Device.dwTimeGlobal + 700;
        CParticlesObject* p = CParticlesObject::Create(*m_nlc_fire_lick, TRUE);
        nlc_fx_place(p, true);
        p->Play(false);
        m_nlc_fire_lick_snd.play_at_pos(nullptr, Position());
        m_nlc_beat_power = 1.f; // the light of a beat
        m_nlc_beat_left = m_nlc_beat_light_time;
        nlc_fire_glow(bolt);
    }
}

void CMosquitoBald::nlc_fire_glow(CPhysicsShellHolder* obj)
{
    if (m_nlc_fire_hot.size() && obj->Visual())
        obj->StartParticles(m_nlc_fire_hot, Fvector{0.f, 1.f, 0.f}, ID());
}

float CMosquitoBald::nlc_fire_state() const
{
    if (!m_nlc_fire)
        return -1.f;
    const s32 t = m_iStateTime - s32(m_dwBlowoutExplosionTime);
    if (m_eZoneState != eZoneStateBlowout || t <= 0)
        return 0.f;
    return std::clamp(1.f - float(t - s32(m_nlc_fire)) / 1000.f, 0.f, 1.f);
}

// Fire that is seen burns ( docs/ANOMALY_VISUALS_DESIGN.md 5.2b ): the first touch costs nlc_fire_first of the zone's damage, whenever it
// comes; the rest is spread evenly over the burn and only for those inside. From the first moment to the end: exactly the zone's damage
void CMosquitoBald::nlc_fire_update()
{
    const s32 t = m_iStateTime - s32(m_dwBlowoutExplosionTime);
    if (!IsEnabled() || m_eZoneState != eZoneStateBlowout || t <= 0)
    {
        m_nlc_burnt.clear();
        m_nlc_fire_over = false;
        return;
    }

    if (m_pLight && m_pLight->get_active()) // it flickers and goes out with the flames
    {
        const float s = float(t) * 0.001f, out = std::clamp(1.f - float(t - s32(m_nlc_fire)) / float(NLC_FIRE_TAIL), 0.f, 1.f);
        const float k = std::min(s / 0.12f, 1.f) * out * (0.80f + 0.12f * _sin(s * 31.f) * _sin(s * 13.f) + 0.08f * _sin(s * 47.f + 1.f));
        m_pLight->set_color(m_LightColor.r * k, m_LightColor.g * k, m_LightColor.b * k);
        m_pLight->set_range(std::max(m_fLightRange * (0.75f + 0.25f * k), 0.1f));
    }

    if (m_nlc_fire_over || Device.dwPrecacheFrame)
        return;
    const s32 end = s32(m_nlc_fire + NLC_FIRE_TAIL), now = std::min(t, end);
    m_nlc_fire_over = t >= end;

    Fvector P;
    XFORM().transform_tiny(P, CFORM()->getSphere().P);
    for (SNlcBurnt& b : m_nlc_burnt)
        b.inside = false;
    for (SZoneObjectInfo& io : m_ObjectInfoMap)
    {
        CPhysicsShellHolder* obj = smart_cast<CPhysicsShellHolder*>(io.object);
        if (!obj || obj->getDestroy())
            continue;
        auto it = std::find_if(m_nlc_burnt.begin(), m_nlc_burnt.end(), [&](const SNlcBurnt& b) { return b.id == obj->ID(); });
        const bool first = it == m_nlc_burnt.end();
        if (io.zone_ignore)
        {
            if (first && smart_cast<CBolt*>(obj))
            {
                m_nlc_burnt.push_back({obj->ID(), now, 0.f, true});
                nlc_fire_glow(obj);
            }
            continue;
        }
        if (const CEntityAlive* E = smart_cast<CEntityAlive*>(obj); E && !E->g_Alive())
            continue;

        float power = Power(std::max(obj->Position().distance_to(P) - obj->Radius(), 0.f));
        if (power <= 0.01f)
            continue;
        if (!first)
        {
            it->inside = true;
            if (now - it->last < NLC_FIRE_TICK && !m_nlc_fire_over)
                continue;
        }
        if (first)
        {
            power *= m_nlc_fire_first;
            m_nlc_burnt.push_back({obj->ID(), now, power, true});
        }
        else
        {
            power *= (1.f - m_nlc_fire_first) * float(now - it->last) / float(end);
            it->last = now;
            it->sum += power;
            if (m_nlc_fire_over && obj->cast_actor())
                nlc_zone_msg("~ [burner] %s: the player stayed to the end, hit power %.2f in all", cName().c_str(), it->sum);
        }
        io.total_damage += power;
        io.hit_num++;
        CreateHit(obj->ID(), ID(), Fvector{0.f, 1.f, 0.f}, power, 0, Fvector{0.f, 0.f, 0.f},
                  first ? m_fHitImpulseScale * power * obj->GetMass() : 0.f, m_eHitTypeBlowout); // no impulse: a tick, see CActor::Hit
        if (first)
        {
            PlayHitParticles(obj);
            if (obj->cast_actor())
                nlc_zone_msg("~ [burner] %s: the player caught fire after %d ms of %d, hit power %.2f now, %.2f more if he stays", cName().c_str(), now, end, power,
                    m_nlc_fire_first > 0.f ? power / m_nlc_fire_first * (1.f - m_nlc_fire_first) * float(end - now) / float(end) : 0.f);
        }
    }
    for (SNlcBurnt& b : m_nlc_burnt)
        if (!b.inside)
            b.last = now; // who comes back does not pay for the time outside

    if (m_nlc_fire_over)
        StopBlowoutLight(); // far away the base class counts its time too slowly and would light it again
}

void CMosquitoBald::nlc_frost_off()
{
    if (!m_nlc_frost_on)
        return;
    m_nlc_frost_on = false;
    nlc_grass_eat(ID(), Position(), 0.f, 0.f);
    nlc_grass_frost(ID(), Position(), 0.f, 0.f, 0.f, 0.f, 0.f);
}

static float nlc_ice_smooth(float a, float b, float x)
{
    const float t = std::clamp((x - a) / (b - a), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

// The fog as haze ( ssfx_haze.h, haze_ice ): lies thin and creeps outwards, is drawn in by the fuse; the burst rolls it out thick and flat, it sinks and
// is gone after nlc_ice_fog_time; then the new one comes with the rime, from the middle. Without the haze the particles do the same. age: s since the burst, below 0 = none
void CMosquitoBald::nlc_ice_fog(float fuse, float back, float age)
{
    const float R = std::min(CFORM()->getSphere().R, 8.f);
    const float rest = m_nlc_ice_fog.x * (1.f + 0.18f * _sin(Device.fTimeGlobal * 1.4f + float(ID() % 64)));
    float d, h, f, creep = 0.10f + 0.08f * m_nlc_ice;
    if (age < 0.f)
    {
        const float in = nlc_ice_smooth(0.f, 0.85f, fuse);
        d = rest * (1.f + 0.5f * in);
        h = m_nlc_ice_fog.z * (1.f - 0.2f * in);
        f = R * (0.98f - 0.35f * in);
    }
    else
    {
        const float T = m_nlc_ice_fog_time, out = 1.f - std::exp(-age * 3.4f);
        d = m_nlc_ice_fog.y * nlc_ice_smooth(0.f, 0.10f, age) * (1.f - nlc_ice_smooth(T * 0.35f, T + 0.3f, age));
        h = m_nlc_ice_fog.w * (0.45f + 0.55f * out) * (1.f - 0.45f * nlc_ice_smooth(0.8f, T, age));
        f = R * (0.08f + (0.5f + 0.5f * m_nlc_ice_reach) * out) + 0.05f * std::min(age, T); // as far as it catches somebody ( nlc_ice_ring )
        creep += 1.6f * std::exp(-age * 2.2f);
        const float k = nlc_ice_smooth(0.25f, 1.f, back), n = rest * k;
        if (n > 0.f)
        {
            const float w = n / (n + d); // the old one goes over into the new one
            d += n * (1.f - 0.5f * std::min(1.f, d));
            h = h * (1.f - w) + m_nlc_ice_fog.z * w;
            f = f * (1.f - w) + R * 0.98f * (0.35f + 0.65f * k) * w;
        }
    }
    m_nlc_ice_fog_wet += (std::min(m_nlc_wet, 1.f) - m_nlc_ice_fog_wet) * std::min(Device.fTimeDelta * 1.2f, 1.f);
    d *= 1.f + 0.3f * m_nlc_ice_fog_wet; // rain makes it thicker
    nlc_haze_shape(ID(), f + 0.7f, h, d, creep, m_nlc_shade);
}

constexpr float NLC_ICE_LIMIT_NEVER = 6.f; // of those that never freeze to death: how frosted they look, and their bodies freeze through at it
static float nlc_ice_limit(const CCustomMonster* M)
{
    const LPCSTR species = READ_IF_EXISTS(pSettings, r_string, M->cNameSect(), "species", "");
    return pSettings->line_exist("nlc_ice_limits", species) ? pSettings->r_float("nlc_ice_limits", species) : READ_IF_EXISTS(pSettings, r_float, "nlc_ice_limits", "default", 4.f);
}

// ( docs/ANOMALY_VISUALS_DESIGN.md 5.12e C ) a creature that runs through is outside again long before the time the player gets: under a living one the ice
// cracks faster, also when it steps in later, and holds it more and more
void CMosquitoBald::nlc_ice_fuse_update(u32 dt)
{
    bool mob = false;
    for (const SZoneObjectInfo& io : m_ObjectInfoMap)
    {
        CCustomMonster* M = io.zone_ignore ? nullptr : smart_cast<CCustomMonster*>(io.object);
        if (!M || !M->g_Alive() || M->getDestroy())
            continue;
        mob = true;
        const u16 id = M->ID();
        auto it = std::find_if(m_nlc_ice_doomed.begin(), m_nlc_ice_doomed.end(), [id](const SNlcDoomed& d) { return d.id == id; });
        if (it == m_nlc_ice_doomed.end())
        {
            LPCSTR why = "";
            const bool dead = nlc_ice_kills(M, why, nlc_ice_cold_now());
            it = m_nlc_ice_doomed.insert(it, {id, dead});
        }
        // down to a fifth when it will freeze to death, else by how much of its limit it will have
        const float limit = nlc_ice_limit(M), share = std::min((M->nlc_cold_points() + nlc_ice_cold_now()) / (limit > 0.f ? limit : NLC_ICE_LIMIT_NEVER), 1.f);
        M->nlc_cold_grip((it->dead ? 0.8f : m_nlc_ice_grip * (0.35f + 0.65f * share)) * m_nlc_ice_fuse, it->dead);
    }
    // it cracks: a creature steps in later, then the short rise takes over
    if (const int want = mob && m_nlc_ice_crack_mob._handle() ? 2 : 1; want > m_nlc_ice_cracks)
    {
        m_nlc_ice_cracks = want;
        if (ref_sound& snd = want == 2 ? m_nlc_ice_crack_mob : m_nlc_ice_crack; snd._handle())
            snd.play_at_pos(nullptr, nlc_fx_xform().c);
        (want == 2 ? m_nlc_ice_crack_mob_vol : m_nlc_ice_crack_vol) = 1.f;
    }
    if (m_nlc_ice_cracks == 2)
        nlc_ice_fade(m_nlc_ice_crack, m_nlc_ice_crack_vol, dt);
    if (mob && m_nlc_ice_fuse_mob)
        m_nlc_ice_fuse_end = std::min(m_nlc_ice_fuse_end, m_iStateTime + s32(m_nlc_ice_fuse_mob));
    const s32 left = m_nlc_ice_fuse_end - (m_iStateTime - s32(dt));
    m_nlc_ice_fuse = left > s32(dt) ? m_nlc_ice_fuse + (1.f - m_nlc_ice_fuse) * float(dt) / float(left) : 1.f; // the cracks run faster then, they do not jump
}

void CMosquitoBald::nlc_ice_sound_load(LPCSTR section, LPCSTR key, ref_sound& snd)
{
    if (LPCSTR name = READ_IF_EXISTS(pSettings, r_string, section, key, nullptr); name && *name)
    {
        snd.create(name, st_Effect, sg_Undefined);
        nlc_sound_shape(snd);
    }
}

// what still plays goes within a sixth of a second
void CMosquitoBald::nlc_ice_fade(ref_sound& snd, float& vol, u32 dt)
{
    if (!snd._feedback())
        return;
    vol -= float(dt) / 160.f;
    if (vol > 0.f)
        snd.set_volume(vol);
    else
        snd.stop();
}

bool CMosquitoBald::AwakingState()
{
    if (m_nlc_ice < 0.f || m_iStateTime < m_nlc_ice_fuse_end)
        return m_nlc_ice < 0.f && inherited::AwakingState();
    SwitchZoneState(eZoneStateBlowout);
    return true;
}

// the wave of cold rolls outwards for a moment: whoever comes in meanwhile is caught as well, everybody once per burst
void CMosquitoBald::nlc_ice_catch_all()
{
    if (Device.dwPrecacheFrame)
        return;
    for (u32 i = 0; i < m_ObjectInfoMap.size(); ++i)
    {
        CPhysicsShellHolder* obj = m_ObjectInfoMap[i].zone_ignore ? nullptr : smart_cast<CPhysicsShellHolder*>(m_ObjectInfoMap[i].object);
        if (obj && !obj->getDestroy())
            nlc_ice_catch(obj);
    }
}

// ... and beyond its edge, where the front has got by now. Not through walls
void CMosquitoBald::nlc_ice_ring(float age)
{
    if (m_nlc_ice_reach <= 1.f || age < 0.12f || Device.dwPrecacheFrame)
        return;
    Fvector C;
    Center(C);
    const float R = CFORM()->getSphere().R, front = R * (1.f + (m_nlc_ice_reach - 1.f) * std::min((age - 0.12f) / 0.4f, 1.f));
    xr_vector<CObject*> near_by;
    Level().ObjectSpace.GetNearest(near_by, C, front + 1.f, this);
    const Fvector from = Fvector{0.f, 0.6f, 0.f}.add(nlc_fx_xform().c);
    for (CObject* O : near_by)
    {
        CEntityAlive* E = smart_cast<CEntityAlive*>(O);
        if (!E || E->getDestroy() || !E->g_Alive() || E->Position().distance_to_xz(C) > front || _abs(E->Position().y - C.y) > R)
            continue;
        if (nlc_visible_body(E) || !E->IsVisibleForZones() || nlc_zone_spares(E) || std::find(m_nlc_ice_caught.begin(), m_nlc_ice_caught.end(), E->ID()) != m_nlc_ice_caught.end() ||
            std::any_of(m_ObjectInfoMap.begin(), m_ObjectInfoMap.end(), [E](const SZoneObjectInfo& io) { return io.object == E; }))
            continue;
        Fvector to;
        E->Center(to);
        to.sub(from);
        const float dist = to.magnitude();
        collide::rq_result rq;
        if (dist > 0.3f && Level().ObjectSpace.RayPick(from, to.div(dist), dist - 0.2f, collide::rqtStatic, rq, nullptr))
            continue;
        nlc_ice_catch(E, true);
    }
}

bool CMosquitoBald::nlc_sets_off(const SZoneObjectInfo& io) const
{
    if (m_nlc_ice < 0.f || !m_nlc_ice_sneak || m_nlc_ice_heard)
        return true;
    const CActor* A = smart_cast<const CActor*>(io.object);
    return !A || !A->g_Alive();
}

// How the player moves on it: 0 quiet, 1 the ice complains, 2 it goes off. Who stands still is quiet, in whatever posture
static int nlc_ice_steps(const CActor* A, bool any_crouch)
{
    const u32 st = A->MovingState();
    if (st & (mcJump | mcSprint | mcLanding2))
        return 2;
    if (st & (mcFall | mcLanding)) // for a moment after every bump in the ground
        return 1;
    if (!(st & mcAnyMove))
        return 0;
    const bool fast = isActorAccelerated(st, A->IsZoomAimingMode());
    if (st & mcCrouch)
        return any_crouch || !fast ? 0 : 1;
    return any_crouch && !fast ? 1 : 2;
}

void CMosquitoBald::nlc_ice_crack_under(CActor* A)
{
    if (!m_nlc_ice_step._handle())
        return;
    m_nlc_ice_step_at = Device.dwTimeGlobal + 450;
    float volume = 0.55f + 0.45f * m_nlc_ice_noise, pitch = ::Random.randF(0.93f, 1.08f);
    Fvector at = A->Position();
    m_nlc_ice_step.play_no_feedback(nullptr, 0, 0, &at, &volume, &pitch);
}

void CMosquitoBald::nlc_ice_listen(u32 dt)
{
    if (!m_nlc_ice_sneak)
        return;
    const float s = float(dt) * 0.001f;
    CActor* A = Actor();
    const bool inside = A && A->g_Alive() && m_eZoneState == eZoneStateIdle &&
        std::any_of(m_ObjectInfoMap.begin(), m_ObjectInfoMap.end(), [A](const SZoneObjectInfo& io) { return io.object == A && !io.zone_ignore; });
    if (!inside)
    {
        m_nlc_ice_noise = 0.f;
        m_nlc_ice_heard = m_nlc_ice_crouched = false;
        m_nlc_ice_inside = std::max(m_nlc_ice_inside - 2.f * s, 0.f);
        if (m_nlc_ice_inside <= 0.f)
            m_nlc_ice_crept = false;
        return;
    }
    const int step = nlc_ice_steps(A, m_nlc_ice_sneak > 1);
    if (step == 2)
        m_nlc_ice_noise = 1.f;
    else
    {
        // to stand up costs half of it: once is safe, up and down again and again is not
        const bool crouches = !!(A->MovingState() & mcCrouch), rises = m_nlc_ice_crouched && !crouches;
        m_nlc_ice_noise = std::clamp(m_nlc_ice_noise + (step ? s : -0.35f * s) + (rises ? 0.5f : 0.f), 0.f, 1.f);
        if (rises || (step && Device.dwTimeGlobal > m_nlc_ice_step_at)) // twice before it is too late
            nlc_ice_crack_under(A);
    }
    m_nlc_ice_crouched = !!(A->MovingState() & mcCrouch);
    if (m_nlc_ice_noise >= 1.f)
        m_nlc_ice_heard = true;
    // the cold gets to him all the same. In a warm suit after twice the time at most, more is not worth counting
    m_nlc_ice_inside = std::min(m_nlc_ice_inside + s, 2.5f * m_nlc_ice_creep);
    if (m_nlc_ice_crept || m_nlc_ice_inside < m_nlc_ice_creep || Device.dwTimeGlobal < m_nlc_ice_ask)
        return;
    m_nlc_ice_ask = Device.dwTimeGlobal + 500;
    luabind::functor<bool> crept;
    if (ai().script_engine().functor("sivol_chill.crept", crept))
        m_nlc_ice_crept = crept(m_nlc_ice, m_nlc_ice_chill * nlc_ice_rain_k(), m_nlc_ice_inside / m_nlc_ice_creep);
    else
    {
        Msg("! [ice] sivol_chill.crept is missing: whoever steals through is not chilled");
        m_nlc_ice_crept = true;
    }
    if (m_nlc_ice_crept)
        nlc_zone_msg("~ [ice] %s: the cold gets to %s after %.1f s", cName().c_str(), A->cName().c_str(), m_nlc_ice_inside);
}

// 5.11g: rain freezes on it to a glaze. m_nlc_wet: what falls on the zone itself, none under a roof ( nlc_rain_update )
float CMosquitoBald::nlc_ice_glaze_update(u32 dt)
{
    if (m_nlc_ice_glaze < 0.f) // it has rained here before anybody came
        m_nlc_ice_glaze = m_nlc_wet = nlc_rain_here();
    const float s = float(dt) * 0.001f;
    const float most = std::clamp(m_nlc_wet, 0.f, 1.f); // a few drops through a hole in the roof never make a full one
    m_nlc_ice_glaze = m_nlc_ice_glaze < most ? std::min(m_nlc_ice_glaze + s / 25.f, most) : std::max(m_nlc_ice_glaze - s / 30.f, most);
    return m_nlc_ice_glaze;
}

// The ground shows what the zone is about to do: cracks run outward while the fuse burns, the burst tears the crust off from the middle outwards, then it is
// wet and dark and the rime grows back the same way; when it is at the edge the zone is armed again
void CMosquitoBald::nlc_ice_update(u32 dt)
{
    if (m_eZoneState != eZoneStateAwaking)
    {
        m_nlc_ice_fuse_end = m_StateTime[eZoneStateAwaking];
        m_nlc_ice_fuse = 0.f;
        m_nlc_ice_cracks = 0;
        m_nlc_ice_doomed.clear();
        nlc_ice_fade(m_nlc_ice_crack, m_nlc_ice_crack_vol, dt);
        nlc_ice_fade(m_nlc_ice_crack_mob, m_nlc_ice_crack_mob_vol, dt);
    }
    if (!IsEnabled())
        return;
    nlc_ice_listen(dt);

    float fuse = 0.f, gone = 0.f, back = 0.f, age = -1.f;
    const float t = float(m_iStateTime);
    if (m_eZoneState == eZoneStateAwaking)
    {
        nlc_ice_fuse_update(dt);
        fuse = m_nlc_ice_fuse;
    }
    else if (m_eZoneState == eZoneStateBlowout)
    {
        fuse = 1.f;
        age = (t - float(m_dwBlowoutExplosionTime)) * 0.001f;
        gone = (1.f - expf(-1.1f * std::clamp(age / m_nlc_ice_tear, 0.f, 1.f))) / (1.f - expf(-1.1f));
        if (age >= 0.f && age * 1000.f <= float(m_nlc_ice_catch_time))
        {
            nlc_ice_catch_all();
            nlc_ice_ring(age);
        }
    }
    else if (m_eZoneState == eZoneStateAccumulate)
    {
        gone = 1.f; // no fuse any more: what comes back is the rime at rest and nothing else ( 5.12g A )
        age = (t + float(m_StateTime[eZoneStateBlowout]) - float(m_dwBlowoutExplosionTime)) * 0.001f;
        back = std::clamp((t / float(std::max(m_StateTime[eZoneStateAccumulate], 1)) - 0.35f) / 0.65f, 0.f, 1.f);
    }
    if (back <= 0.f)
        m_nlc_ice_grows = false;
    else if (!m_nlc_ice_grows)
    {
        m_nlc_ice_grows = true;
        if (m_nlc_ice_grow._handle() && back < 0.2f)
            m_nlc_ice_grow.play_at_pos(nullptr, nlc_fx_xform().c);
    }
    if (m_eZoneState == eZoneStateIdle || m_eZoneState == eZoneStateAwaking)
        m_nlc_ice_caught.clear();

    if (m_nlc_ice_ground.size())
    {
        if (!m_nlc_ground_obj)
        {
            nlc_ground_measure();
            m_nlc_ground_obj = CParticlesObject::Create(*(m_nlc_ground_kind == eNlcGroundSoft && m_nlc_ice_ground_soft.size() ? m_nlc_ice_ground_soft : m_nlc_ice_ground), FALSE);
            nlc_fx_place(m_nlc_ground_obj);
            m_nlc_ground_obj->Play(false);
        }
        m_nlc_ground_obj->nlc_set_color(fuse, gone, back, 1.f);
        m_nlc_ground_obj->nlc_set_touch({}, nlc_ice_glaze_update(dt)); // nlc_ptcl_touch.w of nlc_ice.h
    }

    const Fvector at = nlc_fx_xform().c;
    const float R = std::min(CFORM()->getSphere().R, 8.f);
    if (!m_nlc_frost_on)
    {
        m_nlc_frost_on = true;
        nlc_grass_eat(ID(), at, R, -1.f - m_nlc_ice); // below 0: frost instead of eaten
    }
    nlc_grass_frost(ID(), at, R, m_nlc_ice, fuse, gone, back);
    nlc_ice_fog(fuse, back, age);
}

// 5.12d E: does its kind keep standing when it freezes to death?
static bool nlc_ice_statue(const CCustomMonster* M)
{
    const LPCSTR species = READ_IF_EXISTS(pSettings, r_string, M->cNameSect(), "species", ""), list = READ_IF_EXISTS(pSettings, r_string, "nlc_ice_statue", "species", "");
    string128 one;
    for (int i = 0, n = _GetItemCount(list); i < n; ++i)
        if (!_stricmp(_GetItem(list, i, one), species))
            return true;
    return false;
}

// Bodies ( docs/ANOMALY_VISUALS_DESIGN.md 5.12e D ): one that is frozen through is left alone and does not thaw while it lies inside. Any other sets the zone off
// until it is. One that lay here when it came online ( a loaded game ) was frozen then already
void CMosquitoBald::nlc_look_at(SZoneObjectInfo& io)
{
    if (m_nlc_ice < 0.f)
        return;
    CCustomMonster* M = smart_cast<CCustomMonster*>(io.object);
    if (!M || M->g_Alive())
        return;
    io.zone_ignore = true;
    if (IgnoreAny || (io.small_object && IgnoreSmall) || nlc_zone_ambient(M) || M->nlc_eat_at() >= 0.f)
        return;
    if (!M->nlc_cold_through() && M->nlc_lay_here())
    {
        const float limit = nlc_ice_limit(M);
        M->nlc_cold_add(100.f, limit > 0.f ? limit : NLC_ICE_LIMIT_NEVER, 0, true);
        nlc_zone_msg("~ [ice] %s: the body of [%s] lay here, frozen through", cName().c_str(), M->cName().c_str());
    }
    if (M->nlc_cold_through())
        M->nlc_cold_keep();
    else
        io.zone_ignore = false;
}

u32 CMosquitoBald::nlc_statues(const Fvector* from) const
{
    u32 count = 0;
    if (m_nlc_ice < 0.f || m_nlc_ice_warns.y <= 0.f)
        return 0;
    for (const SZoneObjectInfo& io : m_ObjectInfoMap)
    {
        CCustomMonster* M = smart_cast<CCustomMonster*>(io.object);
        if (!M || M->getDestroy() || M->g_Alive())
            continue;
        const CCharacterPhysicsSupport* support = M->character_physics_support();
        if (!support || !support->nlc_statue() || support->nlc_statue_gone())
            continue;
        if (from)
        {
            Fvector to;
            M->Center(to);
            to.sub(*from);
            const float dist = to.magnitude();
            collide::rq_result rq;
            if (dist > 0.5f && Level().ObjectSpace.RayPick(*from, to.div(dist), dist - 0.3f, collide::rqtStatic, rq, nullptr))
                continue;
        }
        ++count;
    }
    return count;
}

void CMosquitoBald::nlc_ice_freeze_body(CCustomMonster* M)
{
    if (M->nlc_cold_through())
        return;
    const float want = nlc_ice_limit(M), limit = want > 0.f ? want : NLC_ICE_LIMIT_NEVER, have = M->nlc_cold_points(), cold = nlc_ice_cold_now();
    const bool through = have + cold > limit - 0.01f;
    M->nlc_cold_add(cold, limit, 0, through);
    nlc_zone_msg("~ [ice] %s caught the body of [%s]: cold %.1f + %.1f of %.0f%s", cName().c_str(), M->cName().c_str(), have, cold, limit,
                 through ? ", frozen through, it is left alone now" : "");
}

// will the next burst freeze it to death? why = who forbids it
bool CMosquitoBald::nlc_ice_kills(CCustomMonster* M, LPCSTR& why, float cold)
{
    const float limit = nlc_ice_limit(M);
    if (limit <= 0.f || M->nlc_cold_points() + cold <= limit - 0.01f)
        return false;
    luabind::functor<LPCSTR> ask;
    why = ai().script_engine().functor("sivol_anom_effects.why_not_frozen", ask) ? ask(M->lua_game_object()) : "sivol_anom_effects.why_not_frozen is missing";
    return !why || !*why;
}

// Points of cold ( docs/ANOMALY_VISUALS_DESIGN.md 5.12d D ): slower, frosted, and at the limit of its kind it is dead, whatever its immunities say.
// A limit of 0 = never. Whom a story needs is asked in the scripts and only slowed
float CMosquitoBald::nlc_ice_freeze(CCustomMonster* M, float cold, float share)
{
    const float limit = nlc_ice_limit(M);
    const float have = M->nlc_cold_points();
    LPCSTR why = "";
    const bool dead = nlc_ice_kills(M, why, cold);
    M->nlc_cold_add(cold, limit > 0.f ? limit : NLC_ICE_LIMIT_NEVER, m_nlc_ice_slow, dead);

    const float power = dead ? -1.f : nlc_share_power(M, std::max(m_nlc_mob_damage, 0.f) * share * nlc_ice_rain_k());
    nlc_zone_msg("~ [ice] %s caught [%s]%s: cold %.1f + %.1f of %.0f, %s%s%s", cName().c_str(), M->cName().c_str(), share < 1.f ? " beyond its edge" : "", have, cold, limit,
                 dead ? "frozen to death" : "slowed", why && *why ? ", not killed: " : "", why ? why : "");
    return power;
}

// ring: beyond the edge, a point of cold less and a fifth of the damage
void CMosquitoBald::nlc_ice_catch(CPhysicsShellHolder* obj, bool ring)
{
    CEntityAlive* E = smart_cast<CEntityAlive*>(obj);
    if (!E || std::find(m_nlc_ice_caught.begin(), m_nlc_ice_caught.end(), obj->ID()) != m_nlc_ice_caught.end())
        return;
    CCustomMonster* mob = smart_cast<CCustomMonster*>(E);
    if (mob ? mob->nlc_cold_stiff() : !E->g_Alive()) // it freezes to death already
        return;
    m_nlc_ice_caught.push_back(obj->ID());

    const float cold = ring ? std::max(nlc_ice_cold_now() - 1.f, 0.5f) : nlc_ice_cold_now(), share = ring ? 0.2f : 1.f;
    float power = 0.f;
    if (!E->g_Alive())
        nlc_ice_freeze_body(smart_cast<CCustomMonster*>(E));
    else if (CActor* A = smart_cast<CActor*>(E))
    {
        luabind::functor<bool> caught;
        bool again = false;
        if (ai().script_engine().functor("sivol_chill.caught", caught))
            again = caught(m_nlc_ice, m_nlc_ice_chill * (ring ? 0.6f : 1.f) * nlc_ice_rain_k()); // the wet suit freezes: sivol_rain.freeze
        else
            Msg("! [ice] sivol_chill.caught is missing: the player is not chilled");
        power = (again ? m_nlc_ice_again : m_nlc_ice_first) * share * nlc_ice_rain_k();
        if (CCharacterPhysicsSupport* support = A->character_physics_support(); support && support->nlc_stands())
            support->nlc_statue_want(); // if this hit kills him
        nlc_zone_msg("~ [ice] %s caught %s%s, %s, hit power %.2f ( x %.2f for the rain )", cName().c_str(), A->cName().c_str(), ring ? " beyond its edge" : "", again ? "chilled already" : "the first time", power, nlc_ice_rain_k());
    }
    else if (CCustomMonster* M = smart_cast<CCustomMonster*>(E)) // a mutant or a stalker
    {
        power = nlc_ice_freeze(M, cold, share);
        if (CBaseMonster* B = smart_cast<CBaseMonster*>(M); B && nlc_detect_attention())
            nlc_learn_pack(B, power >= 0.f);
    }

    if (power < 0.f)
    {
        // 5.12h B: it stiffens first, the more its kind can take the longer. Caught in the air it falls as a block at once
        CCharacterPhysicsSupport* support = E->character_physics_support();
        const bool statue = support && nlc_ice_statue(mob);
        const u16 killer = m_owner_id != u32(-1) ? u16(m_owner_id) : ID();
        if (support && support->nlc_stands())
            mob->nlc_cold_stiffen(u32(std::clamp(300.f * nlc_ice_limit(mob) / std::max(cold, 0.1f), 200.f, 1200.f)), killer, statue);
        else
        {
            if (statue)
                support->nlc_statue_want();
            E->KillEntity(killer);
        }
    }
    else if (power > 0.f)
        CreateHit(obj->ID(), ID(), Fvector{0.f, 1.f, 0.f}, power, 0, Fvector{0.f, 0.f, 0.f}, 0.f, m_eHitTypeBlowout);
    PlayHitParticles(obj);
}

void CMosquitoBald::nlc_disabled()
{
    nlc_frost_off();
    nlc_feed_stop(false);
    nlc_items_stop();
    if (m_nlc_ground_obj && !nlc_asleep())
        CParticlesObject::SoftRelease(m_nlc_ground_obj, 100);
    m_nlc_ice_crack.stop();
    m_nlc_ice_crack_mob.stop();
    m_nlc_ice_grow.stop();
    m_nlc_ice_glaze = -1.f;
    if (m_nlc_fire_light) // far away nothing updates a disabled zone any more
        m_nlc_fire_light->set_active(false);
    if (m_nlc_touch_light)
        m_nlc_touch_light->set_active(false);
    m_nlc_touch_light_left = 0.f;
    m_nlc_touching.clear();
    m_nlc_burnt.clear();
    m_nlc_fire_over = false;
}

float CMosquitoBald::nlc_above_film(const Fvector& at)
{
    const Fmatrix& G = nlc_fx_xform();
    return Fvector().sub(at, G.c).dotproduct(G.j);
}

// The player: CActor::nlc_film_update does the rest, it goes on when he is outside. Creatures are slowed here, their bites are the zone's normal hits ( Affect )
void CMosquitoBald::nlc_film_update()
{
    if (nlc_film())
        nlc_prints_start(); // its light in the torch is in the same section
    if (nlc_quiet())
        return;
    const SNlcAcid& acid = *m_nlc_acid;
    const Fvector C = nlc_fx_xform().c;
    const float R = std::max(CFORM()->getSphere().R, 0.1f);
    for (SZoneObjectInfo& io : m_ObjectInfoMap)
    {
        CEntityAlive* E = smart_cast<CEntityAlive*>(io.object);
        if (!E || E->getDestroy() || !E->g_Alive())
            continue;
        const float high = nlc_above_film(E->Position()), place = 1.f - std::min(E->Position().distance_to_xz(C) / R, 1.f);
        if (CActor* A = smart_cast<CActor*>(E))
        {
            if (A->Holder())
                continue;
            if (high <= 1.2f && E->Position().distance_to_xz(C) < R + 0.2f) // it lets go of him a moment late
                A->nlc_film_in(acid, *this, place);
            // a jump that ends in it. Every bump in the ground counts as one for a moment, so the height decides
            const u32 now = Device.dwTimeGlobal;
            const bool air = !!(A->MovingState() & (mcJump | mcFall)), was = m_nlc_acid_air && now < m_nlc_acid_seen + 500;
            m_nlc_acid_seen = now;
            m_nlc_acid_air = air;
            m_nlc_acid_top = air && was ? std::max(m_nlc_acid_top, high) : was ? m_nlc_acid_top : high;
            if (was && !air && high < 0.6f && m_nlc_acid_top - high > 0.35f && acid.splash > 0.f)
            {
                A->nlc_film_splash();
                PlayHitParticles(A);
                if (nlc_film())
                    nlc_touch_wave(A->Position(), 1.f);
            }
        }
        else if (CBaseMonster* M = smart_cast<CBaseMonster*>(E); M && high <= 1.2f)
        {
            const float slow = 1.f - (acid.speed.x + (acid.speed.y - acid.speed.x) * place);
            const float film = acid.fill > 0.f ? std::min(float(io.time_in_zone) * 0.001f / acid.fill, 1.f) : 1.f;
            const u32 keep = acid.mobs ? u32(acid.stick * film * 1000.f) : 0;
            M->nlc_apply_move_slow(slow, std::max(keep, 600u), keep > 600 ? 0.2f : 0.75f); // out of it this fades
            if (acid.look > 0.f)
                M->nlc_wet_in(acid.look * film, std::max(float(keep) * 0.001f, 2.5f), film);
        }
    }
}

// The gas over it ( ssfx_haze_gas ): thrown apart by an explosion, gone while it eats and rests, back from the middle in the last seconds before it harms again
float CMosquitoBald::nlc_gas_state(float& spread, float& glow)
{
    const bool quiet = nlc_quiet();
    m_nlc_gas_glow += ((quiet ? 0.f : 1.f) - m_nlc_gas_glow) * (1.f - std::exp(-Device.fTimeDelta * (quiet ? 5.f : 1.f)));
    glow = m_nlc_gas_glow;
    if (m_nlc_meal != u16(-1))
        return 0.f;
    if (m_nlc_sated <= 0)
        return 1.f;
    const float left = float(m_nlc_sated) * 0.001f, gone = m_nlc_blast_at ? float(Device.dwTimeGlobal - m_nlc_blast_at) * 0.001f : 1000.f;
    if (gone < 0.9f)
    {
        spread = 1.f + 1.3f * (1.f - std::exp(-gone * 7.f));
        return std::exp(-gone * 5.f);
    }
    const float k = 1.f - nlc_ice_smooth(0.f, m_nlc_acid ? std::min(6.f, std::max(m_nlc_acid->blast_empty * 0.55f, 1.f)) : 6.f, left);
    spread = 0.12f + 0.88f * k;
    return k > 0.02f ? std::pow(k, 1.2f) : 0.f;
}

// Something exploded in it: a crown of acid, whoever it reaches in a straight line gets a dose, then the bath fills up again
void CMosquitoBald::nlc_blast(const Fvector& at, CObject* who)
{
    const SNlcAcid& acid = *m_nlc_acid;
    const float high = nlc_above_film(at);
    if (acid.blast_reach <= 0.f || !IsEnabled() || at.distance_to_xz(nlc_fx_xform().c) > CFORM()->getSphere().R || high < -1.f || high > 1.2f)
        return;
    if (nlc_quiet())
    {
        nlc_zone_msg("~ [acid] %s is quiet, the explosion throws nothing up", cName().c_str());
        return;
    }
    const Fmatrix& G = nlc_fx_xform();
    const Fvector from = Fvector().mad(at, G.j, 0.6f - high);
    xr_vector<CObject*> near_by;
    Level().ObjectSpace.GetNearest(near_by, from, acid.blast_reach + 1.f, this);
    u32 reached = 0;
    for (CObject* O : near_by)
    {
        CEntityAlive* E = smart_cast<CEntityAlive*>(O);
        if (!E || E->getDestroy() || !E->g_Alive() || nlc_visible_body(E) || !E->IsVisibleForZones() || nlc_zone_spares(E))
            continue;
        Fvector to;
        E->Center(to);
        to.sub(from);
        const float dist = to.magnitude();
        if (dist > acid.blast_reach)
            continue;
        collide::rq_result rq;
        if (dist > 0.3f && Level().ObjectSpace.RayPick(from, to.div(dist), dist - 0.2f, collide::rqtStatic, rq, nullptr))
            continue;
        ++reached;
        const float k = 1.f - 0.5f * dist / acid.blast_reach;
        if (CActor* A = smart_cast<CActor*>(E))
        {
            const float lost = A->Holder() ? 0.f : A->nlc_acid_hit(this, acid.blast_burn * k, acid.blast_wound * k, acid.suit * k);
            nlc_zone_msg("~ [acid] %s splashed the player at %.1f m: %.1f %% of the health%s", cName().c_str(), dist, lost * 100.f, GodMode() ? " ( god mode )" : "");
        }
        else if (CBaseMonster* M = smart_cast<CBaseMonster*>(E))
        {
            const float share = acid.blast_mobs * k * std::clamp(M->conditions().GetHitImmunity(ALife::eHitTypeChemicalBurn), 0.f, 1.f);
            if (share <= 0.f)
                continue;
            M->conditions().nlc_blame(who); // the wave of the grenade comes a few frames later
            M->conditions().ChangeHealth(-share * M->conditions().GetMaxHealth());
            nlc_zone_msg("~ [acid] %s splashed [%s] at %.1f m: %.0f %% of its health", cName().c_str(), M->cName().c_str(), dist, share * 100.f);
        }
        else
        {
            CreateHit(E->ID(), ID(), Fvector{0.f, 1.f, 0.f}, m_fMaxPower * acid.blast_people * k, 0, Fvector{0.f, 0.f, 0.f}, 0.f, m_eHitTypeBlowout);
            nlc_zone_msg("~ [acid] %s splashed [%s] at %.1f m", cName().c_str(), E->cName().c_str(), dist);
        }
    }
    nlc_zone_msg("~ [acid] %s: an explosion throws it up, %u reached, empty for %.0f s", cName().c_str(), reached, acid.blast_empty);

    if (m_nlc_blast_ptcl.size())
    {
        CParticlesObject* p = CParticlesObject::Create(*m_nlc_blast_ptcl, TRUE); // its parts start 0.25 s later: the flash of the grenade hid them
        nlc_fx_place(p, true);
        Fmatrix M;
        M.identity();
        M.c.mad(at, G.j, 0.05f - high);
        p->UpdateParent(M, {});
        p->Play(false);
    }
    m_nlc_blast_snd.play_at_pos(nullptr, from, 0, 0.25f);
    if (nlc_film())
        nlc_touch_wave(at, 1.f);
    if (acid.blast_empty > 0.f) // as after a meal
    {
        m_nlc_waiting = u16(-1);
        m_nlc_sated = s32(acid.blast_empty * 1000.f);
        m_nlc_blast_at = Device.dwTimeGlobal;
        nlc_feed_quiet_objects();
        StopIdleParticles();
    }
}

// A mutant's or a stalker's body inside is dissolved; meanwhile and for a while afterwards it is silent and harms nobody
void CMosquitoBald::nlc_feed_update(u32 dt)
{
    if (m_nlc_sated > 0)
    {
        m_nlc_sated -= s32(dt);
        if (m_nlc_sated > 0)
        {
            if (Device.dwTimeGlobal < m_nlc_feed_next)
                return;
            m_nlc_feed_next = Device.dwTimeGlobal + 700;
            for (const SZoneObjectInfo& io : m_ObjectInfoMap)
            {
                const CCustomMonster* M = smart_cast<CCustomMonster*>(io.object);
                if (!M || M->getDestroy() || M->g_Alive() || M->nlc_eat_at() >= 0.f || io.time_in_zone <= 1500 || m_nlc_waiting == M->ID())
                    continue;
                m_nlc_waiting = M->ID(); // once per body
                nlc_zone_msg("~ [feed] %s rests for %.0f s more, %s has to wait", cName().c_str(), float(m_nlc_sated) * 0.001f, M->cName().c_str());
            }
            return;
        }
        m_nlc_waiting = u16(-1);
        m_nlc_sated = 0;
        nlc_zone_msg("~ [feed] %s is hungry again", cName().c_str());
        PlayIdleParticles();
        for (SZoneObjectInfo& io : m_ObjectInfoMap)
            if (CGameObject* O = smart_cast<CGameObject*>(io.object); O && !O->getDestroy())
                PlayObjectIdleParticles(O);
        return;
    }
    if (m_nlc_meal != u16(-1))
    {
        CCustomMonster* M = smart_cast<CCustomMonster*>(Level().Objects.net_Find(m_nlc_meal));
        if (!M || M->getDestroy() || M->nlc_eat_at() < 0.f)
        {
            nlc_feed_end(0.f);
            return;
        }
        if (M->Position().distance_to_xz(nlc_fx_xform().c) > CFORM()->getSphere().R + 0.5f)
        {
            nlc_zone_msg("~ [feed] %s has lost %s", cName().c_str(), M->cName().c_str()); // something carried it away
            nlc_feed_stop(false);
            PlayIdleParticles();
            return;
        }
        if (m_nlc_feed_obj && M->nlc_eat_at() > 0.9f)
            CParticlesObject::SoftRelease(m_nlc_feed_obj, 3000);
        if (M->nlc_eat_at() > 0.5f)
            nlc_feed_spill(M);
        if (!M->nlc_eat_step(float(dt) * 0.001f))
        {
            nlc_zone_msg("~ [feed] %s has dissolved %s", cName().c_str(), M->cName().c_str());
            M->setVisible(FALSE);
            if (M->Local())
                M->DestroyObject();
            nlc_feed_end(m_nlc_feed_sated * m_nlc_meal_size);
        }
        return;
    }
    if (Device.dwTimeGlobal < m_nlc_feed_next)
        return;
    m_nlc_feed_next = Device.dwTimeGlobal + 700;
    nlc_feed_look();
}

void CMosquitoBald::nlc_feed_look()
{
    const float reach = CFORM()->getSphere().R * 0.9f;
    CCustomMonster* body = nullptr;
    const u32 now = Device.dwTimeGlobal;
    auto refuse = [this, now](CCustomMonster* M, LPCSTR why, u32 pause) { // logged once per body and reason
        const auto it = std::find_if(m_nlc_refused.begin(), m_nlc_refused.end(), [M](const auto& r) { return r.id == M->ID(); });
        const bool known = it != m_nlc_refused.end() && it->why == why;
        if (it != m_nlc_refused.end())
        {
            it->why = why;
            it->again = now + pause;
        }
        else
        {
            if (m_nlc_refused.size() > 32)
                m_nlc_refused.clear();
            m_nlc_refused.push_back({M->ID(), why, now + pause});
        }
        if (known)
            return;
        nlc_zone_msg("~ [feed] %s leaves %s alone: %s", cName().c_str(), M->cName().c_str(), why);
    };
    for (SZoneObjectInfo& io : m_ObjectInfoMap)
    {
        CCustomMonster* M = smart_cast<CCustomMonster*>(io.object);
        if (body || !M || M->getDestroy() || M->H_Parent() || !M->Local() || M->g_Alive() || M->nlc_eat_at() >= 0.f)
            continue;
        if (std::any_of(m_nlc_refused.begin(), m_nlc_refused.end(), [M, now](const SNlcRefused& r) { return r.id == M->ID() && now < r.again; }))
            continue;
        if (!M->cast_stalker() && M->story_id() != INVALID_STORY_ID) // about stalkers the script decides
        {
            refuse(M, "a story needs it", 5000);
            continue;
        }
        if (Device.dwTimeGlobal <= M->GetLevelDeathTime() + 2500 || io.time_in_zone <= 1500)
            continue;
        Fvector v{};
        if (M->PPhysicsShell())
            M->PPhysicsShell()->get_LinearVel(v);
        LPCSTR why = nlc_above_film(M->Position()) >= 1.f ? "it lies too high above the film" :
            M->Position().distance_to_xz(nlc_fx_xform().c) >= reach ? "it lies too near to the edge" :
            v.magnitude() >= 0.6f                                   ? "it still moves" :
                                                                      nullptr;
        if (why)
        {
            if (io.time_in_zone > 6000)
                refuse(M, why, 0);
            continue;
        }
        luabind::functor<LPCSTR> ask;
        if (!ai().script_engine().functor("sivol_anom_effects.why_not_eaten", ask))
        {
            Msg("! [feed] sivol_anom_effects.why_not_eaten is missing: %s eats nothing", cName().c_str());
            m_nlc_feed_time = 0.f;
            return;
        }
        LPCSTR no = ask(M->lua_game_object());
        if (no && *no)
            refuse(M, no, 5000); // the others get their turn
        else
            body = M;
    }
    if (!body)
        return;
    if (CActor* A = Actor(); A && A->character_physics_support())
        if (CPHCapture* held = A->character_physics_support()->movement()->PHCapture(); held && held->taget_object() == body)
            return; // the player still drags it
    if (const CUIGameSP* ui = smart_cast<CUIGameSP*>(HUD().GetUI() ? HUD().GetUI()->UIGame() : nullptr); ui && ui->UICarBodyMenu && ui->UICarBodyMenu->IsShown())
        return; // he may be searching this very body, the window would keep a dead pointer

    Fvector ground;
    m_nlc_meal_size = std::clamp(READ_IF_EXISTS(pSettings, r_float, body->cNameSect(), "nlc_eaten_size", 1.f), 0.05f, 3.f);
    const float time = m_nlc_feed_time * (0.5f + 0.5f * m_nlc_meal_size);
    if (!body->nlc_eat_start(time, ground))
        return;
    nlc_zone_msg("~ [feed] %s begins to dissolve %s, %.0f s", cName().c_str(), body->cName().c_str(), time);
    m_nlc_meal = body->ID();
    m_nlc_spilled = false;
    nlc_feed_quiet_objects();
    StopIdleParticles();
    nlc_feed_show(ground);
}

// Halfway everything a stalker carries comes out beside the film
void CMosquitoBald::nlc_feed_spill(CCustomMonster* M)
{
    if (m_nlc_spilled || !M->cast_stalker())
        return;
    m_nlc_spilled = true;
    luabind::functor<void> spill;
    if (ai().script_engine().functor("sivol_anom_effects.spill_body", spill))
        spill(M->lua_game_object(), lua_game_object());
    else
        Msg("! [feed] sivol_anom_effects.spill_body is missing: what %s carries is lost", M->cName().c_str());
}

void CMosquitoBald::nlc_feed_quiet_objects()
{
    for (SZoneObjectInfo& io : m_ObjectInfoMap)
        if (CGameObject* O = smart_cast<CGameObject*>(io.object); O && !O->getDestroy())
            StopObjectIdleParticles(O);
}

bool CMosquitoBald::nlc_eats_here(const Fvector& at) const { return m_nlc_feed_time > 0.f && at.distance_to_xz(Position()) < CFORM()->getSphere().R + 0.5f; }

void CMosquitoBald::nlc_feed_show(const Fvector& at)
{
    if (!m_nlc_feed_ptcl.size())
        return;
    if (m_nlc_feed_obj)
        CParticlesObject::SoftRelease(m_nlc_feed_obj, 3000);
    m_nlc_feed_obj = CParticlesObject::Create(*m_nlc_feed_ptcl, FALSE);
    nlc_fx_place(m_nlc_feed_obj);
    Fmatrix M = nlc_fx_xform();
    M.c.set(at);
    m_nlc_feed_obj->UpdateParent(M, {});
    m_nlc_feed_obj->Play(false);
}

void CMosquitoBald::nlc_feed_end(float sated)
{
    m_nlc_meal = u16(-1);
    m_nlc_sated = s32(sated * 1000.f);
    if (m_nlc_feed_obj)
        CParticlesObject::SoftRelease(m_nlc_feed_obj, 4000);
    StopIdleParticles();
    if (m_nlc_sated <= 0)
        PlayIdleParticles();
}

void CMosquitoBald::nlc_feed_stop(bool leave)
{
    if (m_nlc_meal != u16(-1))
        if (CCustomMonster* M = smart_cast<CCustomMonster*>(Level().Objects.net_Find(m_nlc_meal)); M && !M->getDestroy() && M->nlc_eat_at() >= 0.f)
        {
            // the zone goes away with the level around it: a stalker keeps what he still carries
            if (M->nlc_flesh_gone() < 0.15f || !M->Local() || Level().is_removing_objects() || (leave && !m_nlc_spilled && M->cast_stalker()))
                M->nlc_eat_stop();
            else
            {
                nlc_feed_spill(M);
                M->DestroyObject(); // half a body does not become whole again
            }
        }
    m_nlc_meal = u16(-1);
    m_nlc_sated = 0;
    if (m_nlc_feed_obj && !leave)
        CParticlesObject::SoftRelease(m_nlc_feed_obj, 3000);
}

bool CMosquitoBald::nlc_in_film(CGameObject* obj)
{
    const float h = nlc_above_film(obj->Position());
    const float low = smart_cast<CEntityAlive*>(obj) && smart_cast<CEntityAlive*>(obj)->g_Alive() ? 0.f : std::min(obj->Radius(), 0.5f); // the living stand on their position
    return h < 0.15f + low && h > -1.f - low && obj->Position().distance_to_xz(nlc_fx_xform().c) < CFORM()->getSphere().R;
}

bool CMosquitoBald::nlc_sounds_later(CGameObject* obj)
{
    const CEntityAlive* E = smart_cast<CEntityAlive*>(obj);
    return nlc_film() && !(E && E->g_Alive());
}

// A thing that falls in makes one wave; whoever wades makes small ones at his feet
void CMosquitoBald::nlc_touch_update(u32 dt)
{
    if (m_nlc_touch_light && m_nlc_touch_light_left > 0.f)
    {
        m_nlc_touch_light_left = std::max(m_nlc_touch_light_left - float(dt) * 0.001f / 0.45f, 0.f);
        const float k = _sqr(m_nlc_touch_light_left);
        m_nlc_touch_light->set_color(m_nlc_touch_light_color.x * k, m_nlc_touch_light_color.y * k, m_nlc_touch_light_color.z * k);
        if (m_nlc_touch_light_left <= 0.f)
            m_nlc_touch_light->set_active(false);
    }

    m_nlc_touching.erase(std::remove_if(m_nlc_touching.begin(), m_nlc_touching.end(),
                             [this](const SNlcTouching& t) {
                                 return std::none_of(m_ObjectInfoMap.begin(), m_ObjectInfoMap.end(), [&t](const SZoneObjectInfo& io) { return io.object && io.object->ID() == t.id; });
                             }),
        m_nlc_touching.end());
    if (nlc_quiet() || Device.vCameraPosition.distance_to_sqr(Position()) > _sqr(60.f))
        return;

    const u32 now = Device.dwTimeGlobal;
    for (SZoneObjectInfo& io : m_ObjectInfoMap)
    {
        CGameObject* O = smart_cast<CGameObject*>(io.object);
        if (!O || O->getDestroy() || O->H_Parent())
            continue;
        auto t = std::find_if(m_nlc_touching.begin(), m_nlc_touching.end(), [O](const SNlcTouching& it) { return it.id == O->ID(); });
        if (t == m_nlc_touching.end())
            t = m_nlc_touching.insert(m_nlc_touching.end(), {O->ID(), false, 0, O->Position()});

        const bool in = nlc_in_film(O);
        const CEntityAlive* E = smart_cast<CEntityAlive*>(O);
        const bool wades = E && E->g_Alive();
        if (in && now >= t->next && (!t->in || (wades && O->Position().distance_to_xz(t->at) > 0.6f)))
        {
            nlc_touch_wave(O->Position(), wades ? 0.45f : 1.f);
            if (!wades)
                nlc_entrance_sound(O->Position());
            t->next = now + (wades ? 700 : 1500);
            t->at = O->Position();
        }
        t->in = in;

        // always the same order: it touches the film, the wave runs, then it goes. In the air never; one that has rolled out in time is saved
        // ( one that has come to rest on a stone just above it goes as well, else it would set the zone off for ever )
        if (m_nlc_bolt_melt && t->melt != u32(-1) && smart_cast<CBolt*>(O))
        {
            if (!t->lay_since || O->Position().distance_to_sqr(t->lay) > _sqr(0.05f))
                t->lay = O->Position(), t->lay_since = now;
            const bool rests = now >= t->lay_since + 1000 && nlc_above_film(O->Position()) < 1.2f;
            if (in && !t->melt)
                t->melt = now + m_nlc_bolt_melt;
            else if (in ? now >= t->melt : rests)
            {
                t->melt = u32(-1);
                io.zone_ignore = true;
                nlc_bolt_dissolve(O);
            }
        }
    }
}

void CMosquitoBald::nlc_bolt_dissolve(CGameObject* bolt)
{
    if (m_nlc_bolt_melt_ptcl.size())
        CParticlesObject::Create(*m_nlc_bolt_melt_ptcl, TRUE)->play_at_pos(bolt->Position());
    m_nlc_bolt_melt_snd.play_at_pos(nullptr, bolt->Position());
    bolt->DestroyObject();
}

void CMosquitoBald::nlc_touch_wave(const Fvector& at, float size)
{
    const u32 now = Device.dwTimeGlobal;
    nlc_touch_bubbles(at);
    const auto last = size < 1.f ? m_nlc_waves.end() - 2 : m_nlc_waves.end();
    if (const auto free = std::find_if(m_nlc_waves.begin(), last, [now](u32 end) { return now >= end; }); free != last)
    {
        *free = now + (size < 1.f ? 1500 : 3700); // small ones cannot be seen any longer
        CParticlesObject* p = CParticlesObject::Create(*m_nlc_wave, TRUE);
        nlc_fx_place(p);
        p->nlc_set_touch(at, size);
        p->Play(false);
    }

    if (m_nlc_touch_light_range <= 0.f || size < 1.f)
        return;
    if (!m_nlc_touch_light)
    {
        m_nlc_touch_light = ::Render->light_create();
        m_nlc_touch_light->set_shadow(false);
        m_nlc_touch_light->set_range(m_nlc_touch_light_range);
    }
    const Fmatrix& G = nlc_fx_xform();
    m_nlc_touch_light->set_position(Fvector().mad(at, G.j, 0.3f - nlc_above_film(at)));
    m_nlc_touch_light->set_color(m_nlc_touch_light_color.x, m_nlc_touch_light_color.y, m_nlc_touch_light_color.z);
    m_nlc_touch_light->set_active(true);
    m_nlc_touch_light_left = 1.f;
}

void CMosquitoBald::nlc_touch_bubbles(const Fvector& at)
{
    if (!m_nlc_touch.size())
        return;
    CParticlesObject* p = CParticlesObject::Create(*m_nlc_touch, TRUE);
    nlc_fx_place(p);
    Fmatrix M = nlc_fx_xform();
    M.c.mad(at, M.j, -nlc_above_film(at));
    p->UpdateParent(M, {});
    p->Play(false);
}

// Bones and pieces of a skeleton: they crumble after a while and feed nobody
void CMosquitoBald::nlc_bones_update(CPhysicsSkeletonObject* bones, float s)
{
    if (bones->nlc_crumbling() || !strstr(bones->cNameVisual().c_str(), "dead_body"))
        return;
    auto L = std::find_if(m_nlc_loose.begin(), m_nlc_loose.end(), [bones](const SNlcLoose& it) { return it.id == bones->ID(); });
    if (L == m_nlc_loose.end())
    {
        float need = -1.f;
        const CSE_ALifeDynamicObject* E = ai().get_alife() ? ai().alife().objects().object(bones->ID(), true) : nullptr;
        if ((!E || E->m_tSpawnID == ALife::_SPAWN_ID(-1)) && bones->story_id() == INVALID_STORY_ID)
            need = READ_IF_EXISTS(pSettings, r_float, "nlc_dissolve", "bones", -1.f);
        L = m_nlc_loose.insert(m_nlc_loose.end(), SNlcLoose{bones->ID(), true, need});
    }
    L->here = true;
    if (L->need < 0.f || nlc_quiet() || !nlc_in_film(bones) || (L->time += s) < L->need)
        return;
    L->need = -1.f;
    SNlcCrumble c;
    c.gone_from = Device.dwTimeGlobal;
    c.gone_to = c.gone_from + 5000;
    c.ground = nlc_fx_xform().c.y;
    bones->nlc_crumble(c);
    bones->SheduleRegister(); // it takes the piece away
    nlc_touch_bubbles(bones->Position());
    nlc_zone_msg("~ [dissolve] %s dissolves the bones %s", cName().c_str(), bones->cName().c_str());
}

// The grenade of a launcher has no fuse of its own as a thing: the round it is fired as goes off in its place
void CMosquitoBald::nlc_set_off_round(CPhysicsShellHolder* ammo, LPCSTR round)
{
    CSE_Abstract* D = Level().spawn_item(round, ammo->Position(), ammo->ai_location().level_vertex_id(), 0xffff, true);
    string64 name;
    xr_sprintf(name, "nlc_lit_%u", u32(ID())); // CExplosiveRocket::net_Spawn
    D->set_name_replace(name);
    NET_Packet P;
    D->Spawn_Write(P, TRUE);
    Level().Send(P, net_flags(TRUE));
    F_entity_Destroy(D);
    nlc_zone_msg("~ [dissolve] %s sets off %s", cName().c_str(), ammo->cName().c_str());
    ammo->setVisible(FALSE);
    ammo->DestroyObject();
}

// Loose things in the film: explosives go off, others dissolve after a while; a sated pool takes nothing, and things never feed it
void CMosquitoBald::nlc_items_update(u32 dt)
{
    const float s = std::min(float(dt) * 0.001f, 1.f);
    for (SNlcLoose& L : m_nlc_loose)
    {
        L.here = false;
        if (L.sink < 0.f || L.need < 0.f)
            continue;
        // what sinks may leave the shape of the zone on its way down: by its id, not by m_ObjectInfoMap
        CGameObject* O = smart_cast<CGameObject*>(Level().Objects.net_Find(L.id));
        if (!O || O->getDestroy() || O->H_Parent() || !O->Local())
            continue; // somebody took it
        L.here = true;
        constexpr float time = 3.f;
        const float step = std::min(s / time, 1.f - L.sink);
        L.sink += step;
        O->XFORM().c.mad(nlc_fx_xform().j, -step * L.depth);
        if ((L.bubbles -= s) <= 0.f)
        {
            L.bubbles = 0.6f;
            nlc_touch_bubbles(O->Position());
        }
        if (L.sink >= 0.999f)
        {
            nlc_zone_msg("~ [dissolve] %s has dissolved %s", cName().c_str(), O->cName().c_str());
            O->setVisible(FALSE);
            O->DestroyObject();
            L.need = -1.f;
        }
    }

    for (SZoneObjectInfo& io : m_ObjectInfoMap)
    {
        CPhysicsShellHolder* O = smart_cast<CPhysicsShellHolder*>(io.object);
        if (CPhysicsSkeletonObject* bones = O ? smart_cast<CPhysicsSkeletonObject*>(O) : nullptr)
        {
            if (!O->getDestroy() && O->Local())
                nlc_bones_update(bones, s);
            continue;
        }
        CInventoryItem* item = O ? smart_cast<CInventoryItem*>(O) : nullptr;
        if (!item || O->getDestroy() || O->H_Parent() || !O->Local() || smart_cast<CArtefact*>(O) || smart_cast<CBolt*>(O))
            continue;
        auto L = std::find_if(m_nlc_loose.begin(), m_nlc_loose.end(), [O](const SNlcLoose& it) { return it.id == O->ID(); });
        if (L == m_nlc_loose.end())
        {
            // things of the level's own spawn and of a story stay, whoever has moved them
            float need = -1.f;
            const CSE_ALifeDynamicObject* E = ai().get_alife() ? ai().alife().objects().object(O->ID(), true) : nullptr;
            if (E && E->m_tSpawnID == ALife::_SPAWN_ID(-1) && O->story_id() == INVALID_STORY_ID)
            {
                luabind::functor<float> ask;
                if (!ai().script_engine().functor("sivol_anom_effects.dissolve_time", ask))
                {
                    Msg("! [dissolve] sivol_anom_effects.dissolve_time is missing: %s dissolves no things", cName().c_str());
                    m_nlc_items = false;
                    return;
                }
                need = ask(O->lua_game_object());
            }
            L = m_nlc_loose.insert(m_nlc_loose.end(), SNlcLoose{O->ID(), true, need});
        }
        L->here = true;
        if (L->need < 0.f || L->sink >= 0.f || nlc_quiet() || !nlc_in_film(O))
            continue;
        const bool worn = smart_cast<CWeapon*>(O) || smart_cast<CCustomOutfit*>(O); // they lose their condition first
        if (worn && item->GetCondition() > 0.01f)
        {
            L->time = 0.f;
            continue;
        }
        L->time += s;
        if (L->time < L->need)
            continue;
        if (CActor* A = Actor(); A && A->character_physics_support())
            if (CPHCapture* held = A->character_physics_support()->movement()->PHCapture(); held && held->taget_object() == O)
                continue;

        if (CExplosive* bomb = O->cast_explosive())
        {
            L->need = -1.f;
            if (bomb->nlc_detonate(ID()))
                nlc_zone_msg("~ [dissolve] %s sets off %s", cName().c_str(), O->cName().c_str());
            continue;
        }
        if (LPCSTR sect = O->cNameSect().c_str();
            smart_cast<CWeaponAmmo*>(O) && 0 == xr_strcmp(READ_IF_EXISTS(pSettings, r_string, "nlc_dissolve_groups", sect, ""), "explosive"))
        {
            LPCSTR round = READ_IF_EXISTS(pSettings, r_string, sect, "fake_grenade_name", nullptr);
            if (!round || !*round)
                round = READ_IF_EXISTS(pSettings, r_string, "nlc_dissolve_rounds", sect, nullptr);
            if (round && pSettings->section_exist(round))
            {
                L->need = -1.f;
                nlc_set_off_round(O, round);
                continue;
            }
        }

        Fvector size;
        O->BoundingBox().getsize(size);
        const float all = size.x + size.y + size.z, least = std::min({size.x, size.y, size.z}), most = std::max({size.x, size.y, size.z});
        L->depth = std::clamp(all - least - most + 0.03f, 0.06f, 0.6f); // it may lie on its side, but hardly stands upright
        L->sink = 0.f;
        nlc_zone_msg("~ [dissolve] %s dissolves %s after %.0f s", cName().c_str(), O->cName().c_str(), L->time);
        O->deactivate_physics_shell(); // it goes through the ground; picked up it gets a new one
    }
    m_nlc_loose.erase(std::remove_if(m_nlc_loose.begin(), m_nlc_loose.end(), [](const SNlcLoose& L) { return !L.here; }), m_nlc_loose.end());
}

void CMosquitoBald::nlc_items_stop()
{
    if (!Level().is_removing_objects())
        for (const SNlcLoose& L : m_nlc_loose)
            if (L.sink >= 0.f && L.need >= 0.f)
                if (CGameObject* O = smart_cast<CGameObject*>(Level().Objects.net_Find(L.id)); O && !O->getDestroy() && !O->H_Parent() && O->Local())
                    O->DestroyObject();
    m_nlc_loose.clear();
}

void CMosquitoBald::UpdateWorkload(u32 dt)
{
    inherited::UpdateWorkload(dt);

    if (m_nlc_fire)
    {
        if (m_nlc_fire_ground.size())
            nlc_fire_ground_update(dt);
        nlc_fire_update();
    }
    if (m_nlc_ice >= 0.f)
        nlc_ice_update(dt);
    if (m_nlc_acid && IsEnabled())
        nlc_film_update();
    if ((m_nlc_feed_time > 0.f || m_nlc_sated > 0) && IsEnabled())
        nlc_feed_update(dt);
    if (nlc_film() && IsEnabled())
        nlc_touch_update(dt);
    if (m_nlc_items && IsEnabled())
        nlc_items_update(dt);
    if (m_nlc_flight.at || m_nlc_flight.report)
        nlc_flight_update();

    for (u32 i = m_nlc_dying.size(); i-- > 0;)
    {
        const SNlcDying& d = m_nlc_dying[i];
        CEntityAlive* E = smart_cast<CEntityAlive*>(Level().Objects.net_Find(d.id));
        const float height = E ? d.height * std::min(1.f, 100.f / std::max(E->GetMass(), 1.f)) : 0.f; // alive it has no mass
        const bool thrown = E && !E->g_Alive() && nlc_throw_shell(E, height, true, nlc_throw_side(E, height));
        if (thrown)
            for (SZoneObjectInfo& io : m_ObjectInfoMap)
                if (io.object == E)
                    io.zone_ignore = true; // it does not set the zone off again
        if (thrown || !E || Device.dwTimeGlobal > d.until)
            m_nlc_dying.erase(m_nlc_dying.begin() + i);
    }
}

void CMosquitoBald::Postprocess(f32 /**val/**/) {}

bool CMosquitoBald::BlowoutState()
{
    bool result = inherited::BlowoutState();
    if (!result)
    {
        m_bLastBlowoutUpdate = false;
        UpdateBlowout();
    }
    else if (!m_bLastBlowoutUpdate)
    {
        m_bLastBlowoutUpdate = true;
        UpdateBlowout();
    }

    return result;
}

void CMosquitoBald::Affect(SZoneObjectInfo* O)
{
    CPhysicsShellHolder* pGameObject = smart_cast<CPhysicsShellHolder*>(O->object);
    if (!pGameObject || m_nlc_fire) // NLC: nlc_fire_update burns
        return;
    if (m_nlc_ice >= 0.f)
    {
        if (!O->zone_ignore)
            nlc_ice_catch(pGameObject);
        return;
    }
    if (nlc_quiet() || (nlc_drains() && smart_cast<CActor*>(pGameObject))) // NLC: nlc_drain_update
        return;
    if (m_nlc_acid && smart_cast<CActor*>(pGameObject)) // NLC: he gets doses ( CActor::nlc_film_update ), here is only what he hears and sees
    {
        if (Device.dwTimeGlobal < m_nlc_acid_hiss + 1000 || nlc_above_film(pGameObject->Position()) > 1.2f)
            return;
        m_nlc_acid_hiss = Device.dwTimeGlobal;
        PlayHitParticles(pGameObject);
        if (nlc_film() && nlc_in_film(pGameObject))
            nlc_touch_bubbles(pGameObject->Position());
        return;
    }

    if (O->zone_ignore && m_nlc_throw <= 0.f)
        return;
    if (m_nlc_bolt_melt && smart_cast<CBolt*>(pGameObject)) // NLC: acid, nlc_touch_update dissolves it; the old kinds have no film, there the first blast does
    {
        if (!nlc_film() && !pGameObject->H_Parent())
        {
            O->zone_ignore = true;
            nlc_bolt_dissolve(pGameObject);
        }
        return;
    }

    Fvector P;
    XFORM().transform_tiny(P, CFORM()->getSphere().P);

    if (O->zone_ignore) // NLC: what does not set the zone off is thrown all the same, but not hurt
    {
        const bool bolt = smart_cast<CBolt*>(pGameObject) != nullptr;
        nlc_throw_thing(O, pGameObject, bolt ? 1.f : RelativePower(std::max(pGameObject->Position().distance_to(P) - pGameObject->Radius(), 0.f)));
        return;
    }

#ifdef DEBUG
    char l_pow[255];
    sprintf_s(l_pow, "zone hit. %.1f", Power(pGameObject->Position().distance_to(P)));
    if (bDebug)
        Msg("%s %s", *pGameObject->cName(), l_pow);
#endif

    Fvector hit_dir;
    hit_dir.set(::Random.randF(-.5f, .5f), ::Random.randF(.0f, 1.f), ::Random.randF(-.5f, .5f));
    hit_dir.normalize();
    if (m_nlc_throw > 0.f)
        hit_dir.set(0.f, 1.f, 0.f); // NLC

    Fvector position_in_bone_space;

    VERIFY(!pGameObject->getDestroy());

    float dist = pGameObject->Position().distance_to(P) - pGameObject->Radius();
    float power = Power(dist > 0.f ? dist : 0.f);
    float impulse = m_fHitImpulseScale * power * pGameObject->GetMass();

    //статистика по объекту
    O->total_damage += power;
    O->hit_num++;

    if (m_nlc_throw > 0.f && smart_cast<CBolt*>(pGameObject)) // NLC: a bolt flies wherever it lies inside, also at the edge without damage
    {
        nlc_throw_thing(O, pGameObject, 1.f);
        PlayHitParticles(pGameObject);
        return;
    }

    if (power > 0.01f)
    {
        m_dwDeltaTime = 0;
        position_in_bone_space.set(0.f, 0.f, 0.f);
        bool spared = false; // NLC: an artifact takes all of it

        if (m_nlc_acid)
            if (CBaseMonster* M = smart_cast<CBaseMonster*>(pGameObject); M && M->g_Alive())
            {
                power *= m_nlc_acid->mobs_bite;
                if (nlc_detect_attention() && O->hit_num == 1) // the first bite of this visit: it and its mates remember the place ( 5.11c H )
                {
                    const u32 mates = nlc_learn_pack(M);
                    nlc_zone_msg("~ [acid] %s bites [%s], %u mates learned the zone", cName().c_str(), M->cName().c_str(), mates);
                }
            }

        if (m_nlc_throw > 0.f || m_nlc_launch > 0.f || m_nlc_launch_mob > 0.f) // NLC
        {
            const float rel = m_fMaxPower > 0.f ? power / m_fMaxPower : 0.f;
            CEntityAlive* E = smart_cast<CEntityAlive*>(pGameObject);
            if (CActor* A = smart_cast<CActor*>(pGameObject); A && A->g_Alive())
            {
                CArtefact* art = m_nlc_launch > 0.f ? A->nlc_spring_artefact() : nullptr;
                const bool thrown = nlc_launch_actor(A, rel, power, art);
                if (art)
                {
                    spared = true;
                    art->ChangeCondition(-m_nlc_launch_wear);
                    nlc_zone_msg("~ [springboard] %s: [%s] takes the damage of %.2f, condition %.4f", cName().c_str(), art->cNameSect().c_str(), power, art->GetCondition());
                }
                else if (thrown)
                    power *= 1.f - m_nlc_launch_land; // the rest when he comes down
            }
            else if (E && E->g_Alive())
            {
                if (m_nlc_dying.size() < 16)
                    m_nlc_dying.push_back({E->ID(), Device.dwTimeGlobal + 600, nlc_body_height(E, rel)});
                if (CBaseMonster* M = smart_cast<CBaseMonster*>(E))
                {
                    if (m_nlc_launch_mob > 0.f)
                        nlc_launch_monster(M, rel);
                    if (m_nlc_mob_damage >= 0.f)
                    {
                        power = nlc_mob_power(M, rel);
                        nlc_zone_msg("~ [springboard] %s: [%s] loses %.0f %% of its health", cName().c_str(), M->cName().c_str(),
                            100.f * power * M->conditions().GetHitImmunity(m_eHitTypeBlowout) * M->conditions().nlc_health_hit_part(m_eHitTypeBlowout) / M->conditions().GetMaxHealth());
                    }
                    if (nlc_detect_attention()) // after the throw: what it avoids it could not be thrown over
                    {
                        const u32 mates = nlc_learn_pack(M);
                        nlc_zone_msg("~ [springboard] %s: [%s] was caught, %u mates learned the zone", cName().c_str(), M->cName().c_str(), mates);
                    }
                }
            }
            else
                nlc_throw_thing(O, pGameObject, rel);
        }

        if (!spared)
            CreateHit(pGameObject->ID(), ID(), hit_dir, power, 0, position_in_bone_space, impulse, m_eHitTypeBlowout);

        PlayHitParticles(pGameObject);
        if (nlc_film() && nlc_in_film(pGameObject))
            nlc_touch_bubbles(pGameObject->Position());
    }
}

// NLC: the nearer to the edge, the more it flies outwards; what moves already goes on ( a mutant the punch killed in its jump )
Fvector CMosquitoBald::nlc_throw_side(CPhysicsShellHolder* obj, float height)
{
    Fvector side{0.f, 0.f, 0.f};
    CPhysicsShell* shell = obj->PPhysicsShell();
    if (m_nlc_throw_lean <= 0.f || height <= 0.f || !ph_world || !shell || !shell->isActive())
        return side;
    const u16 n = shell->get_ElementsNumber();
    for (u16 i = 0; i < n; ++i)
    {
        Fvector v;
        shell->get_ElementByStoreOrder(i)->get_LinearVel(v);
        side.x += v.x / float(n);
        side.z += v.z / float(n);
    }
    if (const float speed = side.magnitude(); speed > 8.f)
        side.mul(8.f / speed);

    Fvector C, at;
    XFORM().transform_tiny(C, CFORM()->getSphere().P);
    obj->Center(at);
    Fvector out{at.x - C.x, 0.f, at.z - C.z};
    const float off = out.magnitude(), R = CFORM()->getSphere().R;
    if (off > 0.05f && R > 0.f)
    {
        out.mul(1.f / off);
        const float lean = _sqrt(2.f * ph_world->Gravity() * height) * m_nlc_throw_lean * std::min(off / R, 1.f);
        side.mad(out, std::clamp(lean - side.dotproduct(out), 0.f, lean));
    }
    return side;
}

// NLC: bolts straight up, the rest leans outwards. After it the zone ignores the thing: it would set it off again and again
void CMosquitoBald::nlc_throw_thing(SZoneObjectInfo* O, CPhysicsShellHolder* obj, float rel)
{
    if (rel <= 0.f || smart_cast<CArtefact*>(obj))
        return;
    float height = m_nlc_throw * rel;
    bool body = false;
    if (smart_cast<CBolt*>(obj))
        height = m_nlc_throw_bolt; // the same everywhere inside: the player reads the strength from it
    else if (CEntityAlive* E = smart_cast<CEntityAlive*>(obj))
    {
        if (E->g_Alive())
            return;
        height = nlc_body_height(E, rel);
        body = true;
    }
    else if (smart_cast<CInventoryItem*>(obj))
    {
        if (O->time_in_zone < 1000) // the scripts look for an ingredient here 0.2 s after it was dropped ( amk_mod.check_af_drop )
            return;
    }
    else if (!obj->PPhysicsShell() || obj->PPhysicsShell()->get_ElementsNumber() != 1) // crates, barrels; not doors, lamps, cars
        return;
    height *= std::min(1.f, 100.f / std::max(obj->GetMass(), 1.f));
    if (nlc_throw_shell(obj, height, body, smart_cast<CBolt*>(obj) ? Fvector{0.f, 0.f, 0.f} : nlc_throw_side(obj, height)))
        O->zone_ignore = true;
}

// As high as the living of its kind; the weight comes on top
float CMosquitoBald::nlc_body_height(CEntityAlive* E, float rel) const
{
    return m_nlc_throw_body * rel * std::clamp(READ_IF_EXISTS(pSettings, r_float, E->cNameSect(), "nlc_throw_k", 1.f), 0.f, 2.f);
}

// Where there is no room he stays and takes all the damage at once
bool CMosquitoBald::nlc_launch_actor(CActor* A, float rel, float power, const CArtefact* art)
{
    CCharacterPhysicsSupport* cps = A->character_physics_support();
    if (m_nlc_launch <= 0.f || !cps || !cps->movement() || !cps->movement()->CharacterExist())
        return false;
    const u32 since = m_nlc_launch_last ? Device.dwTimeGlobal - m_nlc_launch_last : u32(-1);
    if (A->Holder() || A->IsTalking() || since < m_nlc_launch_again)
    {
        nlc_zone_msg("~ [springboard] %s: the player is not thrown: %s ( last throw %.1f s ago ), damage %.2f", cName().c_str(),
            A->Holder() ? "in a vehicle" : A->IsTalking() ? "talking" : "just thrown", since == u32(-1) ? -1.f : float(since) * 0.001f, power);
        return false;
    }

    const Fvector from = A->Position();
    const float want = m_nlc_launch * rel * (art ? art->m_nlc_spring_lift : 1.f);
    const CArtefact* slow = A->nlc_slow_fall_artefact();
    Fvector came;
    cps->movement()->GetCharacterVelocity(came);
    SNlcFlight F;
    if (!nlc_flight_plan(from, came, Device.vCameraDirection, want, 1.9f, false, slow ? slow->m_nlc_slow_fall : 0.f, m_nlc_launch_carry, F))
    {
        nlc_zone_msg("~ [springboard] %s: the player is not thrown: %s for %.2f m, damage %.2f", cName().c_str(), want < 0.25f ? "too near the edge" : "no room above", want, power);
        return false;
    }
    cps->movement()->nlc_launch(F.v, 200);
    // the way up hurts nobody; with an artifact neither does the way down ( the Ruby Spring's 7 m would )
    cps->movement()->BlockDamageSet(u64(ceilf((art ? F.time + 1.f : F.v.y / ph_world->Gravity()) / float(fixed_step))));
    if (art)
        A->nlc_slow_fall_paid(u32((F.time + 1.f) * 1000.f));

    m_nlc_launch_last = std::max(Device.dwTimeGlobal, 1u);
    m_nlc_flight.at = m_nlc_launch_last;
    m_nlc_flight.power = art ? 0.f : power * m_nlc_launch_land;
    m_nlc_flight.y = m_nlc_flight.top = from.y;
    m_nlc_flight.health = A->GetfHealth();
    m_nlc_flight.report = m_nlc_launch_last + 400;
    nlc_zone_msg("~ [springboard] %s: thrown %.2f m of %.2f m up, %.1f m aside ( %s ), %.1f m from the middle, came at %.1f m/s; damage %.2f now, %.2f at the landing; health %.2f", cName().c_str(), F.height,
        want, F.aside, F.why, F.off, F.came, art ? 0.f : power * (1.f - m_nlc_launch_land), m_nlc_flight.power, m_nlc_flight.health);
    return true;
}

// Living mutants: they take all the damage at once; heavy ones fly lower, a pseudogiant only stumbles
void CMosquitoBald::nlc_launch_monster(CBaseMonster* M, float rel)
{
    if (LPCSTR no = M->nlc_throw_refused(ID(), true)) // also out of a charge
    {
        nlc_zone_msg("~ [springboard] %s: [%s] not thrown: %s", cName().c_str(), M->cName().c_str(), no);
        return;
    }
    CPHMovementControl* mc = M->character_physics_support()->movement();
    const float kind = std::clamp(READ_IF_EXISTS(pSettings, r_float, M->cNameSect(), "nlc_throw_k", 1.f), 0.f, 2.f);
    const float want = m_nlc_launch_mob * rel * kind * std::min(1.f, 100.f / std::max(mc->GetMass(), 1.f));
    Fvector came; // before nlc_throw ends a jump of its own
    mc->GetCharacterVelocity(came);
    if (!mc->IsCharacterEnabled() && fis_zero(M->movement().speed())) // it has stopped, to bite for example: the resting body still has its last speed
        came.set(0.f, 0.f, 0.f);
    SNlcFlight F;
    const Fvector from = M->Position();
    const bool room = want >= 0.3f && nlc_flight_plan(from, came, M->Direction(), want, std::clamp(mc->Box().max.y, 0.6f, 2.2f), true, 0.f, m_nlc_launch_carry, F);
    if (room && M->nlc_throw(F.v, F.time, ID(), "springboard", true))
    {
        // it comes down where the anomalies it avoids do not let it walk: they are let go of until it is out, as after a lunge
        const u32 node = ai().level_graph().vertex_id(Fvector{from.x + F.v.x * F.time, from.y + 0.5f, from.z + F.v.z * F.time});
        if (!ai().level_graph().valid_vertex_id(node) || !M->movement().restrictions().accessible(node))
            M->anomaly_detector().nlc_lift();
        nlc_zone_msg("~ [springboard] %s: [%s] thrown %.2f m of %.2f m up, %.1f m aside ( %s ), %.1f m from the middle, came at %.1f m/s", cName().c_str(), M->cName().c_str(), F.height, want,
            F.aside, F.why, F.off, F.came);
        return;
    }
    M->nlc_apply_move_slow(0.6f, 1200);
    M->nlc_stagger();
    nlc_zone_msg("~ [springboard] %s: [%s] only stumbles ( %s )", cName().c_str(), M->cName().c_str(), want < 0.3f ? "too heavy or at the edge" : room ? "no clip" : F.why);
}
