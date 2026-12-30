#pragma once
#include "firedeps.h"

#include "../xr_3da/ObjectAnimator.h"
#include "../Include/xrRender/Kinematics.h"
#include "../Include/xrRender/KinematicsAnimated.h"

#include "actor_defs.h"

class player_hud;
class CHudItem;
class CMotionDef;
struct attachable_hud_item;
class CNlcHudAnchors; // NLC: nlc_hud_anchors.h

struct motion_descr
{
    MotionID mid;
    shared_str name;

    const char* eff_name{};
    const char* prefix{};
};

struct motion_params
{
    float speed_k{1.0f};
    float start_k{0.0f};
    float stop_k{1.0f};
};

struct player_hud_motion
{
    motion_params params{};

    shared_str m_base_name;
    shared_str m_additional_name;

    xr_vector<motion_descr> m_animations;
    xr_vector<motion_descr> m_additional_animations;
};

struct player_hud_motion_container
{
    string_unordered_map<shared_str, player_hud_motion> m_anims;
    player_hud_motion* find_motion(const shared_str& name);
    void load(bool has_separated_hands, IKinematicsAnimated* model, IKinematicsAnimated* animatedHudItem, const shared_str& sect);
};

struct hand_motions
{
    shared_str section;
    player_hud_motion_container pm;
};

struct hud_item_measures
{
    enum
    {
        e_fire_point = (1 << 0),
        e_fire_point2 = (1 << 1),
        e_shell_point = (1 << 2),
        e_16x9_mode_now = (1 << 3)
    };
    Flags8 m_prop_flags;

    Fvector m_item_attach[2]{}; // pos,rot

    enum m_hands_offset_coords : u8
    {
        m_hands_offset_pos,
        m_hands_offset_rot,
        m_hands_offset_size
    };
    enum m_hands_offset_type : u8
    {
        m_hands_offset_type_normal, // Не прицеливаемся
        m_hands_offset_type_aim, // Смотрим в механический прицел
        m_hands_offset_type_gl, // Смотрим в механический прицел в режиме ПГ
        m_hands_offset_type_aim_scope, // Смотрим в присоединяемый нетекстурный прицел (будь то 3д прицел или колиматор) если включен "use_scope_zoom"
        m_hands_offset_type_gl_scope, // Смотрим в присоединяемый нетекстурный прицел (будь то 3д прицел или колиматор) в режиме ПГ если включен "use_scope_grenade_zoom" - мне вот
                                      // щас не понятно зачем это надо, но это как-то используют.
        m_hands_offset_type_aim_gl_normal, // Смотрим в механический прицел если гранатомет присоединен
        m_hands_offset_type_gl_normal_scope, // Смотрим в присоединяемый нетекстурный прицел (будь то 3д прицел или колиматор) если включен "use_scope_zoom" и гранатомет
                                             // присоединен
        m_hands_offset_type_aim_alt,
        m_hands_offset_type_size
    };
    Fvector m_hands_offset[m_hands_offset_size][m_hands_offset_type_size]{};

    u16 m_fire_bone;
    Fvector m_fire_point_offset;
    u16 m_fire_bone2;
    Fvector m_fire_point2_offset;
    u16 m_shell_bone;
    Fvector m_shell_point_offset;
    Fvector m_shoot_point_offset{};

    Fvector m_hands_attach[2]{}; // pos,rot

    void load(const shared_str& sect_name, IKinematics* K);

    bool useCopFirePoint{};
};

enum eMovementLayers
{
    eAimWalk = 0,
    eAimCrouch,
    eCrouch,
    eWalk,
    eRun,
    eSprint,
    move_anms_end
};

struct movement_layer
{
    CObjectAnimator* anm;
    float blend_amount[2];
    bool active;
    float m_power;
    Fmatrix blend;
    u8 m_part{};
    float m_nlc_base_speed{1.f}; // NLC pass 3: the configured speed; the gait cadence scales it

    movement_layer()
    {
        blend.identity();
        anm = xr_new<CObjectAnimator>();
        blend_amount[0] = 0.f;
        blend_amount[1] = 0.f;
        active = false;
        m_power = 1.f;
    }

    ~movement_layer() { xr_delete(anm); }

    void Load(LPCSTR name) const
    {
        if (xr_strcmp(name, anm->Name()))
            anm->Load(name);
    }

    void Play(bool bLoop = true)
    {
        if (!anm->Name())
            return;

        if (IsPlaying())
        {
            active = true;
            return;
        }

        anm->Play(bLoop);
        active = true;
    }

