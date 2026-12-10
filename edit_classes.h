#ifndef _EDIT_CLASSES_H_
#define _EDIT_CLASSES_H_

#include <vector>
#include <iostream>
#include <irrlicht.h>
#include "reflection.h"
#include "CGUIWindow.h"

using namespace irr;

class FormField;
class Reflected_GUI_Edit_Form;
class geometry_scene;
class reflected_tool_base;

namespace reflect
{
    struct TypeDescriptor;
    struct Member;
    struct TypeDescriptor_Struct;
}


class EditWindow : public irr::gui::CGUIWindow
{
public:
    EditWindow(gui::IGUIEnvironment* env, gui::IGUIElement* parent, geometry_scene* g_scene_, s32 id,core::rect<s32> rect)
    : gui::CGUIWindow(env,parent,id,rect) ,g_scene(g_scene_) {}
    ~EditWindow();

    void Show(reflect::TypeDescriptor_Struct* typeDesc, void* obj);
    void refresh();
    virtual void click_OK();
    virtual bool OnEvent(const SEvent& event);
    virtual void write(void* obj);

    int OK_BUTTON_ID = 0;
    Reflected_GUI_Edit_Form* form = NULL;

    reflect::TypeDescriptor_Struct* my_typeDesc = NULL;
    void* my_obj=NULL;
    geometry_scene* g_scene=NULL;
};

enum
{
    CELL_TYPE_LABEL,
    CELL_TYPE_EDIT,
    CELL_TYPE_STATIC,
    CELL_TYPE_UNK
};

enum
{
    CELL_STATUS_NONE,
    CELL_STATUS_ACTIVE,
    CELL_STATUS_SELECT,
    CELL_STATUS_MODIFIED,
    CELL_STATUS_UNSELECT
};

enum
{
    CELL_ELEMENT_LABEL,
    CELL_ELEMENT_EDITBOX,
    CELL_ELEMENT_TEXT_DATA,
    CELL_ELEMENT_CHECKBOX,
    CELL_ELEMENT_COMBOBOX
};

class cell_background : public gui::IGUIElement
{
public:
    cell_background(gui::IGUIEnvironment* env, gui::IGUIElement* parent, FormField* field, s32 id, core::rect<s32> rect);
    ~cell_background();

    virtual void draw();
    virtual bool OnEvent(const SEvent& event);

    void setStatus(int status);
    void setDesiredRect(core::recti);
    

    int my_status = CELL_STATUS_NONE;
    int cell_element_type = CELL_ELEMENT_LABEL;
    bool can_select = true;
    bool selected = false;
    bool hovered = false;
    bool highlight = false;
	bool border = false;
    bool shiftDown = false;
    FormField* my_field = NULL;
    gui::IGUIElement* my_element = NULL;

    int count = 0;
    int desired_width = 0;
    int min_width = 0;
    int desired_tab = 0;
    int min_tab = 0;
};

class Form_Cell
{
public:
    void createElements(Reflected_GUI_Edit_Form* form);

    cell_background* cell_panel = NULL;
    gui::IGUIElement* element = NULL;

    std::wstring text;
    int element_type;
    int desired_width = 0;
    int min_width = 0;
    int desired_tab = 0;
    int min_tab = 0;
    int ID;
    int text_color;
    FormField* field = NULL;
    core::rect<s32> draw_rect;
};

//One step from an object down into an item of a std::vector member: the vector is at
//offset (from the object, or from the item of the previous step), the item is index.
//Fields of list items keep the chain, so their offset is relative to their item.
struct form_vector_link
{
    reflect::TypeDescriptor_StdVector* type;
    size_t offset;
    int index;
};

class Reflected_GUI_Edit_Form : public gui::IGUIElement
{
    struct column_info
    {
        int left_pos;
        int right_pos;
    };

public:

    Reflected_GUI_Edit_Form(gui::IGUIEnvironment* env, gui::IGUIElement* parent, geometry_scene* g_scene_, s32 id,core::rect<s32> rect)
    : gui::IGUIElement(gui::EGUIET_ELEMENT,env,parent,id,rect) , g_scene(g_scene_)
    {
        text_height = env->getSkin()->getFont()->getDimension(L"A").Height;
        line_height = text_height ;
    }
    ~Reflected_GUI_Edit_Form();

