#pragma once

class IKinematics;
class IKinematicsAnimated;
class IParticleCustom;
struct vis_data;

class IRenderVisual
{
public:
    virtual ~IRenderVisual() { ; }

    virtual vis_data& getVisData() = 0;
    virtual u32 getType() = 0;

    virtual shared_str getDebugName() const = 0;
    virtual shared_str getDebugInfo() const = 0;

    virtual void MarkAsHot(bool is_hot){};

    // NLC ( docs/ANOMALY_VISUALS_DESIGN.md 5.15 ): the parts of this model get shaders with holes that grow ( IRenderable::nlc_eaten ), 0 = as they were
    enum : u32
    {
        nlcWhole = 0,
        nlcEatenFlesh,
        nlcEatenBones,
        nlcGone, // a poltergeist that shows or hides its body ( nlc_gone_deffer.h )
        nlcFrosted, // rime that follows the cold ( nlc_frosted.h ); parts without such a shader stay as they are
        nlcWet, // Kisel's film ( nlc_wet_deffer.h ), the same way
        nlcBurnt, // soot on his hands, its edge glows ( nlc_burnt_deffer.h, nlc_burnt_glow.ps ), the same way
        nlcCut, // a mutant without the part that was cut off: raw flesh there ( nlc_cut_deffer.h ), the same way
    };
    virtual void nlc_set_eaten(u32 kind) {}

    virtual IKinematics* dcast_PKinematics() { return nullptr; }
    virtual IKinematicsAnimated* dcast_PKinematicsAnimated() { return nullptr; }
    virtual IParticleCustom* dcast_ParticleCustom() { return nullptr; }

    bool ignore_optimization{false};
};