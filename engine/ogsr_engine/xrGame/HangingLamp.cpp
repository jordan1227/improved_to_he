#include "stdafx.h"
#include "HangingLamp.h"
#include "../xr_3da/LightAnimLibrary.h"
#include "../xr_3da/xr_collide_form.h"
#include "PhysicsShell.h"
#include "Physics.h"
#include "xrserver_objects_alife.h"
#include "PHElement.h"
#include "..\Include/xrRender/Kinematics.h"
#include "..\Include/xrRender/KinematicsAnimated.h"
#include "nlc_stealth.h" // NLC: AI light from lamps
#include "nlc_lamps.h" // NLC
#include "Level.h"
#include "game_object_space.h"
#include "script_callback_ex.h"
#include "script_game_object.h"
// NLC: nlc_lamps.h. The way the torch flickers ( nlc_torch.script ): never a coin toss a frame, so it looks the same at any frame rate
namespace
{
struct SLampCfg
{
    float dim{}, dip{}, emission{}, glass{};
    Fvector2 gap{}, glide{}, radius{};
};
const SLampCfg& lamp_cfg()
{
    static const SLampCfg c = [] {
        constexpr LPCSTR sect = "nlc_lamps";
        const bool there = pSettings->section_exist(sect);
        if (!there)
            Msg("! [lamps] there is no section [%s], defaults", sect);
        const auto f = [&](LPCSTR key, float def) { return there ? READ_IF_EXISTS(pSettings, r_float, sect, key, def) : def; };
        const auto f2 = [&](LPCSTR key, float x, float y) { return there ? READ_IF_EXISTS(pSettings, r_fvector2, sect, key, (Fvector2{x, y})) : Fvector2{x, y}; };
        SLampCfg C;
        C.dim = std::clamp(f("dim", 0.8f), 0.f, 1.f);
        C.dip = std::max(f("dip", 1.25f), 0.f);
        C.emission = std::clamp(f("emission", 0.9f), 0.f, 1.f);
        C.glass = f("glass", 0.12f);
        C.gap = f2("gap", 0.125f, 0.575f);
        C.glide = f2("glide", 4.f, 1.5f);
        C.radius = f2("radius", 8.f, 12.f);
        return C;
    }();
    return c;
}
float s_emission_at{-100.f}, s_him{}, s_test{}, s_test_until{};
bool s_emission{};
} // namespace

void nlc_lamps::emission(bool on)
{
    s_emission = on;
    s_emission_at = Device.fTimeGlobal;
}
void nlc_lamps::round_him(float k) { s_him = std::clamp(k, 0.f, 1.f); }
void nlc_lamps::test(float k, float seconds)
{
    s_test = std::clamp(k, 0.f, 1.f);
    s_test_until = Device.fTimeGlobal + seconds;
}
float nlc_lamps::disturbed(const Fvector& lamp)
{
    const float now = Device.fTimeGlobal;
    float k = s_emission && now - s_emission_at < 3.f && now >= s_emission_at ? lamp_cfg().emission : 0.f;
    if (now < s_test_until && s_test_until - now < 60.f)
        k = std::max(k, s_test);
    if (s_him > k)
        if (const CObject* A = Level().CurrentEntity())
        {
            const Fvector2& R = lamp_cfg().radius;
            const float d = A->Position().distance_to(lamp);
            k = std::max(k, s_him * std::clamp((R.y - d) / std::max(R.y - R.x, 0.1f), 0.f, 1.f));
        }
    return k;
}

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

CHangingLamp::CHangingLamp() { Init(); }

CHangingLamp::~CHangingLamp() {}

void CHangingLamp::Init()
{
    fHealth = 100.f;
    light_bone = BI_NONE;
    ambient_bone = BI_NONE;
    lanim = 0;
    ambient_power = 0.f;
    light_render = 0;
    light_ambient = 0;
    m_nlc_k = 1.f; // NLC
    m_nlc_disturbed = m_nlc_next_tick = m_nlc_next_dip = 0.f;
    m_nlc_dark = m_nlc_fire = false;
}

void CHangingLamp::RespawnInit()
{
    Init();
    if (Visual())
    {
        IKinematics* K = smart_cast<IKinematics*>(Visual());

        // K->LL_SetBonesVisibleAll();
        VisMask new_mask;
        new_mask.set_all();
        K->LL_SetBonesVisible(new_mask);

        K->CalculateBones_Invalidate();
        K->CalculateBones();
    }
}