    virtual bool OnEvent(const SEvent& event);

    void addEditField(FormField*);
    void calculateSize();
    void adjustCellDimensions();
    int ShowWidgets(int start_ID);
    int getTotalHeight();
    int getTotalWidth();
    int getEditFieldsCount();
    void read(void* obj);
    void write(void* obj);
    FormField* getField(int row, int column);
    FormField* getFieldFromId(int);
    FormField* getParentField(FormField*);

    core::rect<s32> getCell(int row, int column, int tab);
    core::rect<s32> getCell(int row, int column, int tab, int len);
    core::rect<s32> getCell(int row, int column);
    cell_background* getCellPanel(int row, int column);

    Form_Cell* addCell(FormField* field, int element_type, int width, int min_tab, int tab, int row, int column, int ID);

    void setColumns(std::vector<s32> width);

    gui::IGUIEnvironment* getEnvironment(){return this->Environment;}

    void set_typeDescriptor(reflect::TypeDescriptor_Struct* td) { m_flat_td = td; }
    reflect::TypeDescriptor_Struct* get_typeDescriptor() { return m_flat_td; }

    FormField* edit_fields = NULL;
    geometry_scene* g_scene = NULL;

    int line_height;
    int text_height;

   // column_info* my_columns = NULL;

    column_info my_columns[2];

    int n_columns = 2;
    int n_rows = 0;
    
    Form_Cell** cell_by_rc = NULL;

    reflect::TypeDescriptor_Struct* m_flat_td = NULL;

    //While the fields are being added: the object the form will show, for widgets whose
    //layout depends on the data (a list adds one row per item). NULL if not known: lists
    //then add nothing.
    void* build_obj = NULL;

    //While the fields are being added: the list items the current fields belong to.
    //addEditField gives each new field a copy.
    std::vector<form_vector_link> vec_stack;
};

//
//  Base for all form edit / static fields
//
enum
{
    FORM_FIELD_NO_BUTTON,
    FORM_FIELD_EXPAND_BUTTON,
    FORM_FIELD_EXPAND_LABEL,
    FORM_FIELD_LABEL,
    FORM_FIELD_BUTTON,
    FORM_FIELD_LIST_BUTTON      //List_FormField: Add / Remove / expand an item, handled by Reflected_Widget_EditArea

};

enum
{
    FORM_TEXT_COLOR_NORMAL,
    FORM_TEXT_COLOR_GREY
};

class FormField
{
public:
    ~FormField(){if(next)delete next; next=NULL;}
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int row) = 0;
	virtual int addInlineWidget(Reflected_GUI_Edit_Form* win, int ID, int row) {return 0;}
    virtual void init(std::string text_, std::vector<int> tree_pos_, size_t offset_, int tab_, bool visible);
	virtual void initInline(std::string text_, std::vector<int> tree_pos_, size_t offset_, int column, bool visible);
	virtual void setText(std::string text_){this->text = text_;}
    virtual void writeValue(void* obj) = 0;
    virtual void readValue(void* obj) = 0;
    virtual void setVisible(bool visible) {bVisible = visible;}
    virtual bool isVisible() {return bVisible;}
    virtual int getHeight(){return (bVisible&&(!bInline))?1:0;}
    virtual int getNumIds(){return 2;}
    virtual int getButtonType() {return FORM_FIELD_NO_BUTTON;}
    virtual int getDesiredLabelWidth();
    virtual int getDesiredFieldWidth();
    virtual void postCreateElement(Reflected_GUI_Edit_Form*) {}
    virtual bool clickButton(s32 id, reflected_tool_base*) { return false; } /*Only return true if this will cause panel to unshow*/
    virtual void clickButton(s32 id) {}
    virtual void copy(void*, void*) {}

    void addStaticTextLabel(std::string label, int row, int tab, int ID); //a label showing (and sized to) label
    void addTextLabelEdit(int row, int column, int tab, int ID);
    void addStaticTextCell(std::string text, int row, int column, int ID);
    void addTextEditCell(std::string text, int row, int column, int ID);
    void addComboBoxCell(int row, int column, int ID);
    void addCheckBoxCell(int row, int column, int ID);

    virtual void onClick(int cell_type) { /*std::cout << "field clicked\n";*/ }

    virtual bool is_equal(void* a, void* b) = 0;
    gui::IGUIElement* getEditElement(int);
    gui::IGUIElement* getStaticElement(int);
    virtual void setActive(int) {};

    std::string text;
    FormField* next = NULL;
    Reflected_GUI_Edit_Form* owner = NULL;
    int my_ID = 0;
    int expand_button_ID = 0;

	bool bInline = false;
    bool bVisible = true;
	bool bBorder = false;
    bool bHighlight = false;
    bool bCanSelect = false;
    bool bExpanded = false;

    int text_color = FORM_TEXT_COLOR_NORMAL;
    size_t offset = 0;
    std::vector<int> tree_pos;
    int tab = 0;
    int my_row = 0;
	int my_column = 0;

    //the list items this field belongs to (empty for an ordinary member)
    std::vector<form_vector_link> vec_path;

    //what offset is relative to: obj itself, or the list item vec_path leads to
    void* base(void* obj)
    {
        char* p = (char*)obj;
        for (const form_vector_link& link : vec_path)
            p = (char*)link.type->getItem_nc(p + link.offset, link.index);
        return p;
    }
};

