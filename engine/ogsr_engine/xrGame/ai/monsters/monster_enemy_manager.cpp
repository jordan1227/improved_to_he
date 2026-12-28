#include "stdafx.h"
#include "monster_enemy_manager.h"
#include "BaseMonster/base_monster.h"
#include "../ai_monsters_misc.h"
#include "../../ai_object_location.h"
#include "../../memory_manager.h"
#include "../../enemy_manager.h"
#include "../../visual_memory_manager.h"
#include "../../actor.h"
#include "../../actor_memory.h"
#include "../../nlc_aflame.h" // NLC

CMonsterEnemyManager::CMonsterEnemyManager()
{
    monster = 0;
    enemy = 0;
    flags.zero();
    forced = false;
    prev_enemy = 0;
    danger_type = eNone;
    my_vertex_enemy_last_seen = u32(-1);
    enemy_vertex_enemy_last_seen = u32(-1);
    m_time_updated = 0;
    m_time_start_see_enemy = 0;
}

void CMonsterEnemyManager::init_external(CBaseMonster* M) { monster = M; }

// NLC: stock counts every enemy it remembers: a stalker seen once, minutes ago and far away, made a lone pseudodog run from the actor.
// The target counts only if the visual memory knows it, as in stock (one only heard or felt never caused a panic)
void CMonsterEnemyManager::nlc_panic_enemies(xr_vector<const CEntityAlive*>& list) const
{
    list.clear();
    const CBaseMonster::SNlcFleeParams& p = monster->m_nlc_flee_p;
    const u32 now = Device.dwTimeGlobal;
    for (const CEntityAlive* e : monster->memory().enemy().objects())
    {
        if (!e || e->getDestroy() || !e->g_Alive())
            continue;
        if (e == enemy)
        {
            list.insert(list.begin(), e);
            continue;
        }
        if (p.enemy_dist > 0.f && e->Position().distance_to(monster->Position()) > p.enemy_dist)
            continue;
        if (p.enemy_ms)
        {
            const u32 seen = monster->memory().visual().visible_object_time_last_seen(e);
            if (seen == u32(-1) || now > seen + p.enemy_ms)
                continue;
        }
        list.push_back(e);
    }
}

