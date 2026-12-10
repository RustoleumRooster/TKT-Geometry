#pragma once

#ifndef _LIGHT_SYSTEM_TOOL_H_
#define _LIGHT_SYSTEM_TOOL_H_

#include <string>
#include <unordered_map>
#include "GUI_tools.h"
#include "NodeClassesTool.h"
#include "CameraPanel.h"
#include "fonts.h"

class CameraQuad;
class LM_Viewer_Window;
class Light_System_Base;
class Module_GUI_Element;
class Vulkan_Workflow;
class VkModule_Properties_Base;
class tkt_graph_node;
class tkt_graph_presenter;
class Vulkan_Workflow_Presenter;
class Light_System_Options_Tool;
class Vk_Add_Module_Base;

class System_GUI_Element : public gui::IGUIElement
{
public:
    //! constructor
    System_GUI_Element(Light_System_Base* base, gui::IGUIEnvironment* environment, IGUIElement* parent, s32 id, core::rect<s32> rectangle);

    //! destructor
    virtual ~System_GUI_Element();

    virtual void draw();

    virtual bool OnEvent(const SEvent& event);

    void left_click();

    Vulkan_Workflow* m_workflow = NULL;
    Light_System_Base* my_base;

};

class Module_GUI_Element : public gui::IGUIElement
{
public:
    //! constructor
    Module_GUI_Element(Light_System_Base* base, gui::IGUIEnvironment* environment, IGUIElement* parent, s32 id, core::rect<s32> rectangle);

    //! destructor
    virtual ~Module_GUI_Element();

    virtual void draw();
    virtual void move(vector2di d) override;

    virtual bool OnEvent(const SEvent& event);
    void resize(core::dimension2di);

    void left_click();

    std::wstring text;
    vector2di click_pos;
    vector2di drag_pos;
    bool bDragging = false;
    bool bMouseDown = false;
    bool bShiftClick = false;
    tkt_graph_node* m_node = NULL;
    Light_System_Base* my_base;
    int module_index = 0;   //index into the cached text positions
};
namespace reflect
{
    struct input_type;
    struct output_type;
}
class Hookup_GUI_Element : public gui::IGUIElement
{
public:
    //! constructor
    Hookup_GUI_Element(Light_System_Base* base, gui::IGUIEnvironment* environment, IGUIElement* parent, s32 id, core::rect<s32> rectangle);

    tkt_graph_node* m_node = NULL;
    reflect::input_type* m_input = NULL;    //exactly one of these is set
    reflect::output_type* m_output = NULL;
    bool is_input = false;
    Light_System_Base* my_base;

    reflect::input_type* get_input() { return m_input; }     //NULL for an output
    reflect::output_type* get_output() { return m_output; }  //NULL for an input

    virtual void draw();
    //virtual void move(vector2di d) override;

    virtual bool OnEvent(const SEvent& event);

    void left_click();

    vector2di click_pos;
    bool bMouseDown = false;
};

//also an IEventReceiver, so its context menu (ContextMenuOwner) can send the selected item back here
class LM_System_Panel : public TestPanel_2D, public irr::IEventReceiver
{
public:
    LM_System_Panel(gui::IGUIEnvironment* environment, video::IVideoDriver* driver, gui::IGUIElement* parent, LM_Viewer_Window* win, s32 id, core::rect<s32> rectangle);
    ~LM_System_Panel();

    virtual scene::ICameraSceneNode* getCamera();
    virtual void Initialize(geometry_scene* geo_scene);
    virtual void setAxis(int);
    virtual void render();

    virtual bool OnEvent(const SEvent& event);
    //virtual void left_click(core::vector2di pos);
    virtual void drawGrid(video::IVideoDriver* driver, const video::SMaterial material);

    void setGridSpacing(int spacing);
    virtual void resize(core::dimension2d<u32> new_size);

    void clear_childern();
    virtual void disconnect_panel() override;
    virtual void startCameraPan(vector2di) override;
    virtual void cameraPan(vector2di) override;

    void showTriangles(bool);
    void showLightmap(bool);

    video::ITexture* uv_texture = NULL;
    void showMaterialGroup(int mg);

    void set_base(Light_System_Base* b) { m_base = b; }

    System_GUI_Element* system_gui_element = NULL;

protected:
    vector2di cameraDragStartPos;
    

