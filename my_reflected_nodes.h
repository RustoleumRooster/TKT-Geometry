#ifndef _TKT_MY_REFLECTED_NODES_
#define _TKT_MY_REFLECTED_NODES_

#include <irrlicht.h>
#include "Reflection.h"
#include "CameraPanel.h"
#include "TwoTrianglesNode.h"
#include "edit_env.h"
#include "reflected_nodes.h"

class Reflected_LightSceneNode : public Reflected_Sprite_SceneNode
{
public:
    Reflected_LightSceneNode(USceneNode* parent, geometry_scene* geo_scene, irr::scene::ISceneManager* smgr, int id, const core::vector3df& pos) :
        Reflected_Sprite_SceneNode(parent, geo_scene, smgr, id, pos) {}

    virtual bool bShowEditorArrow() { return true; }
    virtual ESCENE_NODE_TYPE getType() { return ESNT_LIGHT; }

    virtual void render() { Reflected_Sprite_SceneNode::render(); }
    virtual void translate(core::matrix4);
    virtual void onClear() { my_light = NULL; }
    virtual void postEdit();
    virtual bool addSelfToScene(USceneNode* parent, irr::scene::ISceneManager* smgr, geometry_scene* geo_scene) override;

    scene::ILightSceneNode* my_light = NULL;
    bool enabled = true;
    int light_radius = 50;
    REFLECT2()
};

class Reflected_SimpleEmitterSceneNode : public Reflected_Sprite_SceneNode
{
public:
    Reflected_SimpleEmitterSceneNode(USceneNode* parent, geometry_scene* geo_scene, irr::scene::ISceneManager* smgr, int id, const core::vector3df& pos) :
        Reflected_Sprite_SceneNode(parent, geo_scene, smgr, id, pos) {}

    virtual bool bShowEditorArrow() { return true; }

    virtual void render();
    virtual bool addSelfToScene(USceneNode* parent, irr::scene::ISceneManager* smgr, geometry_scene* geo_scene) override;

    core::vector3df EmitBox = core::vector3df(64, 64, 64);
    TextureInfo* texture = NULL;
    core::vector2df particle_scale = core::vector2df(10, 10);
    int minParticlesPerSecond = 10;
    int maxParticlesPerSecond = 25;
    int lifeTimeMin = 500;
    int lifeTimeMax = 1000;
    bool bool_A;
    bool bool_B;
    video::SColor color;
    core::vector3df Vector_A = core::vector3df(64, 64, 64);
    core::vector3df Vector_B = core::vector3df(64, 64, 64);
    core::vector3df Vector_C = core::vector3df(64, 64, 64);

    REFLECT2()
};

class GeometryStack;

//Editor-only textured plane, e.g. for displaying a heightmap as a reference
//while building geometry. Lies in its local XZ plane facing +Y, so with zero
//rotation it is visible in the top 2D view. Not added to the game scene.
class Reflected_ReferenceImageNode : public Reflected_SceneNode
{
public:
    Reflected_ReferenceImageNode(USceneNode* parent, geometry_scene* geo_scene, irr::scene::ISceneManager* smgr, int id, const core::vector3df& pos);
    ~Reflected_ReferenceImageNode();

    virtual bool bShowEditorArrow() { return true; }

    virtual void OnRegisterSceneNode() override;
    virtual void render() override;
    virtual void render_special(video::SMaterial& material) override;
    virtual const core::aabbox3df& getMyBoundingBox() const override;

    virtual void postEdit() override;
    virtual bool onActionButton(const std::string& name) override;

    //Image plane normal in world space (local +Y)
    core::vector3df get_normal() const;

    //Treats the texture as a heightmap and sets the world Y of every terrain tile vertex
    //(vertices of a grid canonical brush) in the given brushes to
    //    plane Y + brightness(0..1) * scale
    //sampled where the vertex projects onto the plane. Vertices outside the plane are
    //left alone. Returns the number of vertices moved.
    int project_onto_terrain(GeometryStack* geo_stack, const std::vector<int>& brushes, f32 scale, int* n_outside = NULL);

    TextureInfo* texture = NULL;
    reflect::vector2 Size;

    //Serialized stand-in for the texture pointer (TextureInfo* is saved as a
    //raw address, which is meaningless after reload). Has no GUI widget.
    std::string texture_name;

    reflect::action_button ProjectToTerrain;

private:
    void set_buffer();
    void draw_outline(video::IVideoDriver* driver);

    scene::SMeshBuffer* Buffer = NULL;
    mutable core::aabbox3df world_box;

    //True until the first postEdit. On that call (right after creation or
    //deserialization) the texture pointer is untrusted and is resolved from
    //texture_name instead.
    bool bFirstEdit = true;

public:
    REFLECT2()
};

