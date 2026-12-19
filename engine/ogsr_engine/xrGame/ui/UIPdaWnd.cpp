#include "stdafx.h"
#include "../fl_hook.h"
#include "../Actor_Flags.h"
#include "../PDA.h"
#include "../inventory.h"
#include "UIPdaWnd.h"
#include "../Pda.h"

#include "xrUIXmlParser.h"
#include "UIXmlInit.h"
#include "UIInventoryUtilities.h"

#include "../HUDManager.h"
#include "../level.h"
#include "../game_cl_base.h"

#include "UIStatic.h"
#include "UIFrameWindow.h"
#include "UITabControl.h"
//#include "UIPdaCommunication.h"
#include "UIPdaContactsWnd.h"
#include "UIMapWnd.h"
#include "UIDiaryWnd.h"
#include "UIFrameLineWnd.h"
#include "UIEncyclopediaWnd.h"
#include "UIStalkersRankingWnd.h"
#include "UIActorInfo.h"
#include "UIEventsWnd.h"
#include "../object_broker.h"
#include "UIMessagesWindow.h"
#include "UIMainIngameWnd.h"
#include "UITabButton.h"
#include "../actor.h"
#include "UIPdaSpot.h"
#include "player_hud.h"
#include "../../xr_3da/XR_IOConsole.h"
#include "inventory.h"
#include "../ai_space.h"
#include "../script_engine.h"
#include "../string_table.h"

extern ENGINE_API float g_fontWidthScale;
extern ENGINE_API float g_fontHeightScale;

#define PDA_XML "pda.xml"
u32 g_pda_info_state = 0;

CUIPdaWnd::CUIPdaWnd()
{
    SetFadeDurationDefault();
    UIMapWnd = NULL;
    UIPdaContactsWnd = NULL;
    UIEncyclopediaWnd = NULL;
    UIDiaryWnd = NULL;
    UIActorInfo = NULL;
    UIStalkersRanking = NULL;
    UIEventsWnd = NULL;
    m_updatedSectionImage = NULL;
    m_oldSectionImage = NULL;

    last_cursor_pos.set(UI_BASE_WIDTH / 2.f, UI_BASE_HEIGHT / 2.f);

    Init();
}

CUIPdaWnd::~CUIPdaWnd()
{
    delete_data(UIMapWnd);
    delete_data(UIPdaContactsWnd);
    delete_data(UIEncyclopediaWnd);
    delete_data(UIDiaryWnd);
    delete_data(UIActorInfo);
    delete_data(UIStalkersRanking);
    delete_data(UIEventsWnd);
    delete_data(UINotesWnd); // NLC
    delete_data(m_updatedSectionImage);
    delete_data(m_oldSectionImage);
}

//////////////////////////////////////////////////////////////////////////