//
//  List (std::vector of a reflected struct)
//
//  One field per row: the header ("Keys (3)" + Add) and one row per item
//  ("Key 1", +/- to show its members, Remove). The item's members are ordinary
//  fields added below the item row. The buttons are handled by Reflected_Widget_EditArea
//  (FORM_FIELD_LIST_BUTTON), which changes its temp object and rebuilds the form.
//

enum
{
    LIST_FIELD_HEADER,
    LIST_FIELD_ITEM
};

enum
{
    LIST_CLICK_NONE,    //not a list button
    LIST_CLICK_VIEW,    //an item was expanded / collapsed
    LIST_CLICK_DATA     //an item was added or removed
};

class List_FormField : public FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int row);
    virtual void postCreateElement(Reflected_GUI_Edit_Form*) override;
    virtual void readValue(void* obj) {}
    virtual void writeValue(void* obj) {}
    virtual void setActive(int status);
    virtual bool is_equal(void* a, void* b) { return false; }
    virtual int getButtonType() { return FORM_FIELD_LIST_BUTTON; }
    virtual int getNumIds() override { return 3; }   //label; Add or +/-; Remove

    //the list button id was pressed: change the list in obj (the edit area's temp object)
    //and expanded (the list member's item_expanded). Returns a LIST_CLICK_ value.
    int clickListButton(s32 id, void* obj, std::vector<char>& expanded);

    int kind = LIST_FIELD_HEADER;
    int item_index = 0;
    bool editable = true;
    bool item_expanded = false;
    bool buttons_added = false;

    reflect::TypeDescriptor_StdVector* list_type = NULL;   //offset (with vec_path) is the vector's
};

class Icon_FormField : public FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int row);
    virtual void readValue(void* obj) {};
    virtual void writeValue(void* obj) {};
    virtual void setActive(int) {};
    virtual bool is_equal(void* a, void* b) { return false; }
    virtual int getHeight() { return 0; }
    virtual int getNumIds() { return 1; }
    virtual int getButtonType() { return FORM_FIELD_EXPAND_BUTTON; }
};

class ExButton_FormField : public FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int row);
    virtual void readValue(void* obj){};
    virtual void writeValue(void* obj){};
    virtual void setActive(int) {};
    virtual bool is_equal(void* a, void* b) {return false;}
    virtual int getHeight(){return 0;}
    virtual int getNumIds(){return 1;}
    virtual int getButtonType() {return FORM_FIELD_EXPAND_BUTTON;}
};

class Text_FormField : public FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos)=0;
	virtual int addInlineWidget(Reflected_GUI_Edit_Form* win, int ID, int row) {return 0;}
    virtual void readValue(void* obj){}
    virtual void writeValue(void* obj){}
    virtual void setActive(int) {}
    virtual bool is_equal(void* a, void* b) {return false;}
    virtual int getButtonType() = 0;
};