//Moves the mover brushes attached to it (geo_element::mover_uid == UID()). Its position is the
//pivot. In the final scene it attaches a Mover_Animator to its mesh node (GeometryStack::getMoverNode),
//so all the motion state lives with the mesh node and is removed with it.
enum { MOVER_SPIN = 0, MOVER_LOOP = 1, MOVER_PING_PONG = 2 };
enum { MOVER_EASE_LINEAR = 0, MOVER_EASE_SMOOTH = 1, MOVER_EASE_IN = 2, MOVER_EASE_OUT = 3 };

struct Mover_Mode_Option
{
    int value = MOVER_SPIN;
    REFLECT_MULTI_CHOICE()
};

struct Mover_Ease_Option
{
    int value = MOVER_EASE_SMOOTH;
    REFLECT_MULTI_CHOICE()
};

//One key of a mover's motion. The pose is relative to rest: offset is a translation, rotation is
//in degrees (Irrlicht euler order, as a node's rotation) about the mover's pivot. Rotation is
//interpolated per component, so a key can turn by more than 180 degrees.
//time = seconds to move here from the previous key (or from rest), hold = seconds to wait once here.
struct mover_keyframe
{
    core::vector3df offset = core::vector3df(0, 0, 0);
    core::vector3df rotation = core::vector3df(0, 0, 0);
    f32 time = 1.0f;
    f32 hold = 0.0f;
    Mover_Ease_Option ease;     //easing of the move into this key

    REFLECT()
};

//A mover's motion as a function of time: the transform to apply to its mesh (rest = identity).
//Built from the node's settings, owned by its animator, and usable on its own (eg editor preview).
//  spin:      rotates continuously about an axis through the pivot
//  loop:      rest -> key 1 -> ... -> key n, then starts again from rest
//  ping-pong: rest -> key 1 -> ... -> key n -> ... -> key 1 -> rest, and again
class Mover_Motion
{
public:
    void set_spin(const core::vector3df& pivot, const core::vector3df& axis, f32 degrees_per_second);
    void set_keys(const core::vector3df& pivot, const std::vector<mover_keyframe>& keys, f32 rest_hold, bool ping_pong);

    bool moves() const;
    core::matrix4 evaluate(f32 seconds) const;

private:
    struct pose
    {
        core::vector3df offset;
        core::vector3df rotation;
    };

    //a move from a to b (a hold has a == b). A reversed phase plays the a -> b curve backwards.
    struct phase
    {
        pose a;
        pose b;
        f32 duration;
        int ease;
        bool reversed;
    };

    core::matrix4 pose_matrix(const pose& p) const;
    static f32 apply_ease(int ease, f32 u);

    core::vector3df pivot;

    bool spin = false;
    core::vector3df spin_axis = core::vector3df(0, 1, 0);
    f32 spin_speed = 0;

    std::vector<phase> phases;
    f32 total_time = 0;
    pose end_pose = pose{ core::vector3df(0,0,0), core::vector3df(0,0,0) };     //used if the keys take no time
};

class Reflected_Mover_SceneNode : public Reflected_Sprite_SceneNode
{
public:
    Reflected_Mover_SceneNode(USceneNode* parent, geometry_scene* geo_scene, irr::scene::ISceneManager* smgr, int id, const core::vector3df& pos) :
        Reflected_Sprite_SceneNode(parent, geo_scene, smgr, id, pos) {}

    virtual void onSceneInit() override;
    virtual bool onActionButton(const std::string& name) override;
    virtual void preEdit() override;

    //This node's motion, pivoting about its position
    Mover_Motion getMotion() const;

    Mover_Mode_Option mode;

    //Spin: rotates continuously about spin_axis, through the node's position
    core::vector3df spin_axis = core::vector3df(0, 1, 0);
    f32 spin_speed = 45.0f;     //degrees per second, 0 = doesn't move

    //Loop / Ping-Pong
    f32 rest_hold = 0.0f;       //seconds to wait at rest before each cycle
    std::vector<mover_keyframe> keys;

    //The brushes this node moves (refreshed from the brushes in preEdit). Choose opens the Select
    //Brushes window: the chosen (added) brushes become movers moved by this node, and brushes it no
    //longer moves become normal added brushes again. Clear does the latter for all of them.
    reflect::brush_reference Brush;

    //Makes exactly these brushes (element indices) the ones moved by the mover node mover_uid
    static void set_brushes(geometry_scene* geo_scene, u64 mover_uid, const std::vector<int>& brushes);

    REFLECT2()
};

class Reflected_SkyNode : public Reflected_Sprite_SceneNode
{
public:
    Reflected_SkyNode(USceneNode* parent, geometry_scene* geo_scene, irr::scene::ISceneManager* smgr, int id, const core::vector3df& pos);
    ~Reflected_SkyNode();

    virtual bool bShowEditorArrow() { return true; }

