#pragma once
#include "control_combase.h"
#include "nlc_run_out.h"

struct SControlCriticalWoundData : public ControlCom::IComData
{
    LPCSTR animation;
    float speed_k{1.f}; // NLC: playback speed multiplier
};

class CControlCriticalWound : public CControl_ComCustom<SControlCriticalWoundData>
{
    typedef CControl_ComCustom<SControlCriticalWoundData> inherited;

public:
    virtual void on_event(ControlCom::EEventType, ControlCom::IEventData*);
    virtual void activate();
    virtual void on_release();
    virtual bool check_start_conditions();
    float nlc_switch(LPCSTR anim, float speed_k); // plays another clip, the control goes on. Returns the time it takes in s, 0 = not played
    // the body goes on along dir while the clip plays: the longest free line from far down to near m, also a little aside. Returns its length, 0 = no room
    float nlc_run_out(const Fvector& dir, float far_m, float near_m, u32 vel_mask, float time);
    bool nlc_run_lost(); // the line is gone before its end; the body stands from now on. Tells it once
    virtual void update_frame();
    void nlc_held(const Fvector& to, float pace); // every frame while a Greedy holds it: it turns that way, its clip plays pace times as fast

private:
    SNlcRunOut m_nlc_run;
    bool m_nlc_turns{};
};
