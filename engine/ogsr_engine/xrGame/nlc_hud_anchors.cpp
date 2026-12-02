#include "StdAfx.h"
#include "nlc_hud_anchors.h"
#include "ui_base.h"
#include "ui/UIWindow.h"
#include "../Include/xrRender/Kinematics.h"

// NLC: docs/HAND_STATUS_DESIGN.md 3.4

u32 CNlcHudAnchors::s_epoch = 0;

namespace
{
constexpr LPCSTR LIST_SECT = "nlc_hud_anchors";
constexpr float FRUSTUM_HALF = 100000.f; // UI units: the LIT clip must not cut anything; the depth test does the rest

Fvector read_v3(LPCSTR sect, LPCSTR key, const Fvector& def) { return pSettings->line_exist(sect, key) ? pSettings->r_fvector3(sect, key) : def; }
} // namespace

CNlcHudAnchors::CNlcHudAnchors()
{
    ++s_epoch;

    if (!pSettings->section_exist(LIST_SECT) || !pSettings->line_exist(LIST_SECT, "list"))
    {
        Msg("~ [nlc_hud_anchors] no [%s] list: HUD anchors are off", LIST_SECT);
        return;
    }

    LPCSTR list = pSettings->r_string(LIST_SECT, "list");
    const int n = _GetItemCount(list);
    string256 name;
    for (int i = 0; i < n; ++i)
    {
        _GetItem(list, i, name);
        _Trim(name);
        if (!name[0])
            continue;

        string256 sect;
        xr_sprintf(sect, "nlc_hud_anchor_%s", name);
        if (!pSettings->section_exist(sect))
        {
            Msg("! [nlc_hud_anchors] anchor [%s]: section [%s] missing, skipped", name, sect);
            continue;
        }

        anchor a;
        a.name = name;
        a.bone_name = pSettings->r_string(sect, "bone");
        LPCSTR arm = READ_IF_EXISTS(pSettings, r_string, sect, "arm", "left");
        a.arm = (0 == xr_strcmp(arm, "right")) ? 0 : 1;
        a.base_pos = read_v3(sect, "pos", Fvector{});
        a.base_rot = read_v3(sect, "rot", Fvector{});
        a.pos = a.base_pos;
        a.rot = a.base_rot;
        a.scale = read_v3(sect, "scale", Fvector{0.001f, 0.001f, 0.001f});
        a.size = READ_IF_EXISTS(pSettings, r_fvector2, sect, "size", Fvector2().set(100.f, 100.f));

        a.root = xr_new<CUIWindow>();
        a.root->SetWndPos(Fvector2().set(0.f, 0.f));
        a.root->SetWndSize(a.size);
        a.root->SetWindowName(a.name.c_str());

        rebuild_offset(a);
        m_anchors.push_back(a);
    }

    Msg("* [nlc_hud_anchors] %u anchor(s), epoch %u", u32(m_anchors.size()), s_epoch);
}

CNlcHudAnchors::~CNlcHudAnchors()
{
    for (anchor& a : m_anchors)
        xr_delete(a.root); // CUIWindow deletes its auto-delete children (the statics Lua built)
    m_anchors.clear();
}

void CNlcHudAnchors::rebuild_offset(anchor& a)
{
    Fmatrix R;
    R.setHPB(a.rot.x * PI / 180.f, a.rot.y * PI / 180.f, a.rot.z * PI / 180.f);
    R.translate_over(a.pos);
    Fmatrix S;
    S.scale(a.scale.x, a.scale.y, a.scale.z);
    a.offset.mul_43(R, S);
}

void CNlcHudAnchors::bind(const shared_str& hud_sect, IKinematics* right, IKinematics* left)
{
    IKinematics* models[2] = {right, left};
    for (anchor& a : m_anchors)
    {
        IKinematics* K = models[a.arm];
        a.bone_id = K ? K->LL_BoneID(a.bone_name) : BI_NONE;
        if (a.bone_id == BI_NONE)
            Msg("! [nlc_hud_anchors] anchor [%s]: bone [%s] not found in the %s arm of [%s], anchor off for this visual", a.name.c_str(), a.bone_name.c_str(),
                a.arm ? "left" : "right", hud_sect.c_str());

        if (a.tuned)
            continue;

        string256 key;
        a.pos = a.base_pos;
        a.rot = a.base_rot;
        if (hud_sect.size() && pSettings->section_exist(hud_sect))
        {
            xr_sprintf(key, "anchor_%s_pos", a.name.c_str());
            a.pos = read_v3(hud_sect.c_str(), key, a.base_pos);
            xr_sprintf(key, "anchor_%s_rot", a.name.c_str());
            a.rot = read_v3(hud_sect.c_str(), key, a.base_rot);
        }
        rebuild_offset(a);
    }
}

