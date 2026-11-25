#ifndef _CLIP_DEBUG_TOOL_H_
#define _CLIP_DEBUG_TOOL_H_

#include <irrlicht.h>
#include <sstream>
#include <string>
#include <utility>
#include <vector>
#include "GUI_tools.h"
#include "CameraPanel.h"
#include "clip_debug.h"

// Clip Debug Tool
//
// Runs one CSG operation with the active (red) brush against the scene without changing the scene,
// and draws the intermediate stages of the clip in place of the 3D view.

class Clip_Debug_Base;
class Flat_Button;

class Clip_Debug_Widget : public gui::IGUIElement
{
    struct button_entry
    {
        Flat_Button* button;
        int action;
        int value;
    };

public:
    Clip_Debug_Widget(gui::IGUIEnvironment* env, gui::IGUIElement* parent, Clip_Debug_Base*, s32 id, core::rect<s32> rect);
    ~Clip_Debug_Widget();

    void show();
    void refresh();
    virtual bool OnEvent(const SEvent& event);

private:
    void add_row(int& ypos, int action, int first, int n);
    void layout_loop_buttons();
    void do_action(int action, int value);
    std::wstring button_text(const button_entry&);

    std::vector<button_entry> buttons;
    std::vector<gui::IGUIStaticText*> legend;
    gui::IGUIStaticText* report = NULL;
    Clip_Debug_Base* my_base = NULL;
    int next_id = 0;
    int loops_ypos = 0;
    int n_loop_buttons = 0;
};

class Clip_Debug_Base : public tool_base, public panel_debug_view
{
public:
    Clip_Debug_Base(std::wstring name, int my_id, gui::IGUIEnvironment* env, multi_tool_panel* panel)
        : tool_base(name, my_id, env, panel) {}

    virtual void show() override;
    virtual void set_scene(geometry_scene* g_scene_) override;
    virtual void draw(video::IVideoDriver* driver) override;

    void widget_closing(Clip_Debug_Widget*);

    void run(int op);
    void set_stage(int s) { stage = s; }
    void set_side(int s) { side = s; select_all_faces(); }

    //Iterates over the edges which initial topology can classify: of the selected face, or of every face shown
    void step_edge(int dir);
    //Classifies the selected edge again. Set breakpoints first
    void test_edge();
    //an edge is selected and can be seen. The edge then takes over the report and hides the loop buttons
    bool is_edge_mode();

    void step_face(int dir);
    void select_all_faces() { face_pos = -1; clear_tests(); }
    void toggle_only_clipped() { only_clipped = !only_clipped; select_all_faces(); }

    //Classifies one loop of the selected face again. Set breakpoints first
    void test_loop(int p_i);
    int get_n_loops();
    int get_tested_loop() { return tested_loop; }
    std::wstring get_loop_outcome(int p_i);

    void toggle_view() { view_enabled = !view_enabled; update_view(); }

    int get_stage() { return stage; }
    int get_side() { return side; }
    int get_op() { return capture.op; }
    bool is_only_clipped() { return only_clipped; }
    bool is_view_enabled() { return view_enabled; }

    std::wstring get_report();
    void get_legend(std::vector<std::pair<std::wstring, video::SColor>>&);

private:
    //hooks up to / releases the 3D view
    void update_view();

    bool show_side(int s) { return side == CLIP_SIDE_COUNT || side == s; }
    bool is_clipped_face(int side_i, int f_i);
    //the faces which can be shown, as (side, face) pairs
    std::vector<std::pair<int, int>> get_faces();
    bool get_selected_face(int& side_i, int& f_i);
    //as (side, edge) pairs
    std::vector<std::pair<int, int>> get_edges();
    void clear_tests() { tested_loop = -1; edge_pos = -1; edge_tested = false; }
    void report_edge(std::wstringstream& ss);
    void draw_selected_edge(video::IVideoDriver* driver);

    void draw_face_edges(video::IVideoDriver* driver, const clip_debug_mesh& m, int f_i, std::vector<bool>& drawn);

    clip_debug_capture capture;
    Clip_Debug_Widget* widget = NULL;

    int stage = CLIP_STAGE_LOOPS;
    int side = CLIP_SIDE_COUNT; //CLIP_SIDE_COUNT = both
    int face_pos = -1;          //position in get_faces(), -1 = all
    int tested_loop = -1;       //loop of the selected face, numbered as in CLIP_STAGE_LOOPS
    clip_loop_test loop_test;
    int edge_pos = -1;          //position in get_edges(), -1 = none
    bool edge_tested = false;
    clip_edge_test edge_test;
    bool only_clipped = true;
    bool view_enabled = true;
};

class Clip_Debug_Tool
{
    static Clip_Debug_Base* base;
    static multi_tool_panel* panel;

public:

    static void show()
    {
        panel->add_tool(base);
    }

    static void initialize(Clip_Debug_Base* base_, multi_tool_panel* panel_)
    {
        base = base_;
        panel = panel_;
    }

    static Clip_Debug_Base* get_base()
    {
        return base;
    }
};

#endif