void CUIPdaWnd::Init()
{
    CUIXml uiXml;
    bool xml_result = uiXml.Init(CONFIG_PATH, UI_PATH, PDA_XML);
    R_ASSERT3(xml_result, "xml file not found", PDA_XML);

    CUIXmlInit xml_init;

    m_pActiveDialog = NULL;

    xml_init.InitWindow(uiXml, "main", 0, this);

    UIMainPdaFrame = xr_new<CUIStatic>();
    UIMainPdaFrame->SetAutoDelete(true);
    AttachChild(UIMainPdaFrame);
    xml_init.InitStatic(uiXml, "background_static", 0, UIMainPdaFrame);
    def_back = uiXml.ReadAttrib("background_static", 0, "def_back", "");
    model_back = uiXml.ReadAttrib("background_static", 0, "model_back", "");
    back_orig_stretch = uiXml.ReadAttribInt("background_static", 0, "stretch", 0);

    //Элементы автоматического добавления
    xml_init.InitAutoStatic(uiXml, "auto_static", this);

    // Main buttons background
    UIMainButtonsBackground = xr_new<CUIFrameLineWnd>();
    UIMainButtonsBackground->SetAutoDelete(true);
    UIMainPdaFrame->AttachChild(UIMainButtonsBackground);
    xml_init.InitFrameLine(uiXml, "mbbackground_frame_line", 0, UIMainButtonsBackground);

    // Timer background
    UITimerBackground = xr_new<CUIFrameLineWnd>();
    UITimerBackground->SetAutoDelete(true);
    UIMainPdaFrame->AttachChild(UITimerBackground);
    xml_init.InitFrameLine(uiXml, "timer_frame_line", 0, UITimerBackground);

    // Oкно карты
    UIMapWnd = xr_new<CUIMapWnd>();
    UIMapWnd->Init("pda_map.xml", "map_wnd");
    UIMapWnd->SetFadeDurationDefault();

    // Oкно коммуникaции
    UIPdaContactsWnd = xr_new<CUIPdaContactsWnd>();
    UIPdaContactsWnd->Init();
    UIPdaContactsWnd->SetFadeDurationDefault();

    // Oкно новостей
    UIDiaryWnd = xr_new<CUIDiaryWnd>();
    UIDiaryWnd->Init();
    UIDiaryWnd->SetFadeDurationDefault();

    // Окно энциклопедии
    UIEncyclopediaWnd = xr_new<CUIEncyclopediaWnd>();
    UIEncyclopediaWnd->Init();
    UIEncyclopediaWnd->SetFadeDurationDefault();

    // Окно статистики о актере
    UIActorInfo = xr_new<CUIActorInfoWnd>();
    UIActorInfo->Init();
    UIActorInfo->SetFadeDurationDefault();

    // Окно рейтинга сталкеров
    UIStalkersRanking = xr_new<CUIStalkersRankingWnd>();
    UIStalkersRanking->Init();
    UIStalkersRanking->SetFadeDurationDefault();

    UIEventsWnd = xr_new<CUIEventsWnd>();
    UIEventsWnd->Init();

    // NLC: empty host for the script-built Notes tab (ui_pda_notes.script)
    UINotesWnd = xr_new<CUIWindow>();
    xml_init.InitWindow(uiXml, "script_tab_area", 0, UINotesWnd);
    UINotesWnd->SetWindowName("pda_tab_notes");
    UIEventsWnd->SetFadeDurationDefault();

    // Tab control
    UITabControl = xr_new<CUITabControl>();
    UITabControl->SetAutoDelete(true);
    UIMainPdaFrame->AttachChild(UITabControl);
    xml_init.InitTabControl(uiXml, "tab", 0, UITabControl);
    UITabControl->SetMessageTarget(this);

    m_updatedSectionImage = xr_new<CUIStatic>();
    xml_init.InitStatic(uiXml, "updated_section_static", 0, m_updatedSectionImage);

    m_oldSectionImage = xr_new<CUIStatic>();
    xml_init.InitStatic(uiXml, "old_section_static", 0, m_oldSectionImage);

    m_pActiveSection = eptNoActiveTab;

    // NLC: the vanilla Contacts tab is unused; hide it instead of a zero-width button.
    if (TABS_VECTOR* btns = UITabControl->GetButtonsVector(); btns->size() > eptContacts)
    {
        (*btns)[eptContacts]->Show(false);
        (*btns)[eptContacts]->Enable(false);
    }

    // NLC: fitted tab row (docs/PDA_TAB_LAYOUT_DESIGN.md)
    if (TABS_VECTOR* btns = UITabControl->GetButtonsVector(); !btns->empty())
    {
        m_tab_fit.base_font = (*btns->begin())->GetFont();
        m_tab_fit.base_x = (*btns->begin())->GetWndPos().x;
        m_tab_fit.base_y = (*btns->begin())->GetWndPos().y;
    }
    m_tab_fit.right = uiXml.ReadAttribFlt("tab", 0, "fit_right", 0.f);
    m_tab_fit.reserve_text = uiXml.ReadAttrib("tab", 0, "reserve_text", "");
    if (LPCSTR fit_font = uiXml.ReadAttrib("tab", 0, "fit_font", ""); fit_font && fit_font[0])
    {
        m_tab_fit.fit_font = UI()->Font()->InitializeCustomFont(fit_font);
        m_tab_fit.fit_sx = READ_IF_EXISTS(pSettings, r_float, fit_font, "scale_x", 1.f);
        m_tab_fit.fit_sy = READ_IF_EXISTS(pSettings, r_float, fit_font, "scale_y", 1.f);
    }

    // NLC: clock text fit (timer_frame_line fit_font / fit_text)
    m_clock_base_font = UITimerBackground->UITitleText.GetFont();
    m_clock_text_y = UITimerBackground->UITitleText.GetTextY();
    m_clock_text = uiXml.ReadAttrib("timer_frame_line", 0, "fit_text", "");
    if (LPCSTR clock_font = uiXml.ReadAttrib("timer_frame_line", 0, "fit_font", ""); clock_font && clock_font[0])
    {
        m_clock_font = UI()->Font()->InitializeCustomFont(clock_font);
        m_clock_sx = READ_IF_EXISTS(pSettings, r_float, clock_font, "scale_x", 1.f);
        m_clock_sy = READ_IF_EXISTS(pSettings, r_float, clock_font, "scale_y", 1.f);
    }
    m_font_scale_seen.set(g_fontWidthScale, g_fontHeightScale);

    m_tab_status_slot = xr_new<CUIWindow>();
    m_tab_status_slot->SetAutoDelete(true);
    m_tab_status_slot->SetWindowName("pda_tab_status_slot");
    UITabControl->AttachChild(m_tab_status_slot);

    LayoutTabs();
}