class Text_StaticField : public Text_FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos);
	virtual int addInlineWidget(Reflected_GUI_Edit_Form* win, int ID, int row);
    virtual int getButtonType() { return FORM_FIELD_NO_BUTTON; }
};

class Text_StaticLabel : public Text_StaticField
{
public:
    virtual int getButtonType() { return FORM_FIELD_LABEL; }
};

class Text_ExpandableLabel : public Text_StaticField
{
public:
    virtual int getButtonType() { return FORM_FIELD_EXPAND_LABEL; }
};

//
//  Integer
//

class Int_FormField : public FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos)=0;
	virtual int addInlineWidget(Reflected_GUI_Edit_Form* win, int ID, int row)=0;
    virtual void readValue(void* obj);
    virtual void writeValue(void* obj)=0;
    virtual void setActive(int) {};
    virtual int getDesiredFieldWidth();
    virtual void copy(void* obj, void* obj2){
        *get(obj) = *get(obj2);
    }
    virtual bool is_equal(void* a, void* b) {
        return *get(a) == *get(b);
    }
    int* get(void* obj_) {return (int*)((char*)base(obj_) + offset);}
};

class Int_EditField : public Int_FormField
{
public:
    virtual void setActive(int);
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos);
	virtual int addInlineWidget(Reflected_GUI_Edit_Form* win, int ID, int row);
    virtual void writeValue(void* obj);
};

class Int_StaticField : public Int_FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos);
	virtual int addInlineWidget(Reflected_GUI_Edit_Form* win, int ID, int row);
    virtual void writeValue(void* obj){}
};

//
// Color
//

class Color_FormField : public FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos)=0;
    virtual void readValue(void* obj)=0;
    virtual void writeValue(void* obj){}
    virtual int getHeight(){return 0;}
    //virtual int getNumIds(){return 1;}

    video::ITexture* texture = NULL;
    int ypos_=0;
    virtual bool is_equal(void* a, void* b) {
        return *get(a) == *get(b);
    }
    video::SColor* get(void* obj_) {return (video::SColor*)((char*)base(obj_) + offset);}
};

class Color_StaticField : public Color_FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos);
    virtual void readValue(void* obj);
};

//
// UID_Reference
//

class UID_Reference_FormField : public FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos) = 0;
    virtual void readValue(void* obj);
    virtual void writeValue(void* obj) {}
    virtual int getHeight();
    virtual int getButtonType() { return FORM_FIELD_BUTTON; }
    virtual bool clickButton(s32 id, reflected_tool_base*) override;
    virtual int getNumIds() override {return 4;}   //label, Choose, Clear, "n selected"

    int ypos_ = 0;
    virtual bool is_equal(void* a, void* b) {
        return *get(a) == *get(b);
    }

    std::vector<u64>* get(void* obj_) { return (std::vector<u64>*)((char*)base(obj_) + offset); }

    std::vector<u64> target_uid;
};

class UID_Reference_EditField : public UID_Reference_FormField
{
public:
    virtual void postCreateElement(Reflected_GUI_Edit_Form*) override;
    virtual void setActive(int);
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos);
    virtual void writeValue(void* obj);
};

class UID_Reference_StaticField : public UID_Reference_FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos);
  //  virtual void readValue(void* obj);
};

//
// Brush Reference (reflect::brush_reference)
//

class BrushReference_FormField : public FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int row);
    virtual void postCreateElement(Reflected_GUI_Edit_Form*) override;
    virtual void setActive(int);
    virtual void readValue(void* obj);
    virtual void writeValue(void* obj) {}   //Choose / Clear act on the brushes directly
    virtual int getHeight() { return 2; }
    virtual int getButtonType() { return FORM_FIELD_BUTTON; }
    virtual bool clickButton(s32 id, reflected_tool_base*) override;
    virtual int getNumIds() override { return 4; }   //label, Choose, Clear, "n selected"

    virtual bool is_equal(void* a, void* b) {
        return *get(a) == *get(b);
    }

    std::vector<int>* get(void* obj_) { return (std::vector<int>*)((char*)base(obj_) + offset); }

    std::string member_name;
};

//
// Action Button (reflect::action_button)
//

