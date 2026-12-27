#pragma once

#include "PHDefs.h"
#include "PHDestroyableNotificate.h"

class CPhysicsShellHolder;
class CSE_ALifePHSkeletonObject;
class CSE_Abstract;
class CSE_PHSkeleton;
class NET_Packet;
struct SPHNetState;
class CPHSkeleton : public CPHDestroyableNotificate
{
    bool b_removing;
    bool m_nlc_unseen{}; // NLC: nlc_remove_unseen
    bool nlc_out_of_sight();
    static u32 existence_time;
    u32 m_remove_time;
    PHSHELL_PAIR_VECTOR m_unsplited_shels;

    shared_str m_startup_anim;
    Flags8 m_flags;

private:
    // Creating

    void Init();

    void ClearUnsplited();
    // Splitting

    void PHSplit();

    void SpawnCopy();
    // Autoremove
    bool ReadyForRemove();
    void RecursiveBonesCheck(u16 id);

protected:
    void UnsplitSingle(CPHSkeleton* SO);

protected:
    virtual CPhysicsShellHolder* PPhysicsShellHolder() = 0;
    virtual CPHSkeleton* PHSkeleton() { return this; }
    virtual void SpawnInitPhysics(CSE_Abstract* D) = 0;
    virtual void SaveNetState(NET_Packet& P);
    virtual void RestoreNetState(CSE_PHSkeleton* po);
    virtual void InitServerObject(CSE_Abstract* D); //
    virtual void CopySpawnInit();
    void RespawnInit(); // net_Destroy
    bool Spawn(CSE_Abstract* D); // net_spawn
    void Update(u32 dt); // shedule update
    void Load(LPCSTR section); // client load
    void SyncNetState();

public:
    void SetAutoRemove(u32 time = existence_time);
    void SetNotNeedSave();
    void nlc_remove_unseen(u32 time); // NLC
    void nlc_remove_in(u32 time); // NLC: ms, whoever looks
    virtual void nlc_piece_off(CPHSkeleton* piece) {} // NLC: a piece has just broken off
    virtual bool nlc_saved_states(xr_vector<SPHNetState>& states) { return false; } // NLC: what to save instead of the state of each element
    IC bool IsRemoving() { return b_removing; }
    u32 DefaultExitenceTime() { return existence_time; }
    CPHSkeleton();
    virtual ~CPHSkeleton();
};
