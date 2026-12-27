-- NLC: psy phantoms ( docs/ANOMALY_VISUALS_DESIGN.md 5.35, r4_rendertarget_phase_nlc_lens.cpp )

-- the picture a phantom is in when it goes, without the weapon
function element_0(shader, t_base, t_second, t_detail)
	shader:begin("stub_screen_space", "nlc_ghost_keep")
		:fog(false)
		:zb(false, false)
	shader:dx10texture("s_position", "$user$position")
	shader:dx10texture("s_world", "$user$ssfx_pos_world")
	shader:dx10texture("s_image", "$user$postprocess0")
	shader:dx10texture("s_albedo", "$user$nlc_ghost_albedo")

	shader:dx10sampler("smp_nofilter")
	shader:dx10sampler("smp_rtlinear")
end

-- it slips out of its own shape, for the one with a good psy mask
function element_1(shader, t_base, t_second, t_detail)
	shader:begin("stub_screen_space", "nlc_ghost_tell")
		:fog(false)
		:zb(false, false)
	shader:dx10texture("s_position", "$user$position")
	shader:dx10texture("s_world", "$user$ssfx_pos_world")
	shader:dx10texture("s_image", "$user$postprocess0")

	shader:dx10sampler("smp_nofilter")
	shader:dx10sampler("smp_rtlinear")
end

-- what is left of it, from picture 0
function element_2(shader, t_base, t_second, t_detail)
	shader:begin("stub_screen_space", "nlc_ghost")
		:fog(false)
		:zb(false, false)
	shader:dx10texture("s_position", "$user$position")
	shader:dx10texture("s_world", "$user$ssfx_pos_world")
	shader:dx10texture("s_image", "$user$postprocess0")
	shader:dx10texture("s_old0", "$user$nlc_ghost_0")

	shader:dx10sampler("smp_nofilter")
	shader:dx10sampler("smp_rtlinear")
end

-- what is left of it, from picture 1
function element_3(shader, t_base, t_second, t_detail)
	shader:begin("stub_screen_space", "nlc_ghost")
		:fog(false)
		:zb(false, false)
	shader:dx10texture("s_position", "$user$position")
	shader:dx10texture("s_world", "$user$ssfx_pos_world")
	shader:dx10texture("s_image", "$user$postprocess0")
	shader:dx10texture("s_old0", "$user$nlc_ghost_1")

	shader:dx10sampler("smp_nofilter")
	shader:dx10sampler("smp_rtlinear")
end

-- what is left of it, from picture 2
function element_4(shader, t_base, t_second, t_detail)
	shader:begin("stub_screen_space", "nlc_ghost")
		:fog(false)
		:zb(false, false)
	shader:dx10texture("s_position", "$user$position")
	shader:dx10texture("s_world", "$user$ssfx_pos_world")
	shader:dx10texture("s_image", "$user$postprocess0")
	shader:dx10texture("s_old0", "$user$nlc_ghost_2")

	shader:dx10sampler("smp_nofilter")
	shader:dx10sampler("smp_rtlinear")
end

-- what is left of it, from picture 3
function element_5(shader, t_base, t_second, t_detail)
	shader:begin("stub_screen_space", "nlc_ghost")
		:fog(false)
		:zb(false, false)
	shader:dx10texture("s_position", "$user$position")
	shader:dx10texture("s_world", "$user$ssfx_pos_world")
	shader:dx10texture("s_image", "$user$postprocess0")
	shader:dx10texture("s_old0", "$user$nlc_ghost_3")

	shader:dx10sampler("smp_nofilter")
	shader:dx10sampler("smp_rtlinear")
end
