-- NLC: the wave a touch sends through the film of Kisel and the fruit punch ( nlc_film_wave.ps )
function normal		(shader, t_base, t_second, t_detail)
	shader:begin	("nlc_film",	"nlc_film_wave")
			: sorting	(3, true) -- after the gloss of the film, which is not sorted
			: blend		(true,blend.one,blend.one)
			: aref 		(false,0)
			: zb 		(false,false)
			: fog		(false)
	shader:dx10texture	("s_base"		,t_base)
	shader:dx10texture  ("s_position"	,"$user$position")
	shader:dx10texture  ("s_ssfx_zbuffer"	,"$user$zbuffer")

	shader:dx10sampler	("smp_base")
	shader:dx10sampler	("smp_nofilter")
end
