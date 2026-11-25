#include <irrlicht.h>
#include <iostream>
#include <sstream>
#include "ClipDebugTool.h"
#include "geometry_scene.h"
#include "ex_gui_elements.h"

using namespace irr;
using namespace gui;

Clip_Debug_Base* Clip_Debug_Tool::base = NULL;
multi_tool_panel* Clip_Debug_Tool::panel = NULL;

namespace
{
    const video::SColor COL_GREEN(255, 64, 220, 64);
    const video::SColor COL_RED(255, 230, 64, 64);
    const video::SColor COL_BLUE(255, 80, 130, 255);
    const video::SColor COL_YELLOW(255, 240, 220, 40);
    const video::SColor COL_MAGENTA(255, 255, 0, 255);
    const video::SColor COL_CYAN(255, 0, 220, 220);
    const video::SColor COL_GREY(255, 130, 130, 130);
    const video::SColor COL_WHITE(255, 255, 255, 255);
    const video::SColor COL_DIM(255, 56, 56, 56);

    enum
    {
        ACTION_RUN,
        ACTION_STAGE,
        ACTION_SIDE,
        ACTION_FACE,
        ACTION_ONLY_CLIPPED,
        ACTION_VIEW,
        ACTION_TEST_LOOP,
        ACTION_EDGE
    };

    //how a stage is drawn
    enum
    {
        DRAW_LOOPS_BY_DEPTH,
        DRAW_EDGES,
        DRAW_LOOPS,
        DRAW_SPLIT_LOOPS
    };

    int stage_draw_type(int stage)
    {
        switch (stage)
        {
        case CLIP_STAGE_BISECTED:
        case CLIP_STAGE_COMMON_TOPOLOGY:
        case CLIP_STAGE_INITIAL_TOPOLOGY:
        case CLIP_STAGE_TOPOLOGY_GROUPS:
            return DRAW_EDGES;
        case CLIP_STAGE_LOOPS:
            return DRAW_LOOPS;
        case CLIP_STAGE_CLASSIFIED:
        case CLIP_STAGE_MELDED:
            return DRAW_SPLIT_LOOPS;
        }
        return DRAW_LOOPS_BY_DEPTH;
    }

    bool is_valid_vertex(const clip_debug_mesh& m, int v)
    {
        return v >= 0 && v < (int)m.vertices.size();
    }

    bool is_valid_edge(const clip_debug_mesh& m, int e)
    {
        return e >= 0 && e < (int)m.edges.size() &&
            is_valid_vertex(m, m.edges[e].v0) && is_valid_vertex(m, m.edges[e].v1);
    }

    video::SColor edge_color(const poly_edge& e)
    {
        switch (e.topo_group)
        {
        case 0: return COL_GREEN;
        case 1: return COL_RED;
        case 2: return COL_YELLOW;
        case 3: return COL_MAGENTA;
        }
        return COL_GREY;
    }

    video::SColor loop_color(const poly_loop& loop, int draw_type)
    {
        if (draw_type == DRAW_LOOPS_BY_DEPTH)
            return loop.depth % 2 == 0 ? COL_GREEN : COL_BLUE;

        if (loop.topo_group == LOOP_SOLID)
            return COL_GREEN;
        if (loop.topo_group == LOOP_HOLLOW)
            return draw_type == DRAW_SPLIT_LOOPS ? COL_RED : COL_BLUE;

        return loop.type == LOOP_INNER ? COL_YELLOW : COL_GREY;
    }

    void draw_cross(video::IVideoDriver* driver, core::vector3df v, f32 len, video::SColor col)
    {
        driver->draw3DLine(v + core::vector3df(len, 0, 0), v - core::vector3df(len, 0, 0), col);
        driver->draw3DLine(v + core::vector3df(0, len, 0), v - core::vector3df(0, len, 0), col);
        driver->draw3DLine(v + core::vector3df(0, 0, len), v - core::vector3df(0, 0, len), col);
    }