    bool IsPlaying() { return anm->IsPlaying(); }

    void Stop(bool bForce)
    {
        if (bForce)
        {
            anm->Stop();
            blend_amount[0] = 0.f;
            blend_amount[1] = 0.f;
            blend.identity();
        }

        active = false;
    }

    const Fmatrix& XFORM(u8 part)
    {
        auto min_jerk_interp = [](const float t) {
            const float t3 = t * t * t;
            return t3 * (6.0f * t * t - 15.0f * t + 10.0f);
        };

        const float eased = min_jerk_interp(blend_amount[part]);

        // Rotation interpolation
        Fquaternion qA;
        qA.identity();
        Fquaternion qB;
        qB.set(anm->XFORM());
        {
            // Take m_power into account
            float angle;
            if (Fvector axis; qB.get_axis_angle(axis, angle))
            {
                angle *= m_power;
                qB.rotation(axis, angle);
            }
        }
        Fquaternion q;
        q.slerp(qA, qB, eased);

        // Translation interpolation
        Fvector t = anm->XFORM().c;
        t.mul(m_power * eased);

        blend.mk_xform(q, t);

        return blend;
    }
};


struct script_layer
{
    shared_str m_name;
    CObjectAnimator* anm;
    float blend_amount;
    float m_power;
    bool active;
    Fmatrix blend;
    u8 m_part;
    shared_str m_pivot_bone;

    script_layer(LPCSTR name, u8 part, float speed = 1.f, float power = 1.f, bool looped = true, LPCSTR pivot_bone = nullptr)
    {
        m_name = name;
        m_part = part;
        m_power = power;
        m_pivot_bone = pivot_bone;
        blend.identity();
        anm = xr_new<CObjectAnimator>();
        anm->Load(name);
        anm->Play(looped);
        anm->Speed() = speed;
        blend_amount = 0.f;
        active = true;
    }

    ~script_layer()
    {
        xr_delete(anm);
    }

    bool IsPlaying() const { return anm->IsPlaying(); }

    void Stop(bool bForce)
    {
        if (bForce)
        {
            anm->Stop();
            blend_amount = 0.f;
            blend.identity();
        }

        active = false;
    }

    const Fmatrix& XFORM()
    {
        auto min_jerk_interp = [](const float t) {
            const float t3 = t * t * t;
            return t3 * (6.0f * t * t - 15.0f * t + 10.0f);
        };

        const float eased = min_jerk_interp(blend_amount);

        // Rotation interpolation
        Fquaternion qA;
        qA.identity();
        Fquaternion qB;
        qB.set(anm->XFORM());
        {
            // Take m_power into account
            float angle;
            if (Fvector axis; qB.get_axis_angle(axis, angle))
            {
                angle *= m_power;
                qB.rotation(axis, angle);
            }
        }
        Fquaternion q;
        q.slerp(qA, qB, eased);

        // Translation interpolation
        Fvector t = anm->XFORM().c;
        t.mul(m_power * eased);

        blend.mk_xform(q, t);

        return blend;
    }
};

struct attachable_hud_item
{
private:
    player_hud_motion_container m_hand_motions;

public:
    
    player_hud* m_parent{};
    CHudItem* m_parent_hud_item{};
    shared_str m_sect_name;
    shared_str m_visual_name;
    IKinematics* m_model{};
    IRenderVisual* m_nlc_rimed{}; // as player_hud::m_nlc_rimed
    u16 m_attach_place_idx{};
    hud_item_measures m_measures{};
    bool m_has_separated_hands{};

    // runtime positioning
    Fmatrix m_attach_offset;
    Fmatrix m_item_transform;

    // props
    u32 m_upd_firedeps_frame;

    attachable_hud_item(player_hud* pparent) : m_parent(pparent), m_upd_firedeps_frame(u32(-1)) {}
    ~attachable_hud_item();

    void load(const shared_str& sect_name);
    void update(bool bForce);
    void setup_firedeps(firedeps& fd);
    void render(u32 context_id, IRenderable* root);
    void render_item_ui();
    bool render_item_ui_query();
    bool need_renderable();
    void set_bone_visible(const shared_str& bone_name, BOOL bVisibility, BOOL bSilent = FALSE);
    void set_bone_visible(const xr_vector<shared_str>& bone_names, BOOL bVisibility, BOOL bSilent = FALSE);
    BOOL get_bone_visible(const shared_str& bone_name);
    bool has_bone(const shared_str& bone_name);
    void debug_draw_firedeps();

    player_hud_motion* find_motion(const shared_str& name);

