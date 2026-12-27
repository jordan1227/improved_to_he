#include "stdafx.h"
#include "fl_hook.h"
#include "nlc_gunplay.h"
#include <dinput.h>
#include "Actor.h"
#include "Torch.h"
#include "trade.h"
#include "../xr_3da/camerabase.h"
#ifdef DEBUG
#include "PHDebug.h"
#endif
#include "hit.h"
#include "PHDestroyable.h"
#include "Car.h"
#include "HudManager.h"
#include "UIGameSP.h"
#include "inventory.h"
#include "level.h"
#include "game_cl_base.h"
#include "xr_level_controller.h"
#include "UsableScriptObject.h"
#include "clsid_game.h"
#include "actorcondition.h"
#include "actor_input_handler.h"
#include "string_table.h"
#include "UI/UIStatic.h"
#include "CharacterPhysicsSupport.h"
#include "InventoryBox.h"
#include "player_hud.h"
#include "HudItem.h"
#include "WeaponMagazined.h"
#include "../xr_3da/xr_input.h"

float g_nlc_actor_look_k = 1.f; // NLC flytrap (docs/ANOMALY_DESIGN.md 22)

// The Flytrap and the cold of Snezhnaya may slow the mouse at the same time: the lowest value counts
void nlc_set_look_factor(LPCSTR name, float k)
{
    static xr_map<shared_str, float> by;
    if (!_valid(k) || k > 0.999f)
        by.erase(name);
    else
        by[name] = k;
    g_nlc_actor_look_k = 1.f;
    for (const auto& [n, f] : by)
        g_nlc_actor_look_k = std::min(g_nlc_actor_look_k, std::max(f, 0.1f));
}

// NLC burer pass 9 (docs/BURER_REDESIGN.md 8.25): a blow slows the mouse, on top of what a script sets above
static struct
{
    float k{1.f};
    u32 start{}, hold{}, recover{};
} s_nlc_look_knock;

static float nlc_look_knock_k()
{
    const auto& s = s_nlc_look_knock;
    if (s.k >= 1.f)
        return 1.f;
    const u32 age = Device.dwTimeGlobal - s.start; // a new level restarts the clock: the age wraps and it is over
    if (age <= s.hold)
        return s.k;
    if (age - s.hold >= s.recover)
        return 1.f;
    const float q = float(age - s.hold) / float(s.recover);
    return s.k + (1.f - s.k) * q * q * (3.f - 2.f * q);
}

void nlc_look_knock(float k, u32 hold_ms, u32 recover_ms)
{
    if (k < 1.f && nlc_look_knock_k() < k)
        return; // a stronger one still holds
    s_nlc_look_knock.k = clampr(k, 0.1f, 1.f);
    s_nlc_look_knock.start = Device.dwTimeGlobal;
    s_nlc_look_knock.hold = hold_ms;
    s_nlc_look_knock.recover = _max(recover_ms, 1u);
}
#include "CustomDetector.h"
#include "WeaponKnife.h"
#include "Missile.h"
#include "PDA.h"
#include "ui/UIPDAWnd.h"
#include "nlc_view_lock.h" // NLC

bool g_bAutoClearCrouch = true;
int g_iCrouchState = 0;
bool g_bAutoClearFWD = true;
static u32 kick_time = 0;
extern int g_bHudAdjustMode;

