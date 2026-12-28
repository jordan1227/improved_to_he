#pragma once

#include <array>
#include "space_restrictor.h"

class CActor;
class CLAItem;
class CArtefact;
class CParticlesObject;
class CZoneEffector;
class CPhysicsShellHolder;
class CBaseMonster;

#define SMALL_OBJECT_RADIUS 0.6f

//информация о объекте, находящемся в зоне
struct SZoneObjectInfo
{
    SZoneObjectInfo() : object(NULL), zone_ignore(false), time_in_zone(0), hit_num(0), total_damage(0), small_object(false), nonalive_object(false), death_in_zone(false) {}
    CGameObject* object;
    bool small_object;
    bool nonalive_object;
    //игнорирование объекта в зоне
    bool zone_ignore;
    //присоединенные партиклы
    xr_vector<CParticlesObject*> particles_vector;
    //время прибывания в зоне
    u32 time_in_zone;
    //количество раз, сколько зона воздействовала на объект
    u32 hit_num;
    //количество повреждений нанесенных зоной
    float total_damage;
    //существо померло в зоне
    bool death_in_zone;

    bool operator==(const CGameObject* O) const { return object == O; }
};

// NLC: ambient creatures ( rats, section key nlc_zone_ambient ): alive they do not set off anomalies and are not hurt or pulled by them
bool nlc_zone_spares(CObject* O);
bool nlc_visible_body(const CObject* O); // the player's visible body, a creature of its own
bool nlc_zone_ambient(const CObject* O); // ... such a creature, alive or dead

bool nlc_zone_says(const xr_string& tag); // NLC: is that kind of line on
void nlc_zone_msg(LPCSTR format, ...); // NLC: a line about an anomaly, off with its [tag] in config\misc\nlc_log.ltx

// NLC: the ground under a zone, by the name of its material ( docs/ANOMALY_VISUALS_DESIGN.md 5.8 )
enum ENlcGround : u8
{
    eNlcGroundOther, // wood, water, cloth, nothing: the normal effects
    eNlcGroundSoft, // grass, earth, dirt, sand
    eNlcGroundHard, // concrete, tiles, brick, plaster, gravel, slate, metal
    eNlcGroundAsphalt,
};
ENlcGround nlc_ground_kind_of(LPCSTR mtl);

class CCustomZone : public CSpaceRestrictor
{
    friend class CAnomalyZoneScript;

private:
    typedef CSpaceRestrictor inherited;

public:
    CZoneEffector* m_effector;

public:
    CCustomZone(void);
    virtual ~CCustomZone();

    virtual BOOL net_Spawn(CSE_Abstract* DC);
    virtual void net_Export(CSE_Abstract* E);
    virtual void Load(LPCSTR section);
    virtual void net_Destroy();

    virtual void UpdateCL();
    virtual void UpdateWorkload(u32 dt); // related to fast-mode optimizations
    virtual void shedule_Update(u32 dt);
    virtual void enter_Zone(SZoneObjectInfo& io);
    virtual void exit_Zone(SZoneObjectInfo& io);
    virtual void feel_touch_new(CObject* O);
    virtual void feel_touch_delete(CObject* O);
    virtual BOOL feel_touch_contact(CObject* O);
    virtual BOOL feel_touch_on_contact(CObject* O);
    virtual float effective_radius();
    virtual float distance_to_center(CObject* O);
    virtual void Postprocess(float val) {}
    virtual void net_Relcase(CObject* O);
    virtual void OnEvent(NET_Packet& P, u16 type);
    void OnOwnershipTake(u16 id);

    float GetMaxPower() { return m_fMaxPower; }
    void SetMaxPower(float p) { m_fMaxPower = p; }

    //вычисление силы хита в зависимости от расстояния до центра зоны
    //относительный размер силы (от 0 до 1)
    virtual float RelativePower(float dist);
    //абсолютный размер
    float Power(float dist);

    virtual CCustomZone* cast_custom_zone() { return this; }

