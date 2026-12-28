-- NLC: flames and embers on the sleeves of the player ( nlc_fire_hud.ps, drawn by r4_rendertarget_phase_nlc_fx.cpp ), else as particles_nlc_fire_day.s
function normal		(shader, t_base, t_second, t_detail)
	shader:begin	("particle",	"nlc_fire_hud")
			: sorting	(3, false)
			: blend		(true,blend.one,blend.invsrcalpha)
			: aref 		(false,0)
			: zb 		(true,false)
			: fog		(false)
	shader:dx10texture	("s_base"		,t_base)

	shader:dx10sampler	("smp_base")
end
