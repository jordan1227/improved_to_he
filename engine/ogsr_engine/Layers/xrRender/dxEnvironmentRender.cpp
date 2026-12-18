#include "stdafx.h"
#include "dxEnvironmentRender.h"

#include "dxRenderDeviceRender.h"

#include "../../xr_3da/environment.h"
#include "../../Layers/xrRender/ResourceManager.h"

#include "../../xr_3da/xr_efflensflare.h"

#include <DirectXTex.h>

//////////////////////////////////////////////////////////////////////////
// half box def
constexpr Fvector3 hbox_verts[24] = {
    {-1.f, -1.f, -1.f} ,  {-1.f, -1.01f, -1.f}, // down
    {1.f, -1.f, -1.f},    {1.f, -1.01f, -1.f}, // down
    {-1.f, -1.f, 1.f},    {-1.f, -1.01f, 1.f}, // down
    {1.f, -1.f, 1.f},     {1.f, -1.01f, 1.f}, // down
    {-1.f, 1.f, -1.f},    {-1.f, 1.f, -1.f},
    {1.f, 1.f, -1.f},    {1.f, 1.f, -1.f},
    {-1.f, 1.f, 1.f},    {-1.f, 1.f, 1.f},
    {1.f, 1.f, 1.f},     {1.f, 1.f, 1.f},
    {-1.f, -0.01f, -1.f},{-1.f, -1.f, -1.f}, // half
    {1.f, -0.01f, -1.f}, {1.f, -1.f, -1.f}, // half
    {1.f, -0.01f, 1.f},  {1.f, -1.f, 1.f}, // half
    {-1.f, -0.01f, 1.f}, {-1.f, -1.f, 1.f} // half
};
constexpr u16 hbox_faces[20 * 3] = {0, 2,  3, 3, 1, 0, 4, 5, 7,  7,  6,  4, 0,  1,  9, 9, 8, 0,  8, 9, 5, 5, 4,  8, 1,  3, 10, 10, 9, 1,
                                 9, 10, 7, 7, 5, 9, 3, 2, 11, 11, 10, 3, 10, 11, 6, 6, 7, 10, 2, 0, 8, 8, 11, 2, 11, 8, 4,  4,  6, 11};

#pragma pack(push, 1)
struct v_skybox
{
    Fvector3 p;
    u32 color;
    Fvector3 uv[2];

    void set(const Fvector3& _p, const u32 _c, const Fvector3& _tc)
    {
        p = _p;
        color = _c;
        uv[0] = _tc;
        uv[1] = _tc;
    }
};
const u32 v_skybox_fvf = D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX2 | D3DFVF_TEXCOORDSIZE3(0) | D3DFVF_TEXCOORDSIZE3(1);
struct v_clouds
{
    Fvector3 p;
    u32 color;
    u32 intensity;
    void set(Fvector3& _p, u32 _c, u32 _i)
    {
        p = _p;
        color = _c;
        intensity = _i;
    }
};
const u32 v_clouds_fvf = D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_SPECULAR;
#pragma pack(pop)

void dxEnvDescriptorRender::Copy(IEnvDescriptorRender& _in) { *this = *smart_cast<dxEnvDescriptorRender*>(&_in); }

void dxEnvDescriptorMixerRender::Copy(IEnvDescriptorMixerRender& _in) { *this = *smart_cast<dxEnvDescriptorMixerRender*>(&_in); }

void dxEnvironmentRender::Copy(IEnvironmentRender& _in) { *this = *smart_cast<dxEnvironmentRender*>(&_in); }

void dxEnvDescriptorMixerRender::Destroy()
{
    sky_r_textures.clear();
    sky_r_textures_env.clear();
    clouds_r_textures.clear();
}

void dxEnvDescriptorMixerRender::Clear()
{
    const std::pair<u32, ref_texture> zero = mk_pair(u32(0), ref_texture(nullptr));
    sky_r_textures.clear();
    sky_r_textures.push_back(zero);
    sky_r_textures.push_back(zero);

    sky_r_textures_env.clear();
    sky_r_textures_env.push_back(zero);
    sky_r_textures_env.push_back(zero);

    clouds_r_textures.clear();
    clouds_r_textures.push_back(zero);
    clouds_r_textures.push_back(zero);
}