    //различные состояния в которых может находиться зона
    typedef enum
    {
        eZoneStateIdle = 0, //состояние зоны, когда внутри нее нет активных объектов
        eZoneStateAwaking, //пробуждение зоны (объект попал в зону)
        eZoneStateBlowout, //выброс
        eZoneStateAccumulate, //накапливание энергии, после выброса
        eZoneStateDisabled,
        eZoneStateMax
    } EZoneState;

public:
    void SetIgnoreAny(bool status) { IgnoreAny = status; }
    // NLC: for the camera shake ( level.nlc_zone_tug ): -1 = no tugs, 0 .. 1 = the running tug, 1 .. 2 = drawing in before the explosion
    virtual float nlc_tug_state() const;
    // NLC the Burner ( level.nlc_zone_fire ): -1 = does not burn at all, 1 = the pillar stands, 0 = no fire; it falls within a second
    virtual float nlc_fire_state() const { return -1.f; }
    // NLC a sleeping zone ( docs/ANOMALY_VISUALS_DESIGN.md 5.29 ): switched off like by ZoneDisable, but its traces stay. wake: 0 = fast asleep .. 1 = looks awake,
    // still harmless. ZoneEnable arms it, ZoneDisable takes the traces away as well
    void nlc_sleep(float wake);
    bool nlc_asleep() const { return m_nlc_sleep >= 0.f; }
    virtual void nlc_disabled() {} // switched off: it may get no further update ( slow mode )
    bool m_nlc_by_bolt{}; // a bolt set it off: no artefact is born ( they cost nothing )
    virtual bool nlc_rearms_idle() const { return false; } // after its rest it always starts from idle, even with somebody inside
    virtual float nlc_gas_state(float& spread, float& glow) { return 1.f; } // haze of the shape gas: x its density, x its reach, light of the pool; 0 = none
    virtual bool nlc_quiet() const { return false; } // it eats or is sated: harmless, nothing sets it off
    virtual float nlc_quiet_left() const { return 0.f; } // s until it is hungry again

protected:
    bool IgnoreAny{};
    bool IgnoreAnomalyDetector{};
    bool IgnoreNonAlive{};
    bool IgnoreSmall{};
    bool IgnoreArtefact{};
    bool BirthOnNonAlive{};
    bool BirthOnAlive{};
    bool BirthOnDead{};
    bool VisibleDetector{};
    bool BlowoutWind{};
    bool SpawnBlowoutArtefacts{};
    bool UseOnOffTime{};

    u32 m_owner_id; // if created from artefact
    u32 m_ttl;
    //список объетков, находящихся в зоне
    CActor* m_pLocalActor;

    //максимальная сила заряда зоны
    float m_fMaxPower;

    //линейный коэффициент затухания в зависимости от расстояния
    float m_fAttenuation;
    //процент удара зоны, который пойдет на физический импульс
    float m_fHitImpulseScale;
    //размер радиуса в процентах от оригинального,
    //где действует зона
    float m_fEffectiveRadius;

    //тип наносимого хита
    ALife::EHitType m_eHitTypeBlowout;

    EZoneState m_eZoneState;
    bool m_keep_update;

    //текущее время пребывания зоны в определенном состоянии
    int m_iStateTime;
    int m_iPreviousStateTime;

    u32 m_TimeToDisable;
    u32 m_TimeToEnable;
    u32 m_TimeShift;
    u32 m_StartTime;

    //массив с временами, сколько каждое состояние должно
    //длиться (если 0, то мгновенно -1 - бесконечность,
    //-2 - вообще не должно вызываться)
    typedef svector<int, eZoneStateMax> StateTimeSVec;
    StateTimeSVec m_StateTime;

    virtual void SwitchZoneState(EZoneState new_state);
    virtual void OnStateSwitch(EZoneState new_state);
    virtual void CheckForAwaking();
    //обработка зоны в различных состояниях
    virtual bool IdleState();
    virtual bool AwakingState();
    virtual bool BlowoutState();
    virtual bool AccumulateState();

    bool Enable();
    bool Disable();
    void UpdateOnOffState();
    virtual void GoEnabledState();
    virtual void GoDisabledState();

public:
    bool IsEnabled() { return m_eZoneState != eZoneStateDisabled; };
    void ZoneEnable();
    void ZoneDisable(bool = false);
    EZoneState ZoneState() { return m_eZoneState; }

protected:
    //воздействие зоной на объект
    virtual void Affect(SZoneObjectInfo* O) {}

    //воздействовать на все объекты в зоне
    virtual void AffectObjects();

    u32 m_dwAffectFrameNum;

    u32 m_dwDeltaTime;
    u32 m_dwPeriod;
    //	bool					m_bZoneReady;
    //если в зоне есть не disabled объекты
    bool m_bZoneActive;

    //параметры для выброса, с какой задержкой
    //включать эффекты и логику
    u32 m_dwBlowoutParticlesTime;
    u32 m_dwBlowoutLightTime;
    u32 m_dwBlowoutSoundTime;
    u32 m_dwBlowoutExplosionTime;
    void UpdateBlowout();

    //ветер
    bool m_bBlowoutWindActive;
    u32 m_dwBlowoutWindTimeStart;
    u32 m_dwBlowoutWindTimePeak;
    u32 m_dwBlowoutWindTimeEnd;
    //сила ветра (увеличение текущего) (0,1) когда в аномалию попадает актер
    float m_fBlowoutWindPowerMax;
    float m_fStoreWindPower;

    void StartWind();
    void StopWind();
    void UpdateWind();

    //время, через которое, зона перестает реагировать
    //на объект мертвый объект (-1 если не указано)
    int m_iDisableHitTime;
    //тоже самое но для маленьких объектов
    int m_iDisableHitTimeSmall;
    int m_iDisableIdleTime;

    ////////////////////////////////
    // имена партиклов зоны

    //обычное состояние зоны
    shared_str m_sIdleParticles;
    //выброс зоны
    shared_str m_sBlowoutParticles;
    shared_str m_sAccumParticles;
    shared_str m_sAwakingParticles;

