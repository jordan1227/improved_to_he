#pragma once

// NLC: animation view lock (docs/ANIM_VIEW_LOCK_DESIGN.md).
// While a scripted animation holds the actor (knife harvest, match strike), the camera may look around inside soft
// limits around an anchor, and the hands stay on the anchor:
//   camera yaw/pitch = anchor + offset (offset: the player's mouse, soft-limited per profile)
//   HUD basis        = anchor, FOV-corrected so the anchor point keeps its screen pixel under both projections
// Angles use the first-eye camera convention: yaw = -dir.getH(), pitch = -dir.getP() (positive pitch looks down).
// Profiles: [view_lock_*] sections (config/misc/view_lock.ltx). One lock at a time; begin() replaces a running one.

class CActor;
struct SCamEffectorInfo;

namespace nlc_view_lock
{
// Lua (level.nlc_view_lock_*)
bool begin(LPCSTR profile);
void look_at(const Fvector& point, u32 ms, float pitch_offset_deg);
bool look_at_bone(u16 object_id, LPCSTR bone, u32 ms, float pitch_offset_deg);
// The bone whose name contains one of the comma-separated tokens (case-insensitive) nearest to the view ray, within
// 4 m; returns its name, "" when no bone matches (then nothing changes).
LPCSTR look_at_part(u16 object_id, LPCSTR tokens, u32 ms, float pitch_offset_deg);
void end(LPCSTR reason);
bool active();
float offset_angle(); // radians, length of the (yaw, pitch) offset
Fvector anchor_dir(); // horizontal unit vector of the anchor heading
void set_hud_fov_k(float k, u32 ms); // transient HUD FOV multiplier, never persisted

// engine hooks
bool allows_look(); // Level_input.cpp: mouse moves pass level.disable_input()
void on_look(float yaw_delta, float pitch_delta); // ActorInput.cpp: replaces the camera Move while active
float hud_look_share(); // ActorInput.cpp: share of mouse look the HUD inertia still sees (1 - HUD anchor)
void frame(CActor* A); // ActorCameras.cpp cam_Update, before the first-eye camera update
float hud_fov_k(); // ActorCameras.cpp, multiplies psHUD_FOV
void hud_basis(SCamEffectorInfo& hud, float cam_fov_deg); // ActorEffector.cpp, before the HUD-affecting effectors
void reset(LPCSTR reason); // actor net_Destroy
} // namespace nlc_view_lock