void CMonsterEnemyManager::update()
{
    if (m_script_enemy && (m_script_enemy->getDestroy() || !m_script_enemy->g_Alive()))
    {
        script_enemy();
    }
    if (forced)
    {
        // проверить валидность force-объекта
        if (!enemy || enemy->getDestroy() || !enemy->g_Alive())
        {
            enemy = 0;
            return;
        }
    }
    else
    {
        if (m_script_enemy)
        {
            enemy = m_script_enemy;
        }
        else
        {
            const CEntityAlive* const old_enemy = enemy;
            enemy = monster->EnemyMemory.get_enemy();

            if (enemy != old_enemy && CMonsterEnemyMemory::target_debug_log())
            {
                // the old target is only named while it is still remembered (pointer known valid)
                const float old_danger = monster->EnemyMemory.get_danger(old_enemy);
                // dmg = recent health lost to that attacker (fraction of max), as used by damage_threat_k
                Msg("~ [monster_target] [%s]: [%s] (%.3f, dmg %.3f) -> [%s] (%.3f, dmg %.3f)", monster->cName().c_str(),
                    old_enemy ? (old_danger >= 0.f ? old_enemy->cName().c_str() : "<forgotten>") : "none", old_danger,
                    old_danger >= 0.f ? monster->HitMemory.get_recent_damage(old_enemy) : 0.f, enemy ? enemy->cName().c_str() : "none",
                    monster->EnemyMemory.get_danger(enemy), enemy ? monster->HitMemory.get_recent_damage(enemy) : 0.f);
            }
        }

        if (enemy)
        {
            SMonsterEnemy enemy_info = monster->EnemyMemory.get_enemy_info();
            position = enemy_info.position;
            vertex = enemy_info.vertex;
            time_last_seen = enemy_info.time;
        }
    }

    if (!enemy)
    {
        return;
    }

    // обновить информацию о враге в соответствии со звуковой информацией
    if (monster->SoundMemory.IsRememberSound())
    {
        SoundElem sound_elem;
        if (monster->SoundMemory.get_sound_from_object(enemy, sound_elem))
        {
            if (sound_elem.time > time_last_seen)
            {
                position = sound_elem.position;
                vertex = u32(-1);
                time_last_seen = sound_elem.time;
            }
        }
    }

    // проверить видимость
    enemy_see_me = is_faced(enemy, monster);

    // обновить опасность врага
    danger_type = eNone;

    const CBaseMonster::SNlcFleeParams& flee = monster->m_nlc_flee_p;
    const bool nlc_count = flee.enemy_ms || flee.enemy_dist > 0.f;
    if (nlc_count)
        nlc_panic_enemies(m_nlc_counted);

    switch (dwfChooseAction(0, monster->panic_threshold(), 0.f, 0.f, 0.f, monster->g_Team(), monster->g_Squad(), monster->g_Group(), 0, 1, 2, 3, 4, monster, 30.f,
                            nlc_count ? &m_nlc_counted : nullptr))
    {
    case 4:
    case 3:
    case 2:
    case 1: danger_type = eStrong; break;
    case 0: danger_type = eWeak; break;
    }

    // NLC: no flipping between panic and attack; threshold 0 = never panics (alphas, phantoms)
    if (fis_zero(monster->panic_threshold()))
        m_nlc_panic_until = 0;
    else if (danger_type == eStrong)
    {
        if (!m_nlc_panic_until)
            m_nlc_panic_until = Device.dwTimeGlobal + flee.hold_ms;
    }
    else if (Device.dwTimeGlobal < m_nlc_panic_until)
        danger_type = eStrong;
    else
        m_nlc_panic_until = 0;
    // NLC: cornered, it fights for a moment
    if (danger_type == eStrong && monster->nlc_flee_cornered())
        danger_type = eWeak;
    if (nlc_aflame::panics(monster->ID())) // NLC: a small one on fire
        danger_type = eStrong;

    // обновить флаги
    flags.zero();

    if ((prev_enemy == enemy) && (time_last_seen != Device.dwTimeGlobal))
        flags.Or(FLAG_ENEMY_LOST_SIGHT);
    if (prev_enemy && !prev_enemy->g_Alive())
        flags.Or(FLAG_ENEMY_DIE);
    if (!enemy_see_me)
        flags.Or(FLAG_ENEMY_DOESNT_SEE_ME);

    float dist_now, dist_prev;
    if (prev_enemy == enemy)
    {
        dist_now = position.distance_to(monster->Position());
        dist_prev = prev_enemy_position.distance_to(monster->Position());

        if (_abs(dist_now - dist_prev) < 0.2f)
            flags.Or(FLAG_ENEMY_STANDING);
        else
        {
            if (dist_now < dist_prev)
                flags.Or(FLAG_ENEMY_GO_CLOSER);
            else
                flags.Or(FLAG_ENEMY_GO_FARTHER);

            if (_abs(dist_now - dist_prev) < 1.2f)
            {
                if (dist_now < dist_prev)
                    flags.Or(FLAG_ENEMY_GO_CLOSER_FAST);
                else
                    flags.Or(FLAG_ENEMY_GO_FARTHER_FAST);
            }
        }

        if (flags.is(FLAG_ENEMY_STANDING) && flags.is(FLAG_ENEMY_DOESNT_SEE_ME))
            flags.Or(FLAG_ENEMY_DOESNT_KNOW_ABOUT_ME);
    }
    else
        flags.Or(FLAG_ENEMY_STATS_NOT_READY);

    // сохранить текущего врага
    prev_enemy = enemy;
    prev_enemy_position = position;

    expediency = true;

    if (enemy && see_enemy_now())
    {
        my_vertex_enemy_last_seen = monster->ai_location().level_vertex_id();
        enemy_vertex_enemy_last_seen = enemy->ai_location().level_vertex_id();

        if (m_time_start_see_enemy == 0)
            m_time_start_see_enemy = time();
    }
    else
        m_time_start_see_enemy = 0;

    m_time_updated = time();
}

void CMonsterEnemyManager::force_enemy(const CEntityAlive* enemy)
{
    this->enemy = enemy;
    position = enemy->Position();
    vertex = enemy->ai_location().level_vertex_id();
    time_last_seen = time();

    forced = true;

    update();
}

void CMonsterEnemyManager::unforce_enemy()
{
    enemy = monster->EnemyMemory.get_enemy();

    if (enemy)
    {
        SMonsterEnemy enemy_info = monster->EnemyMemory.get_enemy_info();
        position = enemy_info.position;
        vertex = enemy_info.vertex;
        time_last_seen = enemy_info.time;
    }

    forced = false;

    update();
}

