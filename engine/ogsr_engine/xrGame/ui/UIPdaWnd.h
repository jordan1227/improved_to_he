#pragma once

#include "UIDialogWnd.h"
#include "UIPdaAux.h"
#include "../encyclopedia_article_defs.h"

class CInventoryOwner;
class CUIFrameLineWnd;
class CUIButton;
class CUITabControl;
class CUIStatic;
class CUIMapWnd;
class CUIEncyclopediaWnd;
class CUIDiaryWnd;
class CUIActorInfoWnd;
class CUIStalkersRankingWnd;
class CUIEventsWnd;
class CUIPdaContactsWnd;

class CGameFont;

// NLC: fitting of the PDA tab row (docs/PDA_TAB_LAYOUT_DESIGN.md). Without it RearrangeTabButtons packs as before.
struct TabFit
{
    float right{}; // tab-local right limit of the row plus the reserve; 0 = no fitting
    float gap{6.f}; // between the row end and the reserved slot
    shared_str reserve_text; // string id kept free after the row, measured with base_font
    CGameFont* base_font{};
    CGameFont* fit_font{}; // own font instance whose scale is set to whatever fits (last pass), may be null
    float fit_sx{}, fit_sy{}; // its section scale_x / scale_y
    float k_min{0.5f}; // smallest allowed fit_font scale factor
    float base_x{}; // first button position of the XML layout; packing moves the buttons,
    float base_y{}; // so every relayout must start from these
    float reserve_w{}; // out: reserved width (layout units)
    float row_end{}; // out: tab-local x where the row text ends
    int pass{-1}; // out: chosen layout pass
    float k{1.f}; // out: fit_font scale factor of pass 2
    float last_logged_k{-1.f};
    CGameFont* used_font{}; // out: font of the chosen pass (also for the status slot)
};

void RearrangeTabButtons(CUITabControl* pTab, xr_vector<Fvector2>& vec_sign_places, TabFit* fit = nullptr);

class CUIPdaWnd : public CUIDialogWnd
{
private:
    typedef CUIDialogWnd inherited;

protected:
    //элементы декоративного интерфейса
    CUIFrameLineWnd* UIMainButtonsBackground;
    CUIFrameLineWnd* UITimerBackground;

    // кнопки PDA
    CUITabControl* UITabControl;

    // Установить игровое время
    void UpdateDateTime();
    void DrawUpdatedSections();

protected:
    // Бэкграунд
    CUIStatic* UIMainPdaFrame;
    shared_str def_back;
    shared_str model_back;
    int back_orig_stretch{};
    CUIStatic* m_updatedSectionImage;
    CUIStatic* m_oldSectionImage;

    // Текущий активный диалог
    CUIWindow* m_pActiveDialog;
    xr_vector<Fvector2> m_sign_places_main;
    TabFit m_tab_fit; // NLC
    CUIWindow* m_tab_status_slot{}; // NLC: "pda_tab_status_slot", read by ui_pda_addons.script for the battery label
    void LayoutTabs(); // NLC
    // NLC: clock text fitted into its title box with its own scaled font instance
    CGameFont* m_clock_base_font{};
    CGameFont* m_clock_font{};
    float m_clock_sx{}, m_clock_sy{}, m_clock_text_y{};
    float m_clock_k{1.f}; // applied clock font factor (1 = XML font)
    u32 m_layout_dev_w{}, m_layout_dev_h{}; // screen size of the last LayoutTabs
    shared_str m_clock_text; // widest expected clock text
    Fvector2 m_font_scale_seen{}; // g_fontWidthScale / g_fontHeightScale at the last open

public:
    EPdaTabs m_pActiveSection;
    // Поддиалоги PDA
    CUIMapWnd* UIMapWnd;
    CUIPdaContactsWnd* UIPdaContactsWnd;
    CUIEncyclopediaWnd* UIEncyclopediaWnd;
    CUIDiaryWnd* UIDiaryWnd;
    CUIActorInfoWnd* UIActorInfo;
    CUIStalkersRankingWnd* UIStalkersRanking;
    CUIEventsWnd* UIEventsWnd;
    CUIWindow* UINotesWnd{}; // NLC: host of the script-built Notes tab
    virtual void Reset();

public:
    CUIPdaWnd();
    virtual ~CUIPdaWnd();

    virtual void Init();

    virtual void SendMessage(CUIWindow* pWnd, s16 msg, void* pData = NULL);

    virtual void Draw();
    virtual void Update();
    virtual void Show();
    virtual void Hide();
    virtual bool OnMouse(float x, float y, EUIMessages mouse_action) override;
    void MouseMovement(float x, float y);
    virtual bool OnKeyboard(int dik, EUIMessages keyboard_action) override;

    void SetActiveSubdialog(EPdaTabs section);
    void UpdateScriptTabs(); // NLC
    void NotifyNotesTab(bool shown); // NLC
    void NotifyTabChanged(int tab); // NLC
    virtual bool StopAnyMove();

    void PdaContentsChanged(pda_section::part type, bool = true, bool = false);

    Fvector2 last_cursor_pos{};
    bool bButtonL{}, bButtonR{};
    Fvector target_joystickrot{}, joystickrot{};
    float target_buttonpress{}, buttonpress{};

    void ResetJoystick(bool bForce)
    {
        if (bForce)
        {
            joystickrot.set(0.f, 0.f, 0.f);
            buttonpress = 0.f;
        }

        target_joystickrot.set(0.f, 0.f, 0.f);
        target_buttonpress = 0.f;
    }

    bool Is3DPDAActive();
};
