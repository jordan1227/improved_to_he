#include "StdAfx.h"
#include "UIIconParams.h"
#include "UIInventoryUtilities.h"
#include "UIInventoryLayout.h"

void CIconParams::Load(const shared_str& item_section)
{
    // можно все описания иконок потом сгрудить в отдельный файл
    item = item_section;
    // NLC (docs/ART_TIER_ICONS_DESIGN.md): with g_art_tier_icons on, icon_section_alt names the icon section (a dynamic artifact's tier
    // icon); the state it was read with is kept, so Refresh reloads an item's params once the switch changed
    has_alt = pSettings->line_exist(item_section, "icon_section_alt");
    alt_on = !!psInvLayoutFlags.test(ILF_ART_TIER_ICONS);
    if (has_alt && alt_on)
        section = pSettings->r_string(item_section, "icon_section_alt");
    else
        section = READ_IF_EXISTS(pSettings, r_string, item_section, "icon_section", item_section);
    icon_group = READ_IF_EXISTS(pSettings, r_u32, section, "icon_group", 0);
    name = READ_IF_EXISTS(pSettings, r_string, section, "icon_name", nullptr);
    grid_width = pSettings->r_float(section, "inv_grid_width");
    grid_height = pSettings->r_float(section, "inv_grid_height");
    // the place in the atlas is optional: an item with a 3D model (ui3d_cell_icons) needs no 2D icon
    has_position = pSettings->line_exist(section, "inv_grid_x") && pSettings->line_exist(section, "inv_grid_y");
    grid_x = has_position ? pSettings->r_float(section, "inv_grid_x") : 0.f;
    grid_y = has_position ? pSettings->r_float(section, "inv_grid_y") : 0.f;
    show_condition = READ_IF_EXISTS(pSettings, r_bool, section, "inv_show_condition", false);
    loaded = true;
}

void CIconParams::Refresh()
{
    if (loaded && has_alt && alt_on != !!psInvLayoutFlags.test(ILF_ART_TIER_ICONS))
        Load(item);
}

ui_shader& CIconParams::get_shader() const { return InventoryUtilities::GetEquipmentIconsShader(icon_group); }

Frect& CIconParams::original_rect() const
{
    static Frect rect;
    rect.x1 = INV_GRID_WIDTH * grid_x;
    rect.y1 = INV_GRID_HEIGHT * grid_y;
    rect.x2 = rect.x1 + INV_GRID_WIDTH * grid_width;
    rect.y2 = rect.y1 + INV_GRID_HEIGHT * grid_height;
    return rect;
}

void CIconParams::set_shader(CUIStatic* img) const
{
    if (name.size() > 0)
    {
        img->InitTexture(name.c_str());
    }
    else if (has_position)
    {
        img->SetShader(get_shader());
        img->GetUIStaticItem().SetOriginalRect(original_rect());
    }
    else
    {
        // no 2D icon (a 3D model only): nothing to draw
        img->TextureOff();
        return;
    }
    img->TextureOn();
    img->SetStretchTexture(true);
}

void CIconParams::set_shader(CUIStaticItem* img) const
{
    img->SetShader(get_shader());
    img->SetOriginalRect(original_rect());
}
