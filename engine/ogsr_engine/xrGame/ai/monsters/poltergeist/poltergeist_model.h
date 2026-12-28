#pragma once
// NLC: 50 stones in one skinned model, a bone for each ( docs/anomaly_visuals_assets/polter/tools/make_shell_ogf.py, make_clod_ogf.py ). The shell, the rubble
// and the mines of an electric poltergeist have one of their own each
#include "../../../../Include/xrRender/Kinematics.h"
#include "../../../../xr_3da/bone.h"
#include "../../../../xr_3da/nlc_fx.h"

namespace nlc_polter
{
constexpr LPCSTR shell_model[2] = {"monsters\\nlc_polter_shell", "monsters\\nlc_polter_clods"}; // concrete, soft ground

inline void to_m(const Fquaternion& q, Fmatrix& M)
{
    const float n = _sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w), d = n > EPS_S ? 1.f / n : 1.f;
    const float x = q.x * d, y = q.y * d, z = q.z * d, w = q.w * d;
    M.identity();
    M.i.set(1.f - 2.f * (y * y + z * z), 2.f * (x * y + w * z), 2.f * (x * z - w * y));
    M.j.set(2.f * (x * y - w * z), 1.f - 2.f * (x * x + z * z), 2.f * (y * z + w * x));
    M.k.set(2.f * (x * z + w * y), 2.f * (y * z - w * x), 1.f - 2.f * (x * x + y * y));
}
bool has_model(bool soft); // the file is there
} // namespace nlc_polter

class CShellModel final : public ISpatial, public IRenderable
{
public:
    xr_vector<Fmatrix> at; // of each stone, from the middle

    CShellModel(const Fvector& pos, bool soft) : ISpatial(g_SpatialSpace)
    {
        LPCSTR name = nlc_polter::shell_model[soft && nlc_polter::has_model(true)];
        renderable.visual = ::Render->model_Create(name);
        renderable.xform.translate(pos);
        nlc_cost = nlcCostShell;
        nlc_no_shadow = true;
        IKinematics* K = smart_cast<IKinematics*>(renderable.visual);
        R_ASSERT2(K, name);
        at.resize(K->LL_BoneCount());
        for (u16 i = 0; i < u16(at.size()); ++i)
        {
            at[i].scale(0.f, 0.f, 0.f);
            K->LL_GetBoneInstance(i).set_callback(bctCustom, place, &at[i], TRUE);
        }
        K->CalculateBones_Invalidate();
        K->CalculateBones(TRUE);
        K->CalculateBones_Invalidate(); // the stones get their places later in this frame
        spatial.type |= STYPE_RENDERABLE;
        spatial.dbg_name = "nlc_polter_shell";
        spatial.sphere.set(pos, 1.3f);
        spatial_register();
    }
    ~CShellModel() override
    {
        if (IKinematics* K = smart_cast<IKinematics*>(renderable.visual))
            for (u16 i = 0; i < K->LL_BoneCount(); ++i)
                K->LL_GetBoneInstance(i).reset_callback();
        spatial_unregister();
    }
    static void place(CBoneInstance* B) { B->mTransform = *static_cast<const Fmatrix*>(B->callback_param()); }
    Fvector half(u16 i) { return smart_cast<IKinematics*>(renderable.visual)->LL_GetData(i).obb.m_halfsize; }

    void hide(u16 i) { at[i].scale(0.f, 0.f, 0.f); }
    void put(u16 i, const Fvector& from_middle, const Fquaternion& q, float scale)
    {
        Fmatrix& M = at[i];
        nlc_polter::to_m(q, M);
        M.i.mul(scale);
        M.j.mul(scale);
        M.k.mul(scale);
        M.c = from_middle;
    }
    void moved(const Fvector& pos, float radius)
    {
        renderable.xform.translate(pos);
        vis_data& V = renderable.visual->getVisData(); // the model itself measures its bones only now and then
        V.sphere.set(Fvector{0.f, 0.f, 0.f}, radius);
        V.box.set(-radius, -radius, -radius, radius, radius, radius);
        spatial.sphere.set(pos, radius);
        spatial_move();
    }

    IRenderable* dcast_Renderable() override { return this; }
    void renderable_Render(u32 context_id, IRenderable* root) override { ::Render->add_Visual(context_id, root, renderable.visual, renderable.xform); }
    BOOL renderable_ShadowReceive() override { return TRUE; }
};