    //появление большого и мальнекого объекта в зоне
    shared_str m_sEntranceParticlesSmall;
    shared_str m_sEntranceParticlesBig;
    //поражение большого и мальнекого объекта в зоне
    shared_str m_sHitParticlesSmall;
    shared_str m_sHitParticlesBig;
    //нахождение большого и мальнекого объекта в зоне
    shared_str m_sIdleObjectParticlesSmall;
    shared_str m_sIdleObjectParticlesBig;
    BOOL m_bIdleObjectParticlesDontStop;

    ref_sound m_idle_sound;
    ref_sound m_awaking_sound;
    ref_sound m_accum_sound;
    ref_sound m_blowout_sound;
    ref_sound m_nlc_burst_sound; // NLC: key nlc_burst_sound: played at blowout_explosion_time, with a range of its own
    ref_sound m_hit_sound;
    ref_sound m_entrance_sound;

    // Interactive grass Settings
    u32 m_fBlowoutTimeLeft{};

    s8 m_BendGrass_idle_anim{};
    float m_BendGrass_idle_radius{};
    float m_BendGrass_idle_speed{};
    float m_BendGrass_idle_str{};

    s8 m_BendGrass_whenactive_anim{};
    float m_BendGrass_whenactive_speed{};
    float m_BendGrass_whenactive_str{};

    bool m_BendGrass_Blowout{};
    u32 m_BendGrass_Blowout_time{};
    float m_BendGrass_Blowout_speed{};
    float m_BendGrass_Blowout_radius{};

    size_t grassbender_id{};
    virtual bool nlc_grass_held() const { return false; } // NLC: it moves the grass its own way, no entry from here
    u32 grassbender_frame{};

    void GrassBenderRelease();
    void GrassZoneUpdate();
    
    //объект партиклов обычного состояния зоны
    CParticlesObject* m_pIdleParticles;

    //////////////////////////////
    //подсветка аномалии

    //подсветка idle состояния
    ref_light m_pIdleLight;
    Fcolor m_IdleLightColor;
    float m_fIdleLightRange;
    float m_fIdleLightRangeDelta;
    float m_fIdleLightHeight;
    CLAItem* m_pIdleLAnim;

    // подсветка выброса
    ref_light m_pLight;
    Fcolor m_LightColor;
    float m_fLightRange;
    float m_fLightHeight;
    float m_fLightTime;
    float m_fLightTimeLeft;

    bool IdleLight{};
    bool IdleLightShadow{};
    bool IdleLightVolumetric{};
    float IdleLightVolumetricIntensity{};
    float IdleLightVolumetricDistance{};

    bool BlowoutLight{};
    bool BlowoutLightShadow{};
    bool BlowLightVolumetric{};
    float BlowLightVolumetricIntensity{};
    float BlowLightVolumetricDistance{};

    void StartIdleLight();
    void StopIdleLight();
    void UpdateIdleLight();

    void StartBlowoutLight();
    void StopBlowoutLight();
    void UpdateBlowoutLight();

    //список партиклов для объетов внутри зоны
    //	DEFINE_MAP (CObject*, SZoneObjectInfo, OBJECT_INFO_MAP, OBJECT_INFO_MAP_IT);
    DEFINE_VECTOR(SZoneObjectInfo, OBJECT_INFO_VEC, OBJECT_INFO_VEC_IT);
    OBJECT_INFO_VEC m_ObjectInfoMap;

    void CreateHit(u16 id_to, u16 id_from, const Fvector& hit_dir, float hit_power, s16 bone_id, const Fvector& pos_in_bone, float hit_impulse, ALife::EHitType hit_type);

    virtual void Hit(SHit* pHDS);

    //для визуализации зоны
    void PlayIdleParticles();
    void StopIdleParticles();
    void PlayAccumParticles();
    void PlayAwakingParticles();
    void PlayBlowoutParticles();
    void PlayEntranceParticles(CGameObject* pObject);
    virtual bool nlc_sounds_later(CGameObject* obj) { return false; } // NLC: its sound comes when it touches the film
    void PlayBulletParticles(Fvector& pos);

    void PlayHitParticles(CGameObject* pObject);

    void PlayObjectIdleParticles(CGameObject* pObject);
    void StopObjectIdleParticles(CGameObject* pObject);

    virtual bool IsVisibleForZones() { return false; }

    //обновление, если зона передвигается
    virtual void OnMove();
    Fvector m_vPrevPos;
    u32 m_dwLastTimeMoved;

    //видимость зоны детектором
public:
    bool VisibleByDetector() { return VisibleDetector; }

    //////////////////////////////////////////////////////////////////////////
    // список артефактов
protected:
    virtual void SpawnArtefact();

    //рождение артефакта в зоне, во время ее срабатывания
    //и присоединение его к зоне
    void BornArtefact(bool forced);
    //выброс артефактов из зоны
    void ThrowOutArtefact(CArtefact* pArtefact);

    // void	PrefetchArtefacts			();
    virtual BOOL AlwaysTheCrow();

protected:
    DEFINE_VECTOR(CArtefact*, ARTEFACT_VECTOR, ARTEFACT_VECTOR_IT);
    ARTEFACT_VECTOR m_SpawnedArtefacts;

