// Level_Bullet_Manager.h:  для обеспечения полета пули по траектории
//							все пули и осколки передаются сюда
//////////////////////////////////////////////////////////////////////

#pragma once

#include "weaponammo.h"
#include "tracer.h"
//структура, описывающая пулю и ее свойства в полете
struct SBullet
{
    u32 frame_num; //номер кадра на котором была запущена пуля
    union
    {
        struct
        {
            u16 ricochet_was : 1; //пуля срикошетила
            u16 explosive : 1; // special explosive mode for particles
            u16 allow_tracer : 1;
            u16 allow_ricochet : 1; //разрешить рикошет
            u16 allow_sendhit : 1; // statistics
            u16 skipped_frame : 1; //пропуск первой отрисовки
            u16 nlc_returned : 1; // NLC: sent back by a burer's shield: always drawn, as a white-hot tracer
            u16 aim_bullet : 1; //прицеленная пуля( вылетевшая первой после длительного молчания оружия (1-3 сек.))
        };
        u16 _storage;
    } flags;
    u16 bullet_material_idx;

    Fvector pos; //текущая позиция
    Fvector dir;
    float speed; //текущая скорость

    u16 parent_id; // ID персонажа который иницировал действие
    u16 weapon_id; // ID оружия из которого была выпущены пуля

    float fly_dist; //дистанция которую пуля пролетела

    //коэфициенты и параметры патрона
    float hit_power; // power*cartridge
    float hit_impulse; // impulse*cartridge
    //-------------------------------------------------------------------
    float ap;
    float air_resistance;
    //-------------------------------------------------------------------
    float max_speed; // maxspeed*cartridge
    float max_dist; // maxdist*cartridge
    float pierce;
    float wallmark_size;
    //-------------------------------------------------------------------
    u8 m_u8ColorID;
    RStringVec m_ExplodeParticles;

    //тип наносимого хита
    ALife::EHitType hit_type;
    //---------------------------------
    u32 m_dwID;
    ref_sound m_whine_snd;
    ref_sound m_mtl_snd;
    //---------------------------------
    u16 targetID;
    bool operator==(u32 ID) { return ID == m_dwID; }

    bool m_on_bullet_hit;

    // NLC flytrap (docs/ANOMALY_DESIGN.md 3.3): > 0 while the bullet is inside a stasis field: it advances at this speed,
    // "speed" keeps the true one (hit power, pierce and impulse are unchanged)
    float nlc_stasis_speed{};

    // NLC (docs/BURER_REDESIGN.md 8.41): the body it hit last and the parts of it hit so far. A ricochet starts on the very surface
    // it left and often met it again in the next step: one bullet hit the same arm up to 19 times
    u16 nlc_hit_id{u16(-1)};
    u64 nlc_hit_parts{};

public:
    SBullet();
    ~SBullet();

    void Init(const Fvector& position, const Fvector& direction, float start_speed, float power, float impulse, u16 sender_id, u16 sendersweapon_id, ALife::EHitType e_hit_type,
              float maximum_distance, const CCartridge& cartridge, bool SendHit);

    bool isOnBulletHit() { return m_on_bullet_hit; }
    void setOnBulletHit(bool flag) { m_on_bullet_hit = flag; }
};

class CLevel;

class CBulletManager
{
private:
    collide::rq_results rq_storage;
    xr_vector<ISpatial*> rq_spatial;
    collide::rq_results m_rq_results;

private:
    using BulletVec = xr_vector<SBullet>;
    using _hit = std::pair<float, float>;

    friend CLevel;

    enum EventType
    {
        EVENT_HIT = u8(0),
        EVENT_REMOVE,

        EVENT_DUMMY = u8(-1),
    };
    struct _event
    {
        EventType Type;
        BOOL dynamic;
        BOOL Repeated; // последовательное повторное попадание в динамический объект
        _hit result;
        SBullet bullet;
        Fvector normal;
        Fvector point;
        collide::rq_result R;
        u16 tgt_material;
    };

protected:
    xr_vector<ref_sound> m_WhineSounds;
    RStringVec m_ExplodeParticles;

    BulletVec m_Bullets; // working set, locked
    BulletVec m_BulletsRendered; // copy for rendering
    xr_vector<_event> m_Events;

    //остаток времени, который не был учтен на предыдущем кадре
    u32 m_dwTimeRemainder;
    u32 m_dwLastWallmarkFrame{};
    int m_iLastWallmarkObjectID{-1};

    //отрисовка трассеров от пуль
    CTracer tracers;

    //фиксированное время шага просчета пули
    u32 m_dwStepTime;
    //минимальная скорость, на которой пуля еще считается
    static float m_fMinBulletSpeed;

    float m_fHPMaxDist;

    //константа G
    float m_fGravityConst;
    // cколько процентов энергии потеряет пуля при столкновении с материалом (при падении под прямым углом)
    float m_fCollisionEnergyMin;
    //сколькол процентов энергии устанется у пули при любом столкновении
    float m_fCollisionEnergyMax;
    static u32 m_nlc_one_hit; // a bullet hits a body part once: 0 off, 1 the actor's parts, 2 everybody's
    static bool nlc_part_hit_before(SBullet* bullet, const collide::rq_result& result);