// NLC: show the Notes tab button only while the script says it is usable.
void CUIPdaWnd::UpdateScriptTabs()
{
    TABS_VECTOR* btns = UITabControl->GetButtonsVector();
    if (btns->size() <= eptNotes)
        return;

    bool available = false;
    luabind::functor<bool> fn;
    if (ai().script_engine().functor("ui_pda_notes.is_available", fn))
        available = fn();

    CUITabButton* btn = (*btns)[eptNotes];
    if (btn->IsShown() != available)
    {
        btn->Show(available);
        btn->Enable(available);
        LayoutTabs();
    }
    if (!available && m_pActiveSection == eptNotes)
        SetActiveSubdialog(eptMap);
}

void CUIPdaWnd::NotifyNotesTab(bool shown)
{
    luabind::functor<void> fn;
    if (ai().script_engine().functor(shown ? "ui_pda_notes.on_show" : "ui_pda_notes.on_hide", fn))
        fn();
}

// NLC: tells ui_pda_addons which tab is active (EPdaTabs index, -1 when the PDA is closed).
void CUIPdaWnd::NotifyTabChanged(int tab)
{
    luabind::functor<void> fn;
    if (ai().script_engine().functor("ui_pda_addons.on_tab", fn))
        fn(tab);
}

void CUIPdaWnd::SendMessage(CUIWindow* pWnd, s16 msg, void* pData)
{
    if (pWnd == UITabControl)
    {
        if (TAB_CHANGED == msg)
        {
            SetActiveSubdialog((EPdaTabs)UITabControl->GetActiveIndex());
        }
    }
    else
    {
        R_ASSERT(m_pActiveDialog);
        m_pActiveDialog->SendMessage(pWnd, msg, pData);
    }
}

bool CUIPdaWnd::OnMouse(float x, float y, EUIMessages mouse_action)
{
    switch (mouse_action)
    {
    case WINDOW_LBUTTON_DOWN:
    // case WINDOW_RBUTTON_DOWN:
    case WINDOW_LBUTTON_UP:
        // case WINDOW_RBUTTON_UP:
        {
            if (auto pda = Actor()->GetPDA())
            {
                if (pda->IsPending())
                    return true;

                if (mouse_action == WINDOW_LBUTTON_DOWN)
                    bButtonL = true;
                // else if (mouse_action == WINDOW_RBUTTON_DOWN)
                //	bButtonR = true;
                else if (mouse_action == WINDOW_LBUTTON_UP)
                    bButtonL = false;
                // else if (mouse_action == WINDOW_RBUTTON_UP)
                //	bButtonR = false;
            }
            break;
        }
    case WINDOW_RBUTTON_DOWN:
        if (auto pda = Actor()->GetPDA(); pda && pda->Is3DPDA() && psActorFlags.test(AF_3D_PDA))
        {
            pda->m_bZoomed = false;
            HUD().GetUI()->SetMainInputReceiver(nullptr, false);
            return true;
        }
        break;
    }

    CUIDialogWnd::OnMouse(x, y, mouse_action);
    return true; // always true because StopAnyMove() == false
}

