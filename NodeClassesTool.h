#ifndef _NODE_CLASSES_TOOL_H_
#define _NODE_CLASSES_TOOL_H_

#include <irrlicht.h>
#include "Reflection.h"
#include "GUI_tools.h"
#include "tree_struct.h"
#include "reflect_custom_types.h"

using namespace irr;

class Class_Tree_Base;
class geometry_scene;
class Reflected_Widget_EditArea;
class Flat_Button;

struct node_class_item
{
    //REFLECTED MEMBERS:
    int id;                 //index into Class_Tree_Base::get_types()
    std::string class_name;

    //DEFINES:
    DECLARE_TREE_FUNCTIONS(node_class_item)

    //NON REFLECTED MEMBERS:
    reflect::TypeDescriptor_Struct* typeDescriptor = NULL;
    bool placeable = true;
    bool selected = false;
    node_class_item* find_type(reflect::TypeDescriptor_Struct* tD);
    void set_selected_recursive(Class_Tree_Base*);
};

class Class_Tree_Widget : public gui::IGUIElement
{

public:
    Class_Tree_Widget(gui::IGUIEnvironment* env, gui::IGUIElement* parent, geometry_scene*, Class_Tree_Base*, s32 id, core::rect<s32> rect);
    ~Class_Tree_Widget();

    void show();
    void refresh();
    void onRefresh();

    void click_OK();
    virtual bool OnEvent(const SEvent& event);

    int OK_BUTTON_ID = 0;
    int STATIC_TEXT_ID = 0;
    int my_ID;

    Reflected_Widget_EditArea* my_widget = NULL;
    Flat_Button* my_button = NULL;
    gui::IGUIStaticText* my_static_text = NULL;

    geometry_scene* g_scene = NULL;
    Class_Tree_Base* my_base = NULL;
    gui::IGUIElement* edit_panel = NULL;
};

//================================================================
// Class_Tree_Base
//
// A tool listing a set of reflected types as an inheritance tree; click a type
// to select it. A type whose parent isn't in the set is shown at the top level.
// Subclasses say which types, which can be selected (the rest are greyed
// out), and what the button under the tree does.
//
class Class_Tree_Base : public simple_reflected_tool_base
{
public:
    Class_Tree_Base(std::wstring name, int my_id, gui::IGUIEnvironment* env, multi_tool_panel* panel);

    //the types to list. Subclass constructors call build_struct(): it can't run from this constructor
    virtual std::vector<reflect::TypeDescriptor_Struct*> get_types() = 0;
    virtual bool is_placeable(reflect::TypeDescriptor_Struct* /*type*/) { return true; }
    virtual std::string type_label(reflect::TypeDescriptor_Struct* type) { return type->alias ? type->alias : type->name; }

    virtual const wchar_t* button_label() { return L"Ok"; }
    virtual void click_button() {}

    virtual void show();
    void create_widget(gui::IGUIElement* parent, s32 id, core::rect<s32> rect);

    virtual reflect::TypeDescriptor_Struct* getFlatTypeDescriptor();

    virtual void widget_closing(Reflected_Widget_EditArea* widget) override;

    virtual void init_member(reflect::TypeDescriptor_Struct* flat_typeDescriptor, std::vector<int> tree_pos) override;

    virtual void write_attributes(reflect::TypeDescriptor_Struct* flat_typeDescriptor) override;

    virtual void toggle_expanded_struct(reflect::TypeDescriptor_Struct* flat_typeDescriptor, std::vector<int> tree_pos) override;

    void set_selected(node_class_item* item);

    std::string getStaticString();

    reflect::TypeDescriptor_Struct* getSelectedTypeDescriptor() { return selected_type; }

    //sel: a node_class_item::id
    void select(int sel);

    virtual void* getObj() {
        return &m_struct;
    }

    void build_struct();

protected:
    node_class_item make_item(reflect::TypeDescriptor_Struct* type);

    node_class_item m_struct;
    std::vector<reflect::TypeDescriptor_Struct*> types;   //get_types() at the last build_struct
    reflect::TypeDescriptor_Struct* selected_type = NULL;
};

//the scene node classes; the selected class is what gets placed in the scene
class Node_Classes_Base : public Class_Tree_Base
{
public:
    Node_Classes_Base(std::wstring name, int my_id, gui::IGUIEnvironment* env, multi_tool_panel* panel);

    virtual std::vector<reflect::TypeDescriptor_Struct*> get_types() override;
    virtual bool is_placeable(reflect::TypeDescriptor_Struct* type) override;

    virtual void set_scene(geometry_scene* g_scene_) override;
};

class Node_Classes_Tool
{
    static Node_Classes_Base* base;
    static multi_tool_panel* panel;

public:

    static void show()
    {
        panel->add_tool(base);
    }

    static void initialize(Node_Classes_Base* base_, multi_tool_panel* panel_)
    {
        base = base_;
        panel = panel_;
    }

    static Node_Classes_Base* get_base()
    {
        return base;
    }
};

#endif