void dxEnvDescriptorMixerRender::lerp(IEnvDescriptorRender* inA, IEnvDescriptorRender* inB)
{
    dxEnvDescriptorRender* pA = smart_cast<dxEnvDescriptorRender*>(inA);
    dxEnvDescriptorRender* pB = smart_cast<dxEnvDescriptorRender*>(inB);

    sky_r_textures.clear();
    sky_r_textures.push_back(mk_pair(0, pA->sky_texture));
    sky_r_textures.push_back(mk_pair(1, pB->sky_texture));

    sky_r_textures_env.clear();
    sky_r_textures_env.push_back(mk_pair(0, pA->sky_texture_env));
    sky_r_textures_env.push_back(mk_pair(1, pB->sky_texture_env));

    clouds_r_textures.clear();
    clouds_r_textures.push_back(mk_pair(0, pA->clouds_texture));
    clouds_r_textures.push_back(mk_pair(1, pB->clouds_texture));
}

void dxEnvDescriptorRender::OnDeviceCreate(CEnvDescriptor& owner)
{
    static const bool dev_gamedata_unused{!!strstr(Core.Params, "-dev_gamedata_unused")}, dev_reference_copy{!!strstr(Core.Params, "-dev_reference_copy")},
        prefetch_weather_textures{!!strstr(Core.Params, "-prefetch_weather_textures")};
    if (dev_gamedata_unused || dev_reference_copy || prefetch_weather_textures)
    {
        OnPrepare(owner);
        return;
    }

    sky_texture.create("$null");
    sky_texture_env.create("$null");
    clouds_texture.create("$null");
}

void dxEnvDescriptorRender::OnDeviceDestroy()
{
    sky_texture.destroy();
    sky_texture_env.destroy();
    clouds_texture.destroy();
}

// NLC ( docs/STEALTH_DESIGN.md 22 ): brightness of an ambient cube ( sky_texture#small ) as the combine pass lights
// sky-lit surfaces with it: 0.5 x mean of the +Y face + 0.5 x mean of the four side faces, rgb averaged, 0..1.
// Read once per texture from the file the game loads; -1 with a log line when it cannot be measured
static float nlc_sky_ambient_of(const shared_str& name)
{
    static string_unordered_map<shared_str, float> cache;
    if (const auto it = cache.find(name); it != cache.end())
        return it->second;
    float& result = cache[name];
    result = -1.f;

    string_path fn;
    if (!FS.exist(fn, "$game_textures$", name.c_str(), ".dds"))
    {
        Msg("! [env] sky ambient: no file for [%s]", name.c_str());
        return result;
    }
    IReader* file = FS.r_open(fn);
    if (!file)
    {
        Msg("! [env] sky ambient: can't open [%s]", fn);
        return result;
    }
    DirectX::TexMetadata meta{};
    DirectX::ScratchImage tex{};
    const HRESULT hr = DirectX::LoadFromDDSMemory(reinterpret_cast<const uint8_t*>(file->pointer()), file->length(), DirectX::DDS_FLAGS_PERMISSIVE, &meta, tex);
    FS.r_close(file);
    if (FAILED(hr) || !meta.IsCubemap() || meta.arraySize < 6)
    {
        Msg("! [env] sky ambient: [%s] is not a readable cube ( hr %d, array %zu )", fn, int(hr), size_t(meta.arraySize));
        return result;
    }

    // D3D cube face order +X -X +Y -Y +Z -Z
    float face_mean[6]{};
    for (size_t face = 0; face < 6; ++face)
    {
        const DirectX::Image* src = tex.GetImage(0, face, 0);
        DirectX::ScratchImage rgba{};
        const HRESULT hc = !src                                ? E_FAIL :
            DirectX::IsCompressed(meta.format)                 ? DirectX::Decompress(*src, DXGI_FORMAT_R32G32B32A32_FLOAT, rgba) :
                                                                 DirectX::Convert(*src, DXGI_FORMAT_R32G32B32A32_FLOAT, DirectX::TEX_FILTER_DEFAULT, 0.5f, rgba);
        const DirectX::Image* img = SUCCEEDED(hc) ? rgba.GetImage(0, 0, 0) : nullptr;
        if (!img || !img->width || !img->height)
        {
            Msg("! [env] sky ambient: [%s] face %zu can't be decoded ( hr %d, format %d )", fn, face, int(hc), int(meta.format));
            return result;
        }
        double sum = 0.0;
        for (size_t y = 0; y < img->height; ++y)
        {
            const float* row = reinterpret_cast<const float*>(img->pixels + y * img->rowPitch);
            for (size_t x = 0; x < img->width; ++x)
                sum += (double(row[x * 4]) + row[x * 4 + 1] + row[x * 4 + 2]) / 3.0;
        }
        face_mean[face] = float(sum / double(img->width * img->height));
    }
    result = std::clamp(0.5f * face_mean[2] + 0.125f * (face_mean[0] + face_mean[1] + face_mean[4] + face_mean[5]), 0.f, 1.f);
    Msg("~ [env] sky ambient [%s] = %.3f", name.c_str(), result);
    return result;
}