void CUIPdaWnd::MouseMovement(float x, float y)
{
    CPda* pda = Actor()->GetPDA();
    if (!pda)
        return;

    if (pda->ThumbAnimsAllowed())
    {
        if (!pda->IsZoomed() || pda->IsPending())
            return;

        static u32 DeltaUpdTG{}, SavedClickTime{};

        if (Device.dwTimeGlobal < DeltaUpdTG)
            return;

        const xr_string last_thumb_anim_name = pda->thumb_anim_name;

        constexpr float PDA_CURSOR_MOVE_TREASURE = 2.f;
        if (std::abs(x) < PDA_CURSOR_MOVE_TREASURE && std::abs(y) < PDA_CURSOR_MOVE_TREASURE)
        {
            pda->thumb_anim_name = (pda->thumb_anim_name.empty() && SavedClickTime != m_dwLastClickTime) ? "_click" : "";
        }
        else
        {
            const float gyp = std::sqrt(x * x + y * y);
            float angle = std::asin(std::clamp(y / gyp, -1.0f, 1.0f));
            if (negative(x))
                angle = M_PI - angle;
            if (negative(angle))
                angle = angle + 2.0f * M_PI;

            if (angle >= 0.393f && angle < 1.18f)
                pda->thumb_anim_name = "_down_right";
            else if (angle >= 1.18f && angle < 1.96f)
                pda->thumb_anim_name = "_down";
            else if (angle >= 1.96f && angle < 2.74f)
                pda->thumb_anim_name = "_down_left";
            else if (angle >= 2.74f && angle < 3.53f)
                pda->thumb_anim_name = "_left";
            else if (angle >= 3.53f && angle < 4.32f)
                pda->thumb_anim_name = "_up_left";
            else if (angle >= 4.32f && angle < 5.10f)
                pda->thumb_anim_name = "_up";
            else if (angle >= 5.10f && angle < 5.89f)
                pda->thumb_anim_name = "_up_right";
            else
                pda->thumb_anim_name = "_right";
        }

        if (last_thumb_anim_name == pda->thumb_anim_name)
            return;

        DeltaUpdTG = Device.dwTimeGlobal + 117;
        SavedClickTime = m_dwLastClickTime;

        pda->PlayAnimIdle();
        return;
    }

    x *= .1f;
    y *= .1f;
    clamp(x, -.15f, .15f);
    clamp(y, -.15f, .15f);

    if (_abs(x) < .05f)
        x = 0.f;

    if (_abs(y) < .05f)
        y = 0.f;

    bool buttonpressed = (bButtonL || bButtonR);

    target_buttonpress = (buttonpressed ? -.0015f : 0.f);
    target_joystickrot.set(x * -.75f, 0.f, y * .75f);

    x += y * pda->m_thumb_rot[0];
    y += x * pda->m_thumb_rot[1];

    g_player_hud->target_thumb0rot.set(y * .15f, y * -.05f, (x * -.15f) + (buttonpressed ? .002f : 0.f));
    g_player_hud->target_thumb01rot.set(0.f, 0.f, (x * -.25f) + (buttonpressed ? .01f : 0.f));
    g_player_hud->target_thumb02rot.set(0.f, 0.f, (x * .75f) + (buttonpressed ? .025f : 0.f));
}

bool CUIPdaWnd::Is3DPDAActive()
{
    CActor* actor = Actor();
    if (!actor)
        return false;
    auto pda = actor->GetPDA();
    return pda && pda->Is3DPDA() && psActorFlags.test(AF_3D_PDA);
}

void CUIPdaWnd::Show()
{
    if (Core.Features.test(xrCore::Feature::more_hide_weapon) && !psActorFlags.test(AF_3D_PDA))
        Actor()->SetWeaponHideState(INV_STATE_BLOCK_ALL, true);

    auto pda = smart_cast<CPda*>(Actor()->inventory().ItemFromSlot(PDA_SLOT));
    if (pda && pda->Is3DPDA() && psActorFlags.test(AF_3D_PDA) && model_back.size())
    {
        UIMainPdaFrame->SetStretchTexture(false);
        UIMainPdaFrame->InitTexture(model_back.c_str());
    }
    else if (def_back.size())
    {
        UIMainPdaFrame->SetStretchTexture(back_orig_stretch == 1);
        UIMainPdaFrame->InitTexture(def_back.c_str());
    }

    InventoryUtilities::SendInfoToActor("ui_pda");

    UpdateScriptTabs(); // NLC
    LayoutTabs(); // NLC: font scale or resolution may have changed since the last open

    // NLC: news and task texts are wrapped once when added; rebuild them after a font size change
    if (!fsimilar(m_font_scale_seen.x, g_fontWidthScale) || !fsimilar(m_font_scale_seen.y, g_fontHeightScale))
    {
        m_font_scale_seen.set(g_fontWidthScale, g_fontHeightScale);
        if (UIDiaryWnd)
            UIDiaryWnd->ReflowNews();
        if (UIEventsWnd)
            UIEventsWnd->Reload();
        Msg("[PDA tabs] font scale changed (%.2f x %.2f): news and task lists rebuilt", g_fontWidthScale, g_fontHeightScale);
    }

    inherited::Show();

    NotifyTabChanged(m_pActiveSection == eptNoActiveTab ? -1 : int(m_pActiveSection)); // NLC
    if (Is3DPDAActive())
        FinishFade();

    if (Core.Features.test(xrCore::Feature::pda_map_center_on_actor))
    {
        if (m_pActiveSection == eptMap)
            UIMapWnd->CenterOnActor();
        else if (m_pActiveSection == eptQuests)
            UIEventsWnd->CenterMapOnActor();
    }
}

void CUIPdaWnd::Hide()
{
    if (m_pActiveSection == eptNotes)
        NotifyNotesTab(false); // NLC: lets the script save the open note

    inherited::Hide();
    if (Is3DPDAActive())
        FinishFade();

    NotifyTabChanged(-1); // NLC

    InventoryUtilities::SendInfoToActor("ui_pda_hide");
    HUD().GetUI()->UIMainIngameWnd->SetFlashIconState_(CUIMainIngameWnd::efiPdaTask, false);

    if (Core.Features.test(xrCore::Feature::more_hide_weapon) && !psActorFlags.test(AF_3D_PDA))
        Actor()->SetWeaponHideState(INV_STATE_BLOCK_ALL, false);
}

