-- NLC: hand status pods, tuning view (sivol_hand_status.show(true)): hud_hand_status.s without the depth test, so
-- pods placed inside the arm are still visible while the anchor offset is tuned.
function normal		(shader, t_base, t_second, t_detail)
	shader:begin	("hud_hand_status","hud_hand_status")
			: fog		(false)
			: zb 		(false,false)
			: blend		(true,blend.srcalpha,blend.invsrcalpha)
			: dx10color_write_enable( true, true, true, false)
	shader:dx10texture	("s_base", t_base)
	shader:dx10sampler	("smp_base")
end
