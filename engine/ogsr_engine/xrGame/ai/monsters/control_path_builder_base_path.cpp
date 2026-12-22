#include "stdafx.h"
#include "control_path_builder_base.h"
#include "cover_point.h"
#include "../../cover_manager.h"
#include "../../cover_evaluators.h"
#include "BaseMonster/base_monster.h"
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