void CUIPdaWnd::UpdateDateTime()
{
    static shared_str prevStrTime = " ";
    xr_string strTime = *InventoryUtilities::GetGameTimeAsString(InventoryUtilities::etpTimeToMinutes);
    strTime += " ";
    strTime += *InventoryUtilities::GetGameDateAsString(InventoryUtilities::edpDateToDay);

    if (xr_strcmp(strTime.c_str(), prevStrTime))
    {
        UITimerBackground->UITitleText.SetText(strTime.c_str());
        prevStrTime = strTime.c_str();
    }
}

void CUIPdaWnd::Update()
{
    inherited::Update();

    // NLC: a device reset re-reads font scales from fonts.ltx, a resolution change alters text widths: redo the fit
    {
        const bool tabs_lost = m_tab_fit.pass == 2 && m_tab_fit.fit_font &&
            !fsimilar(m_tab_fit.fit_font->GetWidthScale(), g_fontWidthScale * m_tab_fit.fit_sx * m_tab_fit.k);
        const bool clock_lost = m_clock_k < 1.f && m_clock_font && !fsimilar(m_clock_font->GetWidthScale(), g_fontWidthScale * m_clock_sx * m_clock_k);
        if (tabs_lost || clock_lost || m_layout_dev_w != Device.dwWidth || m_layout_dev_h != Device.dwHeight)
            LayoutTabs();
    }
    UpdateDateTime();
}

void CUIPdaWnd::SetActiveSubdialog(EPdaTabs section)
{
    if (m_pActiveSection == section)
        return;

    if (m_pActiveDialog)
    {
        if (m_pActiveSection == eptNotes)
            NotifyNotesTab(false); // NLC
        UIMainPdaFrame->DetachChild(m_pActiveDialog);
        m_pActiveDialog->Show(false);
    }

    switch (section)
    {
    case eptNotes: // NLC
        m_pActiveDialog = UINotesWnd;
        break;
    case eptDiary:
        m_pActiveDialog = smart_cast<CUIWindow*>(UIDiaryWnd);
        InventoryUtilities::SendInfoToActor("ui_pda_events");
        g_pda_info_state &= ~pda_section::diary;
        break;
    case eptContacts:
        m_pActiveDialog = smart_cast<CUIWindow*>(UIPdaContactsWnd);
        InventoryUtilities::SendInfoToActor("ui_pda_contacts");
        g_pda_info_state &= ~pda_section::contacts;
        break;
    case eptMap:
        m_pActiveDialog = smart_cast<CUIWindow*>(UIMapWnd);
        g_pda_info_state &= ~pda_section::map;
        break;
    case eptEncyclopedia:
        m_pActiveDialog = smart_cast<CUIWindow*>(UIEncyclopediaWnd);
        InventoryUtilities::SendInfoToActor("ui_pda_encyclopedia");
        g_pda_info_state &= ~pda_section::encyclopedia;
        break;
    case eptActorStatistic:
        m_pActiveDialog = smart_cast<CUIWindow*>(UIActorInfo);
        InventoryUtilities::SendInfoToActor("ui_pda_actor_info");
        g_pda_info_state &= ~pda_section::statistics;
        break;
    case eptRanking:
        m_pActiveDialog = smart_cast<CUIWindow*>(UIStalkersRanking);
        g_pda_info_state &= ~pda_section::ranking;
        InventoryUtilities::SendInfoToActor("ui_pda_ranking");
        break;
    case eptQuests:
        m_pActiveDialog = smart_cast<CUIWindow*>(UIEventsWnd);
        g_pda_info_state &= ~pda_section::quests;
        break;
    default: Msg("not registered button identifier [%d]", UITabControl->GetActiveIndex());
    }
    UIMainPdaFrame->AttachChild(m_pActiveDialog);
    m_pActiveDialog->Show(true);

    if (UITabControl->GetActiveIndex() != section)
        UITabControl->SetNewActiveTab(section);

    m_pActiveSection = section;

    if (section == eptNotes)
        NotifyNotesTab(true); // NLC

    NotifyTabChanged(int(section)); // NLC
}

void CUIPdaWnd::Draw()
{
    static u32 last_frame{};
    if (fl_hook::pda3d_draw_hack(this, last_frame))
        return;
    if (last_frame == Device.dwFrame)
        return;
    last_frame = Device.dwFrame;

    inherited::Draw();
    DrawUpdatedSections();
}