void CActor::IR_OnKeyboardPress(int cmd)
{
    if (fl_hook::torch_lua && (cmd == kTORCH || cmd == kTORCH_MODE) && !inventory().ActiveItem())
    {
        ++fl_hook::torch_blocked_n;
        return;
    }

    if (g_bHudAdjustMode && pInput->iGetAsyncKeyState(DIK_LSHIFT))
    {
        if (pInput->iGetAsyncKeyState(DIK_RETURN) || pInput->iGetAsyncKeyState(DIK_BACKSPACE) || pInput->iGetAsyncKeyState(DIK_DELETE))
            g_player_hud->tune(Ivector{});

        return;
    }

    if (Remote())
        return;

    //	if (conditions().IsSleeping())	return;
    if (IsTalking())
        return;
    if (m_input_external_handler && !m_input_external_handler->authorized(cmd))
        return;

    //	if (psCallbackFlags.test(CF_KEY_PRESS))
    //		callback(GameObject::eOnKeyPress)(cmd);

    if (cmd == kWPN_FIRE)
    {
        if (inventory().ActiveItem() && inventory().ActiveItem()->StopSprintOnFire())
        {
            mstate_wishful &= ~mcSprint;
        }
    }

    if (!g_Alive())
        return;

    if (nlc_slot_hold_take(cmd))
        return;

    if (m_holder && kUSE != cmd)
    {
        m_holder->OnKeyboardPress(cmd);
        if (m_holder->allowWeapon() && inventory().Action(cmd, CMD_START))
            return;
        return;
    }
    else if (inventory().Action(cmd, CMD_START))
        return;

    switch (cmd)
    {
    case kJUMP: {
        mstate_wishful |= mcJump;
    }
    break;
    case kCROUCH_TOGGLE: {
        g_iCrouchState = (g_iCrouchState + 1) % 3;
        g_bAutoClearCrouch = g_iCrouchState == 0;
        if (g_iCrouchState)
        {
            mstate_wishful |= mcCrouch;
            if (g_iCrouchState > 1)
                mstate_wishful |= mcAccel;
        }
    }
    break;
    case kSPRINT_TOGGLE: {
        if (mstate_wishful & mcSprint)
            mstate_wishful &= ~mcSprint;
        else
            mstate_wishful |= mcSprint;
    }
    break;
    case kCAM_1: cam_Set(eacFirstEye); break;
    case kCAM_2: cam_Set(eacLookAt); break;
    case kCAM_3: cam_Set(eacFreeLook); break;
    case kNIGHT_VISION:
    case kTORCH:
    case kTORCH_MODE: {
        auto switch_torch = [cmd](CTorch* pTorch) {
            if (cmd == kNIGHT_VISION)
            {
                if (g_actor && g_actor->can_switch_nv)
                    pTorch->SwitchNightVision();
                return;
            }
            pTorch->switch_mode = cmd == kTORCH_MODE;
            pTorch->Switch();
        };

        if (!Core.Features.test(xrCore::Feature::busy_actor_restrictions))
        {
            if (auto pTorch = smart_cast<CTorch*>(inventory().ItemFromSlot(TORCH_SLOT)))
                switch_torch(pTorch);
            return;
        }

        auto act_it = inventory().ActiveItem();
        auto active_hud = smart_cast<CHudItem*>(act_it);
        if (active_hud && active_hud->GetState() != CHudItem::eIdle)
            return;
        auto pTorch = smart_cast<CTorch*>(inventory().ItemFromSlot(TORCH_SLOT));
        if (pTorch && !smart_cast<CWeaponMagazined*>(act_it) && !smart_cast<CWeaponKnife*>(act_it) && !smart_cast<CMissile*>(act_it))
            switch_torch(pTorch);
    }
    break;
    case kWPN_8: {
        if (auto det = smart_cast<CCustomDetector*>(inventory().ItemFromSlot(DETECTOR_SLOT)))
            if (!HUD().GetUI()->MainInputReceiver())
                det->ToggleDetector(g_player_hud->attached_item(0) != nullptr);
    }
    break;
    case kFWD_TOGGLE: {
        const bool was = g_bAutoClearFWD;
        g_bAutoClearFWD = !g_bAutoClearFWD;
        if (was)
            mstate_wishful |= mcFwd;
    }
    break;
    case kKICK: {
        CGameObject* obj = m_pObjectWeLookingAt;
        if (!obj)
            break;
        const u32 kick_delay = READ_IF_EXISTS(pSettings, r_u32, "actor", "kick_delay", 2000);
        if (Device.dwTimeContinual - kick_time < kick_delay)
            break;
        static const float kick_impulse = READ_IF_EXISTS(pSettings, r_float, "actor", "kick_impulse", 150.f);

        const Fvector& k = XFORM().k;
        const float inv = 1.f / _sqrt(k.x * k.x + 0.066987298f + k.z * k.z);
        Fvector dir{k.x * inv, 0.25881904f * inv, k.z * inv};

        float mass = 1.f;
        if (auto sh = smart_cast<CPhysicsShellHolder*>(obj))
            mass = sh->GetMass();
        if (auto item = smart_cast<CInventoryItem*>(obj))
            mass = item->Weight();
        if (auto owner = smart_cast<CInventoryOwner*>(obj))
            mass += owner->GetCarryWeight();
        mass = _max(mass, 1.f);

        u16 bone = 0;
        const collide::rq_result& RQ = HUD().GetCurrentRayQuery();
        if (RQ.O == obj && RQ.element != 0xFFFF)
            bone = u16(RQ.element);

        const float power = (mass >= 0.1f ? _min(mass, 100.f) : 0.1f) * 0.001f;
        SHit hit(power, dir, this, bone, obj->Position(), kick_impulse, ALife::eHitTypePhysicStrike);
        obj->Hit(&hit);
        kick_time = Device.dwTimeContinual;
    }
    break;
    case kUSE:
        OnUseKeyPress();
        ActorUse();
        break;
    case kDROP:
        b_DropActivated = TRUE;
        f_DropPower = 0;
        break;
    case kNEXT_SLOT: {
        OnNextWeaponSlot();
    }
    break;
    case kPREV_SLOT: {
        OnPrevWeaponSlot();
    }
    break;

    case kUSE_BANDAGE:
    case kUSE_MEDKIT: {
        auto active_hud = smart_cast<CHudItem*>(inventory().ActiveItem());
        if (active_hud && active_hud->GetState() != CHudItem::eIdle && Core.Features.test(xrCore::Feature::busy_actor_restrictions))
            return;

        if (!(GetTrade()->IsInTradeState()))
        {
            PIItem itm = inventory().item((cmd == kUSE_BANDAGE) ? CLSID_IITEM_BANDAGE : CLSID_IITEM_MEDKIT);
            if (itm)
                inventory().Eat(itm);
        }
    }
    break;
    }
}
void CActor::IR_OnMouseWheel(int direction)
{
    if (g_bHudAdjustMode)
    {
        g_player_hud->tune(Ivector{0, 0, direction});
        return;
    }

    //	if (psCallbackFlags.test(CF_MOUSE_WHEEL_ROT))
    //		this->callback(GameObject::eOnMouseWheel)(direction);

    if (inventory().Action((direction > 0) ? kWPN_ZOOM_DEC : kWPN_ZOOM_INC, CMD_START))
        return;

    // NLC: the script wheel callback (watch pages, alarm editor) has already run and cannot consume the wheel.
    // While a HUD gesture holds the movement-only block (watch up in hold or toggle mode) or the watch key is
    // down before the raise sets it, neither the slot switch nor the fire-mode switch may react.
    extern bool g_block_all_except_movement;
    if (g_block_all_except_movement)
        return;
    const int watch_dik = get_action_dik(action_name_to_id("watch"));
    if (watch_dik && pInput->iGetAsyncKeyState(watch_dik))
        return;

    if (psActorFlags.test(AF_MOUSE_WHEEL_SWITCH_SLOTS))
    {
        if (!nlc_slot_hold_take(direction > 0 ? kNEXT_SLOT : kPREV_SLOT))
        {
            if (direction > 0)
                OnNextWeaponSlot();
            else
                OnPrevWeaponSlot();
        }
    }
    else
    {
        if (direction > 0)
            inventory().Action(kWPN_FIREMODE_NEXT, CMD_START | CMD_OPT);
        else
            inventory().Action(kWPN_FIREMODE_PREV, CMD_START | CMD_OPT);
    }
}
void CActor::IR_OnKeyboardRelease(int cmd)
{
    if (g_bHudAdjustMode && pInput->iGetAsyncKeyState(DIK_LSHIFT))
        return;

    if (Remote())
        return;

    //	if (conditions().IsSleeping())	return;
    if (m_input_external_handler && !m_input_external_handler->authorized(cmd))
        return;

    if (g_Alive())
    {
        //		int dik = get_action_dik((EGameActions)cmd);
        //		if ((dik != DIK_LALT) && (dik != DIK_RALT) && (dik != DIK_F4) /*&& psCallbackFlags.test(CF_KEY_RELEASE)*/)
        //			this->callback(GameObject::eOnKeyRelease)(cmd);
        if (cmd == kUSE)
        {
            PickupModeOff();
            OnUseKeyRelease();
        }

        if (m_holder)
        {
            m_holder->OnKeyboardRelease(cmd);

            if (m_holder->allowWeapon() && inventory().Action(cmd, CMD_STOP))
                return;
            return;
        }
        else if (inventory().Action(cmd, CMD_STOP))
            return;

        switch (cmd)
        {
        case kJUMP: mstate_wishful &= ~mcJump; break;
        case kDROP:
            if (GAME_PHASE_INPROGRESS == Game().Phase())
                g_PerformDrop();
            break;
        case kCROUCH: g_bAutoClearCrouch = true; break;
        case kFWD: g_bAutoClearFWD = true; break;
        }
    }
}

