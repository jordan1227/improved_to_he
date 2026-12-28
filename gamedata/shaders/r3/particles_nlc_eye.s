-- NLC: the aura of a hidden fire poltergeist and its fireballs ( nlc_eye.ps ), premultiplied: it darkens and shines
function normal		(shader, t_base, t_second, t_detail)
	shader:begin	("particle_nlc",	"nlc_eye")
			: sorting	(3, false)
			: blend		(true,blend.one,blend.invsrcalpha)
			: aref 		(false,0)
			: zb 		(true,false)
			: fog		(false)
	shader:dx10texture  ("s_position"	,"$user$position")
	shader:dx10texture  ("s_fog_map"	,"$user$smap_rain")

	shader:dx10sampler	("smp_nofilter")
end