bool CUIPdaWnd::StopAnyMove() { return fl_hook::pda3d_freeze; }

void CUIPdaWnd::PdaContentsChanged(pda_section::part type, bool flash, bool force_update)
{
    if (type == pda_section::encyclopedia)
    {
        if (force_update)
            UIEncyclopediaWnd->ResetArticles();
        else
            UIEncyclopediaWnd->ReloadArticles();
    }
    else if (type == pda_section::news)
    {
        UIDiaryWnd->AddNews();
        UIDiaryWnd->MarkNewsAsRead(UIDiaryWnd->IsShown());
    }
    else if (type == pda_section::quests)
    {
        UIEventsWnd->Reload();
    }
    else if (type == pda_section::contacts)
    {
        UIPdaContactsWnd->Reload();
        flash = false;
    }

    else if (type == pda_section::journal || type == pda_section::info)
    {
        if (force_update)
            UIDiaryWnd->ResetJournal();
        else
            UIDiaryWnd->ReloadJournal();
    }

    if (flash)
    {
        g_pda_info_state |= type;
        HUD().GetUI()->UIMainIngameWnd->SetFlashIconState_(CUIMainIngameWnd::efiPdaTask, true);
    }
}
void draw_sign(CUIStatic* s, Fvector2& pos)
{
    s->SetWndPos(pos);
    s->Draw();
}

void CUIPdaWnd::DrawUpdatedSections()
{
    m_updatedSectionImage->Update();
    m_oldSectionImage->Update();

    Fvector2 tab_pos;
    UITabControl->GetAbsolutePos(tab_pos);

    Fvector2 pos;

    pos = m_sign_places_main[eptQuests];
    pos.add(tab_pos);
    if (g_pda_info_state & pda_section::quests)
        draw_sign(m_updatedSectionImage, pos);
    else
        draw_sign(m_oldSectionImage, pos);

    pos = m_sign_places_main[eptMap];
    pos.add(tab_pos);
    if (g_pda_info_state & pda_section::map)
        draw_sign(m_updatedSectionImage, pos);
    else
        draw_sign(m_oldSectionImage, pos);

    pos = m_sign_places_main[eptDiary];
    pos.add(tab_pos);
    if (g_pda_info_state & pda_section::diary)
        draw_sign(m_updatedSectionImage, pos);
    else
        draw_sign(m_oldSectionImage, pos);

    // NLC: Contacts is hidden; Notes draws the plain sign while its button is shown.
    if (TABS_VECTOR* btns = UITabControl->GetButtonsVector(); btns->size() > eptNotes && (*btns)[eptNotes]->IsShown())
    {
        pos = m_sign_places_main[eptNotes];
        pos.add(tab_pos);
        draw_sign(m_oldSectionImage, pos);
    }

    pos = m_sign_places_main[eptRanking];
    pos.add(tab_pos);
    if (g_pda_info_state & pda_section::ranking)
        draw_sign(m_updatedSectionImage, pos);
    else
        draw_sign(m_oldSectionImage, pos);

    pos = m_sign_places_main[eptActorStatistic];
    pos.add(tab_pos);
    if (g_pda_info_state & pda_section::statistics)
        draw_sign(m_updatedSectionImage, pos);
    else
        draw_sign(m_oldSectionImage, pos);

    pos = m_sign_places_main[eptEncyclopedia];
    pos.add(tab_pos);
    if (g_pda_info_state & pda_section::encyclopedia)
        draw_sign(m_updatedSectionImage, pos);
    else
        draw_sign(m_oldSectionImage, pos);
}

void CUIPdaWnd::Reset()
{
    inherited::Reset();
    if (UITabControl)
        LayoutTabs(); // NLC: level UI reset; Show() relayouts as well
    if (UIMapWnd)
        UIMapWnd->Reset();
    if (UIPdaContactsWnd)
        UIPdaContactsWnd->Reset();
    if (UIEncyclopediaWnd)
        UIEncyclopediaWnd->Reset();
    if (UIDiaryWnd)
        UIDiaryWnd->Reset();
    if (UIActorInfo)
        UIActorInfo->Reset();
    if (UIStalkersRanking)
        UIStalkersRanking->Reset();
    if (UIEventsWnd)
        UIEventsWnd->Reset();
}