void CActor::IR_OnKeyboardHold(int cmd)
{
    if (g_bHudAdjustMode && pInput->iGetAsyncKeyState(DIK_LSHIFT))
    {
        if (pInput->iGetAsyncKeyState(DIK_UP))
            g_player_hud->tune(Ivector{0, -1, 0});
        else if (pInput->iGetAsyncKeyState(DIK_DOWN))
            g_player_hud->tune(Ivector{0, 1, 0});
        else if (pInput->iGetAsyncKeyState(DIK_LEFT))
            g_player_hud->tune(Ivector{-1, 0, 0});
        else if (pInput->iGetAsyncKeyState(DIK_RIGHT))
            g_player_hud->tune(Ivector{1, 0, 0});
        else if (pInput->iGetAsyncKeyState(DIK_PGUP))
            g_player_hud->tune(Ivector{0, 0, 1});
        else if (pInput->iGetAsyncKeyState(DIK_PGDN))
            g_player_hud->tune(Ivector{0, 0, -1});
        return;
    }

    if (Remote() || !g_Alive())
        return;
    //	if (conditions().IsSleeping())				return;
    if (m_input_external_handler && !m_input_external_handler->authorized(cmd))
        return;
    if (IsTalking())
        return;

    //	int dik = get_action_dik((EGameActions)cmd);
    //	if ((dik != DIK_LALT) && (dik != DIK_RALT) && (dik != DIK_F4)/* && psCallbackFlags.test(CF_KEY_HOLD)*/)
    //		this->callback(GameObject::eOnKeyHold)(cmd);

    if (m_holder)
    {
        m_holder->OnKeyboardHold(cmd);
        return;
    }

    float LookFactor = GetLookFactor();
    switch (cmd)
    {
    case kUP:
    case kDOWN: cam_Active()->Move((cmd == kUP) ? kDOWN : kUP, 0, LookFactor); break;
    case kSHOWHUD:
    case kHIDEHUD: cam_Active()->Move(cmd); break;
    case kLEFT:
    case kRIGHT:
        if (eacFreeLook != cam_active)
            cam_Active()->Move(cmd, 0, LookFactor);
        break;

    case kACCEL: mstate_wishful |= mcAccel; break;
    case kL_STRAFE: mstate_wishful |= mcLStrafe; break;
    case kR_STRAFE: mstate_wishful |= mcRStrafe; break;
    case kL_LOOKOUT: mstate_wishful |= mcLLookout; break;
    case kR_LOOKOUT: mstate_wishful |= mcRLookout; break;
    case kFWD: mstate_wishful |= mcFwd; break;
    case kBACK: mstate_wishful |= mcBack; break;
    case kCROUCH: mstate_wishful |= mcCrouch; break;
    }
}

