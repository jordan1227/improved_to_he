-- NLC: cold fog ( nlc_cold.ps ): lit by the weather and the torch as particles\blend, no glow
function normal		(shader, t_base, t_second, t_detail)
	shader:begin	("particle_nlc",	"nlc_cold")
			: sorting	(3, false)
			: blend		(true,blend.srcalpha,blend.invsrcalpha)
			: aref 		(false,0)
			: zb 		(false,false)
			: fog		(false)
	shader:dx10texture	("s_base"		,t_base)
	shader:dx10texture  ("s_position"	,"$user$position")
	shader:dx10texture  ("s_fog_map"	,"$user$smap_rain")

	shader:dx10sampler	("smp_base")
	shader:dx10sampler	("smp_nofilter")
end