    // hands bind position
    Fvector& hands_attach_pos();
    Fvector& hands_attach_rot();

    // hands runtime offset
    Fvector& hands_offset_pos();
    Fvector& hands_offset_rot();

    u32 anim_play(const shared_str& anim_name, BOOL bMixIn, const CMotionDef*& md, bool randomAnim, float speed = 1.f);

    void tune(const Ivector& values);
};

class player_hud
{
public:
    player_hud();
    ~player_hud();
    void load(const shared_str& model_name, bool force = false);
    void load_default() { load("actor_hud_05"); };
    void update(const Fmatrix& trans);
    void render_hud(u32 context_id, IRenderable* root);
    void render_item_ui();
    bool render_item_ui_query();

    u32 anim_play(u16 part, const motion_params& P, const motion_descr& M, BOOL bMixIn, const CMotionDef*& md, float speed, bool hasHands, IKinematicsAnimated* itemModel = nullptr);

    const shared_str& section_name() const { return m_sect_name; }
    attachable_hud_item* create_hud_item(const shared_str& sect);

    void attach_item(CHudItem* item);
    bool allow_activation(CHudItem* item);
    attachable_hud_item* attached_item(u16 item_idx) { return m_attached_items[item_idx]; };
    void detach_item_idx(u16 idx);
    void detach_item(CHudItem* item);
    void detach_all_items()
    {
        m_attached_items[0] = nullptr;
        m_attached_items[1] = nullptr;
    }

    void calc_transform(u16 attach_slot_idx, const Fmatrix& offset, Fmatrix& result);
    void tune(const Ivector& values);

    u32 motion_length(const motion_params& P, const motion_descr& M, const CMotionDef*& md, IKinematicsAnimated* itemModel, float speed);
    u32 motion_length(const shared_str& anim_name, const shared_str& hud_name, const CMotionDef*& md, float speed = 1.f);

    void OnMovementChanged(ACTOR_DEFS::EMoveCommand cmd);
    void re_sync_anim(u8 part, float blend_time = -1.f);
    void GetLHandBoneOffsetPosDir(const shared_str& bone_name, Fvector& dest_pos, Fvector& dest_dir, const Fvector& offset);

    Fvector target_thumb0rot{}, target_thumb01rot{}, target_thumb02rot{};
    Fvector thumb0rot{}, thumb01rot{}, thumb02rot{};
    void reset_thumb(bool bForce)
    {
        if (bForce)
        {
            thumb0rot.set(0.f, 0.f, 0.f);
            thumb01rot.set(0.f, 0.f, 0.f);
            thumb02rot.set(0.f, 0.f, 0.f);
        }
        target_thumb0rot.set(0.f, 0.f, 0.f);
        target_thumb01rot.set(0.f, 0.f, 0.f);
        target_thumb02rot.set(0.f, 0.f, 0.f);
    }

    void load_script(LPCSTR section);
    void reset_model_script()
    {
        script_override_arms = false;
        load(m_sect_name, true);
    };

    u32 script_anim_play(u8 hand, LPCSTR itm_name, LPCSTR anm_name, bool bMixIn = true, float speed = 1.f, bool bOverride_item = false);
    void script_anim_stop();
    u32 motion_length_script(LPCSTR section, LPCSTR anm_name, float speed);
    bool allow_script_anim();

    u8 script_anim_part;
    Fvector script_anim_offset[2];
    u32 script_anim_end;
    float script_anim_offset_factor;
    bool m_bStopAtEndAnimIsRunning;
    bool script_anim_item_attached{};
    bool script_override_arms;
    bool script_override_item;
    IKinematicsAnimated* script_anim_item_model{};
    // NLC: per-clip blend times from the HUD section (blend_in / blend_out, s; <= 0 = the motion's own),
    // and the first frame the scripted item model may render (docs/LOOT_INTERACTION_DESIGN.md 10)
    float script_anim_blend_in{-1.f};
    float script_anim_blend_out{-1.f};
    u32 script_anim_item_show_frame{};
    u32 script_anim_hands_show_frame{}; // NLC: first frame the hands are drawn after a clip starts from hidden hands
    // NLC: ease_in / ease_out (share of the clip, 0..0.45) and ease_speed (speed at the ends): the clip
    // runs slower at its start and end. The blends of the running clip are tracked to steer their speed.
    struct nlc_script_blend
    {
        CBlend* B;
        float base_speed;
        IKinematicsAnimated* model; // the model whose part list held B when the clip started
        u16 part;
        MotionID mid;
    };
    xr_vector<nlc_script_blend> script_anim_blends;
    float script_anim_ease_in{};
    float script_anim_ease_out{};
    float script_anim_ease_k{1.f};
    float script_anim_ease_start_k{}; // the clip window the ease runs over (start_k / stop_k)
    float script_anim_ease_stop_k{1.f};
    bool nlc_script_blend_alive(const nlc_script_blend& e) const;
    void nlc_track_script_blend(CBlend* B);
    void nlc_update_script_ease();

