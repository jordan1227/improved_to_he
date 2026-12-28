#pragma once

class CBaseMonster;
class CPatrolPath;

class CMonsterHome
{
    CBaseMonster* m_object;
    const CPatrolPath* m_path;
    u32 m_level_vertex_id;
    float m_radius_min;
    float m_radius_max;
    float m_radius_middle;
    u32 min_move_dist;
    u32 max_move_dist;

    bool m_aggressive;

public:
    CMonsterHome(CBaseMonster* obj) { m_object = obj; }

    void load(LPCSTR line);
    void setup(LPCSTR path_name, float min_radius, float max_radius, bool aggressive = false, float middle_radius = 0.f);
    void setup(u32 lv_ID, float min_radius, float max_radius, bool aggressive = false, float middle_radius = 0.f);
    void remove_home();
    void set_move_dists(u32 min_dist, u32 max_dist);

    u32 get_place_in_min_home();
    u32 get_place_in_mid_home();
    u32 get_place_in_max_home_to_direction(Fvector to_direction);
    u32 get_place_in_max_home();
    u32 get_place();
    u32 get_place_in_cover();
    bool at_home();
    bool at_home(const Fvector& pos);
    bool at_home(const Fvector& pos, float radius);
    bool at_min_home(const Fvector& pos);
    bool at_mid_home(const Fvector& pos);
    // NLC: m outside of the nearest of its circles ( below 0: inside ), a difference in height counts height_k times: another floor is outside
    float nlc_outside(const Fvector& pos, float height_k);
    Fvector get_home_point();
    float get_min_radius() { return m_radius_min; }
    float get_mid_radius() { return m_radius_middle; }
    float get_max_radius() { return m_radius_max; };
    IC bool has_home() { return (m_path != 0 || m_level_vertex_id != u32(-1)); }
    IC bool is_aggressive() { return m_aggressive; }
    void setup(CPatrolPath*, float, float, bool = false, float = 0.f);

    // NLC: a controller thrall ignores its home (the attack state would send it back there);
    // nlc_resume restores it unless a script set a new home meanwhile
    void nlc_suspend()
    {
        if (m_nlc_suspended)
            return;
        m_nlc_path = m_path;
        m_nlc_level_vertex_id = m_level_vertex_id;
        m_nlc_aggressive = m_aggressive;
        m_nlc_suspended = true;
        remove_home();
    }
    void nlc_resume()
    {
        if (!m_nlc_suspended)
            return;
        m_nlc_suspended = false;
        if (has_home())
            return;
        m_path = m_nlc_path;
        m_level_vertex_id = m_nlc_level_vertex_id;
        m_aggressive = m_nlc_aggressive;
    }

private:
    bool m_nlc_suspended{};
    const CPatrolPath* m_nlc_path{};
    u32 m_nlc_level_vertex_id{u32(-1)};
    bool m_nlc_aggressive{};
};