// NLC: one packing pass. font == nullptr keeps the buttons' current fonts (diary path); text_dy moves the
// labels (not the update signs) down to keep a smaller font centred on the strip.
static float PackTabRow(CUITabControl* pTab, xr_vector<Fvector2>& vec_sign_places, Fvector2 start, CGameFont* font, LPCSTR sep_text, float text_dy)
{
    TABS_VECTOR* btn_vec = pTab->GetButtonsVector();
    vec_sign_places.clear();
    vec_sign_places.resize(btn_vec->size());

    // NLC: drop separators from a previous layout, so it can be redone when a tab appears.
    {
        xr_vector<CUIWindow*> old_seps;
        for (CUIWindow* w : pTab->GetChildWndList())
            if (w->WindowName() == "pda_tab_separator")
                old_seps.push_back(w);
        for (CUIWindow* w : old_seps)
            pTab->DetachChild(w);
    }
    bool first_shown = true;

    Fvector2 pos = start;
    Fvector2 sign_sz;
    sign_sz.set(9.0f + 3.0f, 11.0f);
    float row_end = pos.x;

    for (u32 idx = 0; idx < btn_vec->size(); ++idx)
    {
        CUITabButton* btn = (*btn_vec)[idx];
        if (font)
            btn->SetFont(font);
        if (!btn->IsShown()) // NLC: hidden tabs take no space
        {
            vec_sign_places[idx].set(pos);
            continue;
        }
        if (!first_shown)
        {
            CUIStatic* st = xr_new<CUIStatic>();
            st->SetAutoDelete(true);
            st->SetWindowName("pda_tab_separator");
            pTab->AttachChild(st);
            st->SetFont(btn->GetFont());
            st->SetTextColor(color_rgba(90, 90, 90, 255));
            st->SetText(sep_text);
            st->SetWndSize(btn->GetWndSize());
            st->AdjustWidthToText();
            st->SetWndPos(Fvector2{pos.x, pos.y + text_dy});
            pos.x += st->GetWndSize().x;
        }

        vec_sign_places[idx].set(pos);
        vec_sign_places[idx].y += iFloor((btn->GetWndSize().y - sign_sz.y) / 2.0f);
        vec_sign_places[idx].y = (float)iFloor(vec_sign_places[idx].y);
        pos.x += sign_sz.x;

        btn->SetWndPos(Fvector2{pos.x, pos.y + text_dy});
        btn->AdjustWidthToText();
        pos.x += btn->GetWndSize().x;
        row_end = pos.x;
        pos.x += 3.0f;
        first_shown = false;
    }
    return row_end;
}

static float TextWidthLayout(CGameFont* font, LPCSTR text)
{
    float w = font->SizeOf_(text);
    UI()->ClientToScreenScaledWidth(w);
    return (float)iCeil(w);
}

void RearrangeTabButtons(CUITabControl* pTab, xr_vector<Fvector2>& vec_sign_places, TabFit* fit)
{
    TABS_VECTOR* btn_vec = pTab->GetButtonsVector();
    if (btn_vec->empty())
        return;

    // The diary packs once from the XML position; the PDA relayouts on every open, so it starts from the cached one.
    const Fvector2 start = fit ? Fvector2{fit->base_x, fit->base_y} : (*btn_vec->begin())->GetWndPos();

    if (!fit || fit->right <= 0.f || !fit->base_font)
    {
        // unchanged packing (diary filter tabs, or a pda.xml without fit_right)
        const float end = PackTabRow(pTab, vec_sign_places, start, nullptr, "//", 0.f);
        if (fit)
        {
            fit->row_end = end;
            fit->reserve_w = 0.f;
            fit->pass = 0;
        }
        return;
    }

    const shared_str reserve_s = fit->reserve_text.size() ? CStringTable().translate(fit->reserve_text) : shared_str{};
    LPCSTR reserve = reserve_s.size() ? *reserve_s : "";
    auto text_dy = [&](CGameFont* font) {
        if (font == fit->base_font)
            return 0.f;
        float dy = (fit->base_font->CurrentHeight_() - font->CurrentHeight_()) * 0.5f;
        UI()->ClientToScreenScaledHeight(dy);
        return (float)iFloor(dy);
    };

    // pass 0: XML look; 1: single-slash separators; 2: fit_font scaled down until the row and the reserve fit
    float end = 0.f;
    int chosen = -1;
    for (int p = 0; p < 2 && chosen < 0; ++p)
    {
        end = PackTabRow(pTab, vec_sign_places, start, fit->base_font, p == 0 ? "//" : "/", 0.f);
        fit->reserve_w = reserve[0] ? TextWidthLayout(fit->base_font, reserve) : 0.f;
        if (end + fit->gap + fit->reserve_w <= fit->right)
        {
            chosen = p;
            fit->used_font = fit->base_font;
            fit->k = 1.f;
        }
    }

    if (chosen < 0 && fit->fit_font)
    {
        u32 shown = 0;
        for (CUITabButton* b : *btn_vec)
            if (b->IsShown())
                ++shown;
        const float fixed = 12.f * shown + 3.f * (shown ? shown - 1 : 0); // sign slots and gaps do not scale

        float k = 1.f, applied_k = 1.f;
        for (int it = 0; it < 8; ++it)
        {
            applied_k = k;
            fit->fit_font->SetWidthScale(fit->fit_sx * k);
            fit->fit_font->SetHeightScale(fit->fit_sy * k);
            end = PackTabRow(pTab, vec_sign_places, start, fit->fit_font, "/", text_dy(fit->fit_font));
            fit->reserve_w = reserve[0] ? TextWidthLayout(fit->fit_font, reserve) : 0.f;
            const float need = end + fit->gap + fit->reserve_w;
            if (need <= fit->right || k <= fit->k_min)
                break;
            const float scalable = _max(end - start.x - fixed + fit->reserve_w, 1.f);
            k = _max(fit->k_min, k * (1.f - (need - fit->right) / scalable) - 0.01f);
        }
        chosen = 2;
        fit->used_font = fit->fit_font;
        fit->k = applied_k;
    }
    else if (chosen < 0)
    {
        chosen = 1; // no fit_font: keep the narrower separators
        fit->used_font = fit->base_font;
        fit->k = 1.f;
    }

    if (chosen != fit->pass || (chosen == 2 && !fsimilar(fit->k, fit->last_logged_k, 0.01f)))
    {
        Msg("[PDA tabs] layout pass %d (font k=%.2f): row_end=%.1f reserve=%.1f right=%.1f", chosen, fit->k, end, fit->reserve_w, fit->right);
        fit->last_logged_k = fit->k;
    }
    fit->row_end = end;
    fit->pass = chosen;
}