    virtual void left_click(core::vector2di);
    virtual void right_click(core::vector2di);
    int gridSpace = 128;

    virtual void OnMenuItemSelected(gui::IGUIContextMenu* menu);

    Light_System_Base* m_base = NULL;
};

struct lm_system_struct
{
    bool aVariable = false;

    REFLECT()
};

struct lm_system_options_struct
{
    bool option_1;
};

class Flat_Button;

class Light_System_Widget : public gui::IGUIElement
{

public:
    Light_System_Widget(gui::IGUIEnvironment* env, gui::IGUIElement* parent, Light_System_Base*, s32 id, core::rect<s32> rect);
    ~Light_System_Widget();

    void show();
    void onRefresh();

    //u32 get_total_height() { return total_height; }

    void click_OK();
    virtual bool OnEvent(const SEvent& event);

    int OK_BUTTON_ID = 0;
    int my_ID;

    Reflected_Widget_EditArea* my_widget = NULL;

    //mini_header* header = NULL;
    Flat_Button* my_button = NULL;
    gui::IGUIImage* my_image = NULL;
    gui::IGUIStaticText* my_text = NULL;

    geometry_scene* g_scene = NULL;
    Light_System_Base* my_base = NULL;
    gui::IGUIElement* edit_panel = NULL;

    //u32 total_height = 0;
};

//The Lighting Options sub-panel: lm_system_struct and the Ok button
class Light_System_Options_Tool : public tool_base
{
public:
    Light_System_Options_Tool(std::wstring name, int my_id, gui::IGUIEnvironment* env, Light_System_Base* base)
        : tool_base(name, my_id, env, NULL), my_base(base) {}

    virtual void show() override;

    Light_System_Base* my_base;
};

//The Add Module sub-panel: the module types the workflow's presenter lists, as an inheritance
//tree. Types it can't add (Vulkan_Module, Geometry_Module) are greyed out
class Vk_Add_Module_Base : public Class_Tree_Base
{
public:
    Vk_Add_Module_Base(std::wstring name, int my_id, gui::IGUIEnvironment* env, Light_System_Base* base)
        : Class_Tree_Base(name, my_id, env, NULL), my_base(base) {}

    virtual std::vector<reflect::TypeDescriptor_Struct*> get_types() override;
    virtual bool is_placeable(reflect::TypeDescriptor_Struct* type) override;

    virtual const wchar_t* button_label() override { return L"Add"; }
    virtual void click_button() override;

    virtual void show() override;   //rebuilds the list first: it depends on the presenter

    Light_System_Base* my_base;
};

//The Lighting panel's contents: a header per sub-panel, created together, in a fixed order.
//Destroyed whenever the tool panel lays out again (another tool shown, or Lighting closed)
class Light_System_Sub_Panels : public multi_tool_panel
{
public:
    Light_System_Sub_Panels(Light_System_Base* base, gui::IGUIEnvironment* env, gui::IGUIElement* parent, s32 id, core::rect<s32> rect)
        : multi_tool_panel(env, parent, id, rect), my_base(base) {}

    ~Light_System_Sub_Panels();

    Light_System_Base* my_base;
};

class Light_System_Base : public simple_reflected_tool_base
{
public:
    Light_System_Base(std::wstring name, int my_id, gui::IGUIEnvironment* env, multi_tool_panel* panel) :
        simple_reflected_tool_base(name, my_id, env, panel), lm_options{ true }
        {
        font = (AGG_TT_Font*)(env->getSkin()->getFont());
        }

    ~Light_System_Base();

    virtual void show();
    void refresh();
    void select(int sel);
    virtual void set_scene(geometry_scene* gs) override;

    virtual void initialize(std::wstring name_, int my_id, gui::IGUIEnvironment* env_, geometry_scene* g_scene_, multi_tool_panel* panel_)
    {}

    void initialize();

    void setCameraQuad(CameraQuad* cameraQuad_) { cameraQuad = cameraQuad_; }
    void close_uv_panel();
    void refresh_panel_view();
    void auto_layout_modules();
    //adds a module of type to the workflow, at the top left of the graph view, and selects it
    void add_module(reflect::TypeDescriptor_Struct* type);
    void rebuild_graph_view();

    virtual void* getObj() {
        return &m_struct;
    }

    virtual void* getOptions() {
        return &lm_options;
    }

