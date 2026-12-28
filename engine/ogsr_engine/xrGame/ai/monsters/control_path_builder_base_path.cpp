#include "stdafx.h"
#include "control_path_builder_base.h"
#include "cover_point.h"
#include "../../cover_manager.h"
#include "../../cover_evaluators.h"
#include "BaseMonster/base_monster.h"
#include "monster_home.h"
#include "../../detail_path_manager.h"
#include "../../level_location_selector.h"
#include "../../level_path_manager.h"
#include "../../ai_object_location.h"
#include "anomaly_detector.h"

const float pmt_find_point_dist = 30.f;
const u32 pmt_find_random_pos_attempts = 5;

//////////////////////////////////////////////////////////////////////////
bool CControlPathBuilderBase::target_point_need_update()
{
    if ((m_state & eStatePathFailed) == eStatePathFailed)
        return true;
    else if (m_state == eStatePathValid)
    {
        // если путь ещё не завершен
        if (!m_man->path_builder().is_path_end(m_distance_to_path_end))
        {
            if (m_target_actual && !global_failed())
                return false; // если global_failed - игнорировать актуальность

            // если первый раз строим
            if (m_last_time_target_set == 0)
                return true;

            // если время движения по пути не вышло, не перестраивать
            return (m_last_time_target_set + m_time < time());
        }

        // return (!m_target_actual); // логический конец пути
        return (true);
        //} else if ((m_state & eStateWaitParamsApplied) == eStateWaitParamsApplied) {
        //	return false;
    }
    else if ((m_state & eStateWaitNewPath) == eStateWaitNewPath)
    {
        return false;
    }
    else if ((m_state & eStateNoPath) == eStateNoPath)
    {
        return true;
    }
    else if ((m_state & eStatePathEnd) == eStatePathEnd)
    {
        if (m_target_set.node() != m_object->ai_location().level_vertex_id())
            return true; // физический конец пути
    }

    return false;
}

//////////////////////////////////////////////////////////////////////////
// Нахождение m_target_found
// На входе есть установленные нода и позиция m_target_set
void CControlPathBuilderBase::find_target_point_set()
{
    m_target_found.set(m_target_set.position(), m_target_set.node());

    //---------------------------------------------------
    // Быстрые тесты

    if (m_target_type == eMoveToTarget)
    {
        // 1. быстрый тест на достижимость цели
        Fvector new_position = m_target_found.position();
        if (m_man->path_builder().valid_and_accessible(new_position, m_target_found.node()))
        {
            m_target_found.set_position(new_position);
            return;
        }
        m_target_found.set_position(new_position);
        // 2. быстрый тест на недостижимость цели (выбрать случайную позицию)
        if (!m_man->path_builder().accessible(m_target_found.position()))
        {
            Fvector new_position = m_target_found.position();
            m_target_found.set_node(m_man->path_builder().restrictions().accessible_nearest(m_target_found.position(), new_position));
            m_target_found.set_position(new_position);
            if (nlc_closed_target(new_position, m_target_found.node()))
                return;
            Fvector pos_random;
            Fvector dir;
            dir.random_dir();

            pos_random.mad(m_object->Position(), dir, pmt_find_point_dist);
            set_target_accessible(m_target_found, pos_random);

            if (m_target_found.node() != u32(-1))
                return;
        }
    }

    m_target_found.set_node(u32(-1));

    //---------------------------------------------------
    // I. Выбрать позицию

    if (m_target_type == eRetreatFromTarget)
    {
        Fvector dir;

        dir.sub(m_object->Position(), m_target_found.position());
        dir.normalize_safe();
        m_target_found.set_position(Fvector(m_target_found.position()).mad(m_object->Position(), dir, pmt_find_point_dist));
    }

    // проверить позицию на accessible
    if (!m_man->path_builder().accessible(m_target_found.position()))
    {
        Fvector new_position = m_target_found.position();
        m_target_found.set_node(m_man->path_builder().restrictions().accessible_nearest(Fvector().set(m_target_found.position()), new_position));
        m_target_found.set_position(new_position);
    }

    // если новая позиция = позиции монстра - выбрать рандомную валидную позицию
    for (u32 i = 0; i < pmt_find_random_pos_attempts; i++)
    {
        if (m_target_found.position().similar(m_object->Position(), 0.5f))
        {
            Fvector pos_random;
            Fvector dir;
            dir.random_dir();

            pos_random.mad(m_object->Position(), dir, pmt_find_point_dist);
            set_target_accessible(m_target_found, pos_random);
        }
        else
            break;
    }

    if (m_target_found.node() != u32(-1))
        return;

    if (!ai().level_graph().valid_vertex_position(m_target_found.position()))
    {
        find_target_point_failed();
        return;
    }
    //---------------------------------------------------
    // II. Выбрана позиция, ищем ноду

    find_node();
}