void CHangingLamp::Center(Fvector& C) const
{
    if (renderable.visual)
        renderable.xform.transform_tiny(C, renderable.visual->getVisData().sphere.P);
    else
        C.set(XFORM().c);
}

float CHangingLamp::Radius() const { return (renderable.visual) ? renderable.visual->getVisData().sphere.R : EPS; }

void CHangingLamp::Load(LPCSTR section) { inherited::Load(section); }

void CHangingLamp::net_Destroy()
{
    nlc_stealth::register_lamp(this, false); // NLC
    light_render.destroy();
    light_ambient.destroy();
    RespawnInit();
    if (Visual())
        CPHSkeleton::RespawnInit();
    inherited::net_Destroy();
}

BOOL CHangingLamp::net_Spawn(CSE_Abstract* DC)
{
    CSE_Abstract* e = (CSE_Abstract*)(DC);
    CSE_ALifeObjectHangingLamp* lamp = smart_cast<CSE_ALifeObjectHangingLamp*>(e);
    R_ASSERT(lamp);
    inherited::net_Spawn(DC);
    Fcolor clr;

    // set bone id
    //	CInifile* pUserData		= K->LL_UserData();
    //	R_ASSERT3				(pUserData,"Empty HangingLamp user data!",lamp->get_visual());
    xr_delete(collidable.model);
    if (Visual())
    {
        IKinematics* K = smart_cast<IKinematics*>(Visual());
        R_ASSERT(Visual() && smart_cast<IKinematics*>(Visual()));
        light_bone = K->LL_BoneID(*lamp->light_main_bone);
        VERIFY(light_bone != BI_NONE);
        ambient_bone = K->LL_BoneID(*lamp->light_ambient_bone);
        VERIFY(ambient_bone != BI_NONE);
        collidable.model = xr_new<CCF_Skeleton>(this);

        m_animated = !lamp->startup_animation.empty();
    }
    fBrightness = lamp->brightness;
    clr.set(lamp->color);
    clr.a = 1.f;
    clr.mul_rgb(fBrightness);

    const bool this_is_spot{!!lamp->flags.is(CSE_ALifeObjectHangingLamp::flTypeSpot)};
    //Simp: для поинта не вижу смысла по дефолту включать волюметрик, ибо один поинт - это шесть отдельных источников света направленных в разные стороны. Слишком накладно по 6 волюметриков на светильник.
    const bool need_force_volumetric{this_is_spot};

    light_render = ::Render->light_create();
    light_render->set_shadow(need_force_volumetric || lamp->flags.is(CSE_ALifeObjectHangingLamp::flCastShadow));
    light_render->set_type(this_is_spot ? IRender_Light::SPOT : IRender_Light::POINT);
    light_render->set_range(lamp->range);
    light_render->set_color(clr);
    m_nlc_color = clr; // NLC
    light_render->set_cone(lamp->spot_cone_angle);
    m_nlc_cone = lamp->spot_cone_angle; // NLC
    m_nlc_spot = this_is_spot;
    light_render->set_texture(*lamp->light_texture);
    light_render->set_virtual_size(lamp->m_virtual_size);
    light_render->set_moveable(m_animated);

    // эти флары не юзаются пока в рендере
    // light_render->set_flare(!!lamp->flags.is(CSE_ALifeObjectHangingLamp::flUseFlare));

    if (need_force_volumetric)
        light_render->set_volumetric(true);
    else
        light_render->set_volumetric(!!lamp->flags.is(CSE_ALifeObjectHangingLamp::flVolumetricLight));

    light_render->set_volumetric_intensity(0.25f);
    light_render->set_volumetric_distance(1.f);

    if (lamp->flags.is(CSE_ALifeObjectHangingLamp::flPointAmbient))
    {
        ambient_power = lamp->m_ambient_power;
        light_ambient = ::Render->light_create();
        light_ambient->set_type(IRender_Light::POINT);
        light_ambient->set_shadow(false);
        clr.mul_rgb(ambient_power);
        light_ambient->set_range(lamp->m_ambient_radius);
        light_ambient->set_color(clr);
        light_ambient->set_texture(*lamp->m_ambient_texture);
        light_ambient->set_virtual_size(lamp->m_virtual_size);
        light_ambient->set_moveable(m_animated);
    }

    fHealth = lamp->m_health;

    lanim = LALib.FindItem(*lamp->color_animator);
    m_nlc_fire = lamp->color_animator.size() && !strncmp(*lamp->color_animator, "koster", 6); // NLC

    CPHSkeleton::Spawn(e);
    if (smart_cast<IKinematicsAnimated*>(Visual()))
        smart_cast<IKinematicsAnimated*>(Visual())->PlayCycle("idle");
    if (smart_cast<IKinematics*>(Visual()))
    {
        smart_cast<IKinematics*>(Visual())->CalculateBones_Invalidate();
        smart_cast<IKinematics*>(Visual())->CalculateBones();
        //.intepolate_pos
    }
    if (lamp->flags.is(CSE_ALifeObjectHangingLamp::flPhysic) && !Visual())
        Msg("! WARNING: lamp, obj name [%s],flag physics set, but has no visual", *cName());
    //.	if (lamp->flags.is(CSE_ALifeObjectHangingLamp::flPhysic)&&Visual()&&!guid_physic_bone)	fHealth=0.f;
    if (Alive())
        TurnOn();
    else
    {
        processing_activate(); // temporal enable
        TurnOff(); // -> and here is disable :)
    }

    setVisible((BOOL) !!Visual());
    setEnabled((BOOL) !!collidable.model);

    nlc_stealth::register_lamp(this, true); // NLC: AI light from lamps
    m_nlc_pos = Position();
    return (TRUE);
}