    //есть ли вообще функция выбрасывания артефактов во время срабатывания
    //	bool					m_bSpawnBlowoutArtefacts;
    //вероятность того, что артефакт засповниться при единичном
    //срабатывании аномалии
    float m_fArtefactSpawnProbability;
    // bak вероятность спавна при смерти в зоне
    float m_fArtefactSpawnOnDeathProbability;

    //величина импульса выкидывания артефакта из зоны
    float m_fThrowOutPower;
    //высота над центром зоны, где будет появляться артефакт
    float m_fArtefactSpawnHeight;

    //имя партиклов, которые проигрываются во время и на месте рождения артефакта
    shared_str m_sArtefactSpawnParticles;
    //звук рождения артефакта
    ref_sound m_ArtefactBornSound;

    struct ARTEFACT_SPAWN
    {
        shared_str section;
        float probability;
    };

    DEFINE_VECTOR(ARTEFACT_SPAWN, ARTEFACT_SPAWN_VECTOR, ARTEFACT_SPAWN_IT);
    ARTEFACT_SPAWN_VECTOR m_ArtefactSpawn;

    //расстояние от зоны до текущего актера
    float m_fDistanceToCurEntity;

    // bak / флаг для рождения артефакта
    bool m_bBornOnBlowoutFlag;

protected:
    u32 m_ef_anomaly_type;
    u32 m_ef_weapon_type;
    bool m_b_always_fastmode;

    bool DestroyAfterBlowout{}; //Для самоудаления мин после взрыва
    u32 LastBlowoutTime{};

public:
    virtual u32 ef_anomaly_type() const;
    virtual u32 ef_weapon_type() const;
    virtual bool register_schedule() const { return true; }

    // NLC flytrap (docs/ANOMALY_DESIGN.md 3): a stasis field. Section key nlc_flytrap; no damage of its own.
public:
    bool nlc_flytrap() const { return m_nlc_flytrap; }
    float nlc_detect_k() const { return m_nlc_detect_k; } // multiplies a monster's Anomaly_Detect_Probability for this zone
    bool nlc_detect_attention() const { return m_nlc_detect_attention; } // ... and the species' nlc_anomaly_attention counts
    float nlc_notice_k() const { return m_nlc_notice_k; } // ... and the chance is multiplied by this
    float nlc_fight_notice_k() const { return m_nlc_fight_notice_k; } // in a fight the chance is this x nlc_anomaly_attention, what was noticed before is dropped; below 0 = no difference
    float nlc_fight_danger() const { return m_nlc_fight_danger; } // ... and this share notices it by its danger alone, whoever pays any attention
    float nlc_calm_attention() const { return m_nlc_calm_attention ? 1.f : 0.f; } // 0 = nlc_anomaly_attention counts in a fight only
    bool nlc_learns_pack() const { return m_nlc_learn_mates; }
    const shared_str& nlc_notice_kind() const { return m_nlc_notice_kind; } // a creature's nlc_fight_notice_<kind> is its own chance to notice this zone in a fight
    virtual bool nlc_is_ice() const { return false; }
    virtual bool nlc_is_acid() const { return m_nlc_tendrils_name.size() != 0; } // mutants treat a Greedy as such a pool: they walk round it, nobody leaps over it
    virtual u32 nlc_statues(const Fvector* from = nullptr) const { return 0; } // bodies frozen to statues in it ( that can be seen from there ): a warning to mutants
    virtual float nlc_statue_chance(u32 statues) const { return 0.f; } // ... that so many of them make a mutant notice the zone
    float nlc_memory_k() const { return m_nlc_memory_k; } // so much longer a mutant remembers it ( CAnomalyDetector::nlc_memory )
    bool nlc_follow_enemy() const { return m_nlc_follow_enemy; } // monsters enter it while their enemy is inside

protected:
    bool m_nlc_soft_object_particles{}; // NLC: section key object_particles_soft_stop
    bool m_nlc_flytrap{};
    bool m_nlc_detect_attention{}; // section key monster_detect_attention
    float m_nlc_notice_k{1.f}, m_nlc_memory_k{1.f}; // section keys monster_notice_k, monster_memory_k, only with the one above
    float m_nlc_fight_notice_k{-1.f}; // section key monster_fight_notice_k, the same
    float m_nlc_fight_danger{}; // section key monster_fight_danger, the same
    bool m_nlc_calm_attention{true}; // section key monster_calm_attention
    shared_str m_nlc_notice_kind; // section key monster_notice_kind, the same
    bool m_nlc_learn{true}, m_nlc_learn_mates{true}; // section keys monster_learn, monster_learn_pack: who was caught avoids it, and so do its mates
    u32 nlc_learn_pack(CBaseMonster* monster, bool itself = true); // it ( itself ) and the mates of its kind around avoid the zone now; returns how many mates
    virtual bool nlc_sets_off(const SZoneObjectInfo& io) const { return true; } // false = it is in there, but keeps quiet
    virtual void nlc_look_at(SZoneObjectInfo& io) {} // every shedule_Update, before it is asked whether this one keeps the zone active
    float m_nlc_fx_radius{}; // section key nlc_fx_radius: m, the radius the zone's particles were made for; in a zone of another size they are drawn larger or smaller. 0 = as they are
    bool m_nlc_follow_enemy{};
    bool m_nlc_stasis_on{};
    bool m_nlc_ft_log{};
    float m_nlc_detect_k{1.f};
    float m_nlc_ft_bullet_cap{8.f}; // m/s
    float m_nlc_ft_bullet_ramp{1.5f}; // m
    float m_nlc_ft_slow_rim{0.3f}; // monster speed removed at the edge
    float m_nlc_ft_slow_core{0.7f}; // and past ramp_k of the radius
    float m_nlc_ft_ramp_k{0.6f};
    // loose physics objects (items, bolts, grenades, corpses): slowed time (docs/ANOMALY_DESIGN.md 18)
    float m_nlc_ft_obj_time_rim{0.7f}; // time factor at the edge (velocity, spin, fuse, hit impulse)
    float m_nlc_ft_obj_time_core{0.3f}; // ... and past ramp_k of the radius
    float m_nlc_ft_obj_hit_exp{1.f}; // hit impulses inside x k ^ this (flytrap_object_hit_k_exp)
    float m_nlc_ft_obj_ramp{1.f}; // m from the surface to the core factor (geometric); 0 = R x flytrap_ramp_k
    float m_nlc_ft_obj_gravity_k{1.f}; // gravity inside = g x k^2 x this
    float m_nlc_ft_obj_exit_speed{20.f}; // m/s, own speed limit given back on release
    float m_nlc_ft_ragdoll_exit_speed{8.f}; // m/s, the same for bodies of several elements (corpses)
    float m_nlc_ft_obj_exit_spin{20.f}; // rad/s, own spin limit given back on release
    float m_nlc_ft_monster_cap_rim{4.5f}; // m/s, the physical speed limit of a live monster at the edge
    float m_nlc_ft_monster_cap_core{1.8f}; // ... and in the core (jumps, charges and falls included)
    bool m_nlc_particles_log{}; // section key object_particles_log
    float m_nlc_ft_actor_air{5.f}; // m/s x the actor field factor: the actor's speed limit off the ground
    float m_nlc_ft_learn_radius{25.f}; // m, mates of a trapped monster that learn the zone
    u32 m_nlc_ft_learn_ms{700}; // ms inside before a monster understands
    void nlc_flytrap_update(u32 dt);
    void nlc_flytrap_object(CPhysicsShellHolder* sh, const Fvector& P, float R, float ramp, u32 dt);
    void nlc_flytrap_release(CGameObject* obj);
    void nlc_flytrap_release_all();
    void nlc_flytrap_stasis(bool on);

