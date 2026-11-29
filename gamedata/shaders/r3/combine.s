function element_0(shader, t_base, t_second, t_detail)
	shader:begin("stub_screen_space", "combine_1")
		:fog(false)
		:zb(false, false)
		:blend(true, blend.invsrcalpha,blend.srcalpha)
		:dx10stencil(true, cmp_func.lessequal, 255, 0, stencil_op.keep, stencil_op.keep, stencil_op.keep)
		:dx10stencil_ref(1)
	shader:dx10texture("s_position", "$user$position")
	shader:dx10texture("s_diffuse", "$user$albedo")
	shader:dx10texture("s_accumulator", "$user$accum")
	shader:dx10texture("env_s0", "$user$env_s0")
	shader:dx10texture("env_s1", "$user$env_s1")
	shader:dx10texture("sky_s0", "$user$sky0")
	shader:dx10texture("sky_s1", "$user$sky1")
	-- NLC: fog colour from the sky ( ssfx_fog_atmo.h )
	shader:dx10texture("s_fog_sky0", "$user$sky0")
	shader:dx10texture("s_fog_sky1", "$user$sky1")
	shader:dx10texture("s_fog_map", "$user$smap_rain") -- NLC .201: view-ray sky-access gate
	shader:dx10texture("s_fog_bg", "$user$nlc_sky_bg") -- NLC .237: drawn sky + clouds, fog colour ( SSFX_FOG_BG )
	-- NLC: SSS 23 temporal AO / IL results ( ignored when the shader does not use them )
	shader:dx10texture("s_ssfx_ao", "$user$ssfx_ao_a")
	shader:dx10texture("s_ssfx_il", "$user$ssfx_il_a")
	shader:dx10texture("s_ssfx_il_local", "$user$ssfx_il_local_a") -- NLC .206: local-light bounce

	jitter.jitter(shader)

	shader:dx10sampler("smp_base")
	shader:dx10sampler("smp_nofilter")
	shader:dx10sampler("smp_material")
	shader:dx10sampler("smp_rtlinear")
end

function element_1(shader, t_base, t_second, t_detail)
	shader:begin("stub_screen_space", "combine_distort")
		:fog(false)
		:zb(false, false)
	shader:dx10texture("s_position", "$user$position")
	shader:dx10texture("s_image", "$user$generic0")
	shader:dx10texture("s_distort", "$user$generic1")

	shader:dx10sampler("smp_nofilter")
	shader:dx10sampler("smp_rtlinear")
end

function element_2(shader, t_base, t_second, t_detail)
	shader:begin("stub_screen_space", "combine_tonemap")
		:fog(false)
		:zb(false, false)
	shader:dx10texture("s_position", "$user$position")
	shader:dx10texture("s_diffuse", "$user$albedo")
	shader:dx10texture("s_accumulator", "$user$accum")
	shader:dx10texture("s_image", "$user$generic0")
	shader:dx10texture("s_tonemap", "$user$tonemap")

	shader:dx10sampler("smp_nofilter")
	shader:dx10sampler("smp_material")
	shader:dx10sampler("smp_rtlinear")
end

function element_3(shader, t_base, t_second, t_detail)
	shader:begin("stub_screen_space", "combine_2_naa")
		:fog(false)
		:zb(false, false)
	shader:dx10texture("s_mblur_velocity", "$user$velocity") -- NLC: per-object motion blur
	shader:dx10texture("s_position", "$user$position")
	shader:dx10texture("s_fog_map", "$user$smap_rain") -- NLC .205b: old IL fade by the view-ray fog gate
	shader:dx10texture("s_image", "$user$postprocess0")
	shader:dx10texture("s_bloom", "$user$bloom1")
	shader:dx10texture("s_ssfx_bloom", "$user$ssfx_bloom1")

	shader:dx10texture("s_mask_flare_1", "$user$SunShaftsMaskSmoothed")
	shader:dx10texture("s_mask_flare_2", "$user$sun_shafts1")
	shader:dx10texture("s_flares", "$user$flares")
	shader:dx10texture("s_nlc_bleed_noise", "fx\\nlc_bleed_noise") -- NLC: bleeding film noise (nlc_bleed.h)
	shader:dx10texture("s_noise", "fx\\blue_noise") --Simp: юзается в effects_flare.h!

	shader:dx10sampler("smp_nofilter")
	shader:dx10sampler("smp_rtlinear")
	shader:dx10sampler("smp_linear")
end