void CHangingLamp::SpawnInitPhysics(CSE_Abstract* D)
{
    CSE_ALifeObjectHangingLamp* lamp = smart_cast<CSE_ALifeObjectHangingLamp*>(D);
    if (lamp->flags.is(CSE_ALifeObjectHangingLamp::flPhysic))
        CreateBody(lamp);
    if (smart_cast<IKinematics*>(Visual()))
    {
        smart_cast<IKinematics*>(Visual())->CalculateBones_Invalidate();
        smart_cast<IKinematics*>(Visual())->CalculateBones();
        //.intepolate_pos
    }
}

void CHangingLamp::CopySpawnInit()
{
    CPHSkeleton::CopySpawnInit();
    IKinematics* K = smart_cast<IKinematics*>(Visual());
    if (!K->LL_GetBoneVisible(light_bone))
        TurnOff();
}
void CHangingLamp::net_Save(NET_Packet& P)
{
    inherited::net_Save(P);
    nlc_glass(false); // NLC: it would stay dark, see CopySpawnInit
    CPHSkeleton::SaveNetState(P);
}

BOOL CHangingLamp::net_SaveRelevant() { return (inherited::net_SaveRelevant() || BOOL(PPhysicsShell() != NULL)); }

void CHangingLamp::shedule_Update(u32 dt)
{
    CPHSkeleton::Update(dt);

    inherited::shedule_Update(dt);
}

void CHangingLamp::UpdateCL()
{
    inherited::UpdateCL();

    if (m_pPhysicsShell)
        m_pPhysicsShell->InterpolateGlobalTransform(&XFORM());

    if (!Alive())
        return;

    if (light_render->get_active())
    {
        if (Visual())
            PKinematics(Visual())->CalculateBones(m_animated);

        // update T&R from light (main) bone
        Fmatrix xf;
        if (light_bone != BI_NONE)
        {
            Fmatrix& M = smart_cast<IKinematics*>(Visual())->LL_GetTransform(light_bone);
            xf.mul(XFORM(), M);
            VERIFY(!fis_zero(DET(xf)));
        }
        else
        {
            xf.set(XFORM());
        }
        light_render->set_rotation(xf.k, xf.i);
        light_render->set_position(xf.c);
        m_nlc_pos = xf.c; // NLC
        m_nlc_dir = xf.k;

        // update T&R from ambient bone
        if (light_ambient)
        {
            if (ambient_bone != light_bone)
            {
                if (ambient_bone != BI_NONE)
                {
                    Fmatrix& M = smart_cast<IKinematics*>(Visual())->LL_GetTransform(ambient_bone);
                    xf.mul(XFORM(), M);
                    VERIFY(!fis_zero(DET(xf)));
                }
                else
                {
                    xf.set(XFORM());
                }
            }
            light_ambient->set_rotation(xf.k, xf.i);
            light_ambient->set_position(xf.c);
        }

        if (lanim)
        {
            int frame;
            u32 clr = lanim->CalculateBGR(Device.fTimeGlobal, frame); // возвращает в формате BGR
            Fcolor fclr;
            fclr.set((float)color_get_B(clr), (float)color_get_G(clr), (float)color_get_R(clr), 1.f);
            fclr.mul_rgb(fBrightness / 255.f);
            m_nlc_color = fclr; // NLC
            fclr.mul_rgb(m_nlc_k); // NLC
            light_render->set_color(fclr);

            if (light_ambient)
            {
                fclr.mul_rgb(ambient_power);
                light_ambient->set_color(fclr);
            }
        }
    }

    const bool light_status{lights_turned_on};
    if (light_status && !m_nlc_fire)
        nlc_disturb(); // NLC: was a coin toss a frame with the value of the PDA's screen

    if (light_render)
        light_render->set_active(light_status);

    if (light_ambient)
        light_ambient->set_active(light_status);
}

