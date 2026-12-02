#pragma once

#include "../xr_3da/bone.h" // BI_NONE

// NLC: HUD anchors (docs/HAND_STATUS_DESIGN.md 3.4). Named UI roots locked to bones of the arm models and drawn in
// the 3D HUD UI stage (player_hud::render_item_ui, the stage the elite detector screen uses). Lua builds statics
// into a root with CScriptXmlInit; the engine only places and draws it.
//
// Config: [nlc_hud_anchors] list = name,...; per anchor section [nlc_hud_anchor_<name>]:
//   arm = left | right, bone, pos (m), rot (deg, h/p/b), scale (UI unit -> m, per axis), size (UI units)
// Per hands section override: anchor_<name>_pos, anchor_<name>_rot.
//
// Owned by player_hud (one per level). Lua must drop every static it built when nlc_hud_anchor_epoch() changes.

class CUIWindow;
class IKinematics;

class CNlcHudAnchors
{
public:
    CNlcHudAnchors();
    ~CNlcHudAnchors();

    // a hands visual was (re)loaded: resolve bones, apply the hands section's offsets
    void bind(const shared_str& hud_sect, IKinematics* right, IKinematics* left);

    void arm_drawn(u8 arm) { if (arm < 2) m_arm_frame[arm] = Device.dwFrame; }

    bool render_query() const;
    void render(const Fmatrix& right_xform, IKinematics* right, const Fmatrix& left_xform, IKinematics* left);
    void update();

    CUIWindow* root(LPCSTR name) const;
    bool set_enabled(LPCSTR name, bool on);
    bool drawn(LPCSTR name) const;
    bool set_offset(LPCSTR name, const Fvector& pos, const Fvector& rot_deg);
    bool set_scale(LPCSTR name, const Fvector& scale);

    static u32 epoch() { return s_epoch; }

private:
    struct anchor
    {
        shared_str name;
        shared_str bone_name;
        u8 arm{1}; // 0 = right arm model (m_model), 1 = left (m_model_2)
        Fvector base_pos{}, base_rot{}; // anchor section
        Fvector pos{}, rot{}; // effective
        bool tuned{}; // live offset from Lua: kept across hands visual changes
        Fvector scale{};
        Fvector2 size{};
        u16 bone_id{BI_NONE};
        bool enabled{true};
        CUIWindow* root{};
        Fmatrix offset{};
        u32 drawn_frame{};
    };

    void rebuild_offset(anchor& a);
    anchor* find(LPCSTR name);
    const anchor* find(LPCSTR name) const;
    bool visible(const anchor& a) const;

    xr_vector<anchor> m_anchors;
    u32 m_arm_frame[2]{};
    u32 m_update_frame{};

    static u32 s_epoch;
};
