#pragma once
#include "../../../xr_3da/nlc_fx.h"

// NLC: what single effects cost, in the normal exe. Console: r_nlc_cost <seconds>, then one block "~ [cost]" in the log.
// Every tagged draw lies between two timestamp queries in its own command list; a frame's queries are read some frames later, nothing waits.
// Off: one test of a bool per draw. Tags: IRenderable::nlc_cost, IRender_Light::nlc_cost, or given by the pass

namespace nlc_cost
{
extern bool on; // this frame is measured
extern u8 current; // tag of the draw on the immediate context now ( CParticleEffect::Render counts its sprites by it )

void start(u32 seconds); // console
void render_begin(); // CRender::Render, a real frame of the level
void frame_end(); // before Present
void presented(); // after Present
void shutdown(); // device or renderer goes

void sprites(u8 tag, u32 n, float screens, float m2); // immediate context; screens: their area, 1 = the whole screen, laid over one another and not cut at its edges
void count_draws(u8 tag, u32 n);

class scope
{
public:
    scope(u32 context_id, u8 tag)
    {
        if (on && tag)
            open(context_id, tag);
    }
    ~scope()
    {
        if (m_tag)
            close();
    }
    scope(const scope&) = delete;
    scope& operator=(const scope&) = delete;

private:
    void open(u32 context_id, u8 tag);
    void close();
    ID3D11Query* m_end{};
    u64 m_t0{};
    u32 m_ctx{};
    u8 m_tag{}, m_was{};
};
} // namespace nlc_cost