// NLC: glides into the disturbance and out of it, ten steps a second, short dips at uneven gaps
void CHangingLamp::nlc_disturb()
{
    const SLampCfg& C = lamp_cfg();
    const float now = Device.fTimeGlobal, target = nlc_lamps::disturbed(m_nlc_pos);
    if (target <= 0.f && m_nlc_disturbed <= 0.f)
        return;
    m_nlc_disturbed += (target - m_nlc_disturbed) * std::min(Device.fTimeDelta * (target > m_nlc_disturbed ? C.glide.x : C.glide.y), 1.f);
    float k = 1.f;
    if (target <= 0.f && m_nlc_disturbed < 0.01f)
        m_nlc_disturbed = 0.f;
    else
    {
        if (now < m_nlc_next_tick && m_nlc_next_tick - now < 1.f)
            return;
        m_nlc_next_tick = now + ::Random.randF(0.08f, 0.12f);
        const float d = m_nlc_disturbed;
        k = 1.f - d * C.dim;
        if (now >= m_nlc_next_dip || m_nlc_next_dip - now > 5.f)
        {
            m_nlc_next_dip = now + (C.gap.y - (C.gap.y - C.gap.x) * d) * ::Random.randF(0.65f, 1.45f);
            k *= 1.f - d * C.dip * ::Random.randF(0.6f, 1.f);
        }
        k = std::max(k, 0.01f);
    }
    if (fsimilar(k, m_nlc_k))
        return;
    m_nlc_k = k;
    nlc_glass(k < C.glass);
    Fcolor c = m_nlc_color;
    c.mul_rgb(k);
    light_render->set_color(c);
    if (light_ambient)
    {
        c.mul_rgb(ambient_power);
        light_ambient->set_color(c);
    }
}

void CHangingLamp::nlc_glass(bool dark)
{
    if (dark == m_nlc_dark)
        return;
    m_nlc_dark = dark;
    IKinematics* K = smart_cast<IKinematics*>(Visual());
    if (!K || !lights_turned_on || light_bone == BI_NONE || light_bone == K->LL_GetBoneRoot())
        return;
    K->LL_SetBoneVisible(light_bone, !dark, TRUE);
    K->CalculateBones_Invalidate();
    K->CalculateBones();
}

void CHangingLamp::TurnOn()
{
    m_nlc_dark = false; // NLC
    lights_turned_on = true;
    light_render->set_active(true);
    if (light_ambient)
        light_ambient->set_active(true);
    if (Visual())
    {
        IKinematics* K = smart_cast<IKinematics*>(Visual());
        K->LL_SetBoneVisible(light_bone, TRUE, TRUE);
        K->CalculateBones_Invalidate();
        K->CalculateBones();
    }
    processing_activate();
}

void CHangingLamp::TurnOff()
{
    lights_turned_on = false;
    m_nlc_dark = false; // NLC
    light_render->set_active(false);
    if (light_ambient)
        light_ambient->set_active(false);
    if (Visual())
        smart_cast<IKinematics*>(Visual())->LL_SetBoneVisible(light_bone, FALSE, TRUE);
    processing_deactivate();
}

// void CHangingLamp::Hit(float P,Fvector &dir, CObject* who,s16 element,
//					   Fvector p_in_object_space, float impulse, ALife::EHitType hit_type)
void CHangingLamp::Hit(SHit* pHDS)
{
    SHit HDS = *pHDS;
    callback(GameObject::eHit)(lua_game_object(), HDS.power, HDS.dir, smart_cast<const CGameObject*>(HDS.who)->lua_game_object(), HDS.bone());
    bool bWasAlive = Alive();

    if (m_pPhysicsShell)
        m_pPhysicsShell->applyHit(pHDS->p_in_bone_space, pHDS->dir, pHDS->impulse, pHDS->boneID, pHDS->hit_type);

    if (pHDS->boneID == light_bone)
        fHealth = 0.f;
    else
        fHealth -= pHDS->damage() * 100.f;

    if (bWasAlive && (!Alive()))
        TurnOff();
}

