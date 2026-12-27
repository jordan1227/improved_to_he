#pragma once
#include "../../../../Include/xrRender/Kinematics.h"
#include "../../../../Include/xrRender/RenderVisual.h"
#include "../../../../xr_3da/IRenderable.h"
#include "PhysicsShell.h"
#include "PHCollideValidator.h"
#include "xrserver_objects_alife.h"
#include "ai_space.h"
#include "game_graph.h"
#include "ai_object_location.h"
#include "nlc_crumble.h"

// NLC ( docs/ANOMALY_VISUALS_DESIGN.md 5.15, 5.21 F ): a dead mutant or stalker that Kisel or the fruit punch dissolves. Holes grow from the ground
// upwards and the body sinks, a skeleton of the species ( key nlc_eaten_skeleton ) slumps underneath and crumbles last: a real one
// ( ph_skeleton_object, it finds this body by its name and goes on by itself ), or a drawn one if that does not come in time.
// The zone moves it on ( CCustomMonster::nlc_eat_step ) and removes the body at the end.
class CNlcEatenBody
{
public:
    CNlcEatenBody(CObject& body, LPCSTR skeleton, float seconds, bool pose, bool dry = false) : m_pose(pose), m_dry(dry), m_body(body), m_visual(body.Visual()), m_body_holder(smart_cast<CPhysicsShellHolder*>(&body)), m_time(std::max(seconds, 1.f))
    {
        const Fvector P = body.Position();
        collide::rq_result rq;
        m_ground.set(P.x, P.y - 0.2f, P.z);
        m_up.set(0.f, 1.f, 0.f);
        if (Level().ObjectSpace.RayPick(Fvector{P.x, P.y + 0.6f, P.z}, Fvector{0.f, -1.f, 0.f}, 3.f, collide::rqtStatic, rq, &body))
        {
            m_ground.y = P.y + 0.6f - rq.range;
            if (!rq.O && rq.element >= 0)
            {
                const CDB::TRI* T = Level().ObjectSpace.GetStaticTris() + rq.element;
                const Fvector* V = Level().ObjectSpace.GetStaticVerts();
                m_up.mknormal(V[T->verts[0]], V[T->verts[1]], V[T->verts[2]]);
                if (m_up.y < 0.f)
                    m_up.invert();
                if (m_up.y < 0.6f)
                    m_up.set(0.f, 1.f, 0.f);
            }
        }
        if (skeleton && *skeleton)
        {
            m_bones = ::Render->model_Create(skeleton);
            m_bones_name = skeleton;
            place_bones();
        }
        if (m_visual)
            m_visual->nlc_set_eaten(IRenderVisual::nlcEatenFlesh);
        if (m_bones)
            m_bones->nlc_set_eaten(IRenderVisual::nlcEatenBones);
    }
    CNlcEatenBody(const CNlcEatenBody&) = delete;
    CNlcEatenBody& operator=(const CNlcEatenBody&) = delete;
    ~CNlcEatenBody()
    {
        if (m_visual && m_visual == m_body.Visual())
            m_visual->nlc_set_eaten(IRenderVisual::nlcWhole);
        if (m_bones)
            ::Render->model_Delete(m_bones); // whole again in CKinematics::Depart
    }

    // false = nothing is left of it
    bool step(float dt)
    {
        m_at += dt / m_time;
        if (m_bones && !m_asked && m_at >= 0.20f)
        {
            m_asked = true;
            spawn_bones();
        }
        auto part = [this](float a, float b) { return std::clamp((m_at - a) / (b - a), 0.f, 1.f); };
        m_flesh_gone = part(0.09f, m_bones_name.size() ? 0.59f : 0.92f);
        m_bones_gone = !m_bones ? 1.f : m_at < 0.5f ? 1.f - part(SHOW, SHOWN) : part(CRUMBLE, GONE);
        return m_at < 1.f;
    }

    float flesh_gone() const { return m_flesh_gone; }
    float at() const { return m_at; } // 0 .. 1
    const Fvector& ground() const { return m_ground; }

