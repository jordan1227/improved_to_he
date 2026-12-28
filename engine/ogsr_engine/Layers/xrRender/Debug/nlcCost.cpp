#include "stdafx.h"
#include "nlcCost.h"

namespace nlc_cost
{
bool on{};
u8 current{};

namespace
{
constexpr u32 SLOTS = 6, PAIRS = 512, WARM = 10; // frames in flight; tagged draws of one frame; frames before it counts
constexpr u32 GIVE_UP = 60; // frames: a timestamp that has not come by then never ran ( its command list was dropped )

struct SSlot
{
    ID3D11Query* disjoint{};
    ID3D11Query* ts[PAIRS * 2]{};
    u8 tag[PAIRS]{};
    std::atomic<u32> used{};
    u32 closed{}; // frame
    bool waiting{}, whole{}; // whole: it has the frame's own pair
};
SSlot* s_slots{};
SSlot* s_open{};
ID3D11Query* s_frame_end{};

u32 s_seconds{}, s_warm{}, s_ended{};
u64 s_until{}, s_last{};
bool s_run{}, s_rendered{};

struct STag
{
    std::atomic<u64> cpu{}; // ticks
    std::atomic<u32> draws{};
    double gpu{}, gpu_most{}; // ms
    double n{}, screens{}, m2{};
};
STag s_tag[nlcCostCount];
std::atomic<u32> s_over{};
u32 s_lost{}, s_skipped{}, s_gpu_frames{};
double s_move{};
xr_vector<float> s_frame_ms, s_gpu_ms;

constexpr LPCSTR names[nlcCostCount] = {"", "stones", "stones in shadow maps", "flame ribbon", "flames and patches", "aura and fireballs", "smoke", "arcs", "sensed by a poltergeist", "dust round him", "bent air", "lights of the effects", "Burner particles", "Burner lights", "whole frame"};

u64 ticks()
{
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return u64(t.QuadPart);
}

double ms(u64 t)
{
    static const double k = [] {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        return 1000.0 / double(f.QuadPart);
    }();
    return double(t) * k;
}

ID3D11DeviceContext* imm() { return HW.get_context(CHW::IMM_CTX_ID); }

void release()
{
    on = false;
    current = 0;
    s_open = nullptr;
    s_frame_end = nullptr;
    s_run = false;
    if (!s_slots)
        return;
    for (u32 i = 0; i < SLOTS; ++i)
    {
        _RELEASE(s_slots[i].disjoint);
        for (auto& q : s_slots[i].ts)
            _RELEASE(q);
    }
    delete[] s_slots;
    s_slots = nullptr;
}

bool create()
{
    s_slots = new SSlot[SLOTS];
    D3D11_QUERY_DESC d{D3D11_QUERY_TIMESTAMP_DISJOINT, 0}, t{D3D11_QUERY_TIMESTAMP, 0};
    for (u32 i = 0; i < SLOTS; ++i)
    {
        if (FAILED(HW.pDevice->CreateQuery(&d, &s_slots[i].disjoint)))
            return false;
        for (auto& q : s_slots[i].ts)
            if (FAILED(HW.pDevice->CreateQuery(&t, &q)))
                return false;
    }
    return true;
}

// false: not there yet
bool read(SSlot& S)
{
    D3D11_QUERY_DATA_TIMESTAMP_DISJOINT dis{};
    const bool late = Device.dwFrame - S.closed > GIVE_UP;
    if (imm()->GetData(S.disjoint, &dis, sizeof dis, D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK)
    {
        if (!late)
            return false;
        ++s_lost;
        S.waiting = false;
        return true;
    }
    const u32 n = std::min(S.used.load(), PAIRS);
    static u64 t[PAIRS * 2];
    bool have[PAIRS]{};
    for (u32 i = 0; i < n; ++i)
    {
        have[i] = imm()->GetData(S.ts[i * 2], &t[i * 2], sizeof(u64), D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK &&
            imm()->GetData(S.ts[i * 2 + 1], &t[i * 2 + 1], sizeof(u64), D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK;
        if (!have[i] && !late)
            return false; // timestamps may come after the disjoint query
    }
    S.waiting = false;
    if (!S.whole)
        return true; // no frame of the level: a menu
    if (dis.Disjoint || !dis.Frequency)
    {
        ++s_lost;
        return true;
    }
    const double k = 1000.0 / double(dis.Frequency);
    double sum[nlcCostCount]{};
    for (u32 i = 0; i < n; ++i)
    {
        if (have[i] && t[i * 2 + 1] >= t[i * 2])
            sum[S.tag[i]] += double(t[i * 2 + 1] - t[i * 2]) * k;
        else
            ++s_lost;
    }
    for (u32 i = 1; i < nlcCostCount; ++i)
    {
        s_tag[i].gpu += sum[i];
        s_tag[i].gpu_most = std::max(s_tag[i].gpu_most, sum[i]);
    }
    s_gpu_ms.push_back(float(sum[nlcCostFrame]));
    ++s_gpu_frames;
    return true;
}

struct SSpread
{
    float mean{}, worst{}, most{};
};
SSpread spread(xr_vector<float>& v)
{
    SSpread r;
    if (v.empty())
        return r;
    std::sort(v.begin(), v.end(), std::greater<>());
    double all = 0.0, bad = 0.0;
    const size_t n = std::max<size_t>(v.size() / 100, 1);
    for (size_t i = 0; i < v.size(); ++i)
    {
        all += v[i];
        if (i < n)
            bad += v[i];
    }
    r.mean = float(all / double(v.size()));
    r.worst = float(bad / double(n));
    r.most = v.front();
    return r;
}

void report()
{
    const double frames = double(s_frame_ms.size()), gpu_frames = double(s_gpu_frames);
    if (frames < 1.0 || gpu_frames < 1.0)
    {
        Msg("! [cost] nothing measured: no frame of the level was drawn, or the graphics card gave no times back");
        return;
    }
    const SSpread F = spread(s_frame_ms), G = spread(s_gpu_ms);
    const Fvector& P = Device.vCameraPosition;
    Msg("~ [cost] ---- %u s, %u frames, %ux%u drawn, test: %s; camera %.1f, %.1f, %.1f", s_seconds, u32(s_frame_ms.size()), RImplementation.Target->GetRenderWidth(),
        RImplementation.Target->GetRenderHeight(), nlc_fx().what[0] ? nlc_fx().what : "off", P.x, P.y, P.z);
    Msg("~ [cost] frame          %6.2f ms average ( %.0f fps ), worst 1%% %.2f, longest %.2f%s", F.mean, 1000.f / std::max(F.mean, 0.01f), F.worst, F.most,
        psDeviceFlags.test(rsVSync) ? "   ( v-sync is on: compare the graphics card's times, not these )" : "");
    Msg("~ [cost] graphics card  %6.2f ms average, worst 1%% %.2f, longest %.2f", G.mean, G.worst, G.most);
    for (u32 i = 1; i < nlcCostFrame; ++i)
    {
        const STag& T = s_tag[i];
        if (!T.draws.load())
            continue;
        string256 area{};
        if (T.n > 0.0)
            xr_sprintf(area, ", %.0f sprites, %.0f m2, %.0f%% of the screen", T.n / frames, T.m2 / frames, T.screens / frames * 100.0);
        Msg("~ [cost] %-22s card %.3f ms ( most %.3f ), processor %.3f ms, %.1f draws%s", names[i], T.gpu / gpu_frames, T.gpu_most, ms(T.cpu.load()) / frames, double(T.draws.load()) / frames, area);
    }
    if (s_tag[nlcCostShellShadow].draws.load() && (s_tag[nlcCostLight].draws.load() || s_tag[nlcCostBurnerLight].draws.load()))
        Msg("~ [cost] stones in the shadow map of a light above are in that light's row too: do not add the two");
    if (s_move > 0.0)
        Msg("~ [cost] moving the test effects: processor %.3f ms", s_move / frames);
    if (s_over.load() || s_lost || s_skipped)
        Msg("~ [cost] left out: %u draws over the limit of %u per frame, %u times that never came, %u frames without a free slot", s_over.load(), PAIRS, s_lost, s_skipped);
}
} // namespace

void scope::open(u32 context_id, u8 tag)
{
    m_tag = tag;
    m_ctx = context_id;
    m_was = current;
    if (context_id == CHW::IMM_CTX_ID)
        current = tag;
    s_tag[tag].draws.fetch_add(1, std::memory_order_relaxed);
    if (SSlot* S = s_open)
    {
        const u32 i = S->used.fetch_add(1, std::memory_order_relaxed);
        if (i < PAIRS)
        {
            S->tag[i] = tag;
            m_end = S->ts[i * 2 + 1];
            HW.get_context(context_id)->End(S->ts[i * 2]);
        }
        else
            s_over.fetch_add(1, std::memory_order_relaxed);
    }
    m_t0 = ticks();
}

void scope::close()
{
    s_tag[m_tag].cpu.fetch_add(ticks() - m_t0, std::memory_order_relaxed);
    if (m_end)
        HW.get_context(m_ctx)->End(m_end);
    if (m_ctx == CHW::IMM_CTX_ID)
        current = m_was;
}

void sprites(u8 tag, u32 n, float screens, float m2)
{
    if (!on)
        return;
    s_tag[tag].n += n;
    s_tag[tag].screens += screens;
    s_tag[tag].m2 += m2;
}

void count_draws(u8 tag, u32 n)
{
    if (on)
        s_tag[tag].draws.fetch_add(n, std::memory_order_relaxed);
}

void start(u32 seconds)
{
    if (s_slots)
    {
        Msg("! [cost] still measuring");
        return;
    }
    if (!HW.pDevice || !create())
    {
        release();
        Msg("! [cost] the timer queries could not be made");
        return;
    }
    for (auto& T : s_tag)
    {
        T.cpu = 0;
        T.draws = 0;
        T.gpu = T.gpu_most = T.n = T.screens = T.m2 = 0.0;
    }
    s_over = 0;
    s_lost = s_skipped = s_gpu_frames = 0;
    s_move = 0.0;
    s_frame_ms.clear();
    s_gpu_ms.clear();
    s_frame_ms.reserve(size_t(seconds) * 300);
    s_gpu_ms.reserve(size_t(seconds) * 300);
    s_seconds = seconds;
    s_warm = WARM;
    s_until = 0;
    s_run = true;
    s_rendered = false;
    Msg("~ [cost] measuring for %u s: close the console, keep the view still", seconds);
}

void render_begin()
{
    if (!s_open || s_rendered)
        return;
    s_rendered = true;
    on = true;
    const u32 i = s_open->used.fetch_add(1);
    if (i < PAIRS)
    {
        s_open->tag[i] = nlcCostFrame;
        s_frame_end = s_open->ts[i * 2 + 1];
        s_open->whole = true;
        imm()->End(s_open->ts[i * 2]);
    }
}

void frame_end()
{
    if (!s_open)
        return;
    on = false;
    if (s_frame_end)
        imm()->End(s_frame_end);
    s_frame_end = nullptr;
    imm()->End(s_open->disjoint);
    s_open->closed = Device.dwFrame;
    s_open->waiting = true;
    s_open = nullptr;
}

void presented()
{
    if (!s_slots)
        return;
    const u64 now = ticks();
    if (s_rendered) // the frame just shown was a measured one
    {
        if (s_last)
            s_frame_ms.push_back(float(ms(now - s_last)));
        s_move += nlc_fx().move_ms;
    }
    s_last = now;
    s_rendered = false;

    bool waiting = false;
    for (u32 i = 0; i < SLOTS; ++i)
        if (s_slots[i].waiting && !read(s_slots[i]))
            waiting = true;

    if (s_run)
    {
        if (s_warm)
        {
            --s_warm;
            return;
        }
        if (!s_until)
            s_until = now + u64(double(s_seconds) * 1000.0 / ms(1));
        if (now < s_until)
        {
            for (u32 i = 0; i < SLOTS; ++i)
                if (!s_slots[i].waiting)
                {
                    s_open = &s_slots[i];
                    s_open->used = 0;
                    s_open->whole = false;
                    imm()->Begin(s_open->disjoint);
                    return;
                }
            ++s_skipped;
            return;
        }
        s_run = false;
    }
    if (!waiting)
    {
        report();
        release();
        s_last = 0;
    }
}

void shutdown()
{
    if (s_slots)
        Msg("! [cost] broken off: the renderer was restarted");
    release();
    s_last = 0;
}
} // namespace nlc_cost
