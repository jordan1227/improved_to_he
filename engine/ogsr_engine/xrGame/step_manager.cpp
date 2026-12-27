#include "stdafx.h"
#include "..\Include/xrRender/KinematicsAnimated.h"
#include "step_manager_defs.h"
#include "step_manager.h"
#include "entity_alive.h"
#include "level.h"
#include "gamepersistent.h"
#include "material_manager.h"

#include "IKLimbsController.h"
#include "actor.h"
#include "game_object_space.h"
#include "script_game_object.h"
#include "CustomMonster.h" // NLC
#include "nlc_acid.h" // NLC
#include "nlc_stealth.h" // NLC: actor step AI range (docs/STEALTH_DESIGN.md 21.2)

bool nlc_visible_body_active(); // NLC .217: HUDManager.cpp
bool nlc_gait_owns_steps(const CObject* o); // NLC: nlc_gait.cpp
extern float g_nlc_snd_steps_k; // NLC pass 3: nlc_gait.cpp, console snd_steps_k

CStepManager::CStepManager() {}

CStepManager::~CStepManager() {}

DLL_Pure* CStepManager::_construct()
{
    m_object = smart_cast<CEntityAlive*>(this);
    VERIFY(m_object);
    return (m_object);
}

void CStepManager::reload(LPCSTR section)
{
    m_legs_count = pSettings->r_u8(section, "LegsCount");
    LPCSTR anim_section = pSettings->r_string(section, "step_params");

    if (!pSettings->section_exist(anim_section))
        return;
    VERIFY((m_legs_count >= MIN_LEGS_COUNT) && (m_legs_count <= MAX_LEGS_COUNT));

    SStepParam param;
    param.step[0].time = 0.1f; // avoid warning

    LPCSTR anim_name, val;
    string16 cur_elem;

    m_steps_map.clear();

    IKinematicsAnimated* skeleton_animated = smart_cast<IKinematicsAnimated*>(m_object->Visual());

    for (u32 i = 0; pSettings->r_line(anim_section, i, &anim_name, &val); ++i)
    {
        _GetItem(val, 0, cur_elem);

        param.cycles = u8(atoi(cur_elem));
        R_ASSERT(param.cycles >= 1);

        for (u32 j = 0; j < m_legs_count; j++)
        {
            _GetItem(val, 1 + j * 2, cur_elem);
            param.step[j].time = float(atof(cur_elem));
            _GetItem(val, 1 + j * 2 + 1, cur_elem);
            param.step[j].power = float(atof(cur_elem));
            VERIFY(_valid(param.step[j].power));
        }

        MotionID motion_id = skeleton_animated->ID_Cycle_Safe(anim_name);
        if (!motion_id)
            continue;

        m_steps_map.insert(mk_pair(motion_id, param));
    }

    // reload foot bones
    for (u32 i = 0; i < MAX_LEGS_COUNT; i++)
        m_foot_bones[i] = BI_NONE;
    reload_foot_bones();

    m_time_anim_started = 0;
    m_blend = 0;
}

void CStepManager::on_animation_start(MotionID motion_id, CBlend* blend)
{
    m_blend = blend;
    if (!m_blend)
        return;

    if (m_object->character_ik_controller())
        m_object->character_ik_controller()->PlayLegs(blend);

    m_time_anim_started = Device.dwTimeGlobal;

    // искать текущую анимацию в STEPS_MAP
    STEPS_MAP_IT it = m_steps_map.find(motion_id);
    if (it == m_steps_map.end())
    {
        m_step_info.disable = true;
        return;
    }

    m_step_info.disable = false;
    m_step_info.params = it->second;
    m_step_info.cur_cycle = 1; // all cycles are 1-based

    for (u32 i = 0; i < m_legs_count; i++)
    {
        m_step_info.activity[i].handled = false;
        m_step_info.activity[i].cycle = m_step_info.cur_cycle;
    }

    VERIFY(m_blend);
}

