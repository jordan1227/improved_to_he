-- NLC: the burer's wave ( nlc_front.h )
function normal		(shader, t_base, t_second, t_detail)
	shader:begin	("nlc_front",	"nlc_front")
			: sorting	(3, false)
			: blend		(true,blend.one,blend.one)
			: aref 		(false,0)
			: zb 		(false,false)
			: fog		(false)
			: distort 	(true)
	shader:dx10texture	("s_base"		,t_base)
	shader:dx10texture  ("s_position"	,"$user$position")

	shader:dx10sampler	("smp_base")
	shader:dx10sampler	("smp_nofilter")
end

function l_special	(shader, t_base, t_second, t_detail)
	shader:begin	("nlc_front",	"nlc_front_distort")
			: sorting	(3, false)
			: blend		(true,blend.srcalpha,blend.invsrcalpha)
			: zb 		(false,false)
			: fog		(false)
			: distort 	(true)
	shader:dx10texture	("s_base"		,t_base)
	shader:dx10texture  ("s_position"	,"$user$position")

	shader:dx10sampler	("smp_base")
	shader:dx10sampler	("smp_nofilter")
end