// NLC: fitted tab row plus the status slot after it (docs/PDA_TAB_LAYOUT_DESIGN.md).
void CUIPdaWnd::LayoutTabs()
{
    m_layout_dev_w = Device.dwWidth;
    m_layout_dev_h = Device.dwHeight;

    RearrangeTabButtons(UITabControl, m_sign_places_main, &m_tab_fit);

    if (m_tab_status_slot)
    {
        const float x = m_tab_fit.row_end + m_tab_fit.gap;
        const float w = _max(m_tab_fit.reserve_w, m_tab_fit.right - x);
        m_tab_status_slot->SetWndPos(Fvector2{x, 0.f});
        m_tab_status_slot->SetWndSize(Fvector2{w, UITabControl->GetHeight()});
        if (m_tab_fit.used_font)
            m_tab_status_slot->SetFont(m_tab_fit.used_font); // the battery label uses the row's font
    }

    // NLC: clock text: keep the XML font while the widest expected text fits, else a scaled copy
    if (m_clock_font && m_clock_base_font && m_clock_text.size())
    {
        CUIStatic& title = UITimerBackground->UITitleText;
        const float avail = title.GetWidth();
        const float w = TextWidthLayout(m_clock_base_font, *m_clock_text);
        if (w <= avail)
        {
            m_clock_k = 1.f;
            title.SetFont(m_clock_base_font);
            title.SetTextY(m_clock_text_y);
        }
        else
        {
            const float k = _max(0.5f, avail / w * 0.98f);
            m_clock_k = k;
            m_clock_font->SetWidthScale(m_clock_sx * k);
            m_clock_font->SetHeightScale(m_clock_sy * k);
            float dy = (m_clock_base_font->CurrentHeight_() - m_clock_font->CurrentHeight_()) * 0.5f;
            UI()->ClientToScreenScaledHeight(dy);
            title.SetFont(m_clock_font);
            title.SetTextY(m_clock_text_y + (float)iFloor(dy));
        }
    }
}

bool CUIPdaWnd::OnKeyboard(int dik, EUIMessages keyboard_action)
{
    if (WINDOW_KEY_PRESSED == keyboard_action && IsShown())
    {
        if (psActorFlags.test(AF_3D_PDA))
        {
            CPda* pda = Actor()->GetPDA();
            if (pda && pda->Is3DPDA())
            {
                EGameActions action = get_binded_action(dik);

                if (action == kQUIT) // "Hack" to make Esc key open main menu instead of simply hiding the PDA UI
                {
                    if (pda->GetState() == CPda::eHiding || pda->GetState() == CPda::eHidden)
                    {
                        Console->Execute("main_menu");
                        return false;
                    }
                    else if (pda->m_bZoomed)
                    {
                        pda->m_bZoomed = false;
                        HUD().GetUI()->SetMainInputReceiver(nullptr, false);
                        return true;
                    }
                    else
                    {
                        Actor()->inventory().Activate(NO_ACTIVE_SLOT);
                        return true;
                    }
                }
            }
        }
    }
    return inherited::OnKeyboard(dik, keyboard_action);
}