// NLC: one step of leg i (sound with AI range, ripple, particles, actor callback, camera fx). foot_pos replaces the
// leg's own foot bone for the ripple and the particles (the visible-body puppet's foot, docs/GAIT_CLOCK_DESIGN.md 3.3).
// false: no step sounds for this material pair (the caller stops, as the original loop did)
bool CStepManager::fire_step(u32 i, float power, const Fvector* foot_pos)
{
    SGameMtlPair* mtl_pair = m_object->material().get_current_pair();
    if (!mtl_pair)
        return false;

    // Играть звук
    if (is_on_ground())
    {
        // NLC .216: a ring where the foot lands ( puddles, water ) and a small splash in puddles. .217: not the
        // actor's own feet while the visible-body puppet ( sivol_visible_body ) walks: its feet are the ones seen
        if (foot_pos || (m_foot_bones[i] != BI_NONE && !(nlc_visible_body_active() && m_object == Level().CurrentViewEntity())))
            nlc_impact_add((foot_pos ? *foot_pos : get_foot_position(ELegType(i))), 1.f, 0, std::clamp(power, 0.2f, 1.f));

        auto actor = smart_cast<CActor*>(m_object);

        // NLC: a print of the film out of a Kisel ( docs/ANOMALY_VISUALS_DESIGN.md 5.36 ); the visible body's own steps are the actor's
        if (foot_pos || m_foot_bones[i] != BI_NONE)
        {
            CCustomMonster* mob = actor ? nullptr : smart_cast<CCustomMonster*>(m_object);
            const float film = actor ? actor->nlc_film_out() : mob && !nlc_stealth::is_visible_body(m_object) ? mob->nlc_wet_out() : 0.f;
            if (film > 0.02f)
                nlc_print_step(m_object, foot_pos ? *foot_pos : get_foot_position(ELegType(i)), i == eFrontLeft || i == eBackLeft, film);
        }

        // NLC (docs/STEALTH_DESIGN.md 21.12): the visible-body puppet (section actor_legs) is cosmetic: no step sounds
        // (the actor plays its own; the puppet's were heard by AI as a monster at full step power)
        const bool nlc_puppet = nlc_stealth::is_visible_body(m_object);

        if (!nlc_puppet && mtl_pair->StepSounds.empty())
        {
            if (actor)
            {
                Msg("!![%s] no sound for steps pair id0:[%d], id1:[%d]", __FUNCTION__, mtl_pair->GetMtl0(), mtl_pair->GetMtl1());
            }

            return false;
        }

        if (!nlc_puppet)
        {
        Fvector sound_pos = m_object->Position();
        sound_pos.y += 0.5;
        float step_vol = power * step_volume_k(); // NLC: the actor callback below keeps the original power
        ref_sound& step_snd = GET_RANDOM(mtl_pair->StepSounds);
        // NLC hearing pass (docs/STEALTH_DESIGN.md 21.2): the actor's steps carry an AI range by gait (0 = the sound's own)
        bool ai_noclip = false;
        const float ai_dist = actor ? nlc_stealth::actor_step_ai_dist(actor, ai_noclip) : 0.f;
        // NLC pass 3 (docs/GAIT_CLOCK_DESIGN.md 12.2 D): snd_steps_k is an audible gain only (emitter base volume); the
        // play volume, which also sets the NPCs' range and loudness, stays the step power
        if (actor && step_snd._p)
            step_snd._p->nlc_hear_k = g_nlc_snd_steps_k;
        if (ai_dist > 0.f && step_snd._p)
        {
            step_snd._p->nlc_ai_dist = ai_dist;
            step_snd._p->nlc_ai_noclip = ai_noclip;
        }
        step_snd.play_no_feedback(m_object, 0, 0, &sound_pos, &step_vol);
        if (actor && step_snd._p)
            step_snd._p->nlc_hear_k = 1.f;
        if (ai_dist > 0.f && step_snd._p)
        {
            step_snd._p->nlc_ai_dist = 0.f;
            step_snd._p->nlc_ai_noclip = false;
        }
        }

        if (actor)
            actor->callback(GameObject::eOnActorFootStep)(actor->lua_game_object(), power);
    }

    // Играть партиклы
    if (!mtl_pair->CollideParticles.empty())
    {
        LPCSTR ps_name = *mtl_pair->CollideParticles[::Random.randI(0, mtl_pair->CollideParticles.size())];

        //отыграть партиклы столкновения материалов
        CParticlesObject* ps = CParticlesObject::Create(ps_name, TRUE);

        // вычислить позицию и направленность партикла
        Fmatrix pos;

        // установить направление
        pos.k.set(Fvector().set(0.0f, 1.0f, 0.0f));
        Fvector::generate_orthonormal_basis(pos.k, pos.j, pos.i);

        // установить позицию
        pos.c.set((foot_pos ? *foot_pos : get_foot_position(ELegType(i))));

        ps->UpdateParent(pos, Fvector().set(0.f, 0.f, 0.f));
        GamePersistent().ps_needtoplay.push_back(ps);
    }

    // Play Camera FXs
    event_on_step();

    return true;
}

// NLC: the step-table row of a legs clip (docs/GAIT_CLOCK_DESIGN.md 3.3), nullptr when the clip has none
const SStepParam* CStepManager::nlc_step_params(MotionID motion_id) const
{
    const auto it = m_steps_map.find(motion_id);
    return it == m_steps_map.end() ? nullptr : &it->second;
}