    // NLC silence (docs/ANOMALY_DESIGN.md 16): sounds made or heard inside do not reach the AI. Section key nlc_silence;
    // the actor's own hearing is scripted (sivol_silence.script).
    bool m_nlc_silence{};
    bool m_nlc_silence_on{};
    bool m_nlc_silence_log{};
    float m_nlc_silence_rim{0.7f}; // share of a sound's power removed at the edge
    float m_nlc_silence_core{1.f}; // ... and past ramp_k of the radius
    float m_nlc_silence_ramp_k{0.5f};
    void nlc_silence_register(bool on);

    // NLC: seen only because it bends the picture ( xr_3da\nlc_lens.h, misc\nlc_lens.ltx ). Section keys nlc_lens = flytrap | matrix, nlc_lens_tier = 0 .. 2
    int m_nlc_lens{-1}; // ENlcLens
    int m_nlc_lens_tier{1};
    u16 m_nlc_lens_touch{u16(-1)}; // what flew in last
    void nlc_lens_update();
    // NLC: a Matrix does not hit the actor, it drains him ( docs/ANOMALY_VISUALS_DESIGN.md 5.34 )
    float m_nlc_drain{}; // 0 .. 1, swells while he is in it
    float m_nlc_drain_share{}; // how deep he was last: the share of its strength
    float m_nlc_echo{}; // what it adds to psSoundMatrixEcho
    void nlc_echo_set(float k);
    bool nlc_drains() const;
    void nlc_drain_update(u32 dt);

