-- NLC: particles_nlc_beam.s over the hands of the player ( nlc_beam_hud.ps, drawn by r4_rendertarget_phase_nlc_fx.cpp )
function normal		(shader, t_base, t_second, t_detail)
	shader:begin	("particle",	"nlc_beam_hud")
			: sorting	(3, false)
			: blend		(true,blend.one,blend.one)
			: aref 		(false,0)
			: zb 		(true,false)
			: fog		(false)
end
