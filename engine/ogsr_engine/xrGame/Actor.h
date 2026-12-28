#pragma once

#include "..\xr_3da\feel_touch.h"
#include "..\xr_3da\feel_sound.h"
#include "..\xr_3da\iinputreceiver.h"
#include "..\Include/xrRender/KinematicsAnimated.h"
#include "actor_flags.h"
#include "actor_defs.h"
#include "entity_alive.h"
#include "PHMovementControl.h"
#include "PhysicsShell.h"
#include "InventoryOwner.h"
#include "PhraseDialogManager.h"

#include "step_manager.h"
#include "xr_level_controller.h"

using namespace ACTOR_DEFS;

class CInfoPortion;
struct GAME_NEWS_DATA;
class CActorCondition;
class CCustomOutfit;
class CKnownContactsRegistryWrapper;
class CEncyclopediaRegistryWrapper;
class CGameTaskRegistryWrapper;
class CGameNewsRegistryWrapper;
class CCharacterPhysicsSupport;
// refs
class ENGINE_API CCameraBase;
class ENGINE_API CBoneInstance;
class ENGINE_API CBlend;
class CWeaponList;
class CEffectorBobbing;
class CHolderCustom;
class CUsableScriptObject;

struct SShootingEffector;
struct SSleepEffector;
class CSleepEffectorPP;
class IInventoryBox;
// class  CActorEffector;

class CHudItem;
class CArtefact;

struct SActorMotions;
struct SActorVehicleAnims;
class CActorCondition;
class SndShockEffector;
class CActorFollowerMngr;
class CGameTaskManager;

class CCameraShotEffector;
class CActorInputHandler;

class CActorMemory;
class CActorStatisticMgr;

class CLocationManager;

class CActorCameraManager;

class CCar;

struct ActorRestoreParams
{
    float HealthRestoreSpeed;
    float PowerRestoreSpeed;
    float BleedingRestoreSpeed;
    float SatietyRestoreSpeed;
    float RadiationRestoreSpeed;
    float PsyHealthRestoreSpeed;
    float ThirstRestoreSpeed;
};

class CActor : public CEntityAlive,
               public IInputReceiver,
               public Feel::Touch,
               public CInventoryOwner,
               public CPhraseDialogManager,
               public CStepManager,
               public Feel::Sound
#ifdef DEBUG
    ,
               public pureRender