void dxEnvDescriptorRender::OnPrepare(CEnvDescriptor& owner)
{
    if (b_textures_loaded)
        return;

    if (!owner.sky_texture_name.empty())
        sky_texture.create(owner.sky_texture_name.c_str());

    if (!owner.sky_texture_env_name.empty())
    {
        sky_texture_env.create(owner.sky_texture_env_name.c_str());
        owner.nlc_sky_ambient = nlc_sky_ambient_of(owner.sky_texture_env_name);
    }

    if (!owner.clouds_texture_name.empty())
        clouds_texture.create(owner.clouds_texture_name.c_str());

    b_textures_loaded = true;
}

void dxEnvDescriptorRender::OnUnload(CEnvDescriptor& owner)
{
    if (!b_textures_loaded)
        return;

    sky_texture.destroy();
    sky_texture_env.destroy();
    clouds_texture.destroy();

    sky_texture.create("$null");
    sky_texture_env.create("$null");
    clouds_texture.create("$null");

    b_textures_loaded = false;
}

dxEnvironmentRender::dxEnvironmentRender()
{
    tsky0 = DEV->_CreateTexture("$user$sky0");
    tsky1 = DEV->_CreateTexture("$user$sky1");
}

void dxEnvironmentRender::OnFrame(CEnvironment& env)
{
    const dxEnvDescriptorMixerRender& mixRen = *smart_cast<dxEnvDescriptorMixerRender*>(&*env.CurrentEnv->m_pDescriptorMixer);

    //. Setup skybox textures, somewhat ugly
    ID3DBaseTexture* e0 = mixRen.sky_r_textures[0].second->surface_get();
    ID3DBaseTexture* e1 = mixRen.sky_r_textures[1].second->surface_get();

    tsky0->surface_set(e0);
    tsky1->surface_set(e1);
}

void dxEnvironmentRender::RenderSky(CBackend& cmd_list, CEnvironment& env)
{
    if (env.bNeed_re_create_env)
    {
        OnDeviceDestroy();
        OnDeviceCreate();

        OnFrame(env);

        env.bNeed_re_create_env = FALSE;
    }

    RImplementation.rmFar(cmd_list);

    dxEnvDescriptorMixerRender& mixRen = *smart_cast<dxEnvDescriptorMixerRender*>(&*env.CurrentEnv->m_pDescriptorMixer);

    // draw sky box
    static Fmatrix mSky = Fidentity;
    const Fmatrix mSkyOld = mSky;

    mSky.rotateY(env.CurrentEnv->sky_rotation);
    mSky.translate_over(Device.vCameraPosition);

    u32 i_offset, v_offset;
    const u32 C = color_rgba(iFloor(env.CurrentEnv->sky_color.x * 255.f), iFloor(env.CurrentEnv->sky_color.y * 255.f), 
                             iFloor(env.CurrentEnv->sky_color.z * 255.f), iFloor(env.CurrentEnv->weight * 255.f));

    // Fill index buffer
    u16* pib = RImplementation.Index.Lock(20 * 3, i_offset);
    CopyMemory(pib, hbox_faces, sizeof hbox_faces);
    RImplementation.Index.Unlock(20 * 3);

    // Fill vertex buffer
    v_skybox* pv = (v_skybox*)RImplementation.Vertex.Lock(12, skybox_geom.stride(), v_offset);
    for (u32 v = 0; v < 12; v++)
        pv[v].set(hbox_verts[v * 2], C, hbox_verts[v * 2 + 1]);
    RImplementation.Vertex.Unlock(12, skybox_geom.stride());

    // Render
    cmd_list.set_xform_world(mSky);
    cmd_list.set_xform_world_old(mSkyOld);
    cmd_list.set_Geometry(skybox_geom);
    cmd_list.set_Shader(skybox_sh);

    cmd_list.set_Textures(&mixRen.sky_r_textures);
    cmd_list.Render(D3DPT_TRIANGLELIST, v_offset, 0, 12, i_offset, 20);

    env.eff_LensFlare->Render(cmd_list, TRUE, FALSE, FALSE);

    // Sun
    RImplementation.rmNormal(cmd_list);
}