u32 CMonsterEnemyManager::get_enemies_count() { return monster->EnemyMemory.get_enemies_count(); }

void CMonsterEnemyManager::reinit()
{
    enemy = 0;
    time_last_seen = 0;
    flags.zero();
    forced = false;
    prev_enemy = 0;
    danger_type = eNone;
    m_nlc_panic_until = 0;

    my_vertex_enemy_last_seen = monster->ai_location().level_vertex_id();
    enemy_vertex_enemy_last_seen = u32(-1);

    m_time_updated = 0;
    m_time_start_see_enemy = 0;

    script_enemy();
}

void CMonsterEnemyManager::add_enemy(const CEntityAlive* enemy) { monster->EnemyMemory.add_enemy(enemy); }

bool CMonsterEnemyManager::see_enemy_now() { return monster->memory().visual().visible_right_now(enemy); }

bool CMonsterEnemyManager::see_enemy_now(const CEntityAlive* enemy) { return monster->memory().visual().visible_right_now(enemy); }

bool CMonsterEnemyManager::see_enemy_recently() { return see_enemy_recently(enemy); }

bool CMonsterEnemyManager::see_enemy_recently(const CEntityAlive* enemy) { return monster->memory().visual().visible_now(enemy); }

bool CMonsterEnemyManager::enemy_see_me_now()
{
    if (Actor() == enemy)
    {
        return (Actor()->memory().visual().visible_right_now(monster));
    }
    else
    {
        CCustomMonster* cm = const_cast<CEntityAlive*>(enemy)->cast_custom_monster();
        if (cm)
        {
            return cm->memory().visual().visible_right_now(monster);
        }
    }

    return false;
}

bool CMonsterEnemyManager::is_faced(const CEntityAlive* object0, const CEntityAlive* object1)
{
    if (object0->Position().distance_to(object1->Position()) > object0->ffGetRange())
    {
        return false;
    }

    float yaw1, pitch1, yaw2, pitch2, fYawFov, fPitchFov, fRange;
    Fvector tPosition = object0->Position();

    yaw1 = object0->Orientation().yaw;
    pitch1 = object0->Orientation().pitch;
    fYawFov = angle_normalize_signed(object0->ffGetFov() * PI / 180.f);
    fRange = object0->ffGetRange();

    fYawFov = angle_normalize_signed((_abs(fYawFov) + _abs(atanf(1.f / tPosition.distance_to(object1->Position())))) / 2.f);
    fPitchFov = angle_normalize_signed(fYawFov * 1.f);
    tPosition.sub(object1->Position());
    tPosition.mul(-1);
    tPosition.getHP(yaw2, pitch2);
    yaw1 = angle_normalize_signed(yaw1);
    pitch1 = angle_normalize_signed(pitch1);
    yaw2 = angle_normalize_signed(yaw2);
    pitch2 = angle_normalize_signed(pitch2);
    if ((angle_difference(yaw1, yaw2) <= fYawFov) && (angle_difference(pitch1, pitch2) <= fPitchFov))
        return (true);
    return (false);
}

bool CMonsterEnemyManager::is_enemy(const CEntityAlive* obj) { return ((monster->g_Team() != obj->g_Team()) && monster->is_relation_enemy(obj) && obj->g_Alive()); }

const Fvector& CMonsterEnemyManager::get_enemy_position() { return position; }

void CMonsterEnemyManager::transfer_enemy(CBaseMonster* friend_monster)
{
    // если у friend_monster нет врага
    if (!friend_monster->EnemyMan.get_enemy())
        return;

    monster->EnemyMemory.add_enemy(friend_monster->EnemyMan.get_enemy(), friend_monster->EnemyMan.get_enemy_position(), friend_monster->EnemyMan.get_enemy_vertex(),
                                   friend_monster->EnemyMan.get_enemy_time_last_seen());
}

u32 CMonsterEnemyManager::see_enemy_duration() { return ((m_time_start_see_enemy == 0) ? 0 : (time() - m_time_start_see_enemy)); }

void CMonsterEnemyManager::script_enemy() { m_script_enemy = 0; }

void CMonsterEnemyManager::script_enemy(const CEntityAlive& enemy) { m_script_enemy = &enemy; }

void CMonsterEnemyManager::remove_links(CObject* O)
{
    if (enemy == O)
    {
        enemy = NULL;
    }
    if (prev_enemy == O)
    {
        prev_enemy = NULL;
    }
    if (m_script_enemy == O)
    {
        m_script_enemy = NULL;
    }
}