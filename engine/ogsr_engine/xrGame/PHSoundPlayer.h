#pragma once
#include "../xr_3da/GameMtlLib.h"

class CPhysicsShellHolder;

class CPHSoundPlayer
{
    xr_unordered_map<SGameMtlPair*, ref_sound> m_sound;
    CPhysicsShellHolder* m_object;
    xr_unordered_map<SGameMtlPair*, u32> m_next_snd_time;

public:
    float m_nlc_volume{1.f}; // NLC: a frozen body: the crack of the ice is louder than its thud
    void Init(CPhysicsShellHolder* m_object);

    void Play(SGameMtlPair* mtl_pair, Fvector* pos, bool check_vel = true, float* vol = nullptr);
    void PlayNext(SGameMtlPair* mtl_pair, Fvector* pos, bool check_vel = true, float* vol = nullptr);

    CPHSoundPlayer() : m_object(nullptr){};
    CPHSoundPlayer(CPhysicsShellHolder* m_object);
    virtual ~CPHSoundPlayer();
};
