-- NLC: a hidden poltergeist senses the player ( nlc_sense.ps, CRenderTarget::phase_nlc_sense )
function element_0(shader, t_base, t_second, t_detail)
	shader:begin("stub_screen_space", "nlc_sense")
		:fog(false)
		:zb(false, false)
	shader:dx10texture("s_image", "$user$postprocess0")

	shader:dx10sampler("smp_nofilter")
	shader:dx10sampler("smp_rtlinear")
end
