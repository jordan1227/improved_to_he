-- NLC: burning fuel of the flamethrower, a ribbon ( nlc_stream.ps, drawn by r4_rendertarget_phase_nlc_fx.cpp )
function normal		(shader, t_base, t_second, t_detail)
	shader:begin	("particle",	"nlc_stream")
			: sorting	(3, false)
			: blend		(true,blend.one,blend.invsrcalpha)
			: aref 		(false,0)
			: zb 		(true,false)
			: fog		(false)
	shader:dx10texture  ("s_position"	,"$user$position")

	shader:dx10sampler	("smp_nofilter")
end