// NLC: true = m_target_found is set. The stock code found the nearest open point and then overwrote it with a random one within 30 m
// of the monster: it ran off from an enemy standing beside an anomaly. Only for targets closed by anomalies and nothing else (a leash
// or a restrictor of a script keeps the stock behaviour). Once there it paces near the point instead of standing still.
bool CControlPathBuilderBase::nlc_closed_target(const Fvector& nearest, u32 node)
{
    if (!m_object->nlc_closed_nearest() || !ai().level_graph().valid_vertex_id(node) || !m_object->anomaly_detector().nlc_closed_by_anomalies_only(m_target_set.position()))
        return false;
    const u32 now = Device.dwTimeGlobal;
    const Fvector& self = m_object->Position();
    const bool there = nearest.distance_to(self) < 2.f; // a run overshoots it
    if (CBaseMonster::nlc_restr_debug() && now >= m_nlc_closed_log)
    {
        m_nlc_closed_log = now + 5000;
        Msg("~ [restr] t=%u [%s] its target is closed by an anomaly: %s the open point nearest to it, %.1f m from the target", now, m_object->cName().c_str(),
            there ? "paces near" : "goes to", nearest.distance_to(m_target_set.position()));
    }
    // on its way to a point beside it
    if (now < m_nlc_pace_until && m_nlc_pace.distance_to(self) > 0.8f && m_nlc_pace.distance_to(nearest) < 9.f && m_man->path_builder().accessible(m_nlc_pace) &&
        m_man->path_builder().accessible(m_nlc_pace_node))
    {
        m_target_found.set(m_nlc_pace, m_nlc_pace_node);
        return true;
    }
    m_nlc_pace_until = 0;
    if (!there)
        return true; // the caller has set the nearest point
    for (u32 i = 0; i < pmt_find_random_pos_attempts; ++i)
    {
        const float yaw = ::Random.randF(0.f, PI_MUL_2), dist = ::Random.randF(3.5f, 6.5f);
        const Fvector p = Fvector().set(nearest.x + _cos(yaw) * dist, nearest.y, nearest.z + _sin(yaw) * dist);
        if (!ai().level_graph().valid_vertex_position(p) || !m_man->path_builder().accessible(p))
            continue;
        const u32 v = ai().level_graph().vertex_id(p);
        if (!ai().level_graph().valid_vertex_id(v) || !m_man->path_builder().accessible(v))
            continue;
        const Fvector at = ai().level_graph().vertex_position(v);
        if (_abs(at.y - nearest.y) > 2.f) // another floor
            continue;
        // straight there, not round a wall
        m_man->path_builder().restrictions().add_border(self, at);
        const u32 line = ai().level_graph().check_position_in_direction(m_object->ai_location().level_vertex_id(), self, at);
        m_man->path_builder().restrictions().remove_border();
        if (!ai().level_graph().valid_vertex_id(line))
            continue;
        m_nlc_pace = at;
        m_nlc_pace_node = v;
        m_nlc_pace_until = now + 2500;
        m_target_found.set(at, v);
        return true;
    }
    return false; // nowhere to go here: the stock random point
}

// NLC: the flight (docs/MUTANT_FLEE_DESIGN.md C2). Stock aims 30 m straight away without a look at the ground: at a wall the way there may
// lead past the enemy, at a leash and after a failed path it ran in a random direction
void CControlPathBuilderBase::nlc_flee_mark_bad(float yaw)
{
    auto& slot = m_nlc_flee_bad[0].until <= m_nlc_flee_bad[1].until ? m_nlc_flee_bad[0] : m_nlc_flee_bad[1];
    slot.yaw = yaw;
    slot.until = Device.dwTimeGlobal + 4000;
}

