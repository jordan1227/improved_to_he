-- NLC: a hit lights up the burer's shield ( nlc_hit_light.h ); light only, the rings bend the air
function normal		(shader, t_base, t_second, t_detail)
	shader:begin	("nlc_hit_light",	"nlc_hit_light")
			: sorting	(3, false)
			: blend		(true,blend.one,blend.one)
			: aref 		(false,0)
			: zb 		(false,false)
			: fog		(false)
	shader:dx10texture	("s_base"		,t_base)
	shader:dx10texture  ("s_position"	,"$user$position")

	shader:dx10sampler	("smp_base")
	shader:dx10sampler	("smp_nofilter")
end
