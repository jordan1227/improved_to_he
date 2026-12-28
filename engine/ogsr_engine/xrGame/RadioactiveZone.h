#pragma once
#include "customzone.h"

class CRadioactiveZone : public CCustomZone
{
private:
    typedef CCustomZone inherited;

public:
    CRadioactiveZone(void);
    virtual ~CRadioactiveZone(void);

    virtual void Load(LPCSTR section);
    virtual BOOL net_Spawn(CSE_Abstract* DC); // NLC
    virtual void net_Destroy(); // NLC
    virtual void Affect(SZoneObjectInfo* O);

    virtual void feel_touch_new(CObject* O);
    virtual void UpdateWorkload(u32 dt); // related to fast-mode optimizations
    virtual BOOL feel_touch_contact(CObject* O);

protected:
    virtual bool BlowoutState();
};

// NLC (docs/PLAYER_FEEDBACK_DESIGN.md 5.3): the radiation around the player, one number for the Geiger clicks and the specks.
// In the units of a zone's max_start_power (weak 0.01, average 0.03, strong 0.06). It is not the dose, and changes nothing about it.
namespace nlc_rad
{
float field(); // refreshed 10 times a second; 0 without a player
void expose(float power, float seconds); // a source without a zone: full for half the time, then fades out
void carry(float power); // artifacts on the player, until the next call
void reset(); // forgets the last two
} // namespace nlc_rad