    void draw_loop(video::IVideoDriver* driver, const clip_debug_mesh& m, const poly_loop& loop, video::SColor col, bool inset)
    {
        std::vector<core::vector3df> points;
        core::vector3df center(0, 0, 0);

        for (int v : loop.vertices)
        {
            if (is_valid_vertex(m, v))
            {
                points.push_back(m.vertices[v].V);
                center += m.vertices[v].V;
            }
        }

        if (points.size() < 2)
            return;

        center /= (f32)points.size();

        //neighboring loops share edges, so pull them apart
        if (inset)
        {
            for (core::vector3df& p : points)
            {
                core::vector3df r = center - p;
                f32 len = r.getLength();
                if (len > 0)
                    p += r * (core::min_(2.0f, len * 0.1f) / len);
            }
        }

        for (size_t i = 0; i < points.size(); i++)
            driver->draw3DLine(points[i], points[(i + 1) % points.size()], col);
    }
}

//===================================================
// Clip Debug Widget
//

Clip_Debug_Widget::Clip_Debug_Widget(IGUIEnvironment* env, IGUIElement* parent, Clip_Debug_Base* base, s32 id, core::rect<s32> rect)
    : IGUIElement(EGUIET_ELEMENT, env, parent, id, rect), my_base(base), next_id(id + 1)
{
}

Clip_Debug_Widget::~Clip_Debug_Widget()
{
    my_base->widget_closing(this);
}

void Clip_Debug_Widget::add_row(int& ypos, int action, int first, int n)
{
    const int height = Environment->getSkin()->getFont()->getDimension(L"A").Height + 8;
    const int width = getRelativePosition().getWidth() - 8;

    for (int i = 0; i < n; i++)
    {
        core::rect<s32> r(4 + width * i / n, ypos, 4 + width * (i + 1) / n - 2, ypos + height);

        Flat_Button* button = new Flat_Button(Environment, this, next_id++, r);

        buttons.push_back(button_entry{ button, action, first + i });
        button->drop();
    }

    ypos += height + 2;
}

void Clip_Debug_Widget::show()
{
    const int width = getRelativePosition().getWidth();
    const int text_height = Environment->getSkin()->getFont()->getDimension(L"A").Height + 4;
    int ypos = 4;

    auto add_label = [&](const wchar_t* text) -> IGUIStaticText*
    {
        IGUIStaticText* t = Environment->addStaticText(text, core::rect<s32>(6, ypos, width - 4, ypos + text_height), false, false, this);
        ypos += text_height;
        return t;
    };

    add_label(L"Run operation with active brush:");
    add_row(ypos, ACTION_RUN, 0, 3);
    add_row(ypos, ACTION_RUN, 3, 2);

    add_label(L"Stage:");
    for (int i = 0; i < CLIP_STAGE_COUNT; i += 3)
        add_row(ypos, ACTION_STAGE, i, 3);

    add_label(L"Polyfold:");
    add_row(ypos, ACTION_SIDE, 0, 3);

    add_label(L"Face:");
    add_row(ypos, ACTION_FACE, -1, 3);
    add_row(ypos, ACTION_ONLY_CLIPPED, 0, 1);
    add_row(ypos, ACTION_VIEW, 0, 1);

    add_label(L"Edge (initial topology):");
    add_row(ypos, ACTION_EDGE, -1, 3);

    ypos += 4;
    for (int i = 0; i < 4; i++)
        legend.push_back(add_label(L""));

    ypos += 4;
    loops_ypos = ypos;

    report = Environment->addStaticText(L"", core::rect<s32>(6, ypos, width - 4, getRelativePosition().getHeight()), false, true, this);

    refresh();
}

//One button for each loop of the selected face, above the report. Buttons are hidden rather than
//removed when there are too many, because one of them may be the caller
void Clip_Debug_Widget::layout_loop_buttons()
{
    const int per_row = 3;
    const int n_loops = my_base->is_edge_mode() ? 0 : my_base->get_n_loops();
    const int row_height = Environment->getSkin()->getFont()->getDimension(L"A").Height + 10;

    while (n_loop_buttons < n_loops)
    {
        int ypos = loops_ypos + (n_loop_buttons / per_row) * row_height;
        add_row(ypos, ACTION_TEST_LOOP, n_loop_buttons, per_row);
        n_loop_buttons += per_row;
    }

    for (const button_entry& b : buttons)
        if (b.action == ACTION_TEST_LOOP)
            b.button->setVisible(b.value < n_loops);

    const int n_rows = (n_loops + per_row - 1) / per_row;
    const int ypos = loops_ypos + n_rows * row_height + (n_rows > 0 ? 4 : 0);
    const int bottom = core::max_(ypos, getRelativePosition().getHeight());

    if (report)
        report->setRelativePosition(core::rect<s32>(6, ypos, getRelativePosition().getWidth() - 4, bottom));
}

