-- NLC: bent air of the poltergeists ( nlc_fx_bend.ps ), only into the buffer of distortions
function normal		(shader, t_base, t_second, t_detail)
	shader:begin	("particle",	"nlc_fx_bend")
			: sorting	(3, false)
			: blend		(true,blend.srcalpha,blend.invsrcalpha)
			: aref 		(false,0)
			: zb 		(true,false)
			: fog		(false)
	shader:dx10texture	("s_base"		,t_base)
	shader:dx10texture  ("s_position"	,"$user$position")

	shader:dx10sampler	("smp_base")
	shader:dx10sampler	("smp_nofilter")
end