    // the real bones are there: they get the moments of the drawn ones, a nudge, and do not collide with the body around them
    bool take(CPhysicsShellHolder& bones, SNlcCrumble& c)
    {
        CPhysicsShell* shell = bones.PPhysicsShell();
        if (!m_bones || !m_asked || m_at > 0.31f || !shell)
            return false;
        const u32 now = Device.dwTimeGlobal;
        auto when = [&](float at) { return now + u32(std::max(at - m_at, 0.f) * m_time * 1000.f); };
        c.show_from = when(SHOW);
        c.show_to = when(SHOWN);
        c.gone_from = when(CRUMBLE);
        c.gone_to = when(GONE);
        c.ground = m_ground.y;

        const CGID group = CPHCollideValidator::RegisterGroup();
        shell->RegisterToCLGroup(group);
        const bool posed = m_pose && lay_as_body(*shell);
        Fvector v{};
        if (CPhysicsShell* body = m_body_holder ? m_body_holder->PPhysicsShell() : nullptr)
        {
            body->RegisterToCLGroup(group);
            body->get_LinearVel(v);
        }
        const float a = ::Random.randF(0.f, PI_MUL_2);
        const float push = posed ? 0.25f : 0.4f, turn = posed ? 0.3f : 0.8f;
        v.add(Fvector{push * _cos(a), posed ? 0.f : -0.6f, push * _sin(a)});
        shell->set_LinearVel(v);
        shell->set_AngularVel(Fvector{::Random.randFs(turn), ::Random.randFs(turn), ::Random.randFs(turn)});

        ::Render->model_Delete(m_bones);
        m_bones = nullptr;
        m_bones_gone = 1.f;
        return true;
    }

    void share(float& packed, float& ground) const
    {
        packed = (m_dry ? 1000.f : 0.f) + floorf(m_bones_gone * 100.f + 0.5f) + m_flesh_gone * 0.99f; // nlc_eaten.h takes it apart
        ground = m_ground.y;
    }

    void render(u32 context_id, IRenderable* root) const
    {
        if (m_flesh_gone < 1.f && m_visual)
        {
            // it sinks into the film: squeezed towards the ground to half its height
            const float k = 1.f - (m_dry ? 0.15f : 0.52f) * m_flesh_gone; // dry it falls in only a little
            Fmatrix squeeze, M;
            squeeze.identity();
            squeeze._22 = k;
            squeeze._42 = m_ground.y * (1.f - k);
            M.mul_43(squeeze, m_body.XFORM());
            ::Render->add_Visual(context_id, root, m_visual, M);
            m_visual->getVisData().hom_frame = Device.dwFrame;
        }
        if (m_bones && m_bones_gone < 1.f)
        {
            Fmatrix M = m_bones_at;
            ::Render->add_Visual(context_id, root, m_bones, M);
        }
    }

private:
    static constexpr float SHOW = 0.24f, SHOWN = 0.33f, CRUMBLE = 0.61f, GONE = 0.99f; // of the bones