void CControlPathBuilderBase::nlc_flee_new_way()
{
    if (m_nlc_flee_ok)
        nlc_flee_mark_bad(m_nlc_flee_yaw);
    prepare_builder();
}

void CControlPathBuilderBase::nlc_flee_give_up(u32 time_ms)
{
    prepare_builder();
    m_nlc_flee_off = Device.dwTimeGlobal + time_ms;
    m_time_global_failed_started = time();
}

bool CControlPathBuilderBase::nlc_flee_target()
{
    const CBaseMonster::SNlcFleeParams& p = m_object->m_nlc_flee_p;
    const u32 now = Device.dwTimeGlobal;
    if (now < m_nlc_flee_off)
        return false;
    if (now < m_nlc_flee_next)
        return m_nlc_flee_ok; // m_target_found still holds the last one

    const u32 start = m_object->ai_location().level_vertex_id();
    if (!ai().level_graph().valid_vertex_id(start))
        return false;
    const Fvector self = m_object->Position();
    const Fvector enemy = m_target_set.position();

    // the last way failed before it got anywhere
    if (m_nlc_flee_ok && global_failed() && m_time_global_failed_started >= m_nlc_flee_time && self.distance_to_xz(m_nlc_flee_from) < 2.f)
        nlc_flee_mark_bad(m_nlc_flee_yaw);

    Fvector away = Fvector().sub(self, enemy);
    away.y = 0.f;
    const float base = away.square_magnitude() > EPS_L ? atan2f(away.x, away.z) : ::Random.randF(0.f, PI_MUL_2);
    const bool running = m_nlc_flee_ok && now < m_nlc_flee_time + 4000;
    const Fvector from = ai().level_graph().vertex_position(start);

    static constexpr float turns[] = {0.f, 20.f, -20.f, 40.f, -40.f, 60.f, -60.f, 80.f};
    const float side = ::Random.randI(2) ? 1.f : -1.f;
    float best = -flt_max, best_yaw = 0.f, best_turn = 0.f;
    u32 best_node = u32(-1), open = 0;

    m_man->path_builder().restrictions().add_border(start, p.dist);
    for (const float turn : turns)
    {
        const float yaw = base + deg2rad(turn * side);
        bool bad = false;
        for (const auto& b : m_nlc_flee_bad)
            bad = bad || (now < b.until && angle_difference(angle_normalize(yaw), angle_normalize(b.yaw)) < deg2rad(15.f));
        if (bad)
            continue;
        float reach = p.dist;
        Fvector to;
        do
        {
            to.set(from.x + _sin(yaw) * reach, from.y, from.z + _cos(yaw) * reach);
            reach -= 3.f;
        } while (reach >= p.min_dist && !ai().level_graph().valid_vertex_position(to)); // not over the edge of the map
        if (!ai().level_graph().valid_vertex_position(to))
            continue;
        u32 node = u32(-1);
        ai().level_graph().farthest_vertex_in_direction(start, from, to, node, nullptr, true);
        if (!ai().level_graph().valid_vertex_id(node) || node == start)
            continue;
        const Fvector end = ai().level_graph().vertex_position(node);
        if (self.distance_to_xz(end) < p.min_dist)
            continue;
        ++open;
        float score = end.distance_to_xz(enemy) + ::Random.randF(0.f, 1.5f);
        if (running && angle_difference(angle_normalize(yaw), angle_normalize(m_nlc_flee_yaw)) < deg2rad(30.f))
            score += 3.f; // no zigzag at every new target
        score -= _max(m_object->Home->nlc_outside(end, 1.f), 0.f);
        if (score > best)
        {
            best = score;
            best_yaw = yaw;
            best_turn = turn * side;
            best_node = node;
        }
    }
    m_man->path_builder().restrictions().remove_border();

    if (best_node != u32(-1) && !m_man->path_builder().accessible(best_node))
        best_node = u32(-1);

    const bool was_ok = m_nlc_flee_ok;
    m_nlc_flee_next = now + 300;
    m_nlc_flee_ok = best_node != u32(-1);
    if (!m_nlc_flee_ok)
    {
        if (CBaseMonster::s_nlc_flee_debug && (was_ok || now > m_nlc_flee_time + 5000))
            Msg("~ [flee] t=%u [%s] no straight way of %.0f m: %s", now, m_object->cName().c_str(), p.min_dist, global_failed() ? "random" : "cover or nearest point");
        m_nlc_flee_time = now;
        return false;
    }
    m_target_found.set(ai().level_graph().vertex_position(best_node), best_node);
    if (CBaseMonster::s_nlc_flee_debug && (!running || angle_difference(angle_normalize(best_yaw), angle_normalize(m_nlc_flee_yaw)) > deg2rad(30.f)))
        Msg("~ [flee] t=%u [%s] way: %.0f deg aside, %.1f m, %.1f m -> %.1f m from the enemy (%u of 8 open)", now, m_object->cName().c_str(), _abs(best_turn),
            self.distance_to_xz(m_target_found.position()), self.distance_to_xz(enemy), m_target_found.position().distance_to_xz(enemy), open);
    m_nlc_flee_yaw = best_yaw;
    m_nlc_flee_time = now;
    m_nlc_flee_from = self;
    return true;
}