void CActor::IR_OnMouseMove(int dx, int dy)
{
    if (g_bHudAdjustMode)
    {
        g_player_hud->tune(Ivector{dx, dy, 0});
        return;
    }

    PIItem iitem = inventory().ActiveItem();
    if (iitem && iitem->cast_hud_item())
        iitem->cast_hud_item()->ResetSubStateTime();

    if (Remote())
        return;
    //	if (conditions().IsSleeping())	return;

    //	if (psCallbackFlags.test(CF_MOUSE_MOVE))
    //		this->callback(GameObject::eOnMouseMove)(dx, dy);

    if (m_holder)
    {
        m_holder->OnMouseMove(dx, dy);
        return;
    }

    if (m_input_external_handler)
        m_input_external_handler->on_mouse_move(dx, dy); // NLC
    m_nlc_mouse += u32(_abs(dx) + _abs(dy)); // NLC

    float LookFactor = GetLookFactor();

    CCameraBase* C = cameras[cam_active];
    float scale = (C->f_fov / g_fov) * psMouseSens * psMouseSensScale / 50.f / LookFactor;
    scale /= nlc_air_look(); // NLC: in the air in a Whirligig
    scale *= _max(g_nlc_actor_look_k * nlc_look_knock_k(), 0.1f); // NLC flytrap: level.nlc_set_look_factor (docs/ANOMALY_DESIGN.md 22); burer

    // NLC: in the 3D scope lens mode the camera FOV covers only part of the magnification; slow the mouse by the
    // lens part too, so aiming through the lens feels like the full-screen zoom (g_3dss_lens_sens 0..1).
    if (auto* lens_wpn = smart_cast<CWeapon*>(inventory().ActiveItem()); lens_wpn && lens_wpn->IsZoomed() && lens_wpn->LensModeActive())
    {
        extern float g_3dss_lens_sens;
        const float lens = 1.f + (_max(lens_wpn->LensMag(), 1.f) - 1.f) * lens_wpn->GetZRotatingFactor();
        scale /= powf(lens, g_3dss_lens_sens);
    }
    m_nlc_mouse_turn += double(rad2deg((_abs(float(dx)) + 0.75f * _abs(float(dy))) * scale)); // NLC

    // NLC: animation view lock (docs/ANIM_VIEW_LOCK_DESIGN.md): the step goes to the soft-limited offset around the anchor,
    // and the HUD inertia sees only the share of the look the hands follow (none while they stay on the anchor)
    if (nlc_view_lock::active())
    {
        const float dyaw = dx ? float(dx) * scale : 0.f; // kRIGHT adds to yaw
        const float dpitch = dy ? ((psMouseInvert.test(1)) ? -1 : 1) * float(dy) * scale * 3.f / 4.f : 0.f; // kUP adds to pitch
        nlc_view_lock::on_look(dyaw, dpitch);
        const float share = nlc_view_lock::hud_look_share();
        if (share > 0.f)
            nlc_gunplay::add_look_input(_abs(dyaw) * share, _abs(dpitch) * share);
        return;
    }
    if (dx)
    {
        float d = float(dx) * scale;
        cam_Active()->Move((d < 0) ? kLEFT : kRIGHT, _abs(d));
        nlc_gunplay::add_look_input(_abs(d), 0.f); // NLC: HUD rotational inertia follows the player's own turning
    }
    if (dy)
    {
        float d = ((psMouseInvert.test(1)) ? -1 : 1) * float(dy) * scale * 3.f / 4.f;
        cam_Active()->Move((d > 0) ? kUP : kDOWN, _abs(d));
        nlc_gunplay::add_look_input(0.f, _abs(d)); // NLC
    }
}

