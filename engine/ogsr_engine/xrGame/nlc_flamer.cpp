#include "stdafx.h"
#include "nlc_flamer.h"
#include "nlc_aflame.h"
#include "nlc_burning.h"
#include "nlc_flames.h"
#include "nlc_sounds.h"
#include "nlc_arcs.h"
#include "Weapon.h"
#include "Level.h"
#include "Actor.h"
#include "Inventory.h"
#include "CustomMonster.h"
#include "CustomZone.h"
#include "hit.h"
#include "xrmessages.h"
#include "../xr_3da/gamemtllib.h"
#include "../Include/xrRender/Kinematics.h"
#include "../xr_3da/IGame_Persistent.h"
#include "ai/monsters/burer/burer.h"
#include "ai/monsters/poltergeist/poltergeist.h"
#include "ai/monsters/poltergeist/poltergeist_brain.h"
#include "ai/monsters/poltergeist/poltergeist_strike.h"
#include "ai/monsters/poltergeist/poltergeist_fx.h"

using namespace nlc_flames;

namespace
{
constexpr LPCSTR sect = "nlc_flamer";
constexpr float speed = 15.f, blob_life = 3.2f; // m/s at the nozzle, s: shot upwards it comes down again
constexpr float whole = 0.95f; // s, so long it is a thick flame. Then burning drops that fall
constexpr u32 drops = 3; // of one unit
constexpr float cone = 0.02f, ribbon_life = 0.34f, joins = 0.10f; // s between two drops of one ribbon

struct SHowMuch
{
    bool loaded{};
    float full{}, pause{}; // units until the stream has its full strength; s without fire until it starts anew
    Fvector2 reach{}; // m, whole up to, nothing from
    float object{}; // burn of one unit to things
    nlc_burning::SHow ground;
} s_p;

struct SBlob
{
    float born;
    Fvector o, d, was; // was: as far as it has been checked
    u32 seed;
    float units, strength;
    float hit{-1.f}; // s after it was born, below 0: nothing in its way
    Fvector hit_p{}, hit_n{};
};
struct SDrop // falls from the nozzle once it is over
{
    Fvector p, v;
    float born;
    u32 seed;
};
struct SBody
{
    CObject* O;
    Fvector c;
    float r, thick; // m; thick: round each bone
    xr_vector<Fvector> bones;
};
xr_vector<SBlob> s_blobs;
xr_vector<SDrop> s_drops;
xr_vector<SBody> s_bodies;
CRandom s_rnd{31};
u32 s_seed{};
u16 s_gun{u16(-1)}; // the weapon
u32 s_due{}; // drops that are still to come of the units shot
float s_every{0.031f}, s_wait{}, s_run{}, s_shot_at{-100.f}, s_out_at{-100.f}, s_drip_at{};
float s_glow{}, s_ground_at{};
Fvector s_nozzle{};
ref_light s_light[2];
nlc_snd::SSet s_snd_start, s_snd_end;
ref_sound s_snd;
bool s_snd_ready{}, s_heard{};
float s_heard_at{}, s_snd_k{};

// Only the player hears it: for the others every unit is a shot of the weapon, with the sound from its own section ( CWeaponMagazined::OnShot )
void sounds(float now, float dt, bool on)
{
    if (!std::exchange(s_snd_ready, true))
    {
        s_snd_start.load(sect, "stream_sound_start", "", sg_Undefined);
        s_snd_end.load(sect, "stream_sound_end", "", sg_Undefined);
        nlc_snd::create(s_snd, sect, "stream_sound", "", sg_Undefined);
    }
    if (on != s_heard)
    {
        s_heard = on;
        if (on)
        {
            s_heard_at = now;
            s_snd_start.play(nullptr, s_nozzle, 0.9f, 1.f, Fvector2{4.f, 80.f});
        }
        else if (now - s_heard_at > 0.4f)
            s_snd_end.play(nullptr, s_nozzle, 0.8f, 1.f, Fvector2{4.f, 80.f});
    }
    const float want = on ? step(0.12f, 0.5f, now - s_heard_at) : 0.f;
    s_snd_k += std::clamp(want - s_snd_k, -8.f * dt, 8.f * dt);
    nlc_snd::loops(s_snd, nullptr, s_nozzle, 0.85f * s_snd_k, 1.f, Fvector2{4.f, 80.f});
}

void load()
{
    if (s_p.loaded)
        return;
    s_p.loaded = true;
    const auto f = [](LPCSTR key, float def) { return READ_IF_EXISTS(pSettings, r_float, sect, key, def); };
    if (!pSettings->section_exist(sect))
        Msg("! [flamer] section [%s] is missing: built-in numbers", sect);
    s_p.full = std::max(f("full_units", 3.f), 1.f);
    s_p.pause = f("full_pause", 0.5f);
    s_p.reach = READ_IF_EXISTS(pSettings, r_fvector2, sect, "reach", (Fvector2{6.f, 10.f}));
    s_p.reach.y = std::max(s_p.reach.y, s_p.reach.x + 0.1f);
    s_p.object = f("object_power", 2.5f);
    s_p.ground.radius = std::max(f("ground_radius", 0.6f), 0.2f);
    s_p.ground.seconds = f("ground_time", 3.f);
    s_p.ground.power = f("ground_power", 0.03f);
    s_p.ground.every = std::max(f("ground_every", 0.5f), 0.1f);
    s_p.ground.most = u32(std::clamp(f("ground_most", 12.f), 1.f, 30.f));
    s_p.ground.lights = true;
}

Fvector flown(const SBlob& B, float a)
{
    Fvector p;
    p.mad(B.o, B.d, speed * (1.f - std::exp(-a * 0.75f)) / 0.75f);
    // the flames rise a little at first, what flies on after that is fuel and falls
    const float up = std::max(a - 0.55f, 0.f), most = whole - 0.55f;
    p.y += -3.6f * a * a + 1.8f * (up < most ? up * up : most * most + most * (1.f - std::exp(-2.f * (up - most))));
    return p;
}

// walls and ground, but not leaves
bool wall(const Fvector& from, const Fvector& dir, float range, float& at, Fvector& n)
{
    Fvector p = from;
    float done = 0.f;
    for (u32 i = 0; i < 8 && done < range; ++i)
    {
        collide::rq_result R;
        if (!Level().ObjectSpace.RayPick(p, dir, range - done, collide::rqtStatic, R, nullptr) || R.O || R.element < 0)
            return false;
        done += R.range;
        const CDB::TRI* T = Level().ObjectSpace.GetStaticTris() + R.element;
        const u16 id = u16(T->material);
        const SGameMtl* M = id < GMLib.CountMaterial() ? GMLib.GetMaterialByIdx(id) : nullptr;
        if (!M || !M->Flags.test(SGameMtl::flPassable))
        {
            const Fvector* V = Level().ObjectSpace.GetStaticVerts();
            n.mknormal(V[T->verts[0]], V[T->verts[1]], V[T->verts[2]]);
            if (n.dotproduct(dir) > 0.f)
                n.invert();
            at = done;
            return true;
        }
        done += 0.01f;
        p.mad(from, dir, done);
    }
    return false;
}

// Where the nozzle is seen: the hands are drawn with a lens of their own
Fvector nozzle_seen(CWeapon* W)
{
    Fvector v = Fvector().sub(W->get_LastFP(), Device.vCameraPosition);
    float x = v.dotproduct(Device.vCameraRight), y = v.dotproduct(Device.vCameraTop);
    const float z = v.dotproduct(Device.vCameraDirection);
    if (W->GetHUDmode())
    {
        x *= Device.mProject_hud._11 / Device.mProject._11;
        y *= Device.mProject_hud._22 / Device.mProject._22;
    }
    Fvector p = Device.vCameraPosition;
    p.mad(Device.vCameraRight, x).mad(Device.vCameraTop, y).mad(Device.vCameraDirection, z);
    return p;
}

void throw_blob(CWeapon* W, float now)
{
    CActor* A = Actor();
    Fvector o = s_nozzle, d, n;
    float at, ahead = 9.f;
    if (wall(Device.vCameraPosition, Device.vCameraDirection, 9.f, at, n))
        ahead = std::max(at, 1.6f);
    collide::rq_result R;
    if (Level().ObjectSpace.RayPick(Device.vCameraPosition, Device.vCameraDirection, ahead, collide::rqtObject, R, A) && R.O && !nlc_visible_body(R.O))
        ahead = std::max(R.range, 1.6f);
    d.sub(o, Device.vCameraPosition);
    const float out = d.magnitude();
    if (out > 0.05f && wall(Device.vCameraPosition, d.div(out), out, at, n)) // the nozzle is in a wall
        o.mad(Device.vCameraPosition, d, std::max(at - 0.05f, 0.f));
    SBlob B;
    B.born = now;
    B.o = B.was = o;
    d.mad(Device.vCameraPosition, Device.vCameraDirection, ahead).sub(o).normalize_safe();
    if (d.square_magnitude() < 0.5f)
        d = Device.vCameraDirection;
    B.d.mad(d, nlc_arcs::some_dir(s_rnd), cone).normalize();
    B.seed = ++s_seed;
    B.units = 1.f / float(drops);
    B.strength = std::min(s_run / s_p.full, 1.f);
    s_blobs.push_back(std::move(B));
    s_out_at = now;
}

// The creatures the drops may meet this frame. A thick stream does not slip between the ribs: each bone is a ball
void find_bodies()
{
    s_bodies.clear();
    Fvector lo{flt_max, flt_max, flt_max}, hi{-flt_max, -flt_max, -flt_max};
    for (const SBlob& B : s_blobs)
        if (B.hit < 0.f)
        {
            lo.min(B.was);
            hi.max(B.was);
        }
    if (lo.x > hi.x)
        return;
    const Fvector mid = Fvector().add(lo, hi).mul(0.5f);
    static xr_vector<CObject*> near_by;
    near_by.clear();
    Level().ObjectSpace.GetNearest(near_by, mid, 0.5f * lo.distance_to(hi) + 2.5f, Actor());
    for (CObject* O : near_by)
    {
        CCustomMonster* M = smart_cast<CCustomMonster*>(O);
        if (!M || M->getDestroy() || !M->Visual() || M->H_Parent() || nlc_visible_body(M) || smart_cast<CPoltergeist*>(M))
            continue;
        SBody& T = s_bodies.emplace_back();
        T.O = M;
        T.r = M->Radius();
        M->Center(T.c);
        T.thick = std::clamp(0.22f * T.r, 0.08f, 0.40f);
    }
    for (const CPolterBrain* B : nlc_polter::brains())
    {
        CPoltergeist* P = B->object();
        if (!P->g_Alive() || P->getDestroy() || !P->Visual() || B->core().distance_to(mid) > 0.5f * lo.distance_to(hi) + 3.f)
            continue;
        SBody& T = s_bodies.emplace_back();
        T.O = P;
        T.c = B->core();
        T.r = P->is_hidden() ? 0.7f : 1.4f;
        T.thick = P->is_hidden() ? 0.62f : 0.20f;
        if (P->is_hidden())
            T.bones.push_back(T.c);
    }
}

// m along the way until it touches it, below 0: it does not
float meets(SBody& T, const Fvector& p, const Fvector& d, float len, float r)
{
    const auto near_ = [&](const Fvector& c, float far_, float& s) {
        const Fvector v = Fvector().sub(c, p);
        s = std::clamp(v.dotproduct(d), 0.f, len);
        return Fvector().mad(p, d, s).distance_to_sqr(c) < _sqr(far_);
    };
    float s, best = flt_max;
    if (!near_(T.c, T.r + r + 0.6f, s))
        return -1.f;
    if (T.bones.empty())
    {
        CGameObject* G = smart_cast<CGameObject*>(T.O);
        IKinematics* K = smart_cast<IKinematics*>(T.O->Visual());
        if (!G || !K)
        {
            T.bones.push_back(T.c);
            T.thick = 0.6f * T.r;
        }
        else
            for (u16 i = 0; i < K->LL_BoneCount(); ++i)
                if (K->LL_GetBoneVisible(i))
                {
                    Fvector c;
                    G->XFORM().transform_tiny(c, K->LL_GetTransform(i).c);
                    T.bones.push_back(c);
                }
    }
    for (const Fvector& c : T.bones)
        if (near_(c, T.thick + r, s))
            best = std::min(best, s);
    return best > len ? -1.f : best;
}

void lands(const SBlob& B, float now)
{
    static float rain = 0.f;
    static float next = 0.f;
    if (now >= next || now < next - 2.f)
    {
        next = now + 1.f;
        collide::rq_result R;
        rain = g_pGamePersistent ? g_pGamePersistent->Environment().nlc_rain_density_base : 0.f;
        if (rain > 0.02f && Level().ObjectSpace.RayPick(up_(B.hit_p, 0.3f), Fvector{0.f, 1.f, 0.f}, 40.f, collide::rqtStatic, R, nullptr))
            rain = 0.f;
    }
    CActor* A = Actor();
    nlc_burning::SHow how = s_p.ground;
    how.seconds *= 1.f - 0.45f * std::min(rain * 1.6f, 1.f);
    const u16 who = A ? A->ID() : u16(-1);
    if (B.hit_n.y > 0.6f)
    {
        nlc_burning::light(who, 0, B.hit_p, how, B.units);
        return;
    }
    // a wall: a patch on it, and the fuel runs down
    float at;
    Fvector n;
    const Fvector from = Fvector().mad(B.hit_p, B.hit_n, 0.25f);
    const bool down = from.distance_to(Device.vCameraPosition) < 2.2f && wall(from, Fvector{0.f, -1.f, 0.f}, 2.2f, at, n) && n.y > 0.6f;
    if (down)
        nlc_burning::light(who, 0, up_(from, 0.04f - at), how, B.units);
    how.radius *= 0.8f;
    nlc_burning::light(who, 0, Fvector().mad(B.hit_p, B.hit_n, 0.12f), how, down ? 0.f : B.units); // the fuel counts once
}

void hits_object(CObject* O, const SBlob& B, const Fvector& d, u16 bone, float k)
{
    CGameObject* G = smart_cast<CGameObject*>(O);
    CActor* A = Actor();
    if (!G || G->getDestroy() || !A || k <= 0.f)
        return;
    SHit H;
    H.GenHeader(GE_HIT, G->ID());
    H.whoID = A->ID();
    H.weaponID = s_gun;
    H.dir = d;
    H.power = s_p.object * B.units * B.strength * k;
    H.boneID = bone;
    H.p_in_bone_space.set(0.f, 0.f, 0.f);
    H.impulse = 0.f;
    H.hit_type = ALife::eHitTypeBurn;
    NET_Packet P;
    H.Write_Packet(P);
    CGameObject::u_EventSend(P);
}

void move(SBlob& B, float now)
{
    const float a = std::min(now - B.born, blob_life);
    const Fvector to = flown(B, a);
    Fvector d = Fvector().sub(to, B.was);
    const float len = d.magnitude();
    if (len < 0.001f)
        return;
    d.div(len);
    float at = len;
    Fvector n{};
    const bool stone = wall(B.was, d, len, at, n);
    if (!stone)
        at = len;

    // a thing: door, box, car. Creatures are met by their bones
    collide::rq_result R;
    CObject* thing = nullptr;
    if (Level().ObjectSpace.RayPick(B.was, d, at, collide::rqtObject, R, Actor()) && R.O && !smart_cast<CCustomMonster*>(R.O) && !smart_cast<CActor*>(R.O) && R.O->ID() != s_gun)
    {
        thing = R.O;
        at = R.range;
    }
    SBody* met = nullptr;
    const float r = 0.05f + 0.20f * std::min(a, 1.f);
    for (SBody& T : s_bodies)
        if (const float s = meets(T, B.was, d, at, r); s >= 0.f && (s < at || !met))
        {
            met = &T;
            at = s;
        }
    const Fvector p = Fvector().mad(B.was, d, at);
    B.was = to;
    if (!met && !thing && !stone)
        return;
    B.hit = std::max(a, 0.001f);
    B.hit_p = p;
    B.hit_n = stone && !met && !thing ? n : Fvector().invert(d);
    const float k = 1.f - std::clamp((B.o.distance_to(p) - s_p.reach.x) / (s_p.reach.y - s_p.reach.x), 0.f, 1.f);
    CActor* A = Actor();
    const u16 who = A ? A->ID() : u16(-1);
    if (met)
    {
        if (met->O->getDestroy())
            return;
        const float lights = std::max(k, 0.3f); // from far away it hardly hurts any more, but it still burns
        if (CPoltergeist* P = smart_cast<CPoltergeist*>(met->O))
            P->nlc_fuel(B.units * lights, B.strength * k / lights, who);
        else if (CBurer* U = smart_cast<CBurer*>(met->O); U && U->nlc_shielded()) // it runs off its shield
            nlc_polter::sparks(p, 2, 1.5f, 0.4f, Fcolor{1.f, 0.5f, 0.15f, 1.f}, 0.3f);
        else
            nlc_aflame::fuel(smart_cast<CCustomMonster*>(met->O), B.units * lights, B.strength * k / lights, who, p);
        return;
    }
    if (thing)
    {
        hits_object(thing, B, d, u16(R.element), k);
        return;
    }
    B.hit_p.mad(n, 0.04f);
    lands(B, now);
}

// who stands in it
void ground(float now)
{
    if (now < s_ground_at && s_ground_at - now < 1.f)
        return;
    constexpr float every = 0.1f;
    s_ground_at = now + every;
    Fvector c;
    float r;
    if (!nlc_burning::spread(c, r))
        return;
    static xr_vector<CObject*> near_by;
    near_by.clear();
    Level().ObjectSpace.GetNearest(near_by, c, r + 1.f, Actor());
    for (CObject* O : near_by)
        if (CCustomMonster* M = smart_cast<CCustomMonster*>(O); M && !M->getDestroy() && M->g_Alive() && !M->H_Parent())
            if (const CBurer* U = smart_cast<CBurer*>(M); U && U->nlc_shielded())
                continue;
            else
                nlc_aflame::ground(M, every, 0.25f * M->Radius());
}

void draw_ribbons(float now, bool runs)
{
    SNlcFx& fx = nlc_fx();
    SNlcFxRibbon* R = nullptr;
    float last = 0.f;
    const auto end = [&] {
        if (R && R->pts.size() < 2)
            --fx.ribbons_n;
        R = nullptr;
    };
    if (runs)
    {
        R = &fx.ribbon();
        R->arc = false;
        R->color.set(1.f, 1.f, 1.f, 1.f);
        const float k = std::min(s_run / s_p.full, 1.f);
        R->pts.push_back({s_nozzle, 0.012f, 0.f, 0.55f + 0.45f * k});
        last = now;
    }
    for (size_t i = s_blobs.size(); i--;)
    {
        const SBlob& B = s_blobs[i];
        const float a = now - B.born;
        if (a > ribbon_life)
            break;
        if (B.hit >= 0.f && a > B.hit)
        {
            end();
            continue;
        }
        if (R && last - B.born > joins)
            end();
        if (!R)
        {
            R = &fx.ribbon();
            R->arc = false;
            R->color.set(1.f, 1.f, 1.f, 1.f);
        }
        last = B.born;
        if (a > 0.008f)
            R->pts.push_back({flown(B, a), (0.014f + 0.62f * powf(a, 1.1f)) * (0.5f + 0.5f * B.strength), a * 13.f, step(ribbon_life, 0.14f, a) * (0.5f + 0.5f * B.strength)});
    }
    end();
}

void draw_flames(float now)
{
    static constexpr float ride[3][2] = {{0.05f, 0.36f}, {0.26f, 0.42f}, {0.50f, 0.46f}}; // from, how long
    SNlcFx& fx = nlc_fx();
    for (const SBlob& B : s_blobs)
    {
        const float a = now - B.born;
        const bool lies = B.hit >= 0.f && a > B.hit;
        const Fvector p = lies ? B.hit_p : flown(B, a);
        const float r = (0.11f + 0.66f * std::min(a, whole)) * (0.45f + 0.55f * B.strength), slow = std::exp(-a * 0.75f);
        Fvector v = Fvector().mul(B.d, speed * slow);
        v.y -= 7.2f * a;
        const float vx = v.dotproduct(Device.vCameraRight), vy = v.dotproduct(Device.vCameraTop), seen = _sqrt(vx * vx + vy * vy) / std::max(v.magnitude(), 0.01f);
        for (u32 m = 0; m < 3; ++m)
        {
            const float x = a - ride[m][0] - chance(B.seed, m) * 0.1f, life = ride[m][1];
            if (x < 0.f || x > life || (lies && a > B.hit + 0.25f) || (!nlc_polter::g_quality && m == 1))
                continue;
            const float k = 0.95f * step(0.f, 0.1f, x) * step(life, 0.6f * life, x) * (0.4f + 0.6f * B.strength);
            const bool flip = chance(B.seed, 5 + m) < 0.5f;
            Fvector q = p;
            if (lies)
                q.mad(B.hit_n, r * 0.4f);
            if (!lies && seen > 0.45f && chance(B.seed, 8 + m) < 0.75f)
                flame(q, r * 2.5f, r * 3.75f, atan2f(vx, vy), k, chance(B.seed, 4) < 0.7f ? SNlcFxSprite::tall : SNlcFxSprite::long_, u32(chance(B.seed, 11 + m) * 4.f) * 16u + std::min(u32(x * 34.f), 15u), flip);
            else
                flame(q, r * 3.4f, r * 3.4f, chance(B.seed, 8 + m) * PI_MUL_2, k, SNlcFxSprite::foot, (u32(chance(B.seed, 11 + m) * 64.f) + u32(x * 30.f)) % 64u, flip);
        }
        if (!lies && a > 0.6f) // what is left of it on a long way
        {
            const float k = 0.9f * step(0.6f, whole, a) * step(blob_life, blob_life - 0.5f, a) * (0.4f + 0.6f * B.strength), size = 0.30f + 0.16f * chance(B.seed, 30);
            for (u32 m = 0; m < 2; ++m)
            {
                const float u = a / 0.45f + 0.5f * float(m) + chance(B.seed, 31), one = u - std::floor(u);
                const u32 s = B.seed * 7u + u32(u) * 2u + m;
                Fvector q = Fvector().mad(p, v, -0.02f * one); // it trails behind
                q.x += (chance(s, 1) - 0.5f) * 0.22f;
                q.z += (chance(s, 2) - 0.5f) * 0.22f;
                flame(q, size, 1.7f * size, atan2f(-vx, -vy), k * step(0.f, 0.15f, one) * step(1.f, 0.6f, one), SNlcFxSprite::tall, u32(chance(s, 3) * 4.f) * 16u + std::min(u32(one * 16.f), 15u), chance(s, 4) < 0.5f);
            }
        }
        if (!lies && a > 0.06f) // a drop beside it
        {
            Fvector q = p;
            q.x += (chance(B.seed, 20) - 0.5f) * r * 2.4f;
            q.z += (chance(B.seed, 21) - 0.5f) * r * 2.4f;
            q.y -= chance(B.seed, 22) * a * 0.8f;
            ember(q, 0.035f, step(blob_life, blob_life - 0.4f, a));
        }
        if (B.seed % 4 == 0 && a > 0.55f)
        {
            const float s = 0.7f + a * 0.8f;
            smoke(up_(p, 0.3f + 0.4f * (a - 0.55f)), s, 0.16f * step(0.55f, 0.75f, a) * step(whole, 0.8f, a) * B.strength, chance(B.seed, 25) * PI_MUL_2);
        }
    }
    for (const SDrop& D : s_drops) // small, close: without the fade of the big flames
    {
        const float a = now - D.born, k = step(0.f, 0.05f, a) * step(0.8f, 0.5f, a);
        fx.sprites.push_back({D.p, 0.05f, 0.075f, 0.f, glow(k), SNlcFxSprite::tall, u8(u32(chance(D.seed, 1) * 4.f) * 16u + std::min(u32(a * 19.f), 15u)), chance(D.seed, 2) < 0.5f});
        ember(D.p, 0.016f, k);
    }
}
} // namespace

