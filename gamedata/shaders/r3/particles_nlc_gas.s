-- NLC: gas over the fruit punch ( nlc_gas.ps ): nlc_cold and the light of the pool from below
function normal		(shader, t_base, t_second, t_detail)
	shader:begin	("particle_nlc",	"nlc_gas")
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
