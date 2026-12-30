// dxRender_Visual.cpp: implementation of the dxRender_Visual class.
//
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"


#include "../../xr_3da/render.h"

#include "fbasicvisual.h"
#include "../../xr_3da/fmesh.h"


//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

IRender_Mesh::~IRender_Mesh()
{
    _RELEASE(p_rm_Vertices);
    _RELEASE(p_rm_Indices);
}

shared_str dxRender_Visual::getDebugInfo() const
{
    string512 str;

    if (dbg_shader_id)
    {
        const ref_shader shader = RImplementation.getShader(dbg_shader_id);

        xr_sprintf(str, "shader (by id) [%s] texture [%s]", *shader->dbg_shader_name, *shader->dbg_texture_name);
    }
    else
    {
        xr_sprintf(str, "shader (from model) [%s] texture [%s]", *dbg_shader_name, *dbg_texture_name);
    }

    return str;
}

dxRender_Visual::dxRender_Visual()
{
    Type = 0;
    shader = nullptr;
    vis.clear();
}

dxRender_Visual::~dxRender_Visual() {}

void dxRender_Visual::Release() {}

static bool replaceShadersLine(const char* N, char* fnS, u32 fnS_size, LPCSTR item)
{
    if (!pSettings->line_exist("vis_shaders_replace", item))
        return false;

    LPCSTR overrides = pSettings->r_string("vis_shaders_replace", item);
    const u32 cnt = _GetItemCount(overrides);
    ASSERT_FMT(cnt % 2 == 0, "[%s]: vis_shaders_replace: wrong format cnt = %u: %s = %s", __FUNCTION__, cnt, item, overrides);

    for (u32 i = 0; i < cnt; i += 2)
    {
        string256 s1, s2;
        _GetItem(overrides, i, s1);
        _GetItem(overrides, i + 1, s2);
        if (xr_strcmp(s1, fnS) == 0)
        {
            xr_strcpy(fnS, fnS_size, s2);
            // Msg("~~[%s][%s] replaced [%s] by [%s]", __FUNCTION__, N, s1, s2);
            break;
        }
    }

    return true;
}

static bool replaceShaders(const char* N, char* fnS, u32 fnS_size)
{
    if (!pSettings->section_exist("vis_shaders_replace"))
        return false;

    if (replaceShadersLine(N, fnS, fnS_size, N))
        return true;

    std::string s{N};

    if (strchr(N, ':'))
    {
        s.erase(s.find(":"));
        if (replaceShadersLine(N, fnS, fnS_size, s.c_str()))
            return true;
    }

    while (xr_string_utils::SplitFilename(s))
    {
        if (replaceShadersLine(N, fnS, fnS_size, s.c_str()))
            return true;
    }

    return false;
}

string_unordered_map<std::string, ref_shader> g_ModelShadersCache;

u32 g_nlc_eaten_loading{}; // NLC: IRenderVisual::nlcEaten* while such a shader is being made ( uber_deffer, CBlender_deffer_model )

static ref_shader& GetCachedModelShader(const char* sh, const char* tex)
{
    std::string key{sh};
    key += "_+_";
    key += tex ? tex : "";
    key += "___";
    key += std::to_string(RImplementation.shader_option_skinning());
    key += "___";
    key += std::to_string(RImplementation.shader_option_hud_loading());
    if (g_nlc_eaten_loading)
        key += "___eaten" + std::to_string(g_nlc_eaten_loading);

    if (const auto it = g_ModelShadersCache.find(key); it != g_ModelShadersCache.end())
    {
        //Msg("hit model shader cache: %s", key.c_str());

        return it->second;
    }
    else
    {
        auto& shader = g_ModelShadersCache[key];
        shader.create(sh, tex);
        return shader;
    }
}

void dxRender_Visual::Load(const char* N, IReader* data, u32)
{
    IsHudVisual = ::Render->shader_option_hud_loading();

    dbg_name = N;

    /*if (dbg_name.size() > 0)
        Msg("dxRender_Visual::Load dbg_name=%s", dbg_name.c_str());*/

    // header
    VERIFY(data);
    ogf_header hdr;
    if (data->r_chunk_safe(OGF_HEADER, &hdr, sizeof(hdr)))
    {
        R_ASSERT(hdr.format_version == xrOGF_FormatVersion, "Invalid visual version");
        Type = hdr.type;

        if (hdr.shader_id)
        {
            shader = ::RImplementation.getShader(hdr.shader_id);
            dbg_shader_id = hdr.shader_id;
        }

        vis.box.set(hdr.bb.min, hdr.bb.max);
        vis.sphere.set(hdr.bs.c, hdr.bs.r);
    }
    else
    {
        FATAL("Invalid visual: [%s]", N);
    }

    // Shader
    if (data->find_chunk(OGF_TEXTURE))
    {
        string256 fnT, fnS;
        data->r_stringZ(fnT, sizeof(fnT));
        data->r_stringZ(fnS, sizeof(fnS));
        if (replaceShaders(N, fnS, sizeof fnS)) {
            //Msg("~~[%s] replaced shaders for [%s]: %s", __FUNCTION__, N, fnS);
        }
        dbg_texture_name = fnT;
        dbg_shader_name = fnS;
        nlc_skinning = RImplementation.shader_option_skinning();
        shader = GetCachedModelShader(fnS, fnT);
    }
}

