#ifndef _CLIP_DEBUG_H_
#define _CLIP_DEBUG_H_

#include <iostream>
#include <memory>
#include <vector>
#include "csg_classes.h"

// Records the intermediate states of a clip. The clip functions take an optional pointer to a
// clip_debug_capture; when it is NULL (always, except for the clip debug tool) nothing is recorded.

enum
{
    CLIP_STAGE_INPUT,
    CLIP_STAGE_BISECTED,
    CLIP_STAGE_COMMON_TOPOLOGY,
    CLIP_STAGE_INITIAL_TOPOLOGY,
    CLIP_STAGE_TOPOLOGY_GROUPS,
    CLIP_STAGE_LOOPS,
    CLIP_STAGE_CLASSIFIED,
    CLIP_STAGE_MELDED,
    CLIP_STAGE_RESULT,
    CLIP_STAGE_COUNT
};

enum
{
    CLIP_SIDE_BRUSH,    //pf, pf4
    CLIP_SIDE_SCENE,    //pf2, pf5
    CLIP_SIDE_COUNT
};

enum
{
    CLIP_OP_ADD,
    CLIP_OP_SUBTRACT,
    CLIP_OP_SEMISOLID,
    CLIP_OP_CLIP_BRUSH,
    CLIP_OP_INTERSECT_BRUSH,
    CLIP_OP_COUNT
};

inline const wchar_t* clip_stage_name(int stage)
{
    static const wchar_t* names[CLIP_STAGE_COUNT] = {
        L"Input", L"Intersect + bisect edges", L"Common topology", L"Initial topology", L"Topology groups",
        L"Loops", L"Classified loops", L"Melded loops", L"Result" };

    return names[stage];
}

//The parts of a polyfold worth looking at, without its BVHs
struct clip_debug_mesh
{
    bool valid = false;
    std::vector<poly_vert> vertices;
    std::vector<poly_edge> edges;
    std::vector<poly_face> faces;
};

//The inputs of make_result, as they were before it ran. Enough to classify any one loop again.
//These are full copies, including BVHs. pf2 of the scene side is the brush after it was clipped.
struct clip_debug_context
{
    std::shared_ptr<polyfold> pf4;
    std::shared_ptr<polyfold> pf5;
    std::shared_ptr<polyfold> pf2;
    int rule = 0;
    int rule2 = 0;
    bool overwrite = false;
    bool accelerate_edges = false;

    bool valid() const { return pf4 != nullptr; }
};

//The state before do_initial_topology ran on one side
struct clip_debug_edge_context
{
    std::shared_ptr<polyfold> pf4;
    std::shared_ptr<polyfold> pf5;
    bool accelerate = false;
    std::vector<BVH_intersection_struct> edges_faces; //only if accelerate

    bool valid() const { return pf4 != nullptr; }
};

//One edge against one face of the other polyfold, see initial_topology_inner_loop
struct clip_edge_face_test
{
    bool touches = false;
    int face = -1;
    core::vector3df point;      //where the edge meets the plane of the face
    int vertex = -1;            //vertex of pf4 at that point. Should be one end of the edge
    int topology = TOP_UNDEF;   //what classify_point returned
    int topology_old = TOP_UNDEF; //the same, without classify_point_cone
};

struct clip_edge_test
{
    std::vector<clip_edge_face_test> faces; //only the faces which the edge touches, in order
    int decided_by = -1;        //index into faces. The first face to give an answer decides

    int result() const { return decided_by == -1 ? TOP_UNDEF : faces[decided_by].topology; }
};

//Runs initial topology again for one edge, on copies of the recorded state. Defined in clip_test.cpp
void test_initial_topology(const clip_debug_edge_context& context, int e_i, clip_edge_test& test);

//How classify_result_loop came to its answer
struct clip_loop_test
{
    bool skipped = false;       //empty, or topo_group is LOOP_UNDEF
    bool unchanged_face = false; //only classify_loop is run, and TOP_BEHIND removes the whole face
    int result = -1;            //RET_LOOP_POSITIVE (0), RET_LOOP_NEGATIVE (1) or RET_LOOP_UNKNOWN (-1)
    int coplanar_face = -1;     //decided by an identical loop on this face of the other polyfold
    int topology = TOP_UNDEF;   //otherwise, what classify_loop returned
    LineHolder graph;           //points tested by classify_loop
};

