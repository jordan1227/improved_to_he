#include "stdafx.h"

#include "uiiteminfo.h"
#include "uistatic.h"
#include "UIXmlInit.h"

#include "UIListWnd.h"
#include "UIProgressBar.h"
#include "UIScrollView.h"

#include "../string_table.h"
#include "../Inventory_Item.h"
#include "UIInventoryUtilities.h"
#include "../PhysicsShellHolder.h"
#include "UIWpnParams.h"
#include "ui_af_params.h"
#include "UICellItem.h"
#include "UICellItemFactory.h"
#include <format>

CUIItemInfo::CUIItemInfo()
{
    UIItemImageSize.set(0.0f, 0.0f);
    UICondProgresBar = NULL;
    UICondition = NULL;
    UICost = NULL;
    UIWeight = NULL;
    UIItemImage = NULL;
    UIDesc = NULL;
    UIWpnParams = NULL;
    UIArtefactParams = NULL;
    UIName = NULL;
    m_pInvItem = NULL;
    m_b_force_drawing = false;
}

CUIItemInfo::~CUIItemInfo()
{
    xr_delete(UIWpnParams);
    xr_delete(UIArtefactParams);
}

void CUIItemInfo::Init(LPCSTR xml_name)
{
    CUIXml uiXml;
    bool xml_result = uiXml.Init(CONFIG_PATH, UI_PATH, xml_name);
    R_ASSERT2(xml_result, "xml file not found");

    CUIXmlInit xml_init;

    if (uiXml.NavigateToNode("main_frame", 0))
    {
        Frect wnd_rect;
        wnd_rect.x1 = uiXml.ReadAttribFlt("main_frame", 0, "x", 0);
        wnd_rect.y1 = uiXml.ReadAttribFlt("main_frame", 0, "y", 0);

        wnd_rect.x2 = uiXml.ReadAttribFlt("main_frame", 0, "width", 0);
        wnd_rect.y2 = uiXml.ReadAttribFlt("main_frame", 0, "height", 0);

        inherited::Init(wnd_rect.x1, wnd_rect.y1, wnd_rect.x2, wnd_rect.y2);
    }

    if (uiXml.NavigateToNode("static_name", 0))
    {
        UIName = xr_new<CUIStatic>();
        AttachChild(UIName);
        UIName->SetAutoDelete(true);
        xml_init.InitStatic(uiXml, "static_name", 0, UIName);
    }
    if (uiXml.NavigateToNode("static_weight", 0))
    {
        UIWeight = xr_new<CUIStatic>();
        AttachChild(UIWeight);
        UIWeight->SetAutoDelete(true);
        xml_init.InitStatic(uiXml, "static_weight", 0, UIWeight);
    }

    if (uiXml.NavigateToNode("static_cost", 0))
    {
        UICost = xr_new<CUIStatic>();
        AttachChild(UICost);
        UICost->SetAutoDelete(true);
        xml_init.InitStatic(uiXml, "static_cost", 0, UICost);
    }

    if (uiXml.NavigateToNode("static_condition", 0))
    {
        UICondition = xr_new<CUIStatic>();
        AttachChild(UICondition);
        UICondition->SetAutoDelete(true);
        xml_init.InitStatic(uiXml, "static_condition", 0, UICondition);
    }

    if (uiXml.NavigateToNode("condition_progress", 0))
    {
        UICondProgresBar = xr_new<CUIProgressBar>();
        AttachChild(UICondProgresBar);
        UICondProgresBar->SetAutoDelete(true);
        xml_init.InitProgressBar(uiXml, "condition_progress", 0, UICondProgresBar);
    }

    if (uiXml.NavigateToNode("descr_list", 0))
    {
        UIWpnParams = xr_new<CUIWpnParams>();
        UIWpnParams->InitFromXml(uiXml);

        UIArtefactParams = xr_new<CUIArtefactParams>();
        UIArtefactParams->InitFromXml(uiXml);

        UIDesc = xr_new<CUIScrollView>();
        AttachChild(UIDesc);
        UIDesc->SetAutoDelete(true);
        xml_init.InitScrollView(uiXml, "descr_list", 0, UIDesc);

        m_desc_info.bShowDescrText = !!uiXml.ReadAttribInt("descr_list", 0, "only_text_info", 1);
        xml_init.InitFont(uiXml, "descr_list:font", 0, m_desc_info.uDescClr, m_desc_info.pDescFont);
        m_nlc_desc_pos = UIDesc->GetWndPos();
        m_nlc_desc_h = UIDesc->GetHeight();
    }

    // NLC: exo servo / charge bars, only in the xml files that define them
    static constexpr LPCSTR nlc_caps[2] = {"nlc_bar1_static", "nlc_bar2_static"};
    static constexpr LPCSTR nlc_bars[2] = {"nlc_bar1_progress", "nlc_bar2_progress"};
    for (int i = 0; i < 2; ++i)
    {
        if (uiXml.NavigateToNode(nlc_caps[i], 0))
        {
            UINlcCap[i] = xr_new<CUIStatic>();
            AttachChild(UINlcCap[i]);
            UINlcCap[i]->SetAutoDelete(true);
            xml_init.InitStatic(uiXml, nlc_caps[i], 0, UINlcCap[i]);
            UINlcCap[i]->Show(false);
        }
        if (uiXml.NavigateToNode(nlc_bars[i], 0))
        {
            UINlcBar[i] = xr_new<CUIProgressBar>();
            AttachChild(UINlcBar[i]);
            UINlcBar[i]->SetAutoDelete(true);
            xml_init.InitProgressBar(uiXml, nlc_bars[i], 0, UINlcBar[i]);
            UINlcBar[i]->Show(false);
        }
    }
    m_nlc_desc_shift = uiXml.ReadAttribFlt("nlc_bars", 0, "desc_shift", 0.f); // moves the list down
    m_nlc_desc_cut = uiXml.ReadAttribFlt("nlc_bars", 0, "desc_cut", 0.f); // shortens it from the bottom

    if (uiXml.NavigateToNode("image_static", 0))
    {
        UIItemImage = xr_new<CUIStatic>();
        AttachChild(UIItemImage);
        UIItemImage->SetAutoDelete(true);
        xml_init.InitStatic(uiXml, "image_static", 0, UIItemImage);
        UIItemImage->TextureAvailable(true);

        UIItemImage->TextureOff();
        UIItemImage->ClipperOn();
        UIItemImageSize.set(UIItemImage->GetWidth(), UIItemImage->GetHeight());
    }

    xml_init.InitAutoStaticGroup(uiXml, "auto", 0, this);
}