void dxEnvironmentRender::RenderClouds(CBackend& cmd_list, CEnvironment& env)
{
    RImplementation.rmFar(cmd_list);

    dxEnvDescriptorMixerRender& mixRen = *smart_cast<dxEnvDescriptorMixerRender*>(&*env.CurrentEnv->m_pDescriptorMixer);

    Fmatrix mCloud;
    mCloud.rotateY(env.CurrentEnv->sky_rotation);

    Fmatrix mScale;
    mScale.scale(10, 0.4f, 10);
    mCloud.mulB_43(mScale);

    mCloud.translate_over(Device.vCameraPosition);

    Fvector wd0, wd1;
    Fvector4 wind_dir;
    wd0.setHP(PI_DIV_4, 0);
    wd1.setHP(PI_DIV_4 + PI_DIV_8, 0);
    wind_dir.set(wd0.x, wd0.z, wd1.x, wd1.z).mul(0.5f).add(0.5f).mul(255.f);
    u32 i_offset, v_offset;
    u32 C0 = color_rgba(iFloor(wind_dir.x), iFloor(wind_dir.y), iFloor(wind_dir.w), iFloor(wind_dir.z));
    u32 C1 = color_rgba(iFloor(env.CurrentEnv->clouds_color.x * 255.f), iFloor(env.CurrentEnv->clouds_color.y * 255.f), iFloor(env.CurrentEnv->clouds_color.z * 255.f), iFloor(env.CurrentEnv->clouds_color.w * 255.f));

    // Fill index buffer
    u16* pib = RImplementation.Index.Lock(env.CloudsIndices.size(), i_offset);
    CopyMemory(pib, &env.CloudsIndices.front(), env.CloudsIndices.size() * sizeof(u16));
    RImplementation.Index.Unlock(env.CloudsIndices.size());

    // Fill vertex buffer
    v_clouds* pv = (v_clouds*)RImplementation.Vertex.Lock(env.CloudsVerts.size(), clouds_geom.stride(), v_offset);
    for (FvectorIt it = env.CloudsVerts.begin(); it != env.CloudsVerts.end(); ++it, pv++)
        pv->set(*it, C0, C1);
    RImplementation.Vertex.Unlock(env.CloudsVerts.size(), clouds_geom.stride());

    // Render
    cmd_list.set_xform_world(mCloud);
    cmd_list.set_Geometry(clouds_geom);
    cmd_list.set_Shader(clouds_sh);

    cmd_list.set_Textures(&mixRen.clouds_r_textures);
    cmd_list.Render(D3DPT_TRIANGLELIST, v_offset, 0, env.CloudsVerts.size(), i_offset, env.CloudsIndices.size() / 3);

    RImplementation.rmNormal(cmd_list);
}

void dxEnvironmentRender::OnDeviceCreate()
{
    skybox_sh.create("skybox");
    skybox_geom.create(v_skybox_fvf, RImplementation.Vertex.Buffer(), RImplementation.Index.Buffer());
    clouds_sh.create("clouds");
    clouds_geom.create(v_clouds_fvf, RImplementation.Vertex.Buffer(), RImplementation.Index.Buffer());
}

void dxEnvironmentRender::OnDeviceDestroy()
{
    tsky0->surface_set(nullptr);
    tsky1->surface_set(nullptr);

    skybox_sh.destroy();
    skybox_geom.destroy();
    clouds_sh.destroy();
    clouds_geom.destroy();
}