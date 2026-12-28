#include "stdafx.h"
#include "nlc_polter_test.h"
#include "Level.h"
#include "nlc_arcs.h"
#include "../xr_3da/bone.h"
#include "../Include/xrRender/Kinematics.h"

namespace nlc_polter_test
{
namespace
{
constexpr LPCSTR shell_model = "monsters\\nlc_polter_shell"; // made by docs/anomaly_visuals_assets/polter/tools/make_shell_ogf.py
constexpr float speed = 15.f, blob_life = 1.f; // m/s at the nozzle, s
constexpr float rate = 26.f; // blobs a second
constexpr u32 max_patches = 12;
const Fcolor blue{0.45f, 0.65f, 1.f, 1.f};

CRandom rnd{77};
float r11() { return rnd.randF(-1.f, 1.f); }
Fvector some_dir()
{
    Fvector v;
    do
        v.set(r11(), r11(), r11());
    while (v.square_magnitude() < 0.01f);
    return v.normalize();
}
float step(float a, float b, float x)
{
    const float t = std::clamp((x - a) / (b - a), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}
float chance(u32 seed, u32 n) // the same for one flame all its life
{
    u32 h = seed * 2654435761u ^ (n + 1u) * 0x9E3779B9u;
    h ^= h >> 15;
    h *= 0x85EBCA6Bu;
    h ^= h >> 13;
    return float(h & 0xFFFFFF) / float(0x1000000);
}
u32 glow(float k) { return color_rgba_f(std::clamp(k, 0.f, 1.f), std::clamp(k * 0.9f, 0.f, 1.f), std::clamp(k * 0.8f, 0.f, 1.f), 1.f); }

// ---- the shell: one skinned model, every plate moved by a formula
class CShell final : public ISpatial, public IRenderable
{
public:
    struct SPlate
    {
        Fvector dir, side; // side: along the stone, carried with it
        float far_, phase;
    };
    xr_vector<SPlate> plates;
    xr_vector<Fmatrix> at; // of each plate, from the core
    Fvector home;
    float turn{};
    ref_light light;

    CShell(const Fvector& pos, bool shadow, bool lit, bool light_shadow) : ISpatial(g_SpatialSpace), home(pos)
    {
        renderable.visual = ::Render->model_Create(shell_model);
        renderable.xform.translate(home);
        nlc_cost = nlcCostShell;
        nlc_no_shadow = !shadow;
        IKinematics* K = smart_cast<IKinematics*>(renderable.visual);
        R_ASSERT2(K, shell_model);
        const u16 n = K->LL_BoneCount();
        plates.resize(n);
        at.resize(n);
        for (u16 i = 0; i < n; ++i)
        {
            // even over a ball, then a little off
            const float y = 1.f - float(2 * i + 1) / float(n), a = float(i) * 2.39996f, w = _sqrt(1.f - y * y);
            SPlate& P = plates[i];
            P.dir.set(_cos(a) * w, y, _sin(a) * w).mad(some_dir(), 0.16f).normalize();
            P.far_ = rnd.randF(0.44f, 0.66f);
            P.phase = rnd.randF(0.f, PI_MUL_2);
            Fvector other;
            Fvector::generate_orthonormal_basis(P.dir, P.side, other); // once: from here on it is carried along
            at[i].identity();
            K->LL_GetBoneInstance(i).set_callback(bctCustom, place, &at[i], TRUE);
        }
        move(0.f);
        K->CalculateBones_Invalidate();
        K->CalculateBones(TRUE);
        if (lit)
        {
            light = ::Render->light_create();
            light->nlc_cost = nlcCostLight;
            light->set_type(IRender_Light::POINT);
            light->set_shadow(light_shadow);
            light->set_moveable(true);
            light->set_position(home);
            light->set_range(7.f);
            light->set_active(true);
        }
        spatial.type |= STYPE_RENDERABLE;
        spatial.dbg_name = "nlc_polter_test";
        spatial.sphere.set(home, 1.3f);
        spatial_register();
    }
    ~CShell() override
    {
        if (light)
            light->set_active(false);
        if (IKinematics* K = smart_cast<IKinematics*>(renderable.visual))
            for (u16 i = 0; i < K->LL_BoneCount(); ++i)
                K->LL_GetBoneInstance(i).reset_callback();
        spatial_unregister();
    }

    static void place(CBoneInstance* B) { B->mTransform = *static_cast<const Fmatrix*>(B->callback_param()); }

    void move(float dt)
    {
        turn += dt * 0.55f * 1.6f;
        const float t = Device.fTimeGlobal, c = _cos(turn), s = _sin(turn);
        Fvector front;
        front.sub(Device.vCameraPosition, home);
        front.y *= 0.3f;
        front.normalize_safe();
        for (size_t i = 0; i < plates.size(); ++i)
        {
            const SPlate& P = plates[i];
            const auto turned = [&](const Fvector& v) { return Fvector().set(v.x * c + v.z * s, v.y, -v.x * s + v.z * c); };
            const Fvector u = turned(P.dir), side = turned(P.side);
            Fvector d;
            d.mad(u, front, 0.62f).normalize_safe(); // more of them towards the player
            const float r = P.far_ + 0.07f * _sin(t * 1.3f + P.phase), a = P.phase + t * 0.25f;
            // The stone's own axes turn with the shell and then the shortest way from u to d. Never build them from world up: near the pole
            // that snaps. u and d are never opposite, front weighs less than u
            Fvector n, x = side;
            n.crossproduct(u, d);
            const float e = n.dotproduct(side) / (1.f + u.dotproduct(d));
            x.mul(side, u.dotproduct(d)).add(Fvector().crossproduct(n, side)).mad(n, e);
            Fmatrix& M = at[i];
            M.identity();
            M.j = d; // the flat side out
            const Fvector i0 = x.normalize_safe(), k0 = Fvector().crossproduct(i0, d);
            M.i.mul(i0, _cos(a)).mad(k0, _sin(a));
            M.k.crossproduct(M.i, M.j);
            M.c.set(d.x * r, d.y * r * 1.08f, d.z * r);
        }
        if (light)
        {
            const float k = 1.4f * (0.75f + 0.25f * _sin(t * 35.7f) + 0.18f * _sin(t * 90.f + 1.f));
            light->set_color(blue.r * k, blue.g * k, blue.b * k);
        }
    }

    IRenderable* dcast_Renderable() override { return this; }
    void renderable_Render(u32 context_id, IRenderable* root) override { ::Render->add_Visual(context_id, root, renderable.visual, renderable.xform); }
    BOOL renderable_ShadowReceive() override { return TRUE; }
};

// ---- arcs
xr_vector<SNlcFxRibbon> s_arcs; // kept between two shapes
float s_arcs_next{};

void arc(const Fvector& a, const Fvector& b, float amp, float width, float k, u32 halvings, u32 branches)
{
    nlc_arcs::arc(s_arcs, rnd, blue, a, b, amp, width, k, halvings, branches);
}

// ---- the stream: blobs of fuel fly by a formula, flames ride them
struct SBlob
{
    float born;
    Fvector o, d;
    u32 seed;
    float hit; // s after it was born, below 0: nothing in its way
    Fvector hit_p, hit_n;
};
struct SPatch
{
    Fvector p, n;
    float born, fed;
    u32 seed;
};
xr_vector<SBlob> s_blobs;
xr_vector<SPatch> s_patches;
float s_debt{};
u32 s_seed{};

struct SState
{
    u32 shells{};
    bool stream{}, arc{};
    u32 lights{3}, shadows{0};
    Fvector from{}; // where the arc starts
} s_state;
xr_vector<CShell*> s_shells;
xr_vector<ref_light> s_lights; // of the stream and the arc
bool s_on{};

Fvector flown(const SBlob& B, float a)
{
    Fvector p;
    p.mad(B.o, B.d, speed * (1.f - std::exp(-a * 0.75f)) / 0.75f);
    p.y += -3.6f * a * a + 1.8f * _sqr(std::max(a - 0.55f, 0.f));
    return p;
}

void throw_blob(const Fvector& o, const Fvector& dir, float born)
{
    SBlob B;
    B.born = born;
    B.o = o;
    B.d.mad(dir, some_dir(), 0.02f).normalize();
    B.seed = ++s_seed;
    B.hit = -1.f;
    constexpr u32 steps = 6;
    Fvector p = o;
    for (u32 i = 1; i <= steps; ++i)
    {
        const float a1 = blob_life * float(i) / float(steps), a0 = blob_life * float(i - 1) / float(steps);
        Fvector q = flown(B, a1), d;
        d.sub(q, p);
        const float len = d.magnitude();
        if (len < 0.001f)
            break;
        d.div(len);
        collide::rq_result R;
        if (Level().ObjectSpace.RayPick(p, d, len, collide::rqtStatic, R, nullptr) && !R.O && R.element >= 0)
        {
            const CDB::TRI* T = Level().ObjectSpace.GetStaticTris() + R.element;
            const Fvector* V = Level().ObjectSpace.GetStaticVerts();
            B.hit = a0 + (a1 - a0) * R.range / len;
            B.hit_n.mknormal(V[T->verts[0]], V[T->verts[1]], V[T->verts[2]]);
            if (B.hit_n.dotproduct(d) > 0.f)
                B.hit_n.invert();
            B.hit_p.mad(p, d, R.range).mad(B.hit_n, 0.04f);
            break;
        }
        p = q;
    }
    s_blobs.push_back(B);
}

void burn(const SBlob& B, float now)
{
    SPatch* old = nullptr;
    for (SPatch& P : s_patches)
    {
        if (P.p.distance_to(B.hit_p) < 0.35f)
        {
            P.fed = now;
            return;
        }
        if (!old || P.fed < old->fed)
            old = &P;
    }
    const SPatch P{B.hit_p, B.hit_n, now, now, ++s_seed};
    if (s_patches.size() < max_patches)
        s_patches.push_back(P);
    else
        *old = P;
}

void flame(const Fvector& p, float w, float h, float rot, float k, u8 sheet, u32 picture, bool flip)
{
    if (k > 0.02f)
        nlc_fx().sprites.push_back({p, w, h, rot, glow(k), sheet, u8(picture), flip});
}

// two flames take turns, each keeps one animation, place and side until it is gone
void tongues(const Fvector& p, float size, float k, u32 seed, float spread)
{
    constexpr float life = 0.55f;
    for (u32 j = 0; j < 2; ++j)
    {
        const float u = Device.fTimeGlobal / life + chance(seed, 9) + float(j) * 0.5f, whole = std::floor(u), a = (u - whole) * life;
        const u32 s = seed * 31u + u32(whole) * 2u + j;
        const float w = size * (0.62f + 0.5f * a / life) * (0.8f + 0.4f * chance(s, 0)), h = w * 1.45f;
        Fvector q = p;
        q.x += (chance(s, 1) - 0.5f) * 2.f * spread * size;
        q.z += (chance(s, 2) - 0.5f) * 2.f * spread * size;
        q.y += 0.45f * a + h * 0.3f;
        flame(q, w, h, (chance(s, 3) - 0.5f) * 0.5f, k * step(0.f, 0.09f, a) * step(life, 0.62f * life, a), chance(s, 4) < 0.35f ? SNlcFxSprite::long_ : SNlcFxSprite::tall,
            u32(chance(s, 5) * 4.f) * 16u + std::min(u32(a * 29.f), 15u), chance(s, 6) < 0.5f);
    }
}

void stream(float now, float dt)
{
    SNlcFx& fx = nlc_fx();
    Fvector nozzle = Device.vCameraPosition, dir;
    nozzle.mad(Device.vCameraRight, 0.245f).mad(Device.vCameraTop, -0.26f).mad(Device.vCameraDirection, 0.92f);
    dir.mad(Device.vCameraPosition, Device.vCameraDirection, 9.f).sub(nozzle).normalize();

    s_debt = std::min(s_debt + dt * rate, 4.f);
    for (; s_debt >= 1.f; s_debt -= 1.f)
        throw_blob(nozzle, dir, now);

    for (size_t i = 0; i < s_blobs.size();)
    {
        const float a = now - s_blobs[i].born;
        if (s_blobs[i].hit >= 0.f && a >= s_blobs[i].hit && a - dt < s_blobs[i].hit)
            burn(s_blobs[i], now);
        if (a > blob_life)
            s_blobs.erase(s_blobs.begin() + i);
        else
            ++i;
    }

    // the ribbon: from the nozzle back through the youngest blobs
    SNlcFxRibbon& R = fx.ribbon();
    R.arc = false;
    R.color.set(1.f, 1.f, 1.f, 1.f);
    R.pts.push_back({nozzle, 0.03f, 0.f, 1.f});
    constexpr float ribbon_life = 0.34f;
    for (size_t i = s_blobs.size(); i--;)
    {
        const SBlob& B = s_blobs[i];
        const float a = now - B.born;
        if (a > ribbon_life || (B.hit >= 0.f && a > B.hit))
            break;
        if (a > 0.01f)
            R.pts.push_back({flown(B, a), 0.03f + 0.62f * powf(a, 1.1f), a * 13.f, step(ribbon_life, 0.14f, a)});
    }
    if (R.pts.size() < 2)
        --fx.ribbons_n;

    // flames ride the blobs
    static constexpr float ride[3][2] = {{0.05f, 0.36f}, {0.26f, 0.42f}, {0.50f, 0.46f}}; // from, how long
    for (const SBlob& B : s_blobs)
    {
        const float a = now - B.born;
        const bool lies = B.hit >= 0.f && a > B.hit;
        const Fvector p = lies ? B.hit_p : flown(B, a);
        const float r = 0.11f + 0.66f * a, slow = std::exp(-a * 0.75f);
        Fvector v;
        v.mul(B.d, speed * slow);
        v.y -= 7.2f * a;
        const float vx = v.dotproduct(Device.vCameraRight), vy = v.dotproduct(Device.vCameraTop), seen = _sqrt(vx * vx + vy * vy) / std::max(v.magnitude(), 0.01f);
        for (u32 m = 0; m < 3; ++m)
        {
            const float x = a - ride[m][0] - chance(B.seed, m) * 0.1f, life = ride[m][1];
            if (x < 0.f || x > life || (lies && a > B.hit + 0.25f))
                continue;
            const float k = 0.95f * step(0.f, 0.1f, x) * step(life, 0.6f * life, x);
            const bool flip = chance(B.seed, 5 + m) < 0.5f;
            Fvector q = p;
            if (lies)
                q.mad(B.hit_n, r * 0.4f);
            if (!lies && seen > 0.45f && chance(B.seed, 8 + m) < 0.75f)
                flame(q, r * 2.5f, r * 3.75f, atan2f(vx, vy), k, chance(B.seed, 4) < 0.7f ? SNlcFxSprite::tall : SNlcFxSprite::long_, u32(chance(B.seed, 11 + m) * 4.f) * 16u + std::min(u32(x * 34.f), 15u), flip);
            else
                flame(q, r * 3.4f, r * 3.4f, chance(B.seed, 8 + m) * PI_MUL_2, k, SNlcFxSprite::foot, (u32(chance(B.seed, 11 + m) * 64.f) + u32(x * 30.f)) % 64u, flip);
        }
        if (!lies) // a drop beside it
        {
            Fvector q = p;
            q.x += (chance(B.seed, 20) - 0.5f) * r * 2.4f;
            q.z += (chance(B.seed, 21) - 0.5f) * r * 2.4f;
            q.y -= chance(B.seed, 22) * a * 0.8f;
            fx.sprites.push_back({q, 0.035f, 0.035f, 0.f, color_rgba_f(1.f, 0.5f, 0.15f, 1.f), SNlcFxSprite::spark, 0, false});
        }
        if (B.seed % 4 == 0 && a > 0.55f)
        {
            Fvector q = p;
            q.y += 0.3f + 0.4f * (a - 0.55f);
            const float s = 0.7f + a * 0.8f;
            fx.sprites.push_back({q, s, s, chance(B.seed, 25) * PI_MUL_2, color_rgba_f(0.25f, 0.24f, 0.23f, 0.16f * step(0.55f, 0.75f, a) * step(blob_life, 0.8f, a)), SNlcFxSprite::smoke, 0, false});
        }
    }

    // burning patches
    for (size_t i = 0; i < s_patches.size();)
    {
        const SPatch& P = s_patches[i];
        const float k = step(0.f, 0.35f, now - P.born) * step(3.6f, 2.2f, now - P.fed);
        if (now - P.fed > 3.6f)
        {
            s_patches.erase(s_patches.begin() + i);
            continue;
        }
        const float r = 0.25f + 0.09f * chance(P.seed, 0), w = r * 2.9f * (0.55f + 0.45f * k);
        Fvector q = P.p;
        q.y += w * 0.2f;
        flame(q, w, w, 0.f, 0.85f * k, SNlcFxSprite::foot, (u32(now * 30.f) + u32(chance(P.seed, 1) * 64.f)) % 64u, chance(P.seed, 2) < 0.5f);
        for (u32 n = 0; n < 2; ++n)
            tongues(P.p, r * 1.75f * (0.5f + 0.5f * k), k, P.seed * 7u + n, 0.35f);
        ++i;
    }
}

float flicker(float t, float f) { return 0.75f + 0.25f * _sin(t * f * 2.1f) + 0.18f * _sin(t * f * 5.3f + 1.f); }

void lights(float now)
{
    u32 n = 0;
    auto put = [&](const Fvector& p, float range, float r, float g, float b) {
        if (n >= s_lights.size())
            return;
        ref_light& L = s_lights[n++];
        L->set_position(p);
        L->set_range(range);
        L->set_color(r, g, b);
        if (!L->get_active())
            L->set_active(true);
    };
    if (s_state.stream)
    {
        const u32 most = s_state.lights;
        const SBlob* far_ = nullptr;
        for (const SBlob& B : s_blobs)
            if (now - B.born > 0.3f && now - B.born < 0.45f && (B.hit < 0.f || now - B.born < B.hit))
                far_ = &B;
        Fvector p;
        if (far_)
            p = flown(*far_, now - far_->born);
        else if (!s_patches.empty())
            p.mad(s_patches.back().p, s_patches.back().n, 0.3f);
        else
            p.mad(Device.vCameraPosition, Device.vCameraDirection, 3.f);
        const float k = 5.5f * flicker(now, 3.5f);
        if (most > 0)
            put(p, 9.f, k, k * 0.45f, k * 0.12f);
        if (most > 1)
            put(Fvector().mad(Device.vCameraPosition, Device.vCameraDirection, 1.6f), 6.f, k * 0.44f, k * 0.21f, k * 0.06f);
        for (size_t i = 0; i < s_patches.size() && n < most; i += 2)
        {
            const float e = 1.15f * flicker(now + float(i), 3.5f);
            put(Fvector().mad(s_patches[i].p, s_patches[i].n, 0.35f), 4.5f, e, e * 0.42f, e * 0.1f);
        }
    }
    if (s_state.arc && s_state.lights)
    {
        const float k = 3.f * flicker(now, 21.f);
        put(Fvector().lerp(s_state.from, Device.vCameraPosition, 0.5f), 9.f, blue.r * k, blue.g * k, blue.b * k);
    }
    for (; n < s_lights.size(); ++n)
        if (s_lights[n]->get_active())
            s_lights[n]->set_active(false);
}

void label()
{
    string128& w = nlc_fx().what;
    if (!s_on)
        w[0] = 0;
    else
        xr_sprintf(w, "%u shells, stream %s, arc %s, lights %u, shadows %u", s_state.shells, s_state.stream ? "on" : "off", s_state.arc ? "on" : "off", s_state.lights, s_state.shadows);
}
} // namespace

void help()
{
    Msg("~ [polter] nlc_polter_test off | shell | shell2 | stream | arc | all ( several words are fine )");
    Msg("~ [polter] lights0 .. lights5 ( how many lights the stream may have, now %u ), shadows0 none, shadows1 the stones cast them, shadows2 the lights too ( now %u )", s_state.lights,
        s_state.shadows);
    Msg("~ [polter] then: r_nlc_cost 10");
}

void clear()
{
    for (CShell*& S : s_shells)
        xr_delete(S);
    s_shells.clear();
    for (ref_light& L : s_lights)
        L->set_active(false);
    s_lights.clear();
    s_blobs.clear();
    s_patches.clear();
    s_arcs.clear();
    s_arcs_next = 0.f;
    s_debt = 0.f;
    s_on = false;
    nlc_fx().empty();
    label();
}

void command(LPCSTR args)
{
    if (!g_pGameLevel || !g_pGameLevel->bReady)
    {
        Msg("! [polter] load a game first");
        return;
    }
    SState S;
    bool off = false;
    string64 word;
    const int words = _GetItemCount(args, ' ');
    for (int i = 0; i < words; ++i)
    {
        _GetItem(args, i, word, ' ');
        if (!word[0])
            continue;
        if (!xr_strcmp(word, "off"))
            off = true;
        else if (!xr_strcmp(word, "shell"))
            S.shells = 1;
        else if (!xr_strcmp(word, "shell2"))
            S.shells = 2;
        else if (!xr_strcmp(word, "stream"))
            S.stream = true;
        else if (!xr_strcmp(word, "arc"))
            S.arc = true;
        else if (!xr_strcmp(word, "all"))
        {
            S.shells = 2;
            S.stream = S.arc = true;
        }
        else if (!strncmp(word, "lights", 6) && word[6] >= '0' && word[6] <= '5' && !word[7])
            S.lights = u32(word[6] - '0');
        else if (!strncmp(word, "shadows", 7) && word[7] >= '0' && word[7] <= '2' && !word[8])
            S.shadows = u32(word[7] - '0');
        else
        {
            Msg("! [polter] what is \"%s\"?", word);
            help();
            return;
        }
    }
    clear();
    s_state = S;
    if (off || (!S.shells && !S.stream && !S.arc))
    {
        Msg("~ [polter] off");
        return;
    }
    string_path file;
    if (S.shells && !FS.exist(file, fsgame::game_meshes, shell_model, ".ogf"))
    {
        Msg("! [polter] meshes\\%s.ogf is missing: no shell", shell_model);
        S.shells = s_state.shells = 0;
    }
    Fvector ahead = Device.vCameraDirection, side = Device.vCameraRight;
    ahead.y = side.y = 0.f;
    ahead.normalize_safe();
    side.normalize_safe();
    for (u32 i = 0; i < S.shells; ++i)
    {
        Fvector p;
        p.mad(Device.vCameraPosition, ahead, 4.f + 1.5f * float(i)).mad(side, S.shells < 2 ? 0.f : i ? 1.1f : -0.9f);
        s_shells.push_back(xr_new<CShell>(p, S.shadows > 0, S.lights > 0, S.shadows > 1));
    }
    s_state.from = s_shells.empty() ? Fvector().mad(Device.vCameraPosition, ahead, 8.f) : s_shells.back()->home;
    const u32 n = S.lights ? (S.stream ? S.lights : 0) + (S.arc ? 1 : 0) : 0;
    for (u32 i = 0; i < n; ++i)
    {
        ref_light L = ::Render->light_create();
        L->nlc_cost = nlcCostLight;
        L->set_type(IRender_Light::POINT);
        L->set_shadow(S.shadows > 1);
        L->set_moveable(true);
        s_lights.push_back(L);
    }
    s_on = true;
    label();
    Msg("~ [polter] %s", nlc_fx().what);
}

void on_frame()
{
    if (!s_on)
        return;
    CTimer T;
    T.Start();
    SNlcFx& fx = nlc_fx();
    const float now = Device.fTimeGlobal, dt = std::min(Device.fTimeDelta, 0.1f);

    for (CShell* S : s_shells)
        S->move(dt);

    // new shapes 25 times a second
    if (now >= s_arcs_next || now < s_arcs_next - 1.f)
    {
        s_arcs_next = now + 0.04f;
        s_arcs.clear();
        for (const CShell* S : s_shells)
            for (u32 i = 0; i < 9; ++i)
            {
                Fvector a, b;
                a.mad(S->home, some_dir(), 0.1f);
                if (rnd.randF() < 0.7f)
                    b.add(S->home, S->at[size_t(rnd.randI(int(S->at.size())))].c);
                else
                    b.mad(S->home, some_dir(), rnd.randF(0.25f, 1.1f));
                arc(a, b, 0.4f, 0.04f, rnd.randF(0.5f, 1.f), 4, 2);
            }
        if (s_state.arc)
        {
            Fvector to = Device.vCameraPosition;
            to.mad(Device.vCameraDirection, 0.5f).mad(Device.vCameraTop, -0.3f);
            arc(s_state.from, to, 0.14f, 0.09f, 1.f, 5, 6);
        }
    }
    for (const SNlcFxRibbon& A : s_arcs)
        fx.ribbon() = A;

    if (s_state.stream)
        stream(now, dt);
    lights(now);
    fx.move_ms += T.GetElapsed_sec() * 1000.f;
}
} // namespace nlc_polter_test
