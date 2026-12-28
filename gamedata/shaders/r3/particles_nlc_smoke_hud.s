-- NLC: smoke off the sleeves of the player ( nlc_smoke_hud.ps, drawn by r4_rendertarget_phase_nlc_fx.cpp )
function normal		(shader, t_base, t_second, t_detail)
	shader:begin	("nlc_smoke_hud",	"nlc_smoke_hud")
			: sorting	(3, false)
			: blend		(true,blend.srcalpha,blend.invsrcalpha)
			: aref 		(false,0)
			: zb 		(true,false)
			: fog		(false)
	shader:dx10texture	("s_base"		,t_base)
	shader:dx10texture  ("s_fog_map"	,"$user$smap_rain")

	shader:dx10sampler	("smp_base")
end