bool CActor::use_Holder(CHolderCustom* holder)
{
    if (m_holder)
    {
        bool b = false;
        CGameObject* holderGO = smart_cast<CGameObject*>(m_holder);

        if (smart_cast<CCar*>(holderGO))
            b = use_Vehicle(0);
        else if (holderGO->CLS_ID == CLSID_OBJECT_W_MOUNTED || holderGO->CLS_ID == CLSID_OBJECT_W_STATMGUN)
            b = use_MountedWeapon(0);

        if (inventory().ActiveItem())
        {
            CHudItem* hi = smart_cast<CHudItem*>(inventory().ActiveItem());
            if (hi)
                hi->OnAnimationEnd(hi->GetState());
        }

        return b;
    }
    else
    {
        bool b = false;
        CGameObject* holderGO = smart_cast<CGameObject*>(holder);
        if (smart_cast<CCar*>(holder))
            b = use_Vehicle(holder);

        if (holderGO->CLS_ID == CLSID_OBJECT_W_MOUNTED || holderGO->CLS_ID == CLSID_OBJECT_W_STATMGUN)
            b = use_MountedWeapon(holder);

        if (b)
        { // used succesfully
            // switch off torch...
            CAttachableItem* I = CAttachmentOwner::attachedItem(CLSID_DEVICE_TORCH);
            if (I)
            {
                CTorch* torch = smart_cast<CTorch*>(I);
                if (torch)
                    torch->Switch(false);
            }
        }

        if (inventory().ActiveItem())
        {
            CHudItem* hi = smart_cast<CHudItem*>(inventory().ActiveItem());
            if (hi)
                hi->OnAnimationEnd(hi->GetState());
        }

        return b;
    }
}

