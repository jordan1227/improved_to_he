-- NLC: hand status pods (docs/HAND_STATUS_DESIGN.md 3.4 d). Same state as hud_p3d.s: depth tested against the
-- HUD depth, no depth write, alpha blend, alpha channel untouched. UI statics use it as shader="hud\hand_status".
function normal		(shader, t_base, t_second, t_detail)
	shader:begin	("hud_hand_status","hud_hand_status")
			: fog		(false)
			: zb 		(true,false)
			: blend		(true,blend.srcalpha,blend.invsrcalpha)
			: dx10color_write_enable( true, true, true, false)
	shader:dx10texture	("s_base", t_base)
	shader:dx10sampler	("smp_base")
end
