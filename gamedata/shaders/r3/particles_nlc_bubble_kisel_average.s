-- NLC: bubbles in the film of Kisel and the fruit punch ( nlc_bubble.ps ), here of a average Kisel; the texture is not used
function normal		(shader, t_base, t_second, t_detail)
	shader:begin	("particle_nlc",	"nlc_bubble_kisel_average")
			: sorting	(3, true) -- after the gloss of the film, which is not sorted
			: blend		(true,blend.one,blend.invsrcalpha)
			: aref 		(false,0)
			: zb 		(false,false)
			: fog		(false)
	shader:dx10texture	("s_base"		,t_base)
	shader:dx10texture  ("s_position"	,"$user$position")
	shader:dx10texture  ("s_fog_map"	,"$user$smap_rain")

	shader:dx10sampler	("smp_base")
	shader:dx10sampler	("smp_nofilter")
end