//Classifies one loop again, on copies of the recorded state. Defined in clip_test.cpp
void test_classify_loop(const clip_debug_context& context, int f_i, int p_i, clip_loop_test& test);

class clip_debug_capture
{
public:
    clip_debug_context contexts[CLIP_SIDE_COUNT];
    clip_debug_edge_context edge_contexts[CLIP_SIDE_COUNT];
    clip_debug_mesh meshes[CLIP_STAGE_COUNT][CLIP_SIDE_COUNT];
    int op = -1;
    int n_intersections = 0;
    int n_scene_brushes = 0;

    bool empty() const { return op == -1; }

    void clear()
    {
        for (auto& stage : meshes)
            for (clip_debug_mesh& m : stage)
                m = clip_debug_mesh();

        for (clip_debug_context& context : contexts)
            context = clip_debug_context();

        for (clip_debug_edge_context& context : edge_contexts)
            context = clip_debug_edge_context();

        op = -1;
        n_intersections = 0;
        n_scene_brushes = 0;
    }

    void snapshot(int stage, int side, const polyfold& pf)
    {
        //if the clip crashes, the console shows the last stage it reached
        std::wcout << L"clip debug: " << clip_stage_name(stage)
            << (side == CLIP_SIDE_BRUSH ? L" (brush)" : L" (scene)") << std::endl;

        clip_debug_mesh& m = meshes[stage][side];
        m.vertices = pf.vertices;
        m.edges = pf.edges;
        m.faces = pf.faces;
        m.valid = true;
    }

    void snapshot(int stage, const polyfold& brush, const polyfold& scene)
    {
        snapshot(stage, CLIP_SIDE_BRUSH, brush);
        snapshot(stage, CLIP_SIDE_SCENE, scene);
    }

    void record_edge_context(int side, const polyfold& pf4, const polyfold& pf5, bool accelerate, const std::vector<BVH_intersection_struct>& edges_faces)
    {
        clip_debug_edge_context& context = edge_contexts[side];
        context.pf4 = std::make_shared<polyfold>(pf4);
        context.pf5 = std::make_shared<polyfold>(pf5);
        context.accelerate = accelerate;
        context.edges_faces = edges_faces;
    }

    void record_context(int side, const polyfold& pf4, const polyfold& pf5, const polyfold& pf2, int rule, int rule2, bool overwrite, bool accelerate_edges)
    {
        //copy construction: polyfold::operator= doesn't copy all of the BVHs
        clip_debug_context& context = contexts[side];
        context.pf4 = std::make_shared<polyfold>(pf4);
        context.pf5 = std::make_shared<polyfold>(pf5);
        context.pf2 = std::make_shared<polyfold>(pf2);
        context.rule = rule;
        context.rule2 = rule2;
        context.overwrite = overwrite;
        context.accelerate_edges = accelerate_edges;
    }

    //Inside make_result: the loops of each face, sorted into positive (kept) and negative.
    //Faces which weren't recalculated have the loops of pf, whose vertices are a prefix of pf4's
    void snapshot_split(int stage, int side, const polyfold& pf4, const polyfold& pf, const polyfold& positive, const polyfold& negative)
    {
        snapshot(stage, side, pf4);

        std::vector<poly_face>& faces = meshes[stage][side].faces;

        for (int f_i = 0; f_i < (int)faces.size(); f_i++)
        {
            if (faces[f_i].temp_b == false) //FACE_GEOMETRY_UNCHANGED
            {
                faces[f_i].loops = pf.faces[f_i].loops;
                continue;
            }

            faces[f_i].loops.clear();

            for (poly_loop loop : positive.faces[f_i].loops)
            {
                loop.topo_group = LOOP_SOLID;
                faces[f_i].loops.push_back(loop);
            }
            for (poly_loop loop : negative.faces[f_i].loops)
            {
                loop.topo_group = LOOP_HOLLOW;
                faces[f_i].loops.push_back(loop);
            }
        }
    }
};

#endif