    virtual void init_member(reflect::TypeDescriptor_Struct* flat_typeDescriptor, std::vector<int> tree_pos);
    virtual void write_attributes(reflect::TypeDescriptor_Struct* flat_typeDescriptor);

    void save_workflow();

    std::string GetSelectedString();
    TextureInfo* GetSelectedTexture();

    s32 getWidgetHeight();
    void setWidgetHeight(s32);

    void draw_text();
    void draw_lines(video::IVideoDriver*);

    //==========================================
    // Editing connections in the graph view (all positions are screen coords)
    //
    //  drag from a port to a port of the other direction: connect them
    //  drag from a connected input to empty space:        disconnect it
    //  right-click an input:                              disconnect it
    //  right-click an output:                             disconnect everything it feeds
    //  right-click a module:                              context menu (Delete Module(s)); an
    //                                                     unselected module is selected first
    //
    void begin_port_drag(Hookup_GUI_Element* from, vector2di pos);
    void update_port_drag(vector2di pos);
    void end_port_drag(vector2di pos);
    void graph_right_click(vector2di pos);
    Hookup_GUI_Element* find_hookup_at(vector2di pos);
    Module_GUI_Element* find_module_at(vector2di pos);

    //deletes the selected modules the presenter allows, and rebuilds the graph view
    void delete_selected_modules();

    //rebuilds the graph view at the next LM_System_Panel::render. Never rebuild directly from
    //a graph element's OnEvent: the rebuild destroys every graph element, including the caller
    void request_graph_rebuild();
    bool graph_dirty = false;

    Hookup_GUI_Element* drag_from = NULL;
    vector2di drag_end;
    bool drag_moved = false;
    int drag_target_state = 0;  //over a port of the other direction: 1 can connect, -1 can't; 0 otherwise

    //accumulated camera pan, reapplied when the graph view is rebuilt
    vector2di view_offset{ 0,0 };
//private:


    AGG_TT_Font* font = NULL;

    CachedText_Manager* cached_texts[2] = { NULL,NULL };

    std::vector<std::pair<Hookup_GUI_Element*, Hookup_GUI_Element*>> gui_connections;

    //==========================================
    // Graph view
    //
    // The view only talks to the graph through the presenter (tkt_graph_presenter.h):
    // which nodes / ports / wires to show, edits, selection.
    //

    //NULL when there's no graph to show
    tkt_graph_presenter* graph();

    //height of a node's body: its visible ports
    int node_body_height(tkt_graph_node* node);

    //a node's box and title, with its port elements (add_port_elements)
    Module_GUI_Element* build_node_element(System_GUI_Element* system, tkt_graph_node* node);

    //a hookup per visible port, plus the port labels in cache; returns the body height
    int add_port_elements(gui::IGUIElement* node_base, CachedText& cache, vector2di node_pos, tkt_graph_node* node);

    //the hookup element showing each visible port (key: the input_type / output_type)
    std::unordered_map<const void*, Hookup_GUI_Element*> port_elements;

    //forgets every graph element (they've been, or are about to be, destroyed)
    void clear_graph_elements();

    Vulkan_Workflow* workflow = NULL; //not owned: the current scene's (geometry_scene::get_lightmap_workflow)
    Vulkan_Workflow_Presenter* presenter = NULL;  //owned; presents workflow
    void set_workflow(Vulkan_Workflow* wf);

    //the Lighting panel's sub-panels (Light_System_Sub_Panels), all created in initialize()
    Light_System_Options_Tool* options_tool = NULL;
    VkModule_Properties_Base* module_properties = NULL;   //edits the workflow's selected modules
    Vk_Add_Module_Base* add_module_tool = NULL;
    int active_sub_panel = 0;   //kept while the panel is closed
    int modules_added = 0;      //staggers added modules
    bool isNodeSelected(tkt_graph_node* node);

    int selection = -1;

    LM_System_Panel* m_panel = NULL;
    CameraQuad* cameraQuad = NULL;

    lm_system_options_struct lm_options;
    lm_system_struct m_struct;

    s32 widget_total_height = 0;

};

class Light_System_Tool
{
    static Light_System_Base* base;
    static multi_tool_panel* panel;

public:

    static void show()
    {
        panel->add_tool(base);
    }

    static Light_System_Base* get_base()
    {
        return base;
    }

    static void initialize(Light_System_Base* base_,  multi_tool_panel* panel_)
    {
        base = base_;
        panel = panel_;
    }
};

#endif