#endif
{
    friend class CActorCondition;
    friend class CScriptActor;

private:
    typedef CEntityAlive inherited;
    //////////////////////////////////////////////////////////////////////////
    // General fucntions
    //////////////////////////////////////////////////////////////////////////
public:
    CActor();
    virtual ~CActor();

public:
    virtual BOOL AlwaysTheCrow() { return TRUE; }

    virtual CAttachmentOwner* cast_attachment_owner() { return this; }
    virtual CInventoryOwner* cast_inventory_owner() { return this; }
    virtual CActor* cast_actor() { return this; }
    virtual CGameObject* cast_game_object() { return this; }
    virtual IInputReceiver* cast_input_receiver() { return this; }
    virtual CCharacterPhysicsSupport* character_physics_support() { return m_pPhysics_support; }
    virtual CCharacterPhysicsSupport* character_physics_support() const { return m_pPhysics_support; }
    virtual CPHDestroyable* ph_destroyable();
    CHolderCustom* Holder() { return m_holder; }
    u16 HolderID() { return m_holder_id; }

public:
    virtual void Load(LPCSTR section);

    virtual void shedule_Update(u32 T);
    virtual void UpdateCL();

    virtual void OnEvent(NET_Packet& P, u16 type);

    // Render
    virtual void renderable_Render(u32 context_id, IRenderable* root) override;

    // NLC ( docs/ANOMALY_VISUALS_DESIGN.md 5.12h F ): killed by Snezhnaya he stands there as a statue, killed by Kisel or the fruit punch the film takes his body
    void nlc_eaten(float& share, float& ground) override;
    bool nlc_eat_bones(CPhysicsShellHolder& bones, struct SNlcCrumble& c);
    bool nlc_killed_by_ice() const; // it was the last one that hit him
    // rime on what he sees of himself: his hands ( player_hud ) and his visible body ( CCustomMonster::nlc_body_rime ). 0 = none .. 1, below 0 = it melts
    void nlc_rime(float share, bool melts) { m_nlc_rime = share > 0.01f ? (melts ? -std::min(share, 1.f) : std::min(share, 1.f)) : 0.f; }
    float nlc_rime() const { return m_nlc_rime; }
    // soot on his hands and sleeves ( nlc_burnt.h, poltergeist_alight.cpp ), heat: its edge glows. Rime goes first
    void nlc_soot(float share, float heat) { m_nlc_soot = std::clamp(share, 0.f, 1.f), m_nlc_soot_heat = std::clamp(heat, 0.f, 1.f); }
    float nlc_soot() const { return m_nlc_soot; }

private:
    struct SNlcDeath
    {
        enum EKind : u32
        {
            eUsual,
            eIce,
            eFilm,
            eTorn // by a Whirligig: his body falls to pieces a moment later ( CMincer::nlc_tear_update )
        } kind{eUsual};
        u32 at{};
        u16 zone{u16(-1)};
        bool begun{}; // ice: seen from outside now, film: it takes him
    } m_nlc_death;
    class CNlcEatenBody* m_nlc_eaten{};
    CParticlesObject* m_nlc_vapour{};
    float m_nlc_rime{}, m_nlc_soot{}, m_nlc_soot_heat{};
    void nlc_death_start(CObject* who);
    void nlc_death_update(); // every frame
    void nlc_death_clear();

public:
    virtual BOOL renderable_ShadowReceive() override;

    virtual void feel_sound_new(CObject* who, int type, CSound_UserDataPtr user_data, const Fvector& Position, float power);
    virtual Feel::Sound* dcast_FeelSound() { return this; }
    float m_snd_noise;
#ifdef DEBUG
    virtual void OnRender();
#endif

    // Имеется ли воздействие пси-ауры на ГГ (тряска рук)
    bool PsyAuraAffect{};
    // NLC: script-driven psy hand shake (sivol_psy_vision, level.nlc_set_psy_hand_shake): a smooth tremor layered on
    // the normal bobbing (CWeaponBobbing::NlcPsyShake) at this share of the controller amplitude, 0 = off; off while
    // PsyAuraAffect runs the controller shake. Speed: level.nlc_set_psy_hand_shake_speed (Hz)
    float NlcPsyHandShake{};
    float NlcPsyHandShakeHz{1.5f};

    /////////////////////////////////////////////////////////////////
    // Inventory Owner

public:
    // information receive & dialogs
    virtual bool OnReceiveInfo(shared_str info_id) const;
    virtual void OnDisableInfo(shared_str info_id) const;
    //	virtual void ReceivePdaMessage	(u16 who, EPdaMsg msg, shared_str info_id);

    virtual void NewPdaContact(CInventoryOwner*);
    virtual void LostPdaContact(CInventoryOwner*);

protected:
    //	virtual void AddMapLocationsFromInfo (const CInfoPortion* info_portion) const;
    virtual void AddEncyclopediaArticle(const CInfoPortion*, bool = false) const;
    virtual void AddGameTask(const CInfoPortion* info_portion) const;

protected:
    struct SDefNewsMsg
    {
        GAME_NEWS_DATA* news_data;
        u32 time;
        bool operator<(const SDefNewsMsg& other) const { return time > other.time; }
    };
    xr_vector<SDefNewsMsg> m_defferedMessages;
    void UpdateDefferedMessages();
    u32 m_news_to_show;

public:
    void AddGameNews_deffered(GAME_NEWS_DATA& news_data, u32 delay);
    virtual void AddGameNews(GAME_NEWS_DATA& news_data);
    void PushNewsData(GAME_NEWS_DATA& news_data);
    u32 NewsToShow() { return m_news_to_show; };

protected:
    CGameTaskManager* m_game_task_manager;
    CActorStatisticMgr* m_statistic_manager;

public:
    void StartTalk(CInventoryOwner* talk_partner, bool = true) override;
    virtual void RunTalkDialog(CInventoryOwner* talk_partner);
    CGameTaskManager& GameTaskManager() const { return *m_game_task_manager; }
    CActorStatisticMgr& StatisticMgr() { return *m_statistic_manager; }
    CEncyclopediaRegistryWrapper* encyclopedia_registry;
    CGameNewsRegistryWrapper* game_news_registry;
    CCharacterPhysicsSupport* m_pPhysics_support;

    LPCSTR Name() override { return CInventoryOwner::Name(); }

public:
    // PhraseDialogManager
    virtual void ReceivePhrase(DIALOG_SHARED_PTR& phrase_dialog);
    virtual void UpdateAvailableDialogs(CPhraseDialogManager* partner);
    virtual void TryToTalk();
    bool OnDialogSoundHandlerStart(CInventoryOwner* inv_owner, LPCSTR phrase);
    bool OnDialogSoundHandlerStop(CInventoryOwner* inv_owner);

    virtual void reinit();
    virtual void reload(LPCSTR section);
    virtual bool use_bolts() const;

    virtual void OnItemTake(CInventoryItem* inventory_item);

    virtual void OnItemRuck(CInventoryItem* inventory_item, EItemPlace previous_place);
    virtual void OnItemBelt(CInventoryItem* inventory_item, EItemPlace previous_place);
    virtual void OnItemSlot(CInventoryItem* inventory_item, EItemPlace previous_place);

    virtual void OnItemDrop(CInventoryItem* inventory_item);
    virtual void OnItemDropUpdate();

    virtual void Die(CObject* who);
    virtual void Hit(SHit* pHDS);
    virtual void PHHit(SHit& H);
    virtual void HitSignal(float P, Fvector& vLocalDir, CObject* who, s16 element);
    void HitSector(CObject* who, CObject* weapon);
    void HitMark(float P, Fvector dir, CObject* who, s16 element, Fvector position_in_bone_space, float impulse, ALife::EHitType hit_type);

    virtual float GetMass();
    virtual float GetCarryWeight() const;
    u32 m_nlc_keys_held{}, m_nlc_key_last{}, m_nlc_key_changes{}; // NLC: movement keys; the last one pressed; how often it was another one than before
    Fvector m_nlc_wish{}, m_nlc_own{}; // NLC: m/s over the ground: what the keys ask for ( in the air 1 ), what the legs do ( after nlc_loco_shape ), both without a pull
    virtual float Radius() const;
    virtual void g_PerformDrop();

    virtual bool unlimited_ammo();

public:
    //свойства артефактов
    virtual void UpdateArtefactsOnBelt();
    // NLC (docs/FPS_TIMING_DESIGN.md 1): game seconds gathered toward the next 0.1 s belt step (was a function static)
    float m_belt_update_time{};

    virtual ActorRestoreParams ActiveArtefactsOnBelt();
    virtual float HitArtefactsOnBelt(float, ALife::EHitType, bool = false);
    float nlc_shock_protection(); // NLC: electric protection of suit and belt together, 0 .. 1, without the difficulty
    bool nlc_insulated(); // NLC: a poltergeist's zap neither staggers him nor drains his battery

    // NLC ( docs/ANOMALY_VISUALS_DESIGN.md 5.10b )
    CArtefact* nlc_spring_artefact() const; // takes the Springboard's damage and pays for it, null = none; the one that throws him highest
    CArtefact* nlc_slow_fall_artefact() const; // the one with the slowest fall, null = none
    void nlc_film_in(const struct SNlcAcid& acid, const CGameObject& zone, float place); // renewed every update
    void nlc_film_splash(); // he came down in it
    void nlc_film_clean(float share); // a bandage
    float nlc_film() const { return m_nlc_film[0].acid ? m_nlc_film[0].at : 0.f; }
    float nlc_film_look() const; // of it on his legs
    float nlc_film_out() const; // of it while he is outside, 0 inside
    bool nlc_film_no_sprint() const;
    float nlc_acid_hit(CObject* zone, float burn, float wound, float suit); // one dose, before the suit. Returns the health it costs
    float m_nlc_psy_mask{1.f}; // NLC: what his mask lets through of a Matrix, from the scripts ( sivol.get_mask_psy_k )
    void nlc_psy_drain(CObject* zone, float dose); // NLC: a Matrix, all the time instead of hits
    void nlc_film_slow(float k); // the anomaly he stands in lets him go at this share of his speed; renewed every update, the strongest counts
    u32 m_nlc_mouse{}; // NLC: counts the mouse has moved so far
    double m_nlc_mouse_turn{}; // and degrees it has turned the view by, whether it could follow or not
    // in the grip of a Whirligig: the mouse turns the view so many times slower, the view leans over ( radians, + = left ) and trembles ( radians );
    // renewed every frame
    void nlc_air_view(float look, float lean, float shake)
    {
        m_nlc_air_look = std::max(look, 1.f), m_nlc_air_lean = lean, m_nlc_air_shake = shake, m_nlc_air_end = Device.dwTimeGlobal + 150;
    }
    void nlc_air_jolt() { m_nlc_jolt = 1.f; }
    void nlc_air_nod(float a) { m_nlc_nod_to = a; } // a jerk of the view downwards, radians
    void nlc_numb(u32 ms) { m_nlc_numb_end = std::max(m_nlc_numb_end, Device.dwTimeGlobal + ms); } // a Greedy had him by the legs: no sprint, a little slower
    void nlc_squeezed() { m_nlc_squeeze_at = Device.dwTimeGlobal; } // the next strike is its grip: it does not stop him and opens no wound
    bool nlc_is_squeezed() const { return m_nlc_squeeze_at && Device.dwTimeGlobal - m_nlc_squeeze_at < 300; }
    float nlc_air_look() const { return Device.dwTimeGlobal < m_nlc_air_end ? m_nlc_air_look : 1.f; }
    void nlc_strain(float k) { m_nlc_strain = k, m_nlc_strain_end = Device.dwTimeGlobal + 150; } // walking costs x this much; renewed while something draws him in
    float nlc_strain() const { return Device.dwTimeGlobal < m_nlc_strain_end ? m_nlc_strain : 1.f; }
    void nlc_slow_fall_paid(u32 ms) { m_nlc_fall_paid = Device.dwTimeGlobal + ms; } // a fall that ends within this time has cost something already

private:
    void nlc_slow_fall_update(); // every frame
    float m_nlc_film_want{1.f}, m_nlc_film_k{1.f};
    float m_nlc_strain{1.f};
    float m_nlc_air_look{1.f}, m_nlc_air_lean{}, m_nlc_lean{};
    float m_nlc_air_shake{}, m_nlc_shake{}, m_nlc_jolt{};
    float m_nlc_nod{}, m_nlc_nod_to{};
    u32 m_nlc_air_end{};
    u32 m_nlc_numb_end{}, m_nlc_squeeze_at{};
    u32 m_nlc_strain_end{};
    u32 m_nlc_film_end{}, m_nlc_film_set{}; // the slowness ends; the last time the strongest was renewed
    void nlc_film_slow_update(); // every frame
    // Kisel's film on his legs and the fruit punch around them ( docs/ANOMALY_VISUALS_DESIGN.md 5.11b ). It goes on outside, also without the zone
    struct SNlcFilm
    {
        const struct SNlcAcid* acid{}; // null = none
        u16 zone{u16(-1)};
        shared_str name; // of the zone, for the log
        float at{}; // 0 .. 1
        float place{}; // 0 at the edge .. 1 in the middle
        u32 in{}; // he is inside until then
        u16 bone{u16(-1)}; // the leg of this visit: one bandage is enough
        float tick{}, second{}; // s since the last dose, since the last wound
        float burn{}, wound{}, suit{}; // collected for the next ones
        float inside{}, top{}, lost{}, hurt{}; // for the log: s, film, health, wounds
    } m_nlc_film[2]; // the film of a Kisel; a bath that only burns. One does not wash the other off
    void nlc_film_update(); // every frame
    u32 m_nlc_film_splashed{};
    void nlc_film_update(SNlcFilm& F);
    void nlc_film_dose(SNlcFilm& F, bool wound);
    void nlc_film_end(SNlcFilm& F);
    u16 nlc_film_leg();
    float nlc_acid_hit(CObject* zone, float burn, float wound, float suit, u16 bone, float& hurt);
    bool m_nlc_fell{}; // more than 5 m in this fall
    u32 m_nlc_fall_paid{};

public:

    virtual void UpdateArtefactPanel();

protected:
    void ApplyArtefactEffects(ActorRestoreParams&, CArtefact*);
    //звук тяжелого дыхания
    ref_sound m_HeavyBreathSnd;
    ref_sound m_BloodSnd;

    /////////////////////////////////////////////////////////////////
    // misc properties
protected:
    // Death
    float hit_slowmo;
    float hit_probability;
    bool m_hit_slowmo_jump;

    // media
    SndShockEffector* m_sndShockEffector;
    xr_vector<ref_sound> sndHit[ALife::eHitTypeMax];
    ref_sound sndDie[SND_DIE_COUNT];

    float m_fLandingTime;
    float m_fJumpTime;
    float m_fFallTime;
    float m_fCamHeightFactor;

    // Dropping
    BOOL b_DropActivated;
    float f_DropPower;

    bool m_bOutBorder;
    //сохраняет счетчик объектов в feel_touch, для которых необходимо обновлять размер колижена с актером
    u32 m_feel_touch_characters;
    //разрешения на удаление трупа актера
    //после того как контролирующий его игрок зареспавнился заново.
    //устанавливается в game
    u8 m_loaded_ph_box_id;

private:
    void SwitchOutBorder(bool new_border_state);

public:
    void detach_Vehicle();
    void steer_Vehicle(float angle);
    void attach_Vehicle(CHolderCustom* vehicle);

    virtual bool can_attach(const CInventoryItem* inventory_item) const;

protected:
    CHolderCustom* m_holder;
    u16 m_holderID;
    bool use_Holder(CHolderCustom* holder);

    bool use_Vehicle(CHolderCustom* object);
    bool use_MountedWeapon(CHolderCustom* object);
    void ActorUse();

private:
    CCar* m_pending_car{};
    int m_pending_car_frames{};

    /////////////////////////////////////////////////////////
    // actor model & animations
    /////////////////////////////////////////////////////////
protected:
    BOOL m_bAnimTorsoPlayed;
    static void AnimTorsoPlayCallBack(CBlend* B);

    // Rotation
    SRotation r_torso;
    float r_torso_tgt_roll;
    //положение торса без воздействия эффекта отдачи оружия
    SRotation unaffected_r_torso;

    //ориентация модели
    float r_model_yaw_dest;
    float r_model_yaw; // orientation of model
    float r_model_yaw_delta; // effect on multiple "strafe"+"something"

public:
    SActorMotions* m_anims;
    SActorVehicleAnims* m_vehicle_anims;

    CBlend* m_current_legs_blend;
    CBlend* m_current_torso_blend;
    CBlend* m_current_jump_blend;
    MotionID m_current_legs;
    MotionID m_current_torso;
    MotionID m_current_head;

    // callback на анимации модели актера
    void SetCallbacks();
    void ResetCallbacks();
    static void Spin0Callback(CBoneInstance*);
    static void Spin1Callback(CBoneInstance*);
    static void ShoulderCallback(CBoneInstance*);
    static void HeadCallback(CBoneInstance*);
    static void VehicleHeadCallback(CBoneInstance*);

    virtual const SRotation Orientation() const { return r_torso; };
    SRotation& Orientation() { return r_torso; };

    void g_SetAnimation(u32 mstate_rl);
    void g_SetSprintAnimation(u32 mstate_rl, MotionID& head, MotionID& torso, MotionID& legs);
    //////////////////////////////////////////////////////////////////////////
    // HUD
    //////////////////////////////////////////////////////////////////////////
public:
    virtual void OnHUDDraw(CCustomHUD* hud, u32 context_id, IRenderable* root) override;
    BOOL HUDview() const;

    // visiblity
    virtual float ffGetFov() const { return 90.f; }
    virtual float ffGetRange() const { return 500.f; }

    //////////////////////////////////////////////////////////////////////////
    // Cameras and effectors
    //////////////////////////////////////////////////////////////////////////
public:
    CActorCameraManager& Cameras()
    {
        VERIFY(m_pActorEffector);
        return *m_pActorEffector;
    }
    IC CCameraBase* cam_Active() { return cameras[cam_active]; }
    IC CCameraBase* cam_ByIndex(u16 index) { return (index < eacMaxCam ? cameras[index] : NULL); }
    IC CCameraBase* cam_FirstEye() { return cameras[eacFirstEye]; }
    IC EActorCameras active_cam() { return cam_active; } // KD: need to know which cam active outside actor methods
    CEffectorBobbing* GetEffectorBobbing() { return pCamBobbing; }

protected:
    void cam_Set(EActorCameras style);
    void cam_Update(float dt, float fFOV);
    void cam_Lookout(const Fmatrix& xform, float camera_height);
    void camUpdateLadder(float dt);
    void cam_SetLadder();
    void cam_UnsetLadder();
    float currentFOV();

    // Cameras
    CCameraBase* cameras[eacMaxCam];
    EActorCameras cam_active;
    float fPrevCamPos;
    float current_ik_cam_shift;
    Fvector vPrevCamDir;
    float fCurAVelocity;
    CEffectorBobbing* pCamBobbing;

    //	void					LoadShootingEffector	(LPCSTR section);
    //	SShootingEffector*		m_pShootingEffector;

    void LoadSleepEffector(LPCSTR section);
    SSleepEffector* m_pSleepEffector;
    CSleepEffectorPP* m_pSleepEffectorPP;

    //менеджер эффекторов, есть у каждого актрера
    CActorCameraManager* m_pActorEffector;
    static float f_Ladder_cam_limit;
    ////////////////////////////////////////////
    // для взаимодействия с другими персонажами
    // или предметами
    ///////////////////////////////////////////
public:
    virtual void feel_touch_new(CObject* O);
    virtual void feel_touch_delete(CObject* O);
    virtual BOOL feel_touch_contact(CObject* O);
    virtual BOOL feel_touch_on_contact(CObject* O);

    CGameObject* ObjectWeLookingAt() { return m_pObjectWeLookingAt; }
    CInventoryOwner* PersonWeLookingAt() { return m_pPersonWeLookingAt; }
    LPCSTR GetDefaultActionForObject() { return m_sDefaultObjAction; }
    //.	void					AddFollower					(u16 id);
    //.	void					RemoveFollower				(u16 id);
    //.	void					SendCmdToFollowers			(int cmd);
protected:
    //.	void					DestroyFollowerInternal();//hack
    //.	CActorFollowerMngr&		Followers	();
    //.	CActorFollowerMngr*		m_followers;
    CUsableScriptObject* m_pUsableObject;
    // Person we're looking at
    CInventoryOwner* m_pPersonWeLookingAt;
    CHolderCustom* m_pVehicleWeLookingAt;
    CGameObject* m_pObjectWeLookingAt;
    IInventoryBox* m_pInvBoxWeLookingAt;

    // Tip for action for object we're looking at
    const char* m_sDefaultObjAction;

    //режим подбирания предметов
    bool m_bPickupMode;
    //расстояние подсветки предметов
    float m_fPickupInfoRadius;

    void PickupInfoDraw(CObject* object, bool blocked = false);

    void PickupModeUpdate();
    void PickupModeUpdate_COD();

    // NLC: world item marks shown while Use is held (docs/LOOT_INTERACTION_DESIGN.md 5.3)
    struct SPickupMark
    {
        Fvector pos;
        float dist;
        u16 id;
        bool blocked; // seen through debris: shown dimmed, cannot be taken until it is cleared
    };
    xr_vector<SPickupMark> m_PickupMarks;
    class CUIStaticItem* m_pPickupDot{};
    bool m_bUseKeyHeld{};
    u32 m_dwUseKeyPressTime{};
    u16 m_PickupCandidateID{u16(-1)};
    u16 m_PickupPendingID{u16(-1)};
    u32 m_dwPickupPendingTime{};
    bool PickupInfoActive();

public:
    void PickupModeOn();
    void PickupModeOff();

    // NLC: pickup assist and item marks, read from actor.ltx [actor], writable from Lua for tuning
    bool m_bPickupAssist{true}; // false = crosshair-only (pixel-perfect) pickup
    bool m_bUseRayFromCamera{false}; // true: use/pickup target from the screen centre, not the barrel ray
    float m_fPickupInfoNameRadius{3.f}; // names only within this; dots within pickup_info_radius
    bool m_bPickupInfoNameTargetOnly{}; // name only on the item a Use press would take
    float m_fPickupAssistActorRadius{2.f}; // item centre within this of the actor's feet
    float m_fPickupAssistRayRadius{1.f}; // item centre within this of the view ray
    float m_fPickupAssistConeDeg{0.f}; // > 0: also limit by angle from the view ray
    float m_fPickupAssistMinRadius{0.f}; // floor for the cone radius
    u32 m_PickupInfoMode{2}; // bit 1 = dot, bit 2 = name (1 dot, 2 name, 3 both)
    shared_str m_PickupInfoDotTexture;
    float m_fPickupInfoDotSize{8.f}; // UI pixels (1024x768 space) at the actor
    float m_fPickupInfoDotSizeFar{5.f}; // UI pixels at pickup_info_radius
    u32 m_PickupInfoColor{0xFFDDDDDD};
    u32 m_PickupInfoTargetColor{0xFFFFC83C};
    bool m_bPickupInfoHighlightTarget{};
    float m_fPickupInfoFadeMin{1.f}; // alpha multiplier at pickup_info_radius
    u32 m_PickupInfoHoldMs{};

    void OnUseKeyPress();
    void OnUseKeyRelease();
    void PickupInfoRender(); // called from the main HUD window draw
    bool ScriptPickupItem(CScriptGameObject* obj);

    // NLC (LOOT_INTERACTION_DESIGN 21): while held, slot keys (1-6, next / prev slot incl. the wheel, detector) are
    // remembered instead of acted on; the last one replays once the hold ends. Lua refreshes it every frame
    // (actor:nlc_hold_slot_switch(ms); 0 ends it), so a script that stops calling cannot leave it on.
    u32 m_nlc_slot_hold_until{};
    int m_nlc_slot_pending{-1};
    bool nlc_slot_held() const;
    bool nlc_slot_hold_take(int cmd); // true: the request was remembered, do not act now
    void nlc_hold_slot_switch(u32 ms);
    void nlc_slot_hold_update();

    // NLC (docs/BLEED_FX_DESIGN.md 12.8): time the last fall/collision hit was sent from g_Physics. CActorCondition
    // takes it once for the matching self-initiated strike and skips its wound: falls hurt but do not bleed.
    // Scripted strikes that name the actor as draftsman (anomaly scripts) carry no stamp and still bleed.
    u32 m_nlc_fall_hit_ms{};
    bool m_nlc_fire_tick{}; // in Hit(): the Burner burns on, see HitSignal

    //////////////////////////////////////////////////////////////////////////
    // Motions (передвижения актрера)
    //////////////////////////////////////////////////////////////////////////
public:
    void g_cl_CheckControls(u32 mstate_wf, Fvector& vControlAccel, float& Jump, float dt);
    void g_cl_ValidateMState(float dt, u32 mstate_wf);
    void g_cl_Orientate(u32 mstate_rl, float dt);
    void g_Orientate(u32 mstate_rl, float dt);
    bool g_LadderOrient();
    void UpdateMotionIcon(u32 mstate_rl);

    bool CanAccelerate();
    bool CanJump(float weight);
    bool CanMove();
    float CameraHeight();
    float CurrentHeight;
    bool CanSprint();
    bool CanRun();
    void StopAnyMove();

    bool AnyAction() { return (mstate_real & mcAnyAction) != 0; };
    bool AnyMove() { return (mstate_real & mcAnyMove) != 0; };

    bool is_jump();
    bool is_crouch();
    u32 MovingState() const { return mstate_real; }

    IC float GetJumpSpeed() const { return m_fJumpSpeed; }
    IC float GetWalkAccel() const { return m_fWalkAccel; }
    IC void SetJumpSpeed(float _factor) { m_fJumpSpeed = _factor; }
    IC void SetWalkAccel(float _factor) { m_fWalkAccel = _factor; }

protected:
    u32 mstate_wishful;
    u32 mstate_old;
    u32 mstate_real;

    BOOL m_bJumpKeyPressed;

    float m_fWalkAccel;
    float m_fJumpSpeed;
    float m_fRunFactor;
    float m_fRunBackFactor;
    float m_fWalkBackFactor;
    float m_fCrouchFactor;
    float m_fClimbFactor;
    float m_fSprintFactor;

    float m_fWalk_StrafeFactor;
    float m_fRun_StrafeFactor;
    // NLC: [actor] nlc_speed_mult_once - apply m_fMovementSpeedMultiplier once per movement; the
    // original code multiplies it into the run, sprint, crouch, climb and strafe factors separately
    // (sprint got it squared, sprint-strafe cubed, plain forward walk not at all)
    bool m_nlc_speed_mult_once{};

public:
    float m_fMovementSpeedMultiplier;
    float m_sh_mask_condition{-1.f};
    bool can_switch_nv{true};

protected:
    float m_fLookoutAngle;
    //////////////////////////////////////////////////////////////////////////
    // User input/output
    //////////////////////////////////////////////////////////////////////////
public:
    virtual void IR_OnMouseMove(int x, int y);
    virtual void IR_OnKeyboardPress(int dik);
    virtual void IR_OnKeyboardRelease(int dik);
    virtual void IR_OnKeyboardHold(int dik);
    virtual void IR_OnMouseWheel(int direction);
    virtual float GetLookFactor();
    IC void ResetStates()
    {
        mstate_old = 0;
        mstate_real = 0;
    };

    //////////////////////////////////////////////////////////////////////////
    // Weapon fire control (оружие актрера)
    //////////////////////////////////////////////////////////////////////////
public:
    virtual void g_WeaponBones(int& L, int& R1, int& R2);
    virtual void g_fireParams(CHudItem* pHudItem, Fvector& P, Fvector& D, const bool for_cursor = false) override;
    virtual BOOL g_State(SEntityState& state) const;
    virtual float GetWeaponAccuracy() const;
    bool IsZoomAimingMode() const { return m_bZoomAimingMode; }

protected:
    //если актер целится в прицел
    bool m_bZoomAimingMode;

    //настройки аккуратности стрельбы
    //базовая дисперсия (когда игрок стоит на месте)
    float m_fDispBase;
    float m_fDispAim;
    //коэффициенты на сколько процентов увеличится базовая дисперсия
    //учитывает скорость актера
    float m_fDispVelFactor;
    //если актер бежит
    float m_fDispAccelFactor;
    //если актер сидит
    float m_fDispCrouchFactor;
    // crouch+no acceleration
    float m_fDispCrouchNoAccelFactor;
    //смещение firepoint относительно default firepoint для бросания болтов и гранат
    Fvector m_vMissileOffset;

public:
    // Получение, и запись смещения для гранат
    Fvector GetMissileOffset() const;
    void SetMissileOffset(const Fvector& vNewOffset);

protected:
    //косточки используемые при стрельбе
    int m_r_hand;
    int m_l_finger1;
    int m_r_finger2;
    int m_head;

    int m_l_clavicle;
    int m_r_clavicle;
    int m_spine2;
    int m_spine1;
    int m_spine;
    int m_neck;

    //////////////////////////////////////////////////////////////////////////
    // Network
    //////////////////////////////////////////////////////////////////////////
public:
    virtual BOOL net_Spawn(CSE_Abstract* DC);
    virtual void net_Export(CSE_Abstract* E);
    virtual void net_Destroy();
    virtual BOOL net_Relevant(); //	{ return getSVU() | getLocal(); };		// relevant for export to server
    virtual void net_Relcase(CObject* O); //
    virtual void on_requested_spawn(CObject* object);
    // object serialization
    virtual void save(NET_Packet& output_packet);
    virtual void load(IReader& input_packet);
    virtual void net_Save(NET_Packet& P);
    virtual BOOL net_SaveRelevant();

protected:
    Fvector NET_SavedAccel;

    ////////////////////////////////////////////////////////////////////////////
    virtual bool can_validate_position_on_spawn() { return false; }

    //---------------------------------------------
    //	bool					m_bHasUpdate;
    /// spline coeff /////////////////////
    float SCoeff[3][4]; //коэффициэнты для сплайна Бизье
    float HCoeff[3][4]; //коэффициэнты для сплайна Эрмита
    Fvector IPosS, IPosH, IPosL; //положение актера после интерполяции Бизье, Эрмита, линейной

#ifdef DEBUG
    DEF_DEQUE(VIS_POSITION, Fvector);

    VIS_POSITION LastPosS;
    VIS_POSITION LastPosH;
    VIS_POSITION LastPosL;
#endif

    //////////////////////////////////////////////////////////////////////////
    // Actor physics
    //////////////////////////////////////////////////////////////////////////
public:
    void g_Physics(Fvector& accel, float jump, float dt);
    void SetPhPosition(const Fmatrix& pos);

    void ForceTransform(const Fmatrix& m) override;
    void ForceTransformAndDirection(const Fmatrix& m) override;

    //	virtual void			UpdatePosStack	( u32 Time0, u32 Time1 );
    virtual void MoveActor(Fvector NewPos, Fvector NewDir);

    virtual void spawn_supplies();
    virtual bool human_being() const { return (true); }

    virtual shared_str GetDefaultVisualOutfit() const { return m_DefaultVisualOutfit; };
    virtual void SetDefaultVisualOutfit(shared_str DefaultOutfit) { m_DefaultVisualOutfit = DefaultOutfit; };
    virtual void UpdateAnimation() { g_SetAnimation(mstate_real); };

    virtual void ChangeVisual(shared_str NewVisual);
    virtual void OnChangeVisual();

    //////////////////////////////////////////////////////////////////////////
    // Controlled Routines
    //////////////////////////////////////////////////////////////////////////

    void set_input_external_handler(CActorInputHandler* handler);
    bool input_external_handler_installed() const { return (m_input_external_handler != 0); }

    IC void lock_accel_for(u32 time) { m_time_lock_accel = Device.dwTimeGlobal + time; }

private:
    CActorInputHandler* m_input_external_handler;
    u32 m_time_lock_accel;

    /////////////////////////////////////////
    // DEBUG INFO
protected:

    shared_str m_DefaultVisualOutfit;

    u32 last_hit_frame;
#ifdef DEBUG
    friend class CLevelGraph;
#endif

public:
    void SetWeaponHideState(u32 State, bool bSet, bool now = false);
    virtual CCustomOutfit* GetOutfit() const;

private:
    CActorCondition* m_entity_condition;

protected:
    virtual CEntityConditionSimple* create_entity_condition(CEntityConditionSimple* ec);

public:
    IC CActorCondition& conditions() const;
    virtual DLL_Pure* _construct();
    virtual bool natural_weapon() const { return false; }
    virtual bool natural_detector() const { return false; }
    virtual bool use_center_to_aim() const;

protected:
    u16 m_iLastHitterID;
    u16 m_iLastHittingWeaponID;
    s16 m_s16LastHittedElement;
    Fvector m_vLastHitDir;
    Fvector m_vLastHitPos;
    float m_fLastHealth;
    bool m_bWasHitted;
    bool m_bWasBackStabbed;

public:
    virtual void SetHitInfo(CObject* who, CObject* weapon, s16 element, Fvector Pos, Fvector Dir);

    virtual bool InventoryAllowSprint();
    virtual void OnNextWeaponSlot();
    virtual void OnPrevWeaponSlot();

public:
    virtual void on_weapon_shot_start(CWeapon* weapon);
    virtual void on_weapon_shot_stop(CWeapon* weapon);
    virtual void on_weapon_hide(CWeapon* weapon);
    Fvector weapon_recoil_delta_angle();
    Fvector weapon_recoil_last_delta();

protected:
    virtual void update_camera(CCameraShotEffector* effector);
    // step manager
    virtual bool is_on_ground();

private:
    CActorMemory* m_memory;

public:
    void SetActorVisibility(u16 who, float value);
    IC CActorMemory& memory() const
    {
        VERIFY(m_memory);
        return (*m_memory);
    };

    void OnDifficultyChanged();

    IC float HitProbability() { return hit_probability; }
    virtual CVisualMemoryManager* visual_memory() const;

    virtual void On_B_NotCurrentEntity();

private:
    collide::rq_results RQR;
    BOOL CanPickItem(const CFrustum& frustum, const Fvector& from, CObject* item, bool* behind_debris = nullptr);
    xr_vector<ISpatial*> ISpatialResult;

private:
    CLocationManager* m_location_manager;

public:
    IC const CLocationManager& locations() const
    {
        VERIFY(m_location_manager);
        return (*m_location_manager);
    }

private:
    ALife::_OBJECT_ID m_holder_id;

public:
    virtual bool register_schedule() const { return false; }
    IC u32 get_state() const { return this->mstate_real; }

    IC void set_state(u32 state) { mstate_real = state; }

    IC u32 get_state_wishful() const { return this->mstate_wishful; }

    IC void set_state_wishful(u32 state) { mstate_wishful = state; }

    bool is_actor_normal();
    bool is_actor_crouch();
    bool is_actor_creep();
    bool is_actor_climb();
    bool is_actor_walking();
    bool is_actor_running();
    bool is_actor_sprinting();
    bool is_actor_crouching();
    bool is_actor_creeping();
    bool is_actor_climbing();
    bool is_actor_moving();

    void RepackAmmo();

    bool IsDetectorActive() const;

private:
    // иммунитеты от препаратов, применяемые для ослабления хита
    float m_fDrugPsyProtectionCoeff;
    float m_fDrugRadProtectionCoeff;

public:
    IC void SetDrugRadProtection(float _prot) { m_fDrugRadProtectionCoeff = _prot; };
    IC void SetDrugPsyProtection(float _prot) { m_fDrugPsyProtectionCoeff = _prot; };
};

extern bool isActorAccelerated(u32 mstate, bool ZoomMode);

IC CActorCondition& CActor::conditions() const
{
    VERIFY(m_entity_condition);
    return (*m_entity_condition);
}

extern CActor* g_actor;
CActor* Actor();
extern const float s_fFallTime;
extern float cam_HeightInterpolationSpeed;
extern float cam_LookoutSpeed;
