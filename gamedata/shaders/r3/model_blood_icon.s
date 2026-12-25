local tex_env0	= "$user$sky0"
local tex_env1	= "$user$sky1"

function normal   (shader, t_base, t_second, t_detail)
	  shader:begin	("model_def_lplanes","model_blood_icon")
      : fog         (false)
      : zb          (true,false)
      : blend       (true,blend.srcalpha,blend.one)
      : aref        (true,0)
      : sorting     (2, true)
      : scope_pass  (true)
	shader:dx10texture	("s_base",	t_base)
	shader:dx10texture("s_he_psy", "act\\watch\\icon_thirst2")
	shader:dx10texture("s_he_injury", "act\\watch\\icon_injury") -- NLC: limb injury figure
	shader:dx10texture("s_he_rad", "shaders\\watch\\he_radiation_digits") -- NLC: page 2 (he_watch_common.h)
	shader:dx10texture("s_he_body", "act\\watch\\icon_body")
	shader:dx10texture	("s_nlc_face",	"act\\watch\\nlc_face") -- NLC: the redesigned face (nlc_watch_face.h)
	shader:dx10sampler	("smp_base")
	shader:dx10sampler	("smp_nofilter")
end