    // NLC anomaly haze (docs/ANOMALY_HAZE_DESIGN.md): section key nlc_haze = <profile> ( config\environment\anomaly_haze.ltx ).
    // Registered while the zone is enabled; the zone lights feed the haze and lose their volumetric flag meanwhile.
    shared_str m_nlc_haze_name;
    shared_str m_nlc_haze_list; // NLC .218: the section's profile list ( m_nlc_haze_name is the one chosen at spawn )
    int m_nlc_haze{-1}; // profile index at spawn, -1 = none or filtered out by the profile's levels list
    // walls, steps and edges round the pool, once per position ( docs/ANOMALY_VISUALS_DESIGN.md 5.11e C ): its gas ends there. Eight directions, the
    // first along x, then towards z: 1 / m, 0 = as far as it likes
    bool m_nlc_gas_done{};
    Fvector m_nlc_gas_at{};
    std::array<float, 8> m_nlc_gas_out{};
    float m_nlc_gas_floor{0.35f}; // m, so deep under the plane of the ground it still is
    void nlc_gas_measure();
    bool m_nlc_haze_gas{}; // its shape is gas ( kept: ssfx_haze_reload may give the index to another profile )
    bool m_nlc_haze_on{};
    bool m_nlc_haze_vol_off{}; // the zone lights' volumetric flag is switched off by the haze
    bool m_nlc_haze_ptcl_hidden{}; // idle particles stopped by ssfx_haze_particles 0
    u32 m_nlc_haze_sun_next{};
    shared_str m_nlc_haze_blast; // key nlc_haze_blowout_particles: blowout particles while hazed, empty = the section's
    shared_str m_nlc_haze_ptcl; // key nlc_haze_idle_particles: idle particles while hazed ( trimmed set ), empty = keep
    shared_str m_nlc_haze_ptcl_orig; // the section's idle_particles
    bool m_nlc_haze_ptcl_swapped{};
    void nlc_haze_swap_particles(bool haze);
    void nlc_haze_play_idle_particles();
    Fvector m_nlc_haze_idle_col{}; // last idle light colour ( UpdateIdleLight )
    float m_nlc_haze_idle_range{};
    void nlc_haze_update();
    void nlc_haze_volumetric(bool off);

    // NLC beats ( docs/ANOMALY_VISUALS_DESIGN.md 6.1 ): short events while the zone rests ( Electra: tendrils, arcs ): one
    // particle group, one light flash and one sound per beat, in time with each other. Section keys nlc_beat_*. Looks only.
    struct SNlcBeat
    {
        shared_str particles; // must have a time limit
        float power{}; // of the light and the sound, 0 = neither
    };
    xr_vector<SNlcBeat> m_nlc_beats; // played in turn, empty = no beats
    u32 m_nlc_beat_period{3000}; // ms for the whole list
    float m_nlc_beat_jitter{0.35f}; // the pauses differ by this share
    u32 m_nlc_beat_delay{}; // ms from the start of the particles to the flash and the sound ( when the arc strikes )
    float m_nlc_beat_light_time{0.25f}; // s
    float m_nlc_beat_light_range{}; // m, 0 = no light
    float m_nlc_beat_light_height{0.5f};
    Fvector m_nlc_beat_light_color{1.f, 1.f, 1.f};
    ref_light m_nlc_beat_light;
    // 5.11d: keys nlc_touch_sounds ( several, never the same twice running ) and nlc_touch_sound_gap ( s, from, to ): what a touch sounds like instead of hit_sound and entrance_sound
    xr_vector<ref_sound> m_nlc_touch_snds;
    Fvector2 m_nlc_touch_gap{1.f, 1.f};
    u32 m_nlc_touch_snd_at{}, m_nlc_touch_snd_next{};
    int m_nlc_touch_snd_last{-1};
    void nlc_entrance_sound(const Fvector& at);
    void nlc_touch_sound(const Fvector& at, bool entered);
    xr_vector<ref_sound> m_nlc_beat_sounds; // key nlc_beat_sound: one or several, played in random order
    u32 m_nlc_beat_index{};
    s32 m_nlc_beat_wait{}; // ms to the next beat
    float m_nlc_sleep{-1.f}, m_nlc_sleep_to{}; // nlc_sleep: now, follows to; < 0 = it does not sleep
    shared_str m_nlc_sleep_ptcl; // key nlc_sleep_particles: a rare sign of life while it sleeps, every nlc_sleep_gap s ( from, to )
    Fvector2 m_nlc_sleep_gap{6.f, 14.f};
    s32 m_nlc_sleep_next{};
    shared_str m_nlc_trace_ptcl, m_nlc_trace_grass; // keys nlc_trace_particles, nlc_trace_grass_particles: always there, awake or asleep
    CParticlesObject* m_nlc_trace_obj{};
    bool nlc_litter() const { return m_nlc_hop > 0.f || m_nlc_swarm || m_nlc_beat_tug > 0.f; } // its idle particles lie on the ground when it sleeps
    virtual void nlc_sleep_update(u32 dt);
    void nlc_trace_update();
    s32 m_nlc_beat_strike{-1}; // ms to the flash, -1 = none due
    float m_nlc_beat_power{}; // of the running beat
    float m_nlc_beat_left{}; // s of the flash left
    float m_nlc_beat_shine{}; // brightness now, 0 = dark
    void nlc_beat_load(LPCSTR section);
    void nlc_beat_update(u32 dt);
    void nlc_beat_dark();

