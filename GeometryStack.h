#pragma once

#ifndef _GEOMETRY_STACK_H_
#define _GEOMETRY_STACK_H_

#include <irrlicht.h>
#include "csg_classes.h"
#include "USceneNode.h"
#include "BufferManager.h"
#include "reflected_nodes.h"
#include "soa.h"
#include "LightMaps.h"

using namespace irr;

struct lightmap_info_struct
{
    u32 width = 128;
    u32 height = 128;
    bool bFlipped = false;
    bool bOverrideSize = false;

    REFLECT()
};

struct poly_surface
{
    std::vector<int> my_faces;
    core::stringw texture_name;
    int material_group;
    int surface_type;
    int texture_index; //for serialization only
    int face_index_offset; //set when building geometry
    lightmap_info_struct lightmap_info;

    REFLECT()
};

void combine_polyfolds(const std::vector<polyfold*>& polies, const std::vector<std::vector<poly_surface>>& surfaces, polyfold& res, std::vector<poly_surface>&);

class geo_element
{
public:
    int type = 0;
    int selected_vertex = 0;
    int element_id = -1; //unique incrementing ID
    bool control_vertex_selected = false;
    bool bSelected = false;

    //Mover (door, platform...): behaves like an added brush, but is excluded from all clipping:
    //it is never clipped against the scene, and never clips or is used to clip anything else
    bool b_mover = false;

    //UID of the mover node (Reflected_Mover_SceneNode) that moves this element, 0 for none.
    //Only meaningful with b_mover.
    u64 mover_uid = 0;

    //Which mover this element's faces belong to in the final mesh, 0 for the static mesh.
    //A mover brush not attached to a mover node never moves, so it stays in the static mesh
    //(still unclipped). A UID whose node was deleted gets its own node, which never moves.
    u64 mover_key() const { return b_mover ? mover_uid : 0; }

    polyfold brush;
    polyfold geometry;

    std::vector<poly_surface> surfaces;
    std::vector<int> reverse_index;

    bool has_geometry();
    void draw_brush(video::IVideoDriver* driver);
    void draw_geometry(video::IVideoDriver* driver, const video::SMaterial material);
    void draw_brush_vertices(const core::matrix4& trans, core::dimension2du view_dim, bool bDrawSelectedVertex, video::IVideoDriver* driver);
    video::SColor getColor();

    REFLECT()

        template<typename T>
    void grow(T* obj) const
    {
        obj->aabbMin[0] = fmin(obj->aabbMin[0], brush.bbox.MinEdge.X);
        obj->aabbMin[1] = fmin(obj->aabbMin[1], brush.bbox.MinEdge.Y);
        obj->aabbMin[2] = fmin(obj->aabbMin[2], brush.bbox.MinEdge.Z);

        obj->aabbMax[0] = fmax(obj->aabbMax[0], brush.bbox.MaxEdge.X);
        obj->aabbMax[1] = fmax(obj->aabbMax[1], brush.bbox.MaxEdge.Y);
        obj->aabbMax[2] = fmax(obj->aabbMax[2], brush.bbox.MaxEdge.Z);
    }
    core::vector3df position() const {
        return brush.bbox.getCenter();
    }
};


class Lightmap_Manager;
class clip_debug_capture;
class MyEventReceiver;
class Node_Classes_Base;
class Material_Groups_Base;
class TexturePicker_Base;

class GeometryStack : public USceneNode
{
public:
    GeometryStack();


    void initialize(ISceneNode* parent, scene::ISceneManager* smgr_, MyEventReceiver* receiver);
    void initialize(scene::ISceneManager* smgr_, MyEventReceiver* receiver);
    void initialize(geometry_scene*);

    ~GeometryStack();

    virtual void OnRegisterSceneNode() override;
    virtual void render() override;

    void set_type(int);

    void add();
    void subtract();
    void add_semisolid();
    void add_plane();
    //an added brush excluded from all clipping (see geo_element::b_mover), moved by mover node mover_uid (0 = none)
    void add_mover(u64 mover_uid = 0);
    //Runs the CSG, then regenerates everything derived from it (including rebuild_materials)
    void rebuild_geometry(bool = false);

