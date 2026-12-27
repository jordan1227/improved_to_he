-- NLC: the ground of Snezhnaya ( nlc_ice.h ), drawn with the level's decals: before the lighting, into the albedo only
function normal		(shader, t_base, t_second, t_detail)
	shader:begin	("nlc_film",	"nlc_ice")
			: sorting	(3, false)
			: blend		(true,blend.one,blend.invsrcalpha)
			: aref 		(false,0)
			: zb 		(false,false)
			: fog		(false)
			: wmark		(true)
	shader:dx10texture	("s_base"		,t_base)
	shader:dx10texture	("s_ice_noise"	,"fx\\nlc_film_noise")
	shader:dx10texture  ("s_position"	,"$user$position")
	shader:dx10texture  ("s_ssfx_zbuffer"	,"$user$zbuffer")

	shader:dx10sampler	("smp_base")
	shader:dx10sampler	("smp_nofilter")
	shader:dx10color_write_enable(true, true, true, false)
end