    float m_nlc_beat_dist{50.f}; // key nlc_beat_dist, m from the camera: no beats farther away
    float m_nlc_beat_tug{}; // key nlc_beat_tug: the idle particles stand still and run at this speed for a moment at each beat, 0 = off
    float m_nlc_tug{}; // of the running tug, 1 .. 0
    float m_nlc_gathered{}; // ms the idle particles have had: new ones gather quickly first
    float m_nlc_pull_clock{}; // key nlc_pull_clock: speed the idle particles reach at the explosion ( no new ones meanwhile ), 0 = off
    bool m_nlc_pulling{};
    void nlc_clock_update(u32 dt);
    float m_nlc_grass_rest{0.12f}; // key nlc_grass_rest: how far it leans in at rest, x nlc_grass_tug
    class CNlcTendrils* m_nlc_tendrils{}; // key nlc_tendrils: a section of misc\nlc_greedy.ltx
    class CNlcGreedy* m_nlc_greedy{}; // it grabs with them
    friend class CNlcGreedy;
    shared_str m_nlc_tendrils_name;
    bool m_nlc_tendrils_hidden{};
    void nlc_tendrils_update(u32 dt);
    bool nlc_tendrils_on() const { return m_nlc_tendrils_name.size() && !m_nlc_tendrils_hidden; }

public:
    void nlc_tendrils_hide(bool hide);
    class CNlcGreedy* nlc_greedy() const { return m_nlc_greedy; }

protected:
    float m_nlc_grass_tug{}; // key nlc_grass_tug: the grass leans in with the tugs, strength; 0 = the bend_grass_idle_* animation
    bool m_nlc_grass_out{}; // out of range: it rises, then the bender is given back
    float m_nlc_grass{}, m_nlc_grass_v{}; // the lean now and its speed ( a soft spring )
    void nlc_grass_update(u32 dt);
    float m_nlc_bolt_pull{}; // key nlc_bolt_pull: share of the way to the middle a tug moves a bolt, 0 = off
    float m_nlc_bolt_hop{0.22f}; // key nlc_bolt_hop: m high, on its way
    void nlc_tug_bolts();

    // NLC spent state ( docs/ANOMALY_VISUALS_DESIGN.md 5.1d ): from the explosion to the end of the accumulate state the zone
    // cannot hurt anyone; idle particles, hum, haze and beats show it. Section keys nlc_spent, nlc_spent_particles ( shown
    // instead of the idle ones ), nlc_spent_warn ( ms before the end: the normal looks come back )
    bool m_nlc_spent{};
    shared_str m_nlc_spent_ptcl;
    u32 m_nlc_spent_warn{500};
    bool m_nlc_is_spent{};
    float m_nlc_hum{1.f}; // volume of the idle sound
    CParticlesObject* m_nlc_spent_obj{};
    void nlc_spent_update();
    bool m_nlc_swarm{}; // the idle particles are a swarm ( CMincer ): the pieces that fly apart are the ones that lie there afterwards

    // NLC hops ( the Springboard, docs/ANOMALY_VISUALS_DESIGN.md 5.3b, 5.3d ): at a beat everything is pressed down for nlc_hop_press ms, then the
    // litter pieces of the idle particles are kicked up and bolts inside are lifted; the explosion throws them higher. Key nlc_hop_height > 0
    float m_nlc_hop{}; // m
    float m_nlc_hop_punch{}; // key nlc_hop_punch: m, at the explosion
    float m_nlc_hop_field{0.7f}; // key nlc_hop_field: the pieces lie within this share of the effective radius
    u32 m_nlc_hop_press{180};
    s32 m_nlc_hop_t{-1}; // ms since the hop began, -1 = none
    void nlc_hop_update(u32 dt);
    void nlc_hop_kick(bool punch);
    void nlc_hop_bolts();

    // NLC: things the zone has thrown up ( nlc_throw_* ). Those that fall back in do not set it off again
    float m_nlc_throw{}; // key nlc_throw_height: m, bodies and loose things, 0 = the old random shove
    float m_nlc_throw_bolt{}; // key nlc_throw_bolt: m
    struct SNlcThrown
    {
        u16 id;
        u32 time;
        u32 down; // when it is back on the ground
    };
    xr_vector<SNlcThrown> m_nlc_thrown;
    bool nlc_was_thrown(u16 id) const;
    bool nlc_in_flight(u16 id) const;
    void nlc_mark_thrown(u16 id, u32 flight);
    // up and side ( m/s ); false = nothing to throw. body: without the ragdoll's air drag until it is down again, else light ones hardly leave the ground
    bool nlc_throw_shell(CPhysicsShellHolder* obj, float height, bool body = false, const Fvector& side = Fvector{0.f, 0.f, 0.f});
    struct SNlcNoDrag
    {
        u16 id;
        u32 until;
        float linear, angular; // air resistance to give back
    };
    xr_vector<SNlcNoDrag> m_nlc_no_drag;
    void nlc_drag_back(bool all);