    // 5.12b: the real bones of a human take the pose of the body: each one turns as the body's bone has turned since it stood, then points where that one
    // points ( the arms of the two models are held differently ). They keep their own lengths, so the joints fit. false = the usual lying one
    bool lay_as_body(CPhysicsShell& shell)
    {
        struct SPair
        {
            LPCSTR bone, body, to, to_body; // to: the next bone of the limb, nullptr = as its parent
            int parent;
        };
        static constexpr SPair pairs[] = {
            {"root", "bip01_pelvis", "torso", "bip01_neck", -1},
            {"torso", "bip01_spine1", "head", "bip01_head", 0},
            {"head", "bip01_head", nullptr, "", 1},
            {"foot_left", "bip01_l_thigh", "foot_left1", "bip01_l_calf", 0},
            {"foot_left1", "bip01_l_calf", "foot_left2", "bip01_l_foot", 3},
            {"foot_left2", "bip01_l_foot", nullptr, "", 4},
            {"foot_right", "bip01_r_thigh", "foot_right1", "bip01_r_calf", 0},
            {"foot_right1", "bip01_r_calf", "foot_right2", "bip01_r_foot", 6},
            {"foot_right2", "bip01_r_foot", nullptr, "", 7},
            {"left_hand", "bip01_l_upperarm", "left_hand1", "bip01_l_forearm", 1},
            {"left_hand1", "bip01_l_forearm", "left_hand2", "bip01_l_hand", 9},
            {"left_hand2", "bip01_l_forearm", nullptr, nullptr, 10},
            {"right_hand", "bip01_r_upperarm", "right_hand1", "bip01_r_forearm", 1},
            {"right_hand1", "bip01_r_forearm", "right_hand2", "bip01_r_hand", 12},
            {"right_hand2", "bip01_r_forearm", nullptr, nullptr, 13},
        };
        constexpr u32 count = std::size(pairs);
        IKinematics* body = m_visual ? m_visual->dcast_PKinematics() : nullptr;
        IKinematics* K = shell.PKinematics();
        if (!body || !K || shell.Elements().size() != count)
            return false;
        body->CalculateBones_Invalidate();
        body->CalculateBones(TRUE);
        xr_vector<Fmatrix> stood, bones;
        body->LL_GetBindTransform(stood);
        K->LL_GetBindTransform(bones);

        CPhysicsElement* element[count];
        Fmatrix at[count]; // turn of the bone since it stood, c: where it is now
        for (u32 i = 0; i < count; ++i)
        {
            const SPair& P = pairs[i];
            const u16 id = K->LL_BoneID(P.bone), from = body->LL_BoneID(P.body);
            element[i] = id == BI_NONE ? nullptr : shell.get_Element(id);
            if (!element[i] || from == BI_NONE)
            {
                Msg("! [feed] [%s] has no pose for its skeleton: %s", m_body.cName().c_str(), from == BI_NONE ? P.body : P.bone);
                return false;
            }
            Fmatrix now, back, turn;
            now.mul_43(m_body.XFORM(), body->LL_GetTransform(from));
            back.invert(stood[from]);
            turn.mul_43(now, back);
            if (!P.to && !P.to_body)
                turn = at[P.parent]; // the hand goes on straight
            turn.c.set(0.f, 0.f, 0.f);
            if (P.to)
            {
                const u16 next = K->LL_BoneID(P.to), next_body = body->LL_BoneID(P.to_body);
                if (next == BI_NONE || next_body == BI_NONE)
                    return false;
                Fvector have, want;
                have.sub(bones[next].c, bones[id].c);
                turn.transform_dir(have);
                m_body.XFORM().transform_tiny(want, body->LL_GetTransform(next_body).c);
                want.sub(now.c);
                if (have.magnitude() > 0.02f && want.magnitude() > 0.02f)
                {
                    have.normalize();
                    want.normalize();
                    Fvector axis;
                    axis.crossproduct(have, want);
                    const float s = axis.magnitude();
                    if (s > 0.001f)
                    {
                        Fmatrix R, right, left;
                        const float angle = atan2f(s, have.dotproduct(want));
                        axis.div(s);
                        right.rotation(axis, angle);
                        left.rotation(axis, -angle);
                        Fvector test; // whichever way round the library turns
                        right.transform_dir(test, have);
                        R = test.dotproduct(want) > 0.999f ? right : left;
                        Fmatrix both;
                        both.mul_43(R, turn);
                        turn = both;
                    }
                }
            }
            Fvector c;
            const u16 hinge = P.parent < 0 ? BI_NONE : K->LL_BoneID(pairs[P.parent].bone);
            if (P.parent < 0)
            {
                c.sub(bones[id].c, stood[from].c);
                turn.transform_dir(c);
                c.add(now.c);
            }
            else
            {
                c.sub(bones[id].c, bones[hinge].c);
                at[P.parent].transform_dir(c);
                c.add(at[P.parent].c);
            }
            turn.c.set(c);
            at[i] = turn;
            if (!_valid(turn))
                return false;
        }

        float low = 0.05f; // no joint in the ground
        for (const Fmatrix& M : at)
            low = std::min(low, Fvector().sub(M.c, m_ground).dotproduct(m_up));
        const float lift = std::min(0.05f - low, 0.4f);
        for (u32 i = 0; i < count; ++i)
        {
            Fmatrix stand = bones[K->LL_BoneID(pairs[i].bone)], want, now, form;
            stand.c.set(0.f, 0.f, 0.f);
            const Fvector c = Fvector().mad(at[i].c, m_up, lift);
            at[i].c.set(0.f, 0.f, 0.f);
            want.mul_43(at[i], stand);
            want.c.set(c);
            element[i]->GetGlobalTransformDynamic(&now);
            now.invert();
            form.mul_43(want, now);
            element[i]->TransformPosition(form);
        }
        shell.BlockBreaking(); // a joint that is a little off must not tear it apart
        K->CalculateBones_Invalidate();
        return true;
    }

    void spawn_bones()
    {
        if (!m_body_holder || !m_body_holder->Local())
            return;
        CSE_Abstract* D = F_entity_Create("ph_skeleton_object");
        CSE_ALifePHSkeletonObject* S = smart_cast<CSE_ALifePHSkeletonObject*>(D);
        if (!S)
        {
            if (D)
                F_entity_Destroy(D);
            return;
        }
        S->set_visual(*m_bones_name);
        S->source_id = u16(-1); // nothing is replaced by it
        S->_flags.set(CSE_PHSkeleton::flActive | CSE_PHSkeleton::flNotSave, TRUE);
        S->m_tNodeID = m_body_holder->ai_location().level_vertex_id();
        S->m_tGraphID = ai().get_alife() ? ai().game_graph().current_level_vertex() : GameGraph::_GRAPH_ID(-1);
        string64 name;
        xr_sprintf(name, "nlc_eaten_%u", u32(m_body_holder->ID()));
        D->s_name = "ph_skeleton_object";
        D->set_name_replace(name);
        D->s_gameid = u8(GameID());
        D->s_RP = 0xff;
        D->ID = 0xffff;
        D->ID_Parent = 0xffff;
        D->ID_Phantom = 0xffff;
        D->o_Position = m_bones_at.c;
        m_bones_at.getXYZ(D->o_Angle);
        D->s_flags.assign(M_SPAWN_OBJECT_LOCAL);
        D->RespawnTime = 0;
        NET_Packet P;
        D->Spawn_Write(P, TRUE);
        Level().Send(P, net_flags(TRUE));
        F_entity_Destroy(D);
    }