void nlc_flamer::shot(CWeapon* W)
{
    load();
    const float now = Device.fTimeGlobal;
    if (now - s_shot_at > s_p.pause || now < s_shot_at)
        s_run = 0.f;
    s_run += 1.f;
    s_shot_at = now;
    s_gun = W->ID();
    s_every = std::max(W->nlc_shot_interval(), 0.02f) / float(drops);
    s_due = std::min(s_due + drops, drops * 2);
}

void nlc_flamer::frame(float now, float dt)
{
    CWeapon* W = s_gun == u16(-1) ? nullptr : smart_cast<CWeapon*>(Level().Objects.net_Find(s_gun));
    CActor* A = Actor();
    if (!W || W->getDestroy() || !A || !A->g_Alive() || W->H_Parent() != A || A->inventory().ActiveItem() != W)
    {
        s_due = 0;
        s_shot_at = std::min(s_shot_at, now - 5.f);
        W = nullptr;
    }
    const bool recent = W && now - s_shot_at < 2.f;
    if (recent)
        s_nozzle = nozzle_seen(W);
    if (dt > 0.f)
    {
        s_wait -= dt;
        while (s_due && W && s_wait <= 0.f)
        {
            throw_blob(W, now);
            s_wait += s_every;
            --s_due;
        }
        s_wait = std::max(s_wait, 0.f);
        if (!s_blobs.empty())
        {
            find_bodies();
            for (size_t i = 0; i < s_blobs.size(); ++i)
                if (s_blobs[i].hit < 0.f)
                    move(s_blobs[i], now);
            s_blobs.erase(std::remove_if(s_blobs.begin(), s_blobs.end(), [now](const SBlob& B) { return now - B.born > (B.hit >= 0.f ? std::max(B.hit + 0.3f, whole) : blob_life) || now < B.born; }), s_blobs.end());
        }
        if (recent && now - s_out_at > 0.12f && now - s_out_at < 1.2f && now >= s_drip_at)
        {
            s_drip_at = now + s_rnd.randF(0.14f, 0.34f);
            s_drops.push_back({s_nozzle, Fvector().mul(Device.vCameraDirection, 0.35f), now, ++s_seed});
        }
        for (SDrop& D : s_drops)
        {
            D.v.y -= 9.f * dt;
            D.p.mad(D.v, dt);
        }
        s_drops.erase(std::remove_if(s_drops.begin(), s_drops.end(), [now](const SDrop& D) { return now - D.born > 0.8f || now < D.born; }), s_drops.end());
        ground(now);
    }
    const bool runs = recent && now - s_out_at < 0.07f;
    if (dt > 0.f && (W || s_heard || s_snd_k > 0.f))
        sounds(now, dt, W && now - s_shot_at < std::max(2.2f * s_every * float(drops), 0.2f));
    if (!s_blobs.empty() || runs)
    {
        draw_ribbons(now, runs);
        draw_flames(now);
    }
    else if (!s_drops.empty())
        draw_flames(now);

    // one light where the fire is, one near the nozzle
    const SBlob* far_ = nullptr;
    for (const SBlob& B : s_blobs)
        if (const float a = now - B.born; a > 0.25f && a < 0.5f)
            far_ = &B;
    s_glow += (std::min(float(s_blobs.size()) / 12.f, 1.f) - s_glow) * (1.f - std::exp(-10.f * dt));
    if (s_glow < 0.03f || (s_blobs.empty() && s_glow < 0.1f))
    {
        for (ref_light& L : s_light)
            nlc_polter::light_off(L);
        return;
    }
    static Fvector at{};
    const Fvector want = far_ ? (far_->hit >= 0.f && now - far_->born > far_->hit ? Fvector().mad(far_->hit_p, far_->hit_n, 0.3f) : flown(*far_, now - far_->born)) : s_blobs.empty() ? at : s_blobs.back().hit >= 0.f ? Fvector().mad(s_blobs.back().hit_p, s_blobs.back().hit_n, 0.3f) : s_blobs.back().was;
    if (at.distance_to(want) > 6.f)
        at = want;
    else
        at.lerp(Fvector(at), want, 1.f - std::exp(-12.f * dt));
    const float k = 5.5f * s_glow * flicker(now, 3.5f);
    nlc_polter::set_light(s_light[0], at, 9.f, Fvector{k, k * 0.45f, k * 0.12f}, at.distance_to(Device.vCameraPosition));
    if (nlc_polter::g_quality && now - s_out_at < 0.5f)
        nlc_polter::set_light(s_light[1], Fvector().mad(Device.vCameraPosition, Device.vCameraDirection, 1.6f), 6.f, Fvector{k * 0.44f, k * 0.21f, k * 0.06f}, 1.6f, false);
    else
        nlc_polter::light_off(s_light[1]);
}

void nlc_flamer::clear()
{
    s_blobs.clear();
    s_drops.clear();
    s_bodies.clear();
    for (ref_light& L : s_light)
        L = nullptr;
    s_gun = u16(-1);
    s_due = 0;
    s_run = s_wait = s_glow = s_ground_at = s_drip_at = 0.f;
    s_snd_start.free();
    s_snd_end.free();
    s_snd.destroy();
    s_snd_ready = s_heard = false;
    s_heard_at = s_snd_k = 0.f;
    s_shot_at = s_out_at = -100.f;
}