#define PCOPY(a) a = pFrom->a
void dxRender_Visual::Copy(dxRender_Visual* pFrom)
{
    PCOPY(Type);
    PCOPY(shader);
    PCOPY(vis);
    PCOPY(dbg_name);
    PCOPY(IsHudVisual);
    PCOPY(dbg_shader_name); // NLC
    PCOPY(dbg_texture_name);
    PCOPY(nlc_skinning);
}

// NLC: main thread, a model with its own copy of the shader reference ( every visual from the model pool )
void dxRender_Visual::nlc_set_eaten(u32 kind)
{
    if (kind == nlcWhole)
    {
        if (nlc_shader_whole)
            shader = nlc_shader_whole;
        nlc_shader_whole.destroy();
        return;
    }
    if (!shader || !dbg_texture_name.size())
        return;
    if (kind == nlcFrosted && strstr(dbg_texture_name.c_str(), "act\\watch\\") && xr_strcmp(dbg_texture_name, "act\\watch\\watch") && xr_strcmp(dbg_texture_name, "act\\watch\\watch_exo"))
        return; // of the watch only the case: the display and its glass have a frost of their own ( ssfx_hud_glass.ps )
    if (kind == nlcBurnt && strstr(dbg_texture_name.c_str(), "act\\watch\\")) // cloth burns, the watch does not
        return;
    if (!nlc_shader_whole)
        nlc_shader_whole = shader;

    const bool frosted = kind >= nlcFrosted; // or wet: a coat, no holes
    LPCSTR const mark = kind == nlcGone ? "_nlc_gone" : kind == nlcWet ? "_nlc_wet" : kind == nlcBurnt ? "_nlc_burnt" : kind == nlcCut ? "_nlc_cut" : frosted ? "_nlc_frosted" : "_nlc_eaten";
    auto holes = [mark](const ref_shader& s) {
        const ShaderElement* e = s ? s->E[0]._get() : nullptr;
        return e && !e->passes.empty() && strstr(e->passes[0]->ps->cName.c_str(), mark);
    };
    const int skinning = RImplementation.shader_option_skinning();
    RImplementation.shader_option_skinning(nlc_skinning);
    g_nlc_eaten_loading = kind;
    ref_shader eaten = GetCachedModelShader(dbg_shader_name.c_str(), dbg_texture_name.c_str());
    if (!holes(eaten) && !frosted) // a scripted or a forward shader
        eaten = GetCachedModelShader("models\\model", dbg_texture_name.c_str());
    else if (!holes(eaten) && kind != nlcBurnt && kind != nlcCut && !xr_strcmp(dbg_shader_name, "models\\selflight_det_3")) // the player's visible body: a script of its own ( models_selflight_det_3.s )
        eaten = GetCachedModelShader(kind == nlcWet ? "models\\selflight_det_3_nlc_wet" : "models\\selflight_det_3_nlc_frosted", dbg_texture_name.c_str());
    g_nlc_eaten_loading = nlcWhole;
    RImplementation.shader_option_skinning(skinning);

    if (holes(eaten))
        shader = eaten;
    else if (!frosted)
        Msg("! [eaten] no shader with holes for [%s], texture [%s]", dbg_shader_name.c_str(), dbg_texture_name.c_str());
}

void dxRender_Visual::MarkAsHot(bool is_hot)
{
    const Shader* s = shader._get();
    if (nullptr == s)
        return;
    ShaderElement* e = s->E[0]._get();
    if (nullptr == e || e->passes.empty())
        return;
    const SPass* p = e->passes[0]._get();
    const STextureList* l = p->T._get();
    if (nullptr == l || l->empty())
        return;
    CTexture* t = l->at(0).second._get();
    t->m_is_hot = is_hot;
}

const ShaderElement::Sflags& dxRender_Visual::GetShaderFlags(const size_t idx) const
{
    const Shader* s = shader._get();
    if (nullptr == s)
        return {};
    ShaderElement* e = s->E[idx]._get();
    if (nullptr == e /*|| e->passes.empty()*/)
        return {};
    return e->flags;
}