std::wstring Clip_Debug_Widget::button_text(const button_entry& b)
{
    static const wchar_t* ops[CLIP_OP_COUNT] = { L"Add", L"Subtract", L"Semisolid", L"Clip Brush", L"Intersect Brush" };
    static const wchar_t* stages[CLIP_STAGE_COUNT] = { L"Input", L"Bisected", L"Common", L"Initial", L"Groups",
        L"Loops", L"Classified", L"Melded", L"Result" };
    static const wchar_t* sides[3] = { L"Brush", L"Scene", L"Both" };
    static const wchar_t* edges[3] = { L"Previous", L"Run Edge", L"Next" };
    static const wchar_t* faces[3] = { L"Previous", L"All", L"Next" };

    auto mark = [](bool selected, const wchar_t* text) { return std::wstring(selected ? L"> " : L"") + text; };

    switch (b.action)
    {
    case ACTION_RUN: return mark(my_base->get_op() == b.value, ops[b.value]);
    case ACTION_STAGE: return mark(my_base->get_stage() == b.value, stages[b.value]);
    case ACTION_SIDE: return mark(my_base->get_side() == b.value, sides[b.value]);
    case ACTION_FACE: return faces[b.value + 1];
    case ACTION_EDGE: return edges[b.value + 1];
    case ACTION_ONLY_CLIPPED: return my_base->is_only_clipped() ? L"Faces: touched by the clip" : L"Faces: all";
    case ACTION_TEST_LOOP:
    {
        std::wstring text = L"Run loop " + std::to_wstring(b.value) + my_base->get_loop_outcome(b.value);
        return mark(my_base->get_tested_loop() == b.value, text.c_str());
    }
    case ACTION_VIEW: return my_base->is_view_enabled() ? L"3D view: clip debug" : L"3D view: normal";
    }
    return L"";
}

void Clip_Debug_Widget::refresh()
{
    layout_loop_buttons();

    for (const button_entry& b : buttons)
        b.button->setText(button_text(b).c_str());

    std::vector<std::pair<std::wstring, video::SColor>> entries;
    my_base->get_legend(entries);

    for (size_t i = 0; i < legend.size(); i++)
    {
        legend[i]->setText(i < entries.size() ? entries[i].first.c_str() : L"");
        if (i < entries.size())
            legend[i]->setOverrideColor(entries[i].second);
    }

    if (report)
        report->setText(my_base->get_report().c_str());
}

void Clip_Debug_Widget::do_action(int action, int value)
{
    switch (action)
    {
    case ACTION_RUN: my_base->run(value); break;
    case ACTION_STAGE: my_base->set_stage(value); break;
    case ACTION_SIDE: my_base->set_side(value); break;
    case ACTION_FACE:
        if (value == 0)
            my_base->select_all_faces();
        else
            my_base->step_face(value);
        break;
    case ACTION_ONLY_CLIPPED: my_base->toggle_only_clipped(); break;
    case ACTION_VIEW: my_base->toggle_view(); break;
    case ACTION_TEST_LOOP: my_base->test_loop(value); break;
    case ACTION_EDGE:
        if (value == 0)
            my_base->test_edge();
        else
            my_base->step_edge(value);
        break;
    }

    refresh();
}

bool Clip_Debug_Widget::OnEvent(const SEvent& event)
{
    if (event.EventType == EET_GUI_EVENT && event.GUIEvent.EventType == EGET_BUTTON_CLICKED)
    {
        for (const button_entry& b : buttons)
        {
            if (event.GUIEvent.Caller == b.button)
            {
                do_action(b.action, b.value);
                return true;
            }
        }
    }

    return IGUIElement::OnEvent(event);
}

//===================================================
// Clip Debug Base
//

void Clip_Debug_Base::show()
{
    core::rect<s32> client_rect(core::vector2di(0, 0), panel->getClientRect()->getAbsolutePosition().getSize());

    widget = new Clip_Debug_Widget(env, panel->getClientRect(), this, my_ID, client_rect);
    widget->show();
    widget->drop();

    update_view();
}