extern bool g_bDisableAllInput;

void CActor::ActorUse()
{
    auto pGameSP = smart_cast<CUIGameSP*>(HUD().GetUI()->UIGame());
    if (auto Pda = GetPDA(); Pda && Pda->Is3DPDA() && psActorFlags.test(AF_3D_PDA) && pGameSP->PdaMenu->IsShown())
        return;

    auto active_hud = smart_cast<CHudItem*>(inventory().ActiveItem());
    if (active_hud && active_hud->GetState() != CHudItem::eIdle && Core.Features.test(xrCore::Feature::busy_actor_restrictions))
        return;

    if (g_bDisableAllInput || HUD().GetUI()->MainInputReceiver())
        return;

    if (m_holder)
    {
        CGameObject* GO = smart_cast<CGameObject*>(m_holder);
        NET_Packet P;
        CGameObject::u_EventGen(P, GEG_PLAYER_DETACH_HOLDER, ID());
        P.w_u32(GO->ID());
        CGameObject::u_EventSend(P);
        return;
    }

    if (character_physics_support()->movement()->PHCapture())
    {
        character_physics_support()->movement()->PHReleaseObject();
        return;
    }

    // NLC: with Shift a body is dragged at once. Its own use comes first otherwise, and for a mutant that is the cutting of parts, which switches this off
    if (pInput->iGetAsyncKeyState(DIK_LSHIFT))
    {
        const collide::rq_result& RQ = HUD().GetUseRayQuery();
        CEntityAlive* body = smart_cast<CEntityAlive*>(RQ.O);
        if (body && !body->g_Alive() && body->getVisible() && RQ.range < inventory().GetTakeDist() && body->ActorCanCapture())
        {
            character_physics_support()->movement()->PHCaptureObject(body, (u16)RQ.element);
            return;
        }
    }

    if (m_pUsableObject)
    {
        m_pUsableObject->use(this);
        if (g_bDisableAllInput || HUD().GetUI()->MainInputReceiver())
            return;
    }

    const bool has_shadow_inventory = !!inventory().GetItemFromInventory("shadow_inventory");

    // NLC: corpses and boxes open without a backpack, taken items drop nearby (shadow_inventory:take_item). Trade still needs it.
    if (m_pInvBoxWeLookingAt && m_pInvBoxWeLookingAt->object().nonscript_usable() && m_pInvBoxWeLookingAt->IsOpened())
    {
        // если контейнер открыт
        CUIGameSP* pGameSP = smart_cast<CUIGameSP*>(HUD().GetUI()->UIGame());
        if (pGameSP)
            pGameSP->StartCarBody(this, m_pInvBoxWeLookingAt);
        return;
    }

    else if (!m_pUsableObject || m_pUsableObject->nonscript_usable())
    {
        if (m_pPersonWeLookingAt)
        {
            CEntityAlive* pEntityAliveWeLookingAt = smart_cast<CEntityAlive*>(m_pPersonWeLookingAt);
            VERIFY(pEntityAliveWeLookingAt);
            if (pEntityAliveWeLookingAt->g_Alive())
            {
                m_bAllowTrade = has_shadow_inventory;
                TryToTalk();
                return;
            }
            //обыск трупа
            else if (!pInput->iGetAsyncKeyState(DIK_LSHIFT))
            {
                //только если находимся в режиме single
                CUIGameSP* pGameSP = smart_cast<CUIGameSP*>(HUD().GetUI()->UIGame());
                if (pGameSP)
                    pGameSP->StartCarBody(this, m_pPersonWeLookingAt);
                return;
            }
        }

        collide::rq_result& RQ = HUD().GetUseRayQuery(); // NLC: same camera ray as the look target
        CPhysicsShellHolder* object = smart_cast<CPhysicsShellHolder*>(RQ.O);
        if (object && object->getVisible())
        {
            if (pInput->iGetAsyncKeyState(DIK_LSHIFT))
            {
                if (object->ActorCanCapture())
                {
                    // Msg("--[%s] Actor Captured object: [%s]", __FUNCTION__, object->cName().c_str());
                    character_physics_support()->movement()->PHCaptureObject(object, (u16)RQ.element);

                    return;
                }
            }
            else if (smart_cast<CHolderCustom*>(object) && RQ.range < inventory().GetTakeDist())
            {
                NET_Packet P;
                CGameObject::u_EventGen(P, GEG_PLAYER_ATTACH_HOLDER, ID());
                P.w_u32(object->ID());
                CGameObject::u_EventSend(P);

                return;
            }
        }
    }

    PickupModeOn();

    /*if (g_Alive())
        PickupModeUpdate();*/

    PickupModeUpdate_COD();
}