void CUIItemInfo::Init(float x, float y, float width, float height, LPCSTR xml_name)
{
    inherited::Init(x, y, width, height);
    Init(xml_name);
}

void CUIItemInfo::InitItem(CInventoryItem* pInvItem)
{
    m_pInvItem = pInvItem;
    // the previous item's icon cell
    if (UIItemImage)
        UIItemImage->DetachAll();
    if (!m_pInvItem)
        return;

    if (UIName)
    {
        UIName->SetText(pInvItem->Name());
    }
    if (UIWeight)
    {
        string256 str;
        sprintf_s(str, "%3.2f kg", pInvItem->Weight());
        UIWeight->SetText(str);
    }
    if (UICost)
    {
        static const char* StMoneyDescr = CStringTable().translate("ui_st_money_descr").c_str();  
        UICost->SetText(std::format("{} {}", pInvItem->Cost(), StMoneyDescr).c_str());
    }

    if (UICondProgresBar)
    {
        float cond = pInvItem->GetConditionToShow();
        UICondProgresBar->Show(true);
        UICondProgresBar->SetProgressPos(cond * 100.0f + 1.0f - EPS);
    }

    if (UIDesc)
    {
        UIDesc->Clear();
        VERIFY(0 == UIDesc->GetSize());
        TryAddWpnInfo(pInvItem->object());
        TryAddArtefactInfo(pInvItem->object().cNameSect());
        TryAddCustomInfo(pInvItem->object());
        if (m_desc_info.bShowDescrText)
        {
            CUIStatic* pItem = xr_new<CUIStatic>();
            pItem->SetTextColor(m_desc_info.uDescClr);
            pItem->SetFont(m_desc_info.pDescFont);
            pItem->SetWidth(UIDesc->GetDesiredChildWidth());
            pItem->SetTextComplexMode(true);
            LPCSTR descr = *pInvItem->ItemDescription();
            if (pSettings->line_exist("engine_callbacks", "ui_item_text_info_callback"))
            {
                const std::string callback = pSettings->r_string("engine_callbacks", "ui_item_text_info_callback");
                if (luabind::functor<LPCSTR> lua_function; ai().script_engine().functor(callback.c_str(), lua_function))
                    descr = lua_function(pInvItem->m_Description.c_str(), pInvItem->object().lua_game_object());
            }
            pItem->SetText(descr);
            pItem->AdjustHeightToText();
            UIDesc->AddWindow(pItem, true);
        }
        UIDesc->ScrollToBegin();
    }
    UpdateNlcBars(pInvItem); // after the description: its script callback pushes the values
    if (UIItemImage)
    {
        // the item's icon is its cell in icon mode (the 3D model or the 2D icon with a weapon's addons, as in the inventory lists): the
        // static takes the icon's inventory size (from its top left corner, as the 2D icon was drawn), smaller to fit in its XML size
        const Frect rect = pInvItem->m_icon_params.original_rect();
        const float w = rect.width() * UI()->get_current_kx(), h = rect.height();
        const float scale = std::min({1.f, UIItemImageSize.x / std::max(w, 1.f), UIItemImageSize.y / std::max(h, 1.f)});
        UIItemImage->TextureOff();
        UIItemImage->ClipperOn();
        UIItemImage->SetWidth(w * scale);
        UIItemImage->SetHeight(h * scale);

        CUICellItem* cell = create_icon_cell_item(pInvItem);
        cell->SetAutoDelete(true);
        cell->SetWindowName(item_icon_cell_name);
        cell->InitIcon(UIItemImage);
    }
}