    //Regenerates only what depends on surface properties (texture, material group, lightmap size):
    //the material list, the lightmap layouts and the final mesh. Geometry and edit mesh buffers are kept.
    void rebuild_materials();

    //Calls rebuild_materials if a surface property changed since the last time (see setFinalMeshDirty).
    //Returns true if anything was rebuilt.
    bool update_materials();

    void clear_scene();

    void intersect_active_brush();
    void clip_active_brush();
    void clip_active_brush_plane_geometry();

    //Runs one operation (CLIP_OP_*) with the active brush, recording the stages of the clip.
    //Nothing in the scene is changed, including the active brush.
    void capture_active_brush_clip(int op, clip_debug_capture& capture);

    polyfold get_intersecting_geometry(const polyfold& pf);
    void build_intersecting_target(const polyfold& pf, polyfold& out);
    polyfold* get_total_geometry();
    

    void buildSceneNode(bool finalMesh, int light_mode);
    scene::CMeshSceneNode* getMeshNode() { return my_MeshNode; }

    //Final mesh only: the scene node that renders a mover's buffers (a child of the mesh node,
    //so moving it moves the mover). NULL in the edit mesh, or if the mover has no faces.
    scene::CMeshSubsetSceneNode* getMoverNode(u64 mover_key);

    void setFinalMeshDirty(bool dirty = true) { final_mesh_dirty = dirty; }

    triangle_holder* get_triangles_for_face(int f_i);

    void setRenderType(bool brushes, bool geo, bool loops, bool triangles);
    void GetGeometryLoopLines(LineHolder&,LineHolder&);

    bool renderGeometry() { return render_geometry; }
    geo_element* get_element_by_id(int);
    int get_element_index_by_id(int);

    poly_face* get_brush_face(face_index);
    poly_face* get_geometry_face(face_index);
    polyfold* get_brush(face_index);
    polyfold* get_geometry(face_index);
    int get_element_index(face_index);

    int n_faces();
    int n_surfaces();
    poly_face* brush_face_by_n(int);
    poly_face* geo_face_by_n(int);
    polyfold* brush_by_n(int);
    polyfold* geo_by_n(int);
    geo_element* element_by_n(int);
    int element_id_by_n(int);
    int face_no_by_n(int);
    core::stringw face_texture_by_n(int);
    poly_surface* surface_by_n(int);

    void make_index_lists();

    MeshNode_Interface_Edit edit_meshnode_interface;
    MeshNode_Interface_Final final_meshnode_interface;

    std::vector<geo_element> elements;

    Lightmap_Configuration& get_lightmap_config();
    Lightmap_Configuration& get_lightmap_config(int);
    void set_lightmap_config(int);
    
    REFLECT()

    int n_total_faces = 0;
    int n_total_surfaces = 0;
    std::vector<int> element_id_by_face_n;
    std::vector<int> face_j_by_face_n;
    std::vector<int> element_by_element_id;

private:

    void trianglize_total_geometry();
    void fill_geometry_triangles();
    void generate_meshes();
    void build_total_geometry();

    int base_type = GEO_SOLID;

    int current_lm_config = 0;
    std::vector<Lightmap_Configuration> lightmap_configs;

    //not used yet
    soa_struct<vector3df> geometry_triangles_vertices;
    soa_struct<u16> geometry_triangles_indices;

    //to be replaced
    std::vector<triangle_holder> total_geometry_triangles;

    int build_progress = 0;
    bool progressive_build = true;

    polyfold total_geometry;

    MyEventReceiver* event_receiver = NULL;

    int new_geometry_material_group = 0;

    scene::CMeshSceneNode* my_MeshNode = NULL;

    //children of my_MeshNode, removed with it
    struct mover_node_entry
    {
        u64 mover_key;
        scene::CMeshSubsetSceneNode* node;
    };
    std::vector<mover_node_entry> mover_nodes;

    bool final_mesh_dirty = false;
    bool b_isEditNode = true;
    bool render_brushes = false;
    bool render_geometry = true;
    bool render_loops = false;
    bool render_triangles = false;
    bool render_active_brush = true;
    int selected_brush_vertex_editing = 0;
    int element_id_incrementer = 0;

    LineHolder loops_graph;

    

    friend class Open_Geometry_File;
    friend class geometry_scene;
    friend class Geometry_Scene_File_IO;
   
};

#endif