    // NLC: a second one-hand clip on the free hand while a one-hand clip runs on the other, empty hands
    // only (docs/LOOT_INTERACTION_DESIGN.md 13.1, 16). When the main clip ends first, this one becomes main.
    u8 script_free_part{u8(-1)};
    u32 script_free_end{};
    float script_free_blend_out{-1.f};
    Fvector script_free_offset[2]{}; // the free-hand clip's own hands_position / hands_orientation

    // NLC (LOOT_INTERACTION_DESIGN 18): empty hands, per-hand offset actually applied, eased toward the offset of the
    // clip that hand runs; nlc_hand_frame = last frame that hand was drawn (a hand drawn again after a gap snaps)
    Fvector nlc_hand_offs[2][2]{};
    u32 nlc_hand_frame[2]{};
    bool nlc_script_stop_item{}; // that clip had an item model
    u32 nlc_script_stop_frame{}; // frame the last main clip was stopped (LOOT_INTERACTION_DESIGN 22)
    bool nlc_hand_drawn(u8 hand) const;
    bool nlc_hand_was_drawn(u8 hand) const;

    // NLC (WATCH_DISPLAY_DESIGN 7.15): empty-hand inertia for the left arm, a copy of CHudItem::UpdateInertion (hip,
    // default inertion_data, power factor 0.5), so a left-hand clip with nothing in the hands sways like one with a weapon
    Fvector nlc_inert_last_dir{};
    u32 nlc_inert_frame{};
    Fvector nlc_empty_inertion(const Fmatrix& cam);
    // NLC (WATCH_DISPLAY_DESIGN 7.19): CHudItem::CWeaponBobbing::NlcPsyShake for empty hands (wpn_bobbing_effector values)
    void nlc_empty_psy_shake(Fmatrix& m, Fmatrix& m2);
    bool nlc_was_empty{}; // 7.19: last collision pass had no items (the first empty frame primes the stance)

    // NLC: HUD anchors (docs/HAND_STATUS_DESIGN.md 3.4), UI roots locked to arm bones
    CNlcHudAnchors* m_nlc_anchors{};
    IRenderVisual* m_nlc_rimed[2]{}; // the hands that have the shaders with rime or soot now, only to compare
    u32 m_nlc_coat[2]{}; // which of them, IRenderVisual::nlcFrosted, nlcBurnt
    void nlc_rime_update();
    // NLC: what is drawn of him: 0 right hand, 1 left hand, 2 and 3 what he holds. X: from the camera ( poltergeist_tingle.cpp )
    bool nlc_part(u32 i, IKinematics*& K, Fmatrix& X, shared_str& name);
    u32 m_nlc_part_frame[4]{};
    CNlcHudAnchors* nlc_anchors() const { return m_nlc_anchors; }

public:
    u32 script_anim_play_free_hand(u8 hand, LPCSTR hud_section, LPCSTR anm_name, bool bMixIn, float speed);
    void script_anim_stop_hand(u8 hand);
    bool m_nlc_script_yields{}; // the section's yield_to_item: an item drawn by the hand of the clip ends it
    bool m_nlc_yielded{}; // it just did: that hand goes from where it is into the draw
    void nlc_free_hand_stop();
    void nlc_script_anim_stop_all();
    u8 nlc_hand_slot(u8 hand) const;
    xr_vector<script_layer*> m_script_layers;

    // NLC flytrap (docs/ANOMALY_DESIGN.md 25): the field factor the hands' running blends play at; rescaled once per frame
    // here (not per CHudItem: a weapon and a detector both running a motion scaled the hands twice)
    float m_nlc_hands_field_k{1.f}, m_nlc_hands_time_k{1.f}; // time: without the chill of Snezhnaya, for shots
    u32 m_nlc_hands_field_frame{};
    void nlc_follow_field_factor();
    // NLC pass 3 (docs/GAIT_CLOCK_DESIGN.md 12.2 B, C): the moving / sprint loop of the hands (item or scripted motion with
    // hud_follow_gait) and the movement layers follow the gait cadence; once per frame
    void nlc_follow_gait();
    u32 m_nlc_gait_frame{};
    float m_nlc_gait_k{1.f}; // smoothed nlc_gait::hud_move_k
    float m_nlc_move_k{1.f}; // the factor the current loop's blends run at
    u32 m_nlc_move_serial{};
    const void* m_nlc_move_owner{};
    bool m_nlc_layers_moving{true};
    bool m_nlc_script_follow_gait{}; // the running scripted motion's section has hud_follow_gait = true
    u32 m_nlc_script_serial{};
    u32 m_nlc_script_rec_serial{};
    float m_nlc_script_k{1.f};

