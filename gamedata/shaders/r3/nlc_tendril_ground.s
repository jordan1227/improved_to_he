-- NLC: the Greedy's ground, before the lighting into albedo and gloss. 0: dead ground and hole, 1: their gloss, 2: the dark under a tendril
local function layer(shader, ps, src, gloss)
	shader:begin("nlc_tendril", ps)
		:fog(false)
		:zb(false, false)
		:blend(true, src, blend.invsrcalpha)
	shader:dx10cullmode(1)
	shader:dx10texture("s_position", "$user$position")
	shader:dx10texture("s_ssfx_zbuffer", "$user$zbuffer")
	shader:dx10color_write_enable(not gloss, not gloss, not gloss, gloss)
end

function element_0(shader, t_base, t_second, t_detail)
	layer(shader, "nlc_tendril_hole", blend.one, false)
end

function element_1(shader, t_base, t_second, t_detail)
	layer(shader, "nlc_tendril_gloss", blend.zero, true)
end

function element_2(shader, t_base, t_second, t_detail)
	layer(shader, "nlc_tendril_strip", blend.one, false)
end