void Clip_Debug_Base::widget_closing(Clip_Debug_Widget* w)
{
    //a replacement may already have been created
    if (w != widget)
        return;

    widget = NULL;
    update_view();
}

void Clip_Debug_Base::set_scene(geometry_scene* g_scene_)
{
    tool_base::set_scene(g_scene_);

    capture.clear();
    select_all_faces();
    update_view();

    if (widget)
        widget->refresh();
}

void Clip_Debug_Base::update_view()
{
    bool active = widget && view_enabled && !capture.empty();

    TestPanel_3D::set_debug_view(active ? this : NULL);
}

void Clip_Debug_Base::run(int op)
{
    select_all_faces();
    capture.clear();

    if (g_scene)
        g_scene->geoNode()->capture_active_brush_clip(op, capture);

    view_enabled = true;
    update_view();
}

bool Clip_Debug_Base::is_clipped_face(int side_i, int f_i)
{
    //temp_b is only set once the clip gets as far as the loops
    const clip_debug_mesh& m = capture.meshes[CLIP_STAGE_LOOPS][side_i];

    return !m.valid || (f_i < (int)m.faces.size() && m.faces[f_i].temp_b);
}

std::vector<std::pair<int, int>> Clip_Debug_Base::get_faces()
{
    std::vector<std::pair<int, int>> ret;

    //faces keep their index through every stage
    for (int s = 0; s < CLIP_SIDE_COUNT; s++)
    {
        if (!show_side(s))
            continue;

        const clip_debug_mesh& m = capture.meshes[CLIP_STAGE_INPUT][s];

        for (int f_i = 0; f_i < (int)m.faces.size(); f_i++)
            if (!only_clipped || is_clipped_face(s, f_i))
                ret.push_back(std::pair<int, int>(s, f_i));
    }

    return ret;
}

void Clip_Debug_Base::step_face(int dir)
{
    int n = get_faces().size();
    clear_tests();

    if (n == 0)
        face_pos = -1;
    else if (face_pos == -1)
        face_pos = dir > 0 ? 0 : n - 1;
    else
        face_pos = (face_pos + dir + n) % n;
}

bool Clip_Debug_Base::get_selected_face(int& side_i, int& f_i)
{
    std::vector<std::pair<int, int>> faces = get_faces();

    if (face_pos < 0 || face_pos >= (int)faces.size())
        return false;

    side_i = faces[face_pos].first;
    f_i = faces[face_pos].second;
    return true;
}

std::vector<std::pair<int, int>> Clip_Debug_Base::get_edges()
{
    std::vector<std::pair<int, int>> ret;
    std::vector<std::pair<int, int>> faces = get_faces();
    std::vector<bool> seen[CLIP_SIDE_COUNT];

    const bool single = face_pos >= 0 && face_pos < (int)faces.size();

    for (int s = 0; s < CLIP_SIDE_COUNT; s++)
        seen[s].resize(capture.meshes[CLIP_STAGE_COMMON_TOPOLOGY][s].edges.size(), false);

    for (int i = 0; i < (int)faces.size(); i++)
    {
        if (single && i != face_pos)
            continue;

        const int s = faces[i].first;
        const clip_debug_mesh& m = capture.meshes[CLIP_STAGE_COMMON_TOPOLOGY][s];

        if (!m.valid || faces[i].second >= (int)m.faces.size())
            continue;

        for (int e_i : m.faces[faces[i].second].edges)
        {
            //only these can be classified. The rest are common edges, or were bisected
            if (is_valid_edge(m, e_i) && !seen[s][e_i] && m.edges[e_i].topo_group == 2)
            {
                seen[s][e_i] = true;
                ret.push_back(std::pair<int, int>(s, e_i));
            }
        }
    }

    return ret;
}

void Clip_Debug_Base::step_edge(int dir)
{
    const int n = get_edges().size();

    edge_tested = false;

    if (n == 0)
        edge_pos = -1;
    else if (edge_pos == -1)
        edge_pos = dir > 0 ? 0 : n - 1;
    else
        edge_pos = (edge_pos + dir + n) % n;

    if (edge_pos != -1 && stage_draw_type(stage) != DRAW_EDGES)
        stage = CLIP_STAGE_INITIAL_TOPOLOGY;
}