    // Movement animation layers: 0 = aim_walk, 1 = aim_crouch, 2 = crouch, 3 = walk, 4 = run, 5 = sprint
    xr_vector<movement_layer*> m_movement_layers;

    void updateMovementLayerState();

    Fvector item_pos[2];
    Fmatrix m_item_pos;
    u8 m_attach_idx;

    xr_vector<hand_motions> _m_hand_motions;
    player_hud_motion_container* get_hand_motions(LPCSTR section, IKinematicsAnimated* animatedHudItem);

    float PlayBlendAnm(LPCSTR name, u8 part = 0, float speed = 1.f, float power = 1.f, bool bLooped = true, bool no_restart = false, LPCSTR pivot_bone = nullptr);
    void StopBlendAnm(LPCSTR name, bool bForce = false);
    void StopAllBlendAnms(bool bForce);
    float SetBlendAnmTime(LPCSTR name, float time);

    void update_script_item();

    IKinematicsAnimated* Model() { return m_model; }
    IKinematicsAnimated* Model2() { return m_model_2; }
    void render_script_item_only(u32 context_id, IRenderable* root);
    const Fmatrix& XFORM() const { return m_transform; }

private:
    static void Thumb0Callback(CBoneInstance* B);
    static void Thumb01Callback(CBoneInstance* B);
    static void Thumb02Callback(CBoneInstance* B);

    shared_str m_sect_name;
    Fmatrix m_attach_offset, m_attach_offset_2;
    Fmatrix m_transform, m_transform_2;
    IKinematicsAnimated *m_model{}, *m_model_2{};
    xr_vector<u16> m_ancors;
    attachable_hud_item* m_attached_items[2]{};
    xr_vector<attachable_hud_item*> m_pool;
};

extern player_hud* g_player_hud;

// NLC: actor weapon handling speed factors (player_hud.cpp)
enum : u8 { NLC_SPEED_NONE, NLC_SPEED_RELOAD, NLC_SPEED_DRAW, NLC_SPEED_ADS, NLC_SPEED_FIELD, NLC_SPEED_KINDS }; // ADS: the aim transition (HudItem.cpp), not a clip; FIELD: every motion of the actor's item
extern float g_nlc_hud_speed_k[NLC_SPEED_KINDS];
extern float g_nlc_actor_field_speed_k; // NLC flytrap: actor movement factor (Actor_Movement.cpp), Lua level.nlc_set_actor_field_speed
void nlc_look_knock(float k, u32 hold_ms, u32 recover_ms); // NLC burer: the mouse slows down, then eases back (ActorInput.cpp); k = 1 ends it
extern float g_nlc_actor_look_k; // NLC flytrap: mouse look factor (ActorInput.cpp), the lowest of the named ones
void nlc_set_look_factor(LPCSTR name, float k); // Lua level.nlc_set_look_factor(k) = "field", level.nlc_set_look_factor_by(name, k)
extern float g_nlc_hud_time_k; // the field factor without "chill": cold hands are slow, but guns, shots and detectors work as ever
bool nlc_shot_motion(LPCSTR anm_name);
inline float nlc_field_k(bool shot) { return shot ? g_nlc_hud_time_k : g_nlc_hud_speed_k[NLC_SPEED_FIELD]; }
inline float nlc_hud_speed_k(u8 kind) { return kind < NLC_SPEED_KINDS ? g_nlc_hud_speed_k[kind] : 1.f; }
void nlc_set_hud_speed_factor(u8 kind, LPCSTR name, float k);
float nlc_get_hud_speed_factor(u8 kind, LPCSTR name);
u8 nlc_actor_motion_kind(const CHudItem* item, LPCSTR anm_name);
float nlc_actor_motion_speed_k(const CHudItem* item, LPCSTR anm_name); // kind factor x field factor
float nlc_actor_fire_interval_k(const CHudItem* item); // NLC flytrap: shot interval x this for the actor's weapon (1 / field factor)
void nlc_scale_running_blends(IKinematicsAnimated* ka, float ratio); // NLC flytrap: speed of every running blend x ratio