class ActionButton_FormField : public FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int row);
    virtual void readValue(void* obj) {}
    virtual void writeValue(void* obj) {}
    virtual bool is_equal(void* a, void* b) { return true; }
    virtual int getButtonType() { return FORM_FIELD_BUTTON; }
    virtual int getNumIds() override { return 2; }   //label, button
    virtual void postCreateElement(Reflected_GUI_Edit_Form*) override;
    virtual bool clickButton(s32 id, reflected_tool_base*) override;

    std::string member_name;
};

//
// Power2 Form Field
//

class Pwr2_FormField : public FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos) = 0;
    virtual void readValue(void* obj);
    virtual void writeValue(void* obj) {}
    virtual int getHeight();
    virtual int getButtonType() { return FORM_FIELD_BUTTON; }
    virtual void postCreateElement(Reflected_GUI_Edit_Form*) override {}
   // virtual bool clickButton(s32 id, reflected_tool_base*) override;
    virtual int getDesiredFieldWidth() override;
    virtual void clickButton(s32 id) override;
    virtual int getNumIds() override { return 4; }

    int ypos_ = 0;

    virtual void copy(void* obj, void* obj2) {
        *get(obj) = *get(obj2);
    }

    virtual bool is_equal(void* a, void* b) {
        return *get(a) == *get(b);
    }

    int* get(void* obj_) { return (int*)((char*)base(obj_) + offset); }

    unsigned my_no=2;
};

class Pwr2_EditField : public Pwr2_FormField
{
public:
    virtual void postCreateElement(Reflected_GUI_Edit_Form*);
    virtual void setActive(int);
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos);
    virtual void writeValue(void* obj);
};

class Pwr2_StaticField : public Pwr2_FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos);
    //  virtual void readValue(void* obj);
};


//
// String
//


class String_FormField : public FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int row) = 0;
    virtual void readValue(void* obj);
    virtual void writeValue(void* obj) = 0;
    virtual void setActive(int) {};
    virtual int getButtonType() { return FORM_FIELD_LABEL; }
    virtual void copy(void* obj, void* obj2) {
        *get(obj) = *get(obj2);
    }
    virtual bool is_equal(void* a, void* b) {
        return *get(a) == *get(b);
    }
    std::string* get(void* obj_) { return (std::string*)((char*)base(obj_) + offset); }
};


class String_StaticField : public String_FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int row);
    virtual void writeValue(void* obj) {}
};

class String_EditField : public String_FormField
{
    virtual void setActive(int);
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos);
    virtual int addInlineWidget(Reflected_GUI_Edit_Form* win, int ID, int row);
    virtual void writeValue(void* obj);
    virtual int getButtonType() { return FORM_FIELD_LABEL; }
};

//
// Byte
//

class Byte_FormField : public FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos)=0;
    virtual void readValue(void* obj);
    virtual void writeValue(void* obj)=0;
    virtual void setActive(int) {};
    virtual int getDesiredFieldWidth();
    virtual void copy(void* obj, void* obj2){
        *get(obj) = *get(obj2);
    }
    virtual bool is_equal(void* a, void* b) {
        return *get(a) == *get(b);
    }
    char* get(void* obj_) {return (char*)((char*)base(obj_) + offset);}
};

class Byte_EditField : public Byte_FormField
{
public:
    virtual void setActive(int);
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos);
    virtual void writeValue(void* obj);
};

class Byte_StaticField : public Byte_FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos);
    virtual void writeValue(void* obj){}
};

//
// Texture
//
struct TextureInfo;

class Texture_FormField : public FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int row)=0;
    virtual void readValue(void* obj);
    virtual void writeValue(void* obj)=0;
    virtual void setActive(int) {};
    virtual int getHeight();
    virtual int getNumIds();
    //virtual int getHeight(){return 2;}
    virtual int getButtonType() {return FORM_FIELD_BUTTON;}
    virtual bool clickButton(s32 id, reflected_tool_base*) override;
    virtual bool is_equal(void* a, void* b) {
        return *get(a) == *get(b);
    }
    TextureInfo** get(void* obj_) {return (TextureInfo**)((char*)base(obj_) + offset);}

    TextureInfo* my_texture = NULL;
};

class Texture_EditField : public Texture_FormField
{
public:
    virtual void setActive(int);
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos);
    virtual void writeValue(void* obj);
};