bool Clip_Debug_Base::is_edge_mode()
{
    return stage_draw_type(stage) == DRAW_EDGES && edge_pos >= 0 && edge_pos < (int)get_edges().size();
}

void Clip_Debug_Base::test_edge()
{
    std::vector<std::pair<int, int>> edges = get_edges();

    if (edge_pos < 0 || edge_pos >= (int)edges.size())
        return;

    //show the result
    if (stage_draw_type(stage) != DRAW_EDGES)
        stage = CLIP_STAGE_INITIAL_TOPOLOGY;

    const int s = edges[edge_pos].first;
    const int e_i = edges[edge_pos].second;

    std::cout << "clip debug: initial topology of " << (s == CLIP_SIDE_BRUSH ? "brush" : "scene") << " edge " << e_i << std::endl;

    test_initial_topology(capture.edge_contexts[s], e_i, edge_test);
    edge_tested = true;
}

void Clip_Debug_Base::draw_selected_edge(video::IVideoDriver* driver)
{
    std::vector<std::pair<int, int>> edges = get_edges();

    if (stage_draw_type(stage) != DRAW_EDGES || edge_pos < 0 || edge_pos >= (int)edges.size())
        return;

    const int s = edges[edge_pos].first;
    const clip_debug_mesh& m = capture.meshes[CLIP_STAGE_COMMON_TOPOLOGY][s];
    const clip_debug_mesh& other = capture.meshes[CLIP_STAGE_COMMON_TOPOLOGY][s == CLIP_SIDE_BRUSH ? CLIP_SIDE_SCENE : CLIP_SIDE_BRUSH];

    video::SMaterial material;
    material.Lighting = false;
    material.MaterialType = video::EMT_SOLID;
    material.Thickness = 3.0;
    driver->setMaterial(material);

    const poly_edge& e = m.edges[edges[edge_pos].second];
    driver->draw3DLine(m.vertices[e.v0].V, m.vertices[e.v1].V, COL_WHITE);

    material.Thickness = 1.0;
    driver->setMaterial(material);

    if (!edge_tested)
        return;

    for (int i = 0; i < (int)edge_test.faces.size(); i++)
    {
        const clip_edge_face_test& t = edge_test.faces[i];

        draw_cross(driver, t.point, 3, i == edge_test.decided_by ? COL_YELLOW : COL_GREY);

        //the face which decided
        if (i == edge_test.decided_by && t.face < (int)other.faces.size())
        {
            const poly_face& f = other.faces[t.face];

            for (const poly_loop& loop : f.loops)
                draw_loop(driver, other, loop, COL_CYAN, true);

            driver->draw3DLine(t.point, t.point + f.m_normal * 24, COL_CYAN);
        }
    }
}

void Clip_Debug_Base::report_edge(std::wstringstream& ss)
{
    std::vector<std::pair<int, int>> edges = get_edges();

    if (edge_pos < 0 || edge_pos >= (int)edges.size())
        return;

    const int s = edges[edge_pos].first;
    const int e_i = edges[edge_pos].second;
    const clip_debug_mesh& m = capture.meshes[CLIP_STAGE_COMMON_TOPOLOGY][s];
    const poly_edge& e = m.edges[e_i];

    auto group_name = [](int g)
    {
        static const wchar_t* names[4] = { L"front", L"behind", L"not classified", L"common" };
        return g >= 0 && g < 4 ? names[g] : L"undef";
    };

    ss << L"Edge " << e_i << (s == CLIP_SIDE_BRUSH ? L" of brush" : L" of scene") << L" (" << edge_pos + 1 << L" / " << edges.size() << L")\n";

    for (int v : { e.v0, e.v1 })
        ss << L" vertex " << v << L": " << m.vertices[v].V.X << L", " << m.vertices[v].V.Y << L", " << m.vertices[v].V.Z << L"\n";

    const clip_debug_mesh& initial = capture.meshes[CLIP_STAGE_INITIAL_TOPOLOGY][s];
    const clip_debug_mesh& groups = capture.meshes[CLIP_STAGE_TOPOLOGY_GROUPS][s];

    if (e_i < (int)initial.edges.size())
        ss << L"after initial topology: " << group_name(initial.edges[e_i].topo_group) << L"\n";

    if (e_i < (int)groups.edges.size())
    {
        const bool swapped = capture.op == CLIP_OP_SUBTRACT || capture.op == CLIP_OP_INTERSECT_BRUSH;
        ss << L"after topology groups: " << group_name(groups.edges[e_i].topo_group) << (swapped ? L" (swapped, rule is subtract)" : L"") << L"\n";
    }

    if (!edge_tested)
        return;

    ss << L"Run: " << group_name(edge_test.result() == TOP_UNDEF ? 2 : edge_test.result()) << L"\n";

    if (edge_test.faces.empty())
        ss << L" touches no faces, so it is classified later, by topology groups\n";

    for (int i = 0; i < (int)edge_test.faces.size(); i++)
    {
        const clip_edge_face_test& t = edge_test.faces[i];

        ss << L" face " << t.face << L": " << group_name(t.topology);

        if (t.topology_old != t.topology)
            ss << L" (old method: " << group_name(t.topology_old) << L")";

        if (t.vertex == e.v0 || t.vertex == e.v1)
            ss << L", at vertex " << t.vertex;

        if (i == edge_test.decided_by)
            ss << L" <- used";
        ss << L"\n";

        if (t.vertex != e.v0 && t.vertex != e.v1)
            ss << L" ** met at " << t.point.X << L", " << t.point.Y << L", " << t.point.Z << L" (vertex " << t.vertex << L"), not an end of the edge\n";
    }
}