//////////////////////////////////////////////////////////////////////////
// if path FAILED
void CControlPathBuilderBase::find_target_point_failed()
{
    // если новая позиция = позиции монстра - выбрать рандомную валидную позицию
    for (u32 i = 0; i < pmt_find_random_pos_attempts; i++)
    {
        Fvector pos_random;
        Fvector dir;
        dir.random_dir();

        pos_random.mad(m_object->Position(), dir, pmt_find_point_dist);
        set_target_accessible(m_target_found, pos_random);

        if (!m_target_found.position().similar(m_object->Position(), 0.5f))
            break;
    }

    if (m_target_found.node() != u32(-1))
        return;

    //---------------------------------------------------
    // II. Выбрана позиция, ищем ноду
    find_node();
}

void CControlPathBuilderBase::find_node()
{
    // нода в прямой видимости?
    m_man->path_builder().restrictions().add_border(m_object->Position(), m_target_found.position());
    m_target_found.set_node(ai().level_graph().check_position_in_direction(m_object->ai_location().level_vertex_id(), m_object->Position(), m_target_found.position()));
    m_man->path_builder().restrictions().remove_border();

    if (ai().level_graph().valid_vertex_id(m_target_found.node()) && m_man->path_builder().accessible(m_target_found.node()))
    {
        // корректировка позиции
        Fvector new_position = m_target_found.position();
        m_man->path_builder().fix_position(Fvector().set(m_target_found.position()), m_target_found.node(), new_position);
        m_target_found.set_position(new_position);
        return;
    }

    // искать ноду по прямому запросу
    if (ai().level_graph().valid_vertex_position(m_target_found.position()))
    {
        m_target_found.set_node(ai().level_graph().vertex_id(m_target_found.position()));
        if (ai().level_graph().valid_vertex_id(m_target_found.node()) && m_man->path_builder().accessible(m_target_found.node()))
        {
            // корректировка позиции
            Fvector new_position = m_target_found.position();
            m_man->path_builder().fix_position(Fvector().set(m_target_found.position()), m_target_found.node(), new_position);
            m_target_found.set_position(new_position);
            return;
        }
    }

    // находим с помощью каверов
    if (m_cover_info.use_covers)
    {
        m_cover_approach->setup(m_target_found.position(), m_cover_info.min_dist, m_cover_info.max_dist, m_cover_info.deviation);
        const CCoverPoint* point = ai().cover_manager().best_cover(m_object->Position(), m_cover_info.radius, *m_cover_approach);
        // нашли кавер?
        if (point)
        {
            m_target_found.set_node(point->m_level_vertex_id);
            m_target_found.set_position(point->m_position);
            return;
        }
    }

    // нода не найдена. на следующем этапе будет использован селектор
    m_target_found.set_node(m_man->path_builder().find_nearest_vertex(m_object->ai_location().level_vertex_id(), m_target_found.position(), 30.f));
    m_target_found.set_position(ai().level_graph().vertex_position(m_target_found.node()));
}
