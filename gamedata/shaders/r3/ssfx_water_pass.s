-- NLC: SSS 23 water passes ( r4_rendertarget_phase_ssfx.cpp, phase_ssfx_water )

-- Reflection prepass: water geometry into $user$ssfx_water_a ( reduced size, no depth buffer )
function element_0(shader, t_base, t_second, t_detail)
	shader:begin("water_regular", "ssfx_water_ssr")
		:fog(false)
		:zb(false, false)
	shader:dx10texture("s_position", "$user$position")
	shader:dx10texture("s_rimage", "$user$generic_temp")
	shader:dx10texture("sky_s0", "$user$sky0")
	shader:dx10texture("sky_s1", "$user$sky1")
	shader:dx10texture("s_fog_bg", "$user$nlc_sky_bg") -- SSS24 9.17: drawn sky + clouds for the sky reflection
	shader:dx10texture("s_bluenoise", "fx\\blue_noise")
	shader:dx10texture("s_ssfx_velocity", "$user$velocity")
	shader:dx10texture("s_ssfx_zbuffer", "$user$zbuffer")
	shader:dx10texture("s_ssfx_water_history", "$user$ssfx_water")
	shader:dx10texture("s_fog_map", "$user$smap_rain") -- NLC .205b: fog fade by the view-ray gate
	shader:dx10texture("s_ssfx_scene_prev", "$user$ssfx_scene_prev") -- NLC .209: last frame's finished scene
	shader:dx10texture("s_prev_pos", "$user$ssfx_prev_pos") -- .209: its disocclusion test ( unbound = current scene )
	shader:dx10sampler("smp_base")
	shader:dx10sampler("smp_linear")
	shader:dx10sampler("smp_nofilter")
	shader:dx10sampler("smp_rtlinear")
end

-- Blur, pass 1 ( a -> b )
function element_1(shader, t_base, t_second, t_detail)
	shader:begin("stub_screen_space", "ssfx_water_blur")
		:fog(false)
		:zb(false, false)
	shader:dx10texture("water_buffer", "$user$ssfx_water_a")
	shader:dx10sampler("smp_rtlinear")
end

-- Blur, pass 2 ( b -> a )
function element_2(shader, t_base, t_second, t_detail)
	shader:begin("stub_screen_space", "ssfx_water_blur")
		:fog(false)
		:zb(false, false)
	shader:dx10texture("water_buffer", "$user$ssfx_water_b")
	shader:dx10sampler("smp_rtlinear")
end

-- NLC ( SSS 24 ): generated waves into $user$ssfx_water_waves_tmp ( height, caustics; 256 x 256 )
function element_3(shader, t_base, t_second, t_detail)
	shader:begin("stub_screen_space", "ssfx_water_waves")
		:fog(false)
		:zb(false, false)
end

-- NLC ( SSS 24 ): their normals into $user$ssfx_water_waves ( mips generated after ); water_n0 = the SSS 24 water_normal
function element_4(shader, t_base, t_second, t_detail)
	shader:begin("stub_screen_space", "ssfx_water_waves_build")
		:fog(false)
		:zb(false, false)
	shader:dx10texture("water_waves", "$user$ssfx_water_waves_tmp")
	shader:dx10texture("water_n0", "fx\\ssfx_water_normal")
	shader:dx10sampler("smp_linear")
end