int Clip_Debug_Base::get_n_loops()
{
    int s, f_i;

    if (!get_selected_face(s, f_i) || !capture.contexts[s].valid())
        return 0;

    return capture.contexts[s].pf4->faces[f_i].loops.size();
}

void Clip_Debug_Base::test_loop(int p_i)
{
    int s, f_i;

    if (p_i >= get_n_loops() || !get_selected_face(s, f_i))
        return;

    std::cout << "clip debug: classify " << (s == CLIP_SIDE_BRUSH ? "brush" : "scene") << " face " << f_i << ", loop " << p_i << std::endl;

    test_classify_loop(capture.contexts[s], f_i, p_i, loop_test);
    tested_loop = p_i;
}

//What the recorded clip decided for a loop, found by looking for it in the classified loops
std::wstring Clip_Debug_Base::get_loop_outcome(int p_i)
{
    int s, f_i;

    if (p_i >= get_n_loops() || !get_selected_face(s, f_i))
        return L"";

    const poly_face& face = capture.contexts[s].pf4->faces[f_i];
    const clip_debug_mesh& m = capture.meshes[CLIP_STAGE_CLASSIFIED][s];

    if (!face.temp_b || !m.valid)
        return L"";

    for (const poly_loop& loop : m.faces[f_i].loops)
        if (loop.vertices == face.loops[p_i].vertices)
            return loop.topo_group == LOOP_SOLID ? L" (+)" : L" (-)";

    return L" (none)";
}

void Clip_Debug_Base::draw_face_edges(video::IVideoDriver* driver, const clip_debug_mesh& m, int f_i, std::vector<bool>& drawn)
{
    for (int e_i : m.faces[f_i].edges)
    {
        //edges are given topo_group -1 when they have been bisected
        if (!is_valid_edge(m, e_i) || drawn[e_i] || m.edges[e_i].topo_group == -1)
            continue;

        drawn[e_i] = true;

        const poly_edge& e = m.edges[e_i];
        driver->draw3DLine(m.vertices[e.v0].V, m.vertices[e.v1].V, edge_color(e));
    }
}

