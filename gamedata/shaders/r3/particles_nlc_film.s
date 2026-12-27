-- NLC: the wet film of Kisel and the fruit punch ( nlc_film.h ), drawn with the level's decals: before the lighting, into albedo and gloss
function normal		(shader, t_base, t_second, t_detail)
	shader:begin	("nlc_film",	"nlc_film")
			: sorting	(3, false)
			: blend		(true,blend.one,blend.invsrcalpha)
			: aref 		(false,0)
			: zb 		(false,false)
			: fog		(false)
			: wmark		(true)
	shader:dx10texture	("s_base"		,t_base)
	shader:dx10texture  ("s_position"	,"$user$position")
	shader:dx10texture  ("s_ssfx_zbuffer"	,"$user$zbuffer")

	shader:dx10sampler	("smp_base")
	shader:dx10sampler	("smp_nofilter")
	shader:dx10color_write_enable(true, true, true, true)
end
