#ifndef _CREATE_PRIMITIVES_H_
#define _CREATE_PRIMITIVES_H_

#include "edit_classes.h"
#include <irrlicht.h>
#include "geometry_scene.h"

using namespace irr;

class GeometryFactory;



class EditCubeWindow : public  EditWindow
{
public:
    EditCubeWindow(gui::IGUIEnvironment* env, gui::IGUIElement* parent, s32 id,core::rect<s32> rect)
    : EditWindow(env,parent,NULL,id,rect){}

private:
    virtual void click_OK();
};

class EditCylinderWindow : public  EditWindow
{
public:
    EditCylinderWindow(gui::IGUIEnvironment* env, gui::IGUIElement* parent,s32 id,core::rect<s32> rect)
    : EditWindow(env,parent,NULL,id,rect){}

private:
    virtual void click_OK();
};

class EditSphereWindow : public  EditWindow
{
public:
    EditSphereWindow(gui::IGUIEnvironment* env, gui::IGUIElement* parent,s32 id,core::rect<s32> rect)
    : EditWindow(env,parent,NULL,id,rect){}

private:
    virtual void click_OK();
};

class EditPlaneWindow : public  EditWindow
{
public:
    EditPlaneWindow(gui::IGUIEnvironment* env, gui::IGUIElement* parent,s32 id,core::rect<s32> rect)
    : EditWindow(env,parent,NULL,id,rect){}

private:
    virtual void click_OK();
};

class EditConeWindow : public  EditWindow
{
public:
    EditConeWindow(gui::IGUIEnvironment* env, gui::IGUIElement* parent,s32 id,core::rect<s32> rect)
    : EditWindow(env,parent,NULL,id,rect){}

private:
    virtual void click_OK();
};

class EditCurveWindow : public  EditWindow
{
public:
    EditCurveWindow(gui::IGUIEnvironment* env, gui::IGUIElement* parent, s32 id, core::rect<s32> rect)
        : EditWindow(env, parent, NULL, id, rect) {}

private:
    virtual void click_OK();
};

class EditTerrainGridWindow : public  EditWindow
{
public:
    EditTerrainGridWindow(gui::IGUIEnvironment* env, gui::IGUIElement* parent, s32 id, core::rect<s32> rect)
        : EditWindow(env, parent, NULL, id, rect) {}

private:
    virtual void click_OK();
};


class EditStaircaseWindow : public  EditWindow
{
public:
    EditStaircaseWindow(gui::IGUIEnvironment* env, gui::IGUIElement* parent, s32 id, core::rect<s32> rect)
        : EditWindow(env, parent, NULL, id, rect) {}

private:
    virtual void click_OK();
};

class geometry_scene;

class GeometryFactory
{

    struct SphereOptions {
        int value;
        REFLECT_MULTI_CHOICE()
        };

    struct RadiusOptions {
        int value;
        REFLECT_MULTI_CHOICE()
    };

    struct Cube{
        int height;
        int width;
        int length;
        REFLECT()
        };

    struct Cylinder {
        int height;
        int radius;
        int nSides;
        RadiusOptions radius_type;
        bool align_to_side;
        REFLECT()
        };

    struct Sphere {
        SphereOptions type;
        int radius;
        int nSides;
        int nZenSides;
        bool simplify;
        REFLECT()
        };

    struct Plane {
        int length;
        int width;
        REFLECT()
        };

    struct Cone
        {
        int height;
        int radius;
        int nSides;
        REFLECT()
        };

    struct Curve
    {
        int degStart;
        int degEnd;
        int innerRadius;
        int outerRadius;
        int height;
        int nSections;
        RadiusOptions radius_type;
        REFLECT()
    };

    struct TerrainGrid
    {
        int height;
        int gridSize;   // world size of one grid square (x = y)
        int nX;         // # squares in X
        int nY;         // # squares in Y
        REFLECT()
    };

    struct Staircase
    {
        int stepHeight;
        int stepLength;
        int width;
        int nSteps;
        REFLECT()
    };

public:

    static Cube cube;
    static Cylinder cylinder;
    static Sphere sphere;
    static Plane plane;
    static Cone cone;
    static Curve curve;
    static TerrainGrid terrain_grid;
    static Staircase staircase;

    static gui::IGUIEnvironment* env;
    static geometry_scene* g_scene;

    static void initialize(gui::IGUIEnvironment* env_, geometry_scene* g_scene_)
    {
        env=env_;
        g_scene= g_scene_;
    }

    static void set_scene(geometry_scene* g_scene_)
    {
        g_scene = g_scene_;
    }

    static void MakeCubeWindow();
    static void MakeCylinderWindow();
    static void MakeSphereWindow();
    static void MakePlaneWindow();
    static void MakeConeWindow();
    static void MakeCurveWindow();
    static void MakeTerrainGridWindow();
    static void MakeStaircaseWindow();

    static void CreateCube(EditCubeWindow*);
    static void CreateCylinder(EditCylinderWindow*);
    static void CreateSphere(EditSphereWindow*);
    static void CreatePlane(EditPlaneWindow*);
    static void CreateCone(EditConeWindow*);
    static void CreateCurve(EditCurveWindow*);
    static void CreateTerrainGrid(EditTerrainGridWindow*);
    static void CreateStaircase(EditStaircaseWindow*);
};


geo_element make_poly_cube(int, int, int);
geo_element make_poly_plane(int, int);
geo_element make_cylinder(int height, int radius, int faces, int radius_type);
geo_element make_sphere(int radius, int faces, int zen_faces, bool simplify, bool dome = false);
geo_element make_cone(int height, int radius, int faces);
geo_element make_terrain_grid(int height, int gridSize, int nX, int nY);
geo_element make_staircase(int step_height, int step_length, int width, int nSteps);
geo_element make_curve(int degrees_begin, int degrees_end, int inner_radius, int outer_radius, int height, int nSections, int radius_type);

#endif