void Clip_Debug_Base::draw(video::IVideoDriver* driver)
{
    video::SMaterial material;
    material.Lighting = false;
    material.Thickness = 1.0;
    material.MaterialType = video::EMT_SOLID;

    driver->setTransform(video::ETS_WORLD, core::IdentityMatrix);
    driver->setMaterial(material);

    //the input, for reference. Drawn first, the depth test is <= so the colored lines go over it
    for (int s = 0; s < CLIP_SIDE_COUNT; s++)
    {
        const clip_debug_mesh& m = capture.meshes[CLIP_STAGE_INPUT][s];

        for (const poly_face& f : m.faces)
            for (const poly_loop& loop : f.loops)
                draw_loop(driver, m, loop, COL_DIM, false);
    }

    const int draw_type = stage_draw_type(stage);
    std::vector<std::pair<int, int>> faces = get_faces();

    bool single = face_pos >= 0 && face_pos < (int)faces.size();

    std::vector<bool> drawn[CLIP_SIDE_COUNT];
    for (int s = 0; s < CLIP_SIDE_COUNT; s++)
        drawn[s].resize(capture.meshes[stage][s].edges.size(), false);

    for (int i = 0; i < (int)faces.size(); i++)
    {
        if (single && i != face_pos)
            continue;

        const int s = faces[i].first;
        const int f_i = faces[i].second;
        const clip_debug_mesh& m = capture.meshes[stage][s];

        if (!m.valid || f_i >= (int)m.faces.size())
            continue;

        const poly_face& f = m.faces[f_i];

        if (draw_type == DRAW_EDGES)
        {
            draw_face_edges(driver, m, f_i, drawn[s]);

            //vertices which the clip added
            const int n_input = capture.meshes[CLIP_STAGE_INPUT][s].vertices.size();
            for (int v : f.vertices)
                if (v >= n_input && is_valid_vertex(m, v))
                    draw_cross(driver, m.vertices[v].V, 2, COL_CYAN);
        }
        else
        {
            for (const poly_loop& loop : f.loops)
                draw_loop(driver, m, loop, loop_color(loop, draw_type), draw_type != DRAW_LOOPS_BY_DEPTH);
        }

        if (single)
        {
            if (tested_loop != -1)
            {
                //loops are numbered as in this stage, whichever one is showing
                const clip_debug_mesh& m_loops = capture.meshes[CLIP_STAGE_LOOPS][s];

                if (m_loops.valid && f_i < (int)m_loops.faces.size() && tested_loop < (int)m_loops.faces[f_i].loops.size())
                    draw_loop(driver, m_loops, m_loops.faces[f_i].loops[tested_loop], COL_WHITE, true);

                for (const core::vector3df& p : loop_test.graph.points)
                    draw_cross(driver, p, 2, COL_YELLOW);
            }

            draw_cross(driver, f.m_center, 3, COL_CYAN);
            driver->draw3DLine(f.m_center, f.m_center + f.m_normal * 24, COL_CYAN);
        }
    }

    draw_selected_edge(driver);
}

void Clip_Debug_Base::get_legend(std::vector<std::pair<std::wstring, video::SColor>>& ret)
{
    if (capture.empty())
        return;

    auto add = [&](const wchar_t* text, video::SColor col) { ret.push_back(std::pair<std::wstring, video::SColor>(text, col)); };

    switch (stage_draw_type(stage))
    {
    case DRAW_LOOPS_BY_DEPTH:
        add(L"outer loop", COL_GREEN);
        add(L"hole", COL_BLUE);
        break;
    case DRAW_EDGES:
        //do_topology_groups swaps front and behind when the rule is subtract
        add(stage == CLIP_STAGE_TOPOLOGY_GROUPS ? L"edge kept" : L"edge in front", COL_GREEN);
        add(stage == CLIP_STAGE_TOPOLOGY_GROUPS ? L"edge clipped away" : L"edge behind", COL_RED);
        add(L"edge not classified", COL_YELLOW);
        add(L"edge common to both", COL_MAGENTA);
        break;
    case DRAW_LOOPS:
        add(L"loop solid", COL_GREEN);
        add(L"loop hollow", COL_BLUE);
        add(L"inner loop not classified (error)", COL_YELLOW);
        add(L"outer loop (ignored)", COL_GREY);
        break;
    case DRAW_SPLIT_LOOPS:
        add(L"loop positive", COL_GREEN);
        add(L"loop negative", COL_RED);
        break;
    }
}

