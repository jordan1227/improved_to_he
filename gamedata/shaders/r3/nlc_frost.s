-- NLC: ice on the mask, or frost at the edge of sight without one ( nlc_frost.ps, CRenderTarget::phase_nlc_frost )
function element_0(shader, t_base, t_second, t_detail)
	shader:begin("stub_screen_space", "nlc_frost")
		:fog(false)
		:zb(false, false)
	shader:dx10texture("s_image", "$user$postprocess0")
	shader:dx10texture("s_blur_8", "$user$blur_8")
	shader:dx10texture("s_ice_glass", "fx\\nlc_ice_glass")
	shader:dx10texture("s_ice_visor", "fx\\nlc_ice_visor")

	shader:dx10sampler("smp_nofilter")
	shader:dx10sampler("smp_rtlinear")
end