BOOL CActor::HUDview() const { return IsFocused() && (cam_active == eacFirstEye) && ((!m_holder) || (m_holder && m_holder->allowWeapon() && m_holder->HUDView())); }

// void CActor::IR_OnMousePress(int btn)
constexpr u32 SlotsToCheck[] = {
    KNIFE_SLOT, // 0
    FIRST_WEAPON_SLOT, // 1
    SECOND_WEAPON_SLOT, // 2
    GRENADE_SLOT, // 3
    APPARATUS_SLOT, // 4
    BOLT_SLOT, // 5
    PDA_SLOT,
};

// NLC (LOOT_INTERACTION_DESIGN 21): slot-switch hold during an empty-hand pickup
bool CActor::nlc_slot_held() const { return m_nlc_slot_hold_until != 0 && Device.dwTimeGlobal < m_nlc_slot_hold_until; }

bool CActor::nlc_slot_hold_take(int cmd)
{
    if (!nlc_slot_held())
        return false;
    const bool slot_cmd = (cmd >= kWPN_1 && cmd <= kWPN_6) || cmd == kNEXT_SLOT || cmd == kPREV_SLOT || cmd == kWPN_8;
    if (!slot_cmd)
        return false;
    m_nlc_slot_pending = cmd;
    return true;
}

