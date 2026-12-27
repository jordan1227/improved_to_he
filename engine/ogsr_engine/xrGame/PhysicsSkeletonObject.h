#pragma once

#include "physicsshellholder.h"
#include "PHSkeleton.h"
#include "nlc_crumble.h"

class CSE_ALifePHSkeletonObject;
class CPhysicsSkeletonObject : public CPhysicsShellHolder, public CPHSkeleton

{
    typedef CPhysicsShellHolder inherited;

public:
    CPhysicsSkeletonObject(void);
    virtual ~CPhysicsSkeletonObject(void);

    virtual BOOL net_Spawn(CSE_Abstract* DC);
    virtual void net_Destroy();
    virtual void Load(LPCSTR section);
    virtual void UpdateCL(); // Called each frame, so no need for dt
    virtual void shedule_Update(u32 dt); //
    virtual void net_Save(NET_Packet& P);
    virtual BOOL net_SaveRelevant();
    virtual BOOL UsedAI_Locations();

    // NLC: collision damage of a telekinetic throw (telekinesis_hit_callback.h), owned as in CPhysicObject
    virtual ICollisionHitCallback* get_collision_hit_callback() { return m_collision_hit_callback; }
    virtual void set_collision_hit_callback(ICollisionHitCallback* cc);

    // NLC ( docs/ANOMALY_VISUALS_DESIGN.md 5.21 ): Kisel or the fruit punch dissolves these bones; they do it by themselves and go away. Not saved
    void nlc_crumble(const SNlcCrumble& c);
    bool nlc_crumbling() const { return m_nlc_crumble.on(); }
    void nlc_eaten(float& share, float& ground) override;
    void nlc_piece_off(CPHSkeleton* piece) override;

private:
    ICollisionHitCallback* m_collision_hit_callback{};
    SNlcCrumble m_nlc_crumble;

protected:
    virtual CPhysicsShellHolder* PPhysicsShellHolder() { return PhysicsShellHolder(); }
    virtual CPHSkeleton* PHSkeleton() { return this; }
    virtual void SpawnInitPhysics(CSE_Abstract* D);
    virtual void PHObjectPositionUpdate();
    virtual void CreatePhysicsShell(CSE_Abstract* e);
};