std::wstring Clip_Debug_Base::get_report()
{
    std::wstringstream ss;

    if (capture.empty())
    {
        ss << L"Load the scene as it was before the operation which breaks it, with the active brush in place, "
            L"then run the operation above. The scene is not changed.";
        return ss.str();
    }

    if (is_edge_mode())
    {
        report_edge(ss);
        return ss.str();
    }

    ss << clip_stage_name(stage) << L"\n";
    ss << L"overlapping scene brushes: " << capture.n_scene_brushes << L"\n";
    ss << L"intersections: " << capture.n_intersections << L"\n";

    if (capture.n_intersections == 0)
        ss << L"No intersections, the clip stopped early.\n";

    std::vector<std::pair<int, int>> faces = get_faces();

    for (int s = 0; s < CLIP_SIDE_COUNT; s++)
    {
        if (!show_side(s))
            continue;

        const clip_debug_mesh& m = capture.meshes[stage][s];
        ss << L"\n" << (s == CLIP_SIDE_BRUSH ? L"Brush: " : L"Scene: ");

        if (!m.valid)
        {
            ss << L"not recorded at this stage\n";
            continue;
        }

        int n_loops = 0, n_bad_loops = 0, n_edges = 0, n_unclassified = 0;

        for (const poly_face& f : m.faces)
            for (const poly_loop& loop : f.loops)
            {
                n_loops++;
                if (f.temp_b && loop.type == LOOP_INNER && loop.topo_group == LOOP_UNDEF)
                    n_bad_loops++;
            }

        for (const poly_edge& e : m.edges)
            if (e.topo_group != -1)
            {
                n_edges++;
                if (e.topo_group == 2)
                    n_unclassified++;
            }

        ss << m.faces.size() << L" faces, " << n_edges << L" edges, " << m.vertices.size() << L" vertices, " << n_loops << L" loops\n";

        if (stage == CLIP_STAGE_TOPOLOGY_GROUPS && n_unclassified > 0)
            ss << L"** " << n_unclassified << L" edges not classified\n";

        if (stage == CLIP_STAGE_LOOPS && n_bad_loops > 0)
            ss << L"** " << n_bad_loops << L" inner loops not classified\n";
    }

    if (tested_loop != -1)
    {
        auto result_name = [](int result) { return result == 0 ? L"positive" : result == 1 ? L"negative" : L"unknown"; };

        ss << L"\nLoop " << tested_loop << L": " << result_name(loop_test.result) << L"\n";

        if (loop_test.skipped)
            ss << L"skipped, the loop is empty or undef\n";
        else if (loop_test.coplanar_face != -1)
            ss << L"decided by an identical loop on face " << loop_test.coplanar_face << L" of the other polyfold\n";
        else
        {
            ss << L"classify_loop: " << (loop_test.topology == TOP_FRONT ? L"front" : loop_test.topology == TOP_BEHIND ? L"behind" : L"undef")
                << (loop_test.graph.points.size() > 0 ? L", from a test point\n" : L", from an edge of the loop\n");

            for (const core::vector3df& p : loop_test.graph.points)
                ss << L" point " << p.X << L", " << p.Y << L", " << p.Z << L"\n";
        }

        if (loop_test.unchanged_face)
            ss << L"the clip did not touch this face\n";
    }

    if (face_pos >= 0 && face_pos < (int)faces.size())
    {
        const int s = faces[face_pos].first;
        const int f_i = faces[face_pos].second;
        const clip_debug_mesh& m = capture.meshes[stage][s];

        ss << L"\nFace " << f_i << (s == CLIP_SIDE_BRUSH ? L" of brush" : L" of scene") << L" (" << face_pos + 1 << L" / " << faces.size() << L")\n";

        if (m.valid && f_i < (int)m.faces.size())
        {
            const poly_face& f = m.faces[f_i];

            if (s == CLIP_SIDE_SCENE)
                ss << L"element id " << f.element_id << L", face id " << f.face_id << L"\n";

            ss << L"normal " << f.m_normal.X << L", " << f.m_normal.Y << L", " << f.m_normal.Z << L"\n";
            ss << f.edges.size() << L" edges, " << f.loops.size() << L" loops\n";

            for (size_t p = 0; p < f.loops.size(); p++)
            {
                const poly_loop& loop = f.loops[p];
                ss << L" loop " << p << L": " << loop.vertices.size() << L" verts, "
                    << (loop.type == LOOP_INNER ? L"inner" : L"outer") << L", "
                    << (loop.topo_group == LOOP_SOLID ? L"solid" : loop.topo_group == LOOP_HOLLOW ? L"hollow" : L"undef")
                    << L", depth " << loop.depth << L"\n";
            }
        }
    }
    else
        ss << L"\nShowing " << faces.size() << L" faces\n";

    return ss.str();
}
