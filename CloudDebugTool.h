#ifndef _CLOUD_DEBUG_TOOL_H_
#define _CLOUD_DEBUG_TOOL_H_

#include <irrlicht.h>
#include <string>
#include <vector>
#include "GUI_tools.h"

// Cloud Debug Tool
//
// Swaps the shader used by clouds (Material_Groups_Base::Material_Clouds_Type) between several views.
// The views are added in initialize_materials. The choice remains when the tool is closed.

class Cloud_Debug_Base;
class Flat_Button;

class Cloud_Debug_Widget : public gui::IGUIElement
{
public:
    Cloud_Debug_Widget(gui::IGUIEnvironment* env, gui::IGUIElement* parent, Cloud_Debug_Base*, s32 id, core::rect<s32> rect);

    void show();
    void refresh();
    virtual bool OnEvent(const SEvent& event);

private:
    std::vector<Flat_Button*> buttons; //one for each view
    Cloud_Debug_Base* my_base = NULL;
};

class Cloud_Debug_Base : public tool_base
{
    struct cloud_view
    {
        std::wstring name;
        video::E_MATERIAL_TYPE type;
    };

public:
    Cloud_Debug_Base(std::wstring name, int my_id, gui::IGUIEnvironment* env, multi_tool_panel* panel)
        : tool_base(name, my_id, env, panel) {}

    virtual void show() override;

    //The first view added is the normal one
    void add_view(std::wstring name, s32 material_type);
    void select_view(int n);

    int get_n_views() { return (int)views.size(); }
    int get_selected_view() { return selected; }
    std::wstring get_view_name(int n) { return views[n].name; }
    //false if the shader did not compile
    bool is_valid_view(int n) { return (s32)views[n].type > 0; }

private:
    std::vector<cloud_view> views;
    int selected = 0;
};

class Cloud_Debug_Tool
{
    static Cloud_Debug_Base* base;
    static multi_tool_panel* panel;

public:

    static void show()
    {
        panel->add_tool(base);
    }

    static void initialize(Cloud_Debug_Base* base_, multi_tool_panel* panel_)
    {
        base = base_;
        panel = panel_;
    }

    static Cloud_Debug_Base* get_base()
    {
        return base;
    }
};

#endif