    virtual bool addSelfToScene(USceneNode* parent, irr::scene::ISceneManager* smgr, geometry_scene* geo_scene) override;
    virtual void onSceneInit() override;

    virtual void preEdit() override;
    virtual void postEdit() override;
    virtual void endScene() override;

    int my_material_group = 44;

    bool enabled;
    reflect::uid_reference target;
  
    MySkybox_SceneNode* regular_skynode = NULL;
    MySkybox_SceneNode* underwater_skynode = NULL;
    
    REFLECT2()
};

//Editor-only marker for the lightmapper's Sunlight_Module. When one is present in
//the scene, its arrow (the node's rotated +Z) is the direction sunlight travels,
//and the module lights the scene from the opposite direction (toward the sun).
//Not added to the game scene.
class Reflected_SunlightNode : public Reflected_Sprite_SceneNode
{
public:
    //Default rotation pitches the arrow 60 degrees below horizontal. At zero rotation the
    //arrow (+Z) is horizontal, i.e. a sun on the horizon, which leaves floors unlit.
    Reflected_SunlightNode(USceneNode* parent, geometry_scene* geo_scene, irr::scene::ISceneManager* smgr, int id, const core::vector3df& pos) :
        Reflected_Sprite_SceneNode(parent, geo_scene, smgr, id, pos)
    {
        setRotation(core::vector3df(60, 30, 0));
    }

    virtual bool bShowEditorArrow() { return true; }

    //unit vector pointing TOWARD the sun (what Sunlight_Module expects)
    core::vector3df get_sun_direction() { return -get_direction_vector(); }

    REFLECT2()
};

class Reflected_WaterSurfaceNode : public Reflected_Sprite_SceneNode
{
public:
    Reflected_WaterSurfaceNode(USceneNode* parent, geometry_scene* geo_scene, irr::scene::ISceneManager* smgr, int id, const core::vector3df& pos);
    ~Reflected_WaterSurfaceNode();

    virtual bool bShowEditorArrow() { return true; }

    virtual bool addSelfToScene(USceneNode* parent, irr::scene::ISceneManager* smgr, geometry_scene* geo_scene) override;
    virtual void onSceneInit() override;

    virtual void preEdit() override;
    virtual void postEdit() override;
    virtual void endScene() override;

    void connect_sky_sceneNode(MySkybox_SceneNode*);

    bool enabled = true;
    reflect::uid_reference target;

    //animated normal map
    f32 speed = 1.0;
    f32 scale = 1.0;            //tile size multiplier (1.0 = 128 world units)

    WaterSurface_SceneNode* my_node = NULL;

    REFLECT2()
};

class Reflected_MeshBuffer_Clouds_SceneNode : public Reflected_MeshBuffer_SceneNode
{
public:

    Reflected_MeshBuffer_Clouds_SceneNode(USceneNode* parent, geometry_scene* geo_scene, irr::scene::ISceneManager* smgr, int id, const core::vector3df& pos);
    ~Reflected_MeshBuffer_Clouds_SceneNode();

    virtual bool addSelfToScene(USceneNode* parent, irr::scene::ISceneManager* smgr, geometry_scene* geo_scene) override;
    virtual void onSceneInit() override;

    REFLECT2()
};

class Reflected_MeshBuffer_AreaLight_SceneNode : public Reflected_MeshBuffer_SceneNode
{
public:

    Reflected_MeshBuffer_AreaLight_SceneNode(USceneNode* parent, geometry_scene* geo_scene, irr::scene::ISceneManager* smgr, int id, const core::vector3df& pos);
    ~Reflected_MeshBuffer_AreaLight_SceneNode();

    virtual bool addSelfToScene(USceneNode* parent, irr::scene::ISceneManager* smgr, geometry_scene* geo_scene) override;
    virtual void onSceneInit() override;

    u32 intensity = 1000;
    u32 power;                  //this is a transient value
    core::vector3df normal;     //transient

    REFLECT2()
};

class Reflected_MeshBuffer_AnimatedTexture_SceneNode : public Reflected_MeshBuffer_SceneNode
{
public:

    Reflected_MeshBuffer_AnimatedTexture_SceneNode(USceneNode* parent, geometry_scene* geo_scene, irr::scene::ISceneManager* smgr, int id, const core::vector3df& pos);
    ~Reflected_MeshBuffer_AnimatedTexture_SceneNode();

    virtual bool addSelfToScene(USceneNode* parent, irr::scene::ISceneManager* smgr, geometry_scene* geo_scene) override;
    virtual void onSceneInit() override;
    virtual void postEdit() override;

    void set_shader_params(IMeshBuffer* buffer);

    f32 speed = 1.0;
    f32 scale = 1.0;
    f32 ambient = 0.5;          //fraction of the lightmap not redirected into caustics

    REFLECT2()
};


#endif
