-- NLC ( SSS 24, docs/SSS24_UPGRADE_DESIGN.md 3.6 ): rain ripple simulation ( r4_rendertarget_phase_ssfx.cpp,
-- phase_ssfx_pre_gbuffer ). Two simulation steps per frame ( ping-pong ), then the normal map read by nlc_ripples.h

-- Step A: $user$ssfx_rain_ripples_prev -> $user$ssfx_rain_ripples
function element_0(shader, t_base, t_second, t_detail)
	shader:begin("stub_screen_space", "ssfx_rain_ripples")
		:fog(false)
		:zb(false, false)
	shader:dx10texture("ripples_prev", "$user$ssfx_rain_ripples_prev")
	shader:dx10sampler("smp_base")
	shader:dx10sampler("smp_nofilter")
end

-- Step B: $user$ssfx_rain_ripples -> $user$ssfx_rain_ripples_prev
function element_1(shader, t_base, t_second, t_detail)
	shader:begin("stub_screen_space", "ssfx_rain_ripples")
		:fog(false)
		:zb(false, false)
	shader:dx10texture("ripples_prev", "$user$ssfx_rain_ripples")
	shader:dx10sampler("smp_base")
	shader:dx10sampler("smp_nofilter")
end

-- Normal map: $user$ssfx_rain_ripples_prev -> $user$ssfx_rain_ripples
function element_2(shader, t_base, t_second, t_detail)
	shader:begin("stub_screen_space", "ssfx_rain_ripples_build")
		:fog(false)
		:zb(false, false)
	shader:dx10texture("ripples", "$user$ssfx_rain_ripples_prev")
	shader:dx10sampler("smp_base")
end
