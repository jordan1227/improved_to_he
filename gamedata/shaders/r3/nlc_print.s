-- NLC: prints out of a Kisel ( docs/ANOMALY_VISUALS_DESIGN.md 5.36 ), CRenderTarget::phase_nlc_prints. Over the lit scene, premultiplied
function element_0(shader, t_base, t_second, t_detail)
	shader:begin("nlc_tendril", "nlc_print")
		:fog(false)
		:zb(false, false)
		:blend(true, blend.one, blend.invsrcalpha)
	shader:dx10cullmode(1)
	shader:dx10texture("s_position", "$user$position")
	shader:dx10texture("s_ssfx_zbuffer", "$user$zbuffer")
	shader:dx10color_write_enable(true, true, true, false)
end