    // in the middle of the body, the head where the body has it. Of a beast: on its side, the legs where it has them; of a human: on its back or its
    // belly, as the body lies
    void place_bones()
    {
        IKinematics* body = m_visual ? m_visual->dcast_PKinematics() : nullptr;
        IKinematics* K = m_bones->dcast_PKinematics();
        if (K)
        {
            K->CalculateBones_Invalidate();
            K->CalculateBones(TRUE);
        }
        auto bone = [&](LPCSTR name, Fvector& at) {
            const u16 id = body ? body->LL_BoneID(name) : BI_NONE;
            if (id == BI_NONE)
                return false;
            m_body.XFORM().transform_tiny(at, body->LL_GetTransform(id).c);
            return true;
        };
        auto flat = [this](Fvector& v) { // into the plane of the ground
            v.mad(m_up, -v.dotproduct(m_up));
            return v.magnitude();
        };

        Fvector neck, pelvis, head = m_body.XFORM().k, middle = m_body.Position();
        if (bone("bip01_neck", neck) && bone("bip01_pelvis", pelvis))
        {
            head.sub(neck, pelvis);
            middle.add(neck, pelvis).mul(0.5f);
        }
        if (flat(head) < 0.05f)
            head.set(m_up.y, -m_up.x, 0.f);
        head.normalize();

        const Fbox& box = m_bones->getVisData().box;
        Fvector size;
        box.getsize(size);
        Fmatrix& M = m_bones_at;
        M.identity();
        Fvector c = middle;
        if (size.y > 1.6f * size.z) // the model stands: its head is at +y, its face at -z
        {
            Fvector lhip, rhip, back, p{0.f, 1.32f * size.y / 1.84f, 0.f};
            float k = -1.f;
            if (bone("bip01_l_thigh", lhip) && bone("bip01_r_thigh", rhip) && back.crossproduct(lhip.sub(rhip), head).dotproduct(m_up) > 0.f)
                k = 1.f;
            M.j.set(head);
            M.k.set(m_up).mul(k);
            M.i.crossproduct(M.j, M.k);
            M.transform_dir(p);
            c.sub(p); // the middle of its spine
            settle(box, c);
            return;
        }

        Fvector legs{}, at;
        u32 cnt = 0;
        for (LPCSTR name : {"bip01_l_foot", "bip01_r_foot", "bip01_l_hand", "bip01_r_hand"})
            if (bone(name, at))
                legs.add(at), ++cnt;
        if (cnt)
            legs.div(float(cnt)).sub(middle);
        legs.mad(m_up, -legs.dotproduct(m_up));
        legs.mad(head, -legs.dotproduct(head));
        if (legs.magnitude() < 0.05f)
            legs.crossproduct(head, m_up);
        legs.normalize();

        // the model stands: y up, its head at -z
        M.j.set(legs).invert();
        M.k.set(head).invert();
        M.i.crossproduct(M.j, M.k);

        Fvector centre;
        box.getcenter(centre);
        M.transform_dir(centre);
        c.mad(legs, 0.16f).mad(head, 0.06f).sub(centre);
        settle(box, c);
    }

    // the lowest point of it 2 cm above the ground
    void settle(const Fbox& box, Fvector c)
    {
        Fmatrix& M = m_bones_at;
        float low = flt_max;
        Fvector p;
        for (int i = 0; i < 8; ++i)
        {
            box.getpoint(i, p);
            M.transform_dir(p);
            low = std::min(low, p.dotproduct(m_up));
        }
        const float height = Fvector().sub(c, m_ground).dotproduct(m_up) + low; // of its lowest point
        c.mad(m_up, 0.02f - height);
        M.c.set(c);
    }

    bool m_pose; // key nlc_eaten_pose
    bool m_dry; // a Greedy sucks it dry: a black net spreads, the flesh between it goes
    CObject& m_body;
    IRenderVisual* m_visual;
    IRenderVisual* m_bones{}; // the drawn ones
    shared_str m_bones_name; // empty = it has none
    bool m_asked{}; // for the real ones
    CPhysicsShellHolder* m_body_holder;
    Fmatrix m_bones_at;
    Fvector m_ground, m_up;
    float m_time; // s
    float m_at{};
    float m_flesh_gone{}, m_bones_gone{1.f};
};