bool CNlcHudAnchors::visible(const anchor& a) const
{
    // render_hud ran earlier this frame: an arm not drawn now keeps a stale pose
    return a.enabled && a.root && a.bone_id != BI_NONE && a.root->IsShown() && !a.root->GetChildWndList().empty() && m_arm_frame[a.arm] == Device.dwFrame;
}

bool CNlcHudAnchors::render_query() const
{
    for (const anchor& a : m_anchors)
        if (visible(a))
            return true;
    return false;
}

void CNlcHudAnchors::render(const Fmatrix& right_xform, IKinematics* right, const Fmatrix& left_xform, IKinematics* left)
{
    IKinematics* models[2] = {right, left};
    const Fmatrix* xforms[2] = {&right_xform, &left_xform};

    for (anchor& a : m_anchors)
    {
        if (!visible(a) || !models[a.arm])
            continue;

        IKinematics* K = models[a.arm];
        if (a.bone_id >= K->LL_BoneCount())
            continue;

        Fmatrix M;
        M.mul(*xforms[a.arm], K->LL_GetTransform(a.bone_id));
        M.mulB_43(a.offset);
        UIRender->CacheSetXformWorld(M);

        // LIT polygons are clipped against ScreenFrustumLIT (UICustomItem.cpp); it holds whatever the last 3D UI set
        C2DFrustum saved = UI()->ScreenFrustumLIT();
        UI()->ScreenFrustumLIT().CreateFromRect(Frect().set(-FRUSTUM_HALF, -FRUSTUM_HALF, FRUSTUM_HALF, FRUSTUM_HALF));
        a.root->Draw();
        UI()->ScreenFrustumLIT() = saved;

        a.drawn_frame = Device.dwFrame;
    }
}

void CNlcHudAnchors::update()
{
    if (m_update_frame == Device.dwFrame)
        return;
    m_update_frame = Device.dwFrame;

    for (anchor& a : m_anchors)
        if (a.enabled && a.root && !a.root->GetChildWndList().empty())
            a.root->Update();
}

CNlcHudAnchors::anchor* CNlcHudAnchors::find(LPCSTR name)
{
    for (anchor& a : m_anchors)
        if (0 == xr_strcmp(a.name, name))
            return &a;
    return nullptr;
}

const CNlcHudAnchors::anchor* CNlcHudAnchors::find(LPCSTR name) const
{
    for (const anchor& a : m_anchors)
        if (0 == xr_strcmp(a.name, name))
            return &a;
    return nullptr;
}

CUIWindow* CNlcHudAnchors::root(LPCSTR name) const
{
    const anchor* a = name ? find(name) : nullptr;
    return a ? a->root : nullptr;
}

bool CNlcHudAnchors::set_enabled(LPCSTR name, bool on)
{
    anchor* a = name ? find(name) : nullptr;
    if (!a)
        return false;
    a->enabled = on;
    return true;
}

bool CNlcHudAnchors::drawn(LPCSTR name) const
{
    const anchor* a = name ? find(name) : nullptr;
    return a && a->drawn_frame != 0 && a->drawn_frame + 1 >= Device.dwFrame;
}

bool CNlcHudAnchors::set_offset(LPCSTR name, const Fvector& pos, const Fvector& rot_deg)
{
    anchor* a = name ? find(name) : nullptr;
    if (!a)
        return false;
    a->pos = pos;
    a->rot = rot_deg;
    a->tuned = true;
    rebuild_offset(*a);
    Msg("* [nlc_hud_anchors] anchor [%s] offset pos %.4f,%.4f,%.4f rot %.2f,%.2f,%.2f (session only)", a->name.c_str(), pos.x, pos.y, pos.z, rot_deg.x,
        rot_deg.y, rot_deg.z);
    return true;
}

bool CNlcHudAnchors::set_scale(LPCSTR name, const Fvector& scale)
{
    anchor* a = name ? find(name) : nullptr;
    if (!a)
        return false;
    a->scale = scale;
    rebuild_offset(*a);
    Msg("* [nlc_hud_anchors] anchor [%s] scale %.5f,%.5f,%.5f (session only)", a->name.c_str(), scale.x, scale.y, scale.z);
    return true;
}