void CStepManager::update()
{
    START_PROFILE("Step Manager")

    if (m_step_info.disable)
        return;
    if (!m_blend)
        return;

    // NLC: while the actor's gait clock fires the steps (docs/GAIT_CLOCK_DESIGN.md 3.3) the clip timer only restarts,
    // so the legacy path picks up cleanly when the clock lets go (landing, ladder, clock off)
    if (nlc_gait_owns_steps(m_object))
    {
        m_time_anim_started = Device.dwTimeGlobal;
        m_step_info.cur_cycle = 1;
        for (u32 i = 0; i < m_legs_count; i++)
        {
            m_step_info.activity[i].handled = false;
            m_step_info.activity[i].cycle = 1;
        }
        return;
    }

    SGameMtlPair* mtl_pair = m_object->material().get_current_pair();
    if (!mtl_pair)
        return;

    // получить параметры шага
    SStepParam& step = m_step_info.params;
    u32 cur_time = Device.dwTimeGlobal;

    // время одного цикла анимации
    float cycle_anim_time = get_blend_time() / step.cycles;

    // пройти по всем ногам и проверить время
    for (u32 i = 0; i < m_legs_count; i++)
    {
        // если событие уже обработано для этой ноги, то skip
        if (m_step_info.activity[i].handled && (m_step_info.activity[i].cycle == m_step_info.cur_cycle))
            continue;

        // вычислить смещённое время шага в соответствии с параметрами анимации ходьбы
        u32 offset_time = m_time_anim_started + u32(1000 * (cycle_anim_time * (m_step_info.cur_cycle - 1) + cycle_anim_time * step.step[i].time));
        if (offset_time <= cur_time)
        {
            if (!fire_step(i, m_step_info.params.step[i].power, nullptr)) // NLC: body moved to fire_step (docs/GAIT_CLOCK_DESIGN.md 3.3)
                return;

            // обновить поле handle
            m_step_info.activity[i].handled = true;
            m_step_info.activity[i].cycle = m_step_info.cur_cycle;
        }
    }

    // определить текущий цикл
    if (m_step_info.cur_cycle < step.cycles)
        m_step_info.cur_cycle = 1 + u8(float(cur_time - m_time_anim_started) / (1000.f * cycle_anim_time));

    // если анимация циклическая...
    u32 time_anim_end = m_time_anim_started + u32(get_blend_time() * 1000); // время завершения работы анимации
    if (!m_blend->stop_at_end && (time_anim_end < cur_time))
    {
        m_time_anim_started = time_anim_end;
        m_step_info.cur_cycle = 1;

        for (u32 i = 0; i < m_legs_count; i++)
        {
            m_step_info.activity[i].handled = false;
            m_step_info.activity[i].cycle = m_step_info.cur_cycle;
        }
    }
    STOP_PROFILE
}

//////////////////////////////////////////////////////////////////////////
// Function for foot processing
//////////////////////////////////////////////////////////////////////////
Fvector CStepManager::get_foot_position(ELegType leg_type)
{
    R_ASSERT2(m_foot_bones[leg_type] != BI_NONE, make_string("[%s] foot bone had not been set", m_object->Name()));

    IKinematics* pK = smart_cast<IKinematics*>(m_object->Visual());
    const Fmatrix& bone_transform = pK->LL_GetBoneInstance(m_foot_bones[leg_type]).mTransform;

    Fmatrix global_transform;
    global_transform.mul_43(m_object->XFORM(), bone_transform);

    return global_transform.c;
}

void CStepManager::load_foot_bones(CInifile::Sect& data)
{
    for (const auto& item : data.Data)
    {
        u16 index = smart_cast<IKinematics*>(m_object->Visual())->LL_BoneID(item.second.c_str());
        VERIFY3(index != BI_NONE, "foot bone not found", item.second.c_str());

        if (xr_strcmp(item.first.c_str(), "front_left") == 0)
            m_foot_bones[eFrontLeft] = index;
        else if (xr_strcmp(item.first.c_str(), "front_right") == 0)
            m_foot_bones[eFrontRight] = index;
        else if (xr_strcmp(item.first.c_str(), "back_right") == 0)
            m_foot_bones[eBackRight] = index;
        else if (xr_strcmp(item.first.c_str(), "back_left") == 0)
            m_foot_bones[eBackLeft] = index;
    }
}

void CStepManager::reload_foot_bones()
{
    CInifile* ini = smart_cast<IKinematics*>(m_object->Visual())->LL_UserData();
    if (ini && ini->section_exist("foot_bones"))
    {
        load_foot_bones(ini->r_section("foot_bones"));
    }
    else
    {
        if (!pSettings->line_exist(*m_object->cNameSect(), "foot_bones"))
            R_ASSERT2(false, "section [foot_bones] not found in monster user_data");
        load_foot_bones(pSettings->r_section(pSettings->r_string(*m_object->cNameSect(), "foot_bones")));
    }

    // проверка на соответсвие
    int count = 0;
    for (u32 i = 0; i < MAX_LEGS_COUNT; i++)
        if (m_foot_bones[i] != BI_NONE)
            count++;

    VERIFY(count == m_legs_count);
}

float CStepManager::get_blend_time() { return (m_blend->loop_length() / m_blend->speed); } // NLC: the real cycle (open loops)