static BONE_P_MAP bone_map = BONE_P_MAP();
void CHangingLamp::CreateBody(CSE_ALifeObjectHangingLamp* lamp)
{
    if (!Visual())
        return;
    if (m_pPhysicsShell)
        return;

    IKinematics* pKinematics = smart_cast<IKinematics*>(Visual());

    m_pPhysicsShell = P_create_Shell();

    bone_map.clear();
    LPCSTR fixed_bones = *lamp->fixed_bones;
    if (fixed_bones)
    {
        int count = _GetItemCount(fixed_bones);
        for (int i = 0; i < count; ++i)
        {
            string64 fixed_bone;
            _GetItem(fixed_bones, i, fixed_bone);
            u16 fixed_bone_id = pKinematics->LL_BoneID(fixed_bone);
            R_ASSERT2(BI_NONE != fixed_bone_id, "wrong fixed bone");
            bone_map.insert(mk_pair(fixed_bone_id, physicsBone()));
        }
    }
    else
    {
        bone_map.insert(mk_pair(pKinematics->LL_GetBoneRoot(), physicsBone()));
    }

    m_pPhysicsShell->build_FromKinematics(pKinematics, &bone_map);
    m_pPhysicsShell->set_PhysicsRefObject(this);
    m_pPhysicsShell->mXFORM.set(XFORM());
    m_pPhysicsShell->Activate(true); //,
    // m_pPhysicsShell->SmoothElementsInertia(0.3f);
    m_pPhysicsShell->SetAirResistance(); // 0.0014f,1.5f

    /////////////////////////////////////////////////////////////////////////////
    BONE_P_PAIR_IT i = bone_map.begin(), e = bone_map.end();
    for (; i != e; ++i)
    {
        CPhysicsElement* fixed_element = i->second.element;
        /// R_ASSERT2(fixed_element,"fixed bone has no physics");
        if (fixed_element)
            fixed_element->Fix();
    }

    m_pPhysicsShell->mXFORM.set(XFORM());
    m_pPhysicsShell->SetAirResistance(0.001f, 0.02f);
    SAllDDOParams disable_params;
    disable_params.Load(smart_cast<IKinematics*>(Visual())->LL_UserData());
    m_pPhysicsShell->set_DisableParams(disable_params);
    ApplySpawnIniToPhysicShell(&lamp->spawn_ini(), m_pPhysicsShell, fixed_bones[0] != '\0');
}

void CHangingLamp::net_Export(CSE_Abstract* E) { VERIFY(Local()); }

BOOL CHangingLamp::UsedAI_Locations() { return (FALSE); }

void CHangingLamp::SetLSFParams(float _speed, float _amount, float _jit)
{
// оставил для совместимости со старыми скриптами, так то это добавлять наверно смысла нет
    // light_render->set_lsf_params(_speed, _amount, _jit);
}


void CHangingLamp::script_register(lua_State* L)
{
    luabind::module(L)[luabind::class_<CHangingLamp, CGameObject>("hanging_lamp")
                           .def(luabind::constructor<>())
                           .def("turn_on", &CHangingLamp::TurnOn)
                           .def("turn_off", &CHangingLamp::TurnOff)
                           .def("set_lsf_params", &CHangingLamp::SetLSFParams)
                           .def("set_volumetric", [](CHangingLamp* self, const bool val) { self->light_render->set_volumetric(val); })
                           .def("set_volumetric_intensity", [](CHangingLamp* self, const float val) { self->light_render->set_volumetric_intensity(val); })
                           .def("set_volumetric_distance", [](CHangingLamp* self, const float val) { self->light_render->set_volumetric_distance(val); })
    ];
}

// NLC: light state for the AI light term (nlc_stealth lamp_k)
bool CHangingLamp::nlc_light(Fvector& pos, Fvector& dir, float& range, float& bright, float& cos_half) const
{
    if (fHealth <= 0.f || !light_render || !const_cast<ref_light&>(light_render)->get_active())
        return false;
    pos = m_nlc_pos;
    dir = m_nlc_dir;
    range = light_render->get_range();
    bright = _max(m_nlc_color.r, _max(m_nlc_color.g, m_nlc_color.b)) * (1.f - m_nlc_disturbed * lamp_cfg().dim); // without the dips: his view does not flicker
    cos_half = m_nlc_spot ? _cos(m_nlc_cone * 0.5f) : -2.f;
    return range > 0.f && bright > 0.f;
}