    //параметры отрисовки трассеров
    float m_fTracerWidth;
    float m_fTracerLengthMax;
    float m_fTracerLengthMin;

protected:
    void PlayWhineSound(SBullet* bullet, CObject* object, const Fvector& pos);
    void PlayExplodePS(const Fmatrix& xf, RStringVec&);
    //функция обработки хитов объектов
    static BOOL test_callback(const collide::ray_defs& rd, CObject* object, LPVOID params);
    static BOOL firetrace_callback(collide::rq_result& result, LPVOID params);

    // Deffer event
    void RegisterEvent(EventType Type, BOOL _dynamic, SBullet* bullet, const Fvector& end_point, collide::rq_result& R, u16 target_material);

    //попадание по динамическому объекту
    void DynamicObjectHit(_event& E);

    //попадание по статическому объекту
    void StaticObjectHit(_event& E);

    //попадание по любому объекту, на выходе - импульс и сила переданные пулей объекту
    _hit ObjectHit(SBullet* bullet, const Fvector& end_point, collide::rq_result& R, u16 target_material, Fvector& hit_normal);
    //отметка на пораженном объекте
    void FireShotmark(SBullet* bullet, const Fvector& vDir, const Fvector& vEnd, collide::rq_result& R, u16 target_material, const Fvector& vNormal, bool ShowMark = true);
    //просчет полета пули за некоторый промежуток времени
    //принимается что на этом участке пуля движется прямолинейно
    //и равномерно, а после просчета также изменяется текущая
    //скорость и положение с учетом гравитации и ветра
    //возвращаем true если пуля продолжает полет
    bool CalcBullet(collide::rq_results& rq_storage, xr_vector<ISpatial*>& rq_spatial, SBullet* bullet, u32 delta_time);
    void UpdateWorkload();

public:
    CBulletManager();
    virtual ~CBulletManager();

    void Load();
    void Clear();
    SBullet& AddBullet(const Fvector& position, const Fvector& direction, float starting_speed, float power, float impulse, u16 sender_id, u16 sendersweapon_id,
                       ALife::EHitType e_hit_type, float maximum_distance, const CCartridge& cartridge, bool SendHit, bool AimBullet = false);

    // NLC flytrap: stasis fields (spheres) registered by the flytrap zones; bullets inside advance at "cap" m/s
    struct SNlcStasis
    {
        u16 id;
        Fvector center;
        float radius;
        float cap; // m/s inside, past the ramp
        float ramp; // m from the surface over which the speed eases to the cap
    };
    static void nlc_stasis_set(u16 id, const Fvector& center, float radius, float cap, float ramp);
    static void nlc_stasis_remove(u16 id);
    static void nlc_stasis_clear();

    // NLC (docs/ANOMALY_DESIGN.md 20): armed thrown grenades register a sphere; a bullet whose step passes through one
    // detonates that grenade (its own mesh is about 10 cm). Registered from the main thread, read by the bullet update.
    struct SNlcFuse
    {
        u16 id;
        Fvector center;
        float radius;
    };
    static void nlc_fuse_set(u16 id, const Fvector& center, float radius);
    static void nlc_fuse_remove(u16 id);

    // NLC (docs/BURER_REDESIGN.md 8.26): what a burer holds in the air is hit anywhere in the veil round it. The holder sets its
    // whole list every frame on the main thread; a bullet of anyone else ends at the veil, unless it hits something before it
    struct SNlcHeld
    {
        u16 id, holder;
        Fvector center;
        float radius, squash; // height / width
        u32 time;
        // a stone of an electric poltergeist or its core ( poltergeist_shell.cpp ): everything that is shot ends there, not only bullets
        u16 part{u16(-1)};
        Fvector axis{0.f, 1.f, 0.f}; // flat along it
    };
    static void nlc_held_set(u16 holder, const xr_vector<SNlcHeld>& held);

    // NLC (docs/BURER_REDESIGN.md 8.17): bullets held in a burer's shield, drawn as short glowing streaks. Set every frame by
    // the owner on the main thread, drawn by Render until removed
    struct SNlcStreak
    {
        Fvector pos, dir;
        float length, width, halo;
        u32 color, core;
    };
    static void nlc_streaks_set(u16 owner, const xr_vector<SNlcStreak>& streaks);
    static void nlc_streaks_remove(u16 owner);

private:
    xr_vector<SNlcStasis> m_nlc_stasis; // this update's copy of the registered fields
    xr_vector<SNlcFuse> m_nlc_fuses; // this update's copy of the armed grenades
    xr_vector<std::pair<u16, u16>> m_nlc_fuse_hits; // grenade, shooter: detonated in CommitEvents (main thread)
    struct SNlcHeldHit
    {
        u16 id, shooter;
        Fvector point, dir;
        float impulse;
        u16 part, weapon;
        float power;
        ALife::EHitType type;
    };
    xr_vector<SNlcHeld> m_nlc_held; // this update's copy
    xr_vector<SNlcHeldHit> m_nlc_held_hits; // told to the holder in CommitEvents (main thread)

public:
    void CommitEvents(); // @ the start of frame
    void CommitRenderSet(); // @ the end of frame
    void Render();
};

struct bullet_test_callback_data
{
    SBullet* pBullet;
    bool bStopTracing;
};