class Texture_StaticField : public Texture_FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos);
    virtual void writeValue(void* obj){}
};

//
// Floating Point
//

class Float_FormField : public FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos)=0;
	virtual int addInlineWidget(Reflected_GUI_Edit_Form* win, int ID, int row)=0;
    virtual void readValue(void* obj);
    virtual void writeValue(void* obj)=0;
    virtual void setActive(int) {};
    virtual int getDesiredFieldWidth();
    virtual void copy(void* obj, void* obj2){
        *get(obj) = *get(obj2);
    }
    virtual bool is_equal(void* a, void* b) {
        return *get(a) == *get(b);
    }
    f32* get(void* obj_) {return (f32*)((char*)base(obj_) + offset);}
};

class Float_EditField : public Float_FormField
{
public:
    virtual void setActive(int);
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos);
	virtual int addInlineWidget(Reflected_GUI_Edit_Form* win, int ID, int row);
    virtual void writeValue(void* obj);
};

class Float_StaticField : public Float_FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos);
	virtual int addInlineWidget(Reflected_GUI_Edit_Form* win, int ID, int row);
    virtual void writeValue(void* obj){}
};

//
//  ComboBox
//

class ComboBox_FormField : public FormField
{
public:
    void AddItem(std::wstring);

    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos)=0;
    virtual void writeValue(void* obj)=0;
    virtual void readValue(void* obj)=0;
    virtual void setActive(int);
    virtual int getDesiredFieldWidth();
    virtual void copy(void* obj, void* obj2){
        *get(obj) = *get(obj2);
    }
    virtual bool is_equal(void* a, void* b) {
        return *get(a) == *get(b);
    }

    std::vector<std::wstring> items;
    int* get(void* obj_) {return (int*)((char*)base(obj_) + offset);}
};

class ComboBox_EditField : public ComboBox_FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos);
    virtual void writeValue(void* obj);
    virtual void readValue(void* obj);
};

class ComboBox_StaticField : public ComboBox_FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos);
    virtual void writeValue(void* obj){}
    virtual void readValue(void* obj);
};

//
//  Boolean
//

class CheckBox_FormField : public FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos)=0;
    virtual void writeValue(void* obj)=0;
    virtual void readValue(void* obj)=0;
    virtual void copy(void* obj, void* obj2){
        *get(obj) = *get(obj2);
    }
    virtual bool is_equal(void* a, void* b) {
        return *get(a) == *get(b);
    }
    bool* get(void* obj_) {return (bool*)((char*)base(obj_) + offset);}
};

class CheckBox_EditField : public CheckBox_FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos);
    virtual void writeValue(void* obj);
    virtual void readValue(void* obj);
};

class CheckBox_StaticField : public CheckBox_FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos);
    virtual void writeValue(void* obj){}
    virtual void readValue(void* obj);
};

//
//  Vector2
//


class Vector2_FormField : public FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos)=0;
    virtual void writeValue(void* obj)=0;
    virtual void readValue(void* obj);
    virtual int getHeight(){return 2;}
    virtual int getNumIds(){return 2;}
    virtual bool is_equal(void* a, void* b) {
        return *get(a) == *get(b);
    }
    core::vector2df* get(void* obj_) {return (core::vector2df*)((char*)base(obj_) + offset);}
};

class Vector2_EditField : public Vector2_FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos);
    virtual void writeValue(void* obj);
};

class Vector2_StaticField : public Vector2_FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos);
    virtual void writeValue(void* obj){}
};

//
//  Vector3
//

class Vector3_FormField : public FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos)=0;
    virtual void writeValue(void* obj)=0;
    virtual void readValue(void* obj);
    virtual int getHeight(){return 3;}
    virtual bool is_equal(void* a, void* b) {
        return *get(a) == *get(b);
    }
    core::vector3df* get(void* obj_) {return (core::vector3df*)((char*)base(obj_) + offset);}
};

class Vector3_EditField : public Vector3_FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos);
    virtual void writeValue(void* obj);
};

class Vector3_StaticField : public Vector3_FormField
{
public:
    virtual int addWidget(Reflected_GUI_Edit_Form* win, int ID, int ypos);
    virtual void writeValue(void* obj){}
};


#endif
