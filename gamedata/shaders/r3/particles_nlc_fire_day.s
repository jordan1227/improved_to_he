-- NLC: flames of the poltergeists ( nlc_fire_day.ps ), premultiplied, as particles_nlc_fire.s
function normal		(shader, t_base, t_second, t_detail)
	shader:begin	("particle",	"nlc_fire_day")
			: sorting	(3, false)
			: blend		(true,blend.one,blend.invsrcalpha)
			: aref 		(false,0)
			: zb 		(true,false)
			: fog		(false)
	shader:dx10texture	("s_base"		,t_base)
	shader:dx10texture  ("s_position"	,"$user$position")

	shader:dx10sampler	("smp_base")
	shader:dx10sampler	("smp_nofilter")
end