void CUIItemInfo::UpdateNlcBars(CInventoryItem* item)
{
    bool any = false;
    for (int i = 0; i < 2; ++i)
    {
        const float v = item->m_nlc_ui_bar[i];
        const bool show = v >= 0.f && UINlcBar[i];
        any = any || show;
        if (UINlcBar[i])
        {
            UINlcBar[i]->Show(show);
            if (show)
                UINlcBar[i]->SetProgressPos(std::clamp(v, 0.f, 1.f) * 100.0f + 1.0f - EPS);
        }
        if (UINlcCap[i])
            UINlcCap[i]->Show(show);
    }
    if (UIDesc && (m_nlc_desc_shift > 0.f || m_nlc_desc_cut > 0.f))
    {
        const float shift = any ? m_nlc_desc_shift : 0.f;
        const float cut = any ? m_nlc_desc_cut : 0.f;
        UIDesc->SetWndPos(Fvector2{m_nlc_desc_pos.x, m_nlc_desc_pos.y + shift});
        UIDesc->SetHeight(m_nlc_desc_h - shift - cut);
    }
}

void CUIItemInfo::TryAddWpnInfo(CPhysicsShellHolder& obj)
{
    if (UIWpnParams->Check(obj))
    {
        UIWpnParams->SetInfo(obj);
        UIDesc->AddWindow(UIWpnParams, false);
    }
}

void CUIItemInfo::TryAddArtefactInfo(const shared_str& af_section)
{
    if (UIArtefactParams->Check(af_section))
    {
        UIArtefactParams->SetInfo(af_section);
        UIDesc->AddWindow(UIArtefactParams, false);
    }
}

#include "script_game_object.h"

void CUIItemInfo::TryAddCustomInfo(CPhysicsShellHolder& obj)
{
    if (pSettings->line_exist("engine_callbacks", "ui_item_info_callback"))
    {
        const char* callback = pSettings->r_string("engine_callbacks", "ui_item_info_callback");
        if (luabind::functor<void> lua_function; ai().script_engine().functor(callback, lua_function))
        {
            lua_function(UIDesc, obj.lua_game_object());
        }
    }
}

void CUIItemInfo::Draw()
{
    if (m_pInvItem || m_b_force_drawing)
        inherited::Draw();
}