void CActor::nlc_hold_slot_switch(u32 ms) { m_nlc_slot_hold_until = ms ? Device.dwTimeGlobal + ms : 0; }

// once the hold has ended (released or expired): the remembered request runs, outside any script call
void CActor::nlc_slot_hold_update()
{
    if (m_nlc_slot_pending < 0 || nlc_slot_held())
        return;
    const int cmd = m_nlc_slot_pending;
    m_nlc_slot_pending = -1;
    m_nlc_slot_hold_until = 0;
    if (g_Alive() && !HUD().GetUI()->MainInputReceiver())
    {
        IR_OnKeyboardPress(cmd);
        IR_OnKeyboardRelease(cmd);
    }
}

void CActor::OnNextWeaponSlot()
{
    u32 ActiveSlot = inventory().GetActiveSlot();
    if (ActiveSlot == NO_ACTIVE_SLOT)
        ActiveSlot = inventory().GetPrevActiveSlot();

    if (ActiveSlot == NO_ACTIVE_SLOT)
        ActiveSlot = KNIFE_SLOT;

    constexpr u32 NumSlotsToCheck = sizeof(SlotsToCheck) / sizeof(u32);
    u32 CurSlot = 0;

    for (; CurSlot < NumSlotsToCheck; CurSlot++)
        if (SlotsToCheck[CurSlot] == ActiveSlot)
            break;

    if (CurSlot >= NumSlotsToCheck)
        return;

    for (u32 i = CurSlot + 1; i < NumSlotsToCheck; i++)
    {
        if (inventory().ItemFromSlot(SlotsToCheck[i]))
        {
            if (SlotsToCheck[i] == PDA_SLOT)
                IR_OnKeyboardPress(kACTIVE_JOBS);
            else
                IR_OnKeyboardPress(kWPN_1 + i);
            return;
        }
    }
}

void CActor::OnPrevWeaponSlot()
{
    u32 ActiveSlot = inventory().GetActiveSlot();
    if (ActiveSlot == NO_ACTIVE_SLOT)
        ActiveSlot = inventory().GetPrevActiveSlot();

    if (ActiveSlot == NO_ACTIVE_SLOT)
        ActiveSlot = KNIFE_SLOT;

    constexpr u32 NumSlotsToCheck = sizeof(SlotsToCheck) / sizeof(u32);
    u32 CurSlot = 0;

    for (; CurSlot < NumSlotsToCheck; CurSlot++)
        if (SlotsToCheck[CurSlot] == ActiveSlot)
            break;

    if (CurSlot >= NumSlotsToCheck)
        return;

    for (s32 i = s32(CurSlot - 1); i >= 0; i--)
    {
        if (inventory().ItemFromSlot(SlotsToCheck[i]))
        {
            if (SlotsToCheck[i] == PDA_SLOT)
                IR_OnKeyboardPress(kACTIVE_JOBS);
            else
                IR_OnKeyboardPress(kWPN_1 + i);
            return;
        }
    }
}

float CActor::GetLookFactor()
{
    if (m_input_external_handler)
        return m_input_external_handler->mouse_scale_factor();

    float factor = 1.f;

    PIItem pItem = inventory().ActiveItem();

    // NLC: per-weapon look slowdown (control_inertion_factor / scope_inertion_factor) only with
    // g_weapon_look_factor on; off keeps one true mouse sensitivity for every weapon.
    if (pItem && psActorFlags.test(AF_WEAPON_LOOK_FACTOR))
        factor *= pItem->GetControlInertionFactor();

    VERIFY(!fis_zero(factor));

    return factor;
}

void CActor::set_input_external_handler(CActorInputHandler* handler)
{
    // clear state
    if (handler)
        mstate_wishful = 0;

    // release fire button
    if (handler)
        IR_OnKeyboardRelease(kWPN_FIRE);

    // set handler
    m_input_external_handler = handler;
}
