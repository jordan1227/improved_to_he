-- NLC: the Greedy's tendrils ( nlc_tendril.ps ), drawn before the forward pass: opaque, they carry the scene behind them themselves
function element_0(shader, t_base, t_second, t_detail)
	shader:begin("nlc_tendril", "nlc_tendril")
		:fog(false)
		:zb(true, true)
		:blend(false, blend.one, blend.zero)
	shader:dx10cullmode(1)
	shader:dx10texture("s_position", "$user$position")
	shader:dx10texture("s_ssfx_zbuffer", "$user$zbuffer")
	shader:dx10texture("s_diffuse", "$user$albedo")
	shader:dx10texture("s_scene", "$user$generic_temp")
	shader:dx10color_write_enable(true, true, true, false)
end