    // NLC: a throw of a living one ( the Springboard; the burst of a Whirligig, docs/ANOMALY_VISUALS_DESIGN.md 5.3c, 5.25 )
    struct SNlcFlight
    {
        Fvector v{};
        float height{}, aside{}, time{}; // m, m, s
        float off{}; // m from the middle
        float came{}; // m/s sideways, before the throw
        LPCSTR why{"no room above"};
    };
    // a flight of a body ( m high ) from here: up, on the way it came ( m/s, x carry ) and outwards; look = where it goes from the middle when it stood;
    // mutant: any floor will do, the player lands only where he can walk; slow_fall: m/s, 0 = it falls as everybody
    bool nlc_flight_plan(const Fvector& from, const Fvector& came, const Fvector& look, float want, float body, bool mutant, float slow_fall, float carry, SNlcFlight& F, float hangs = 0.f); // hangs: m he is held above the ground already
    struct
    {
        LPCSTR tag{"springboard"}; // of its lines in the log
        u32 at{}; // the throw, 0 = nobody in the air
        float power{}; // of the landing part
        float y{}, top{}; // his height at the throw and the highest since
        float health{};
        u32 report{}; // when to log what the hits did, 0 = nothing to log
    } m_nlc_flight; // the player's
    void nlc_flight_update();
public:
    // key actor_hit_no_guard: this once the one-shot guard counts all the same
    virtual bool nlc_hit_guarded() const { return false; }
protected:

    // NLC: key nlc_fx_room_light: the lit particles take the light of the room ( docs/PARTICLE_LIGHTING_DESIGN.md 16 ), measured once per position
    bool m_nlc_room_light{};
    bool m_nlc_room_done{};
    Fvector m_nlc_room_at{};
    float m_nlc_eaten{}, m_nlc_eaten_r{}; // keys nlc_grass_eaten ( 0 .. 1 ), nlc_grass_eaten_radius: m, default the zone's own; the grass on it is gone
    bool m_nlc_eaten_on{};
    void nlc_grass_eaten(bool on);
    float m_nlc_shade{}; // 0 = as outdoors .. 1 = a closed room
    void nlc_room_measure();

    // NLC ground fit: key nlc_ground_fit: idle and beat particles lie on the slope under the zone ( rays once per position )
    bool m_nlc_ground_fit{};
    bool m_nlc_ground_done{};
    bool m_nlc_ground_found{}; // there is ground within reach below
    ENlcGround m_nlc_ground_kind{}; // by the material under the middle
    bool m_nlc_ground_fx{}; // key nlc_ground_fx: idle, beat and blowout particles have variants <name>_hard and <name>_asph ( docs/ANOMALY_VISUALS_DESIGN.md 5.8 )
    LPCSTR nlc_ground_ptcl(const shared_str& name, string256& buf); // the variant for the ground under the zone
    Fvector m_nlc_ground_at{};
    Fmatrix m_nlc_ground_xform{};
    bool m_nlc_ground_tilt{}; // key nlc_ground_tilt: old effects made to stand upright are turned as a whole; console switch nlc_zone_tilt
    bool m_nlc_ground_tilted{};
    const Fmatrix& nlc_fx_xform();
    void nlc_fx_place(CParticlesObject* p, bool upright = false); // on the ground under the zone; upright: at its height, but level
    void nlc_ground_measure(); // m_nlc_ground_xform for the current position

    // NLC ( docs/ANOMALY_VISUALS_DESIGN.md 5.2d ): the explosion effect
    bool m_nlc_blast_upright{}; // key nlc_blowout_upright: it stands upright on a slope too ( fire )
    float m_nlc_blast_height{}; // key nlc_blowout_height: m; under a lower ceiling ...
    shared_str m_nlc_blast_low; // key nlc_blowout_low_particles: ... this one is shown instead
    float nlc_room_above(float reach); // m, reach + 0.3 at most

    // NLC: a hot zone in the rain. Keys nlc_rain_particles ( loop ), nlc_rain_beat_particles ( with each beat )
    shared_str m_nlc_rain_ptcl, m_nlc_rain_beat;
    CParticlesObject* m_nlc_rain_obj{};
    float m_nlc_wet{}; // 0 .. 1
    float nlc_rain_here(); // 0 .. 1, on the zone itself, none under a roof
    u32 m_nlc_wet_next{};
    void nlc_rain_update();

    float m_nlc_mob_damage{-1.f}; // key nlc_mob_damage: share of a mutant's health in the middle, -1 = the same power as for everybody
    float nlc_mob_power(CBaseMonster* M, float rel) const;
    float nlc_share_power(CEntityAlive* E, float share) const; // hit power on the bone 0 that costs this share of its full health

    // NLC ( docs/ANOMALY_VISUALS_DESIGN.md 5.5g ): keys nlc_sound_fade, nlc_sound_reach: the zone's sounds come in softly instead of jumping in
    float m_nlc_snd_fade{0.4f}, m_nlc_snd_reach{1.4f};
    void nlc_sound_shape(ref_sound& snd) const;

    u32 m_nlc_react_next{}; // the small reaction to ignored objects ( bolts, rats ) is limited

    // optimization FAST/SLOW mode
public:
    bool o_fastmode;
    IC void o_switch_2_fast()
    {
        if (o_fastmode)
            return;
        o_fastmode = true;
        processing_activate();
    }
    IC void o_switch_2_slow()
    {
        if (!o_fastmode)
            return;
        o_fastmode = false;
        processing_deactivate();
    }
};
