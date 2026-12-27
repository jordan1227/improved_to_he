-- NLC: Flytrap and Matrix ( docs/ANOMALY_VISUALS_DESIGN.md 5.32 ), CRenderTarget::phase_nlc_lens
function element_0(shader, t_base, t_second, t_detail)
	shader:begin("stub_screen_space", "nlc_lens")
		:fog(false)
		:zb(false, false)
	shader:dx10texture("s_position", "$user$position")
	shader:dx10texture("s_image", "$user$postprocess0")
	shader:dx10texture("s_old0", "$user$nlc_lens_0")
	shader:dx10texture("s_old1", "$user$nlc_lens_1")
	shader:dx10texture("s_old2", "$user$nlc_lens_2")

	shader:dx10sampler("smp_nofilter")
	shader:dx10sampler("smp_rtlinear")
end

-- one older picture for it
function element_1(shader, t_base, t_second, t_detail)
	shader:begin("stub_screen_space", "nlc_lens_keep")
		:fog(false)
		:zb(false, false)
	shader:dx10texture("s_position", "$user$position")
	shader:dx10texture("s_image", "$user$postprocess0")

	shader:dx10sampler("smp_nofilter")
	shader:dx10sampler("smp_rtlinear")
end
