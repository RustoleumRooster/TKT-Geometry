
#include <irrlicht.h>
#include <iostream>
#include "NodeClassesTool.h"
#include "reflected_nodes.h"
#include "Reflection.h"
#include "GUI_tools.h"
#include "ex_gui_elements.h"
#include "edit_env.h"
#include "edit_classes.h"
#include <sstream>
#include <algorithm>
#include "geometry_scene.h"

using namespace irr;
using namespace gui;

Node_Classes_Base* Node_Classes_Tool::base = NULL;
multi_tool_panel* Node_Classes_Tool::panel = NULL;


REFLECT_CUSTOM_STRUCT_BEGIN(node_class_item)
	REFLECT_STRUCT_MEMBER(id)
	REFLECT_STRUCT_MEMBER(class_name)
	REFLECT_TREE_STRUCT_MEMBERS()
REFLECT_STRUCT_END()

DEFINE_TREE_FUNCTIONS(node_class_item)

node_class_item* node_class_item::find_type(reflect::TypeDescriptor_Struct* tD)
{
	if (this->typeDescriptor == tD)
		return this;

	else for (node_class_item& sub : sub_classes)
	{
		node_class_item* res = sub.find_type(tD);
		if (res)
			return res;
	}

	return NULL;
}

void node_class_item::set_selected_recursive(Class_Tree_Base* base)
{
	base->set_selected(this);

	for (node_class_item& item : sub_classes)
		item.set_selected_recursive(base);
}

void node_class_item::my_typeDesc::addFormWidget(Reflected_GUI_Edit_Form* win, TypeDescriptor_Struct* type_struct, std::vector<int> tree_0, size_t offset_base, bool bVisible, bool bEditable, int tab)
{
	TREE_STRUCT_ADD_FORMWIDGET_HEADER()

	if (type_struct != NULL)
		{
			size_t offset = type_struct->members[m_i].offset + offset_base;

			String_StaticField* f = new String_StaticField();

			//f->setText(type_struct->members[m_i].name);
			f->init(self_pointer->class_name, tree_0, offset + ALIGN_BYTES, tab, bVisible);
			f->bCanSelect = true;

			if (self_pointer->placeable == false)
			{
				f->text_color = FORM_TEXT_COLOR_GREY;
				f->bCanSelect = false;
			}
			if (self_pointer->selected)
			{
				f->bHighlight = true;
			}

			win->addEditField(f);
		}

	TREE_STRUCT_ADD_FORMWIDGET_FOOTER()
}

//================================================================
// Class_Tree_Widget
//

Class_Tree_Widget::Class_Tree_Widget(gui::IGUIEnvironment* env, gui::IGUIElement* parent, geometry_scene* g_scene_, Class_Tree_Base* base_, s32 id, core::rect<s32> rect)
	: gui::IGUIElement(gui::EGUIET_ELEMENT, env, parent, id, rect), my_base(base_), g_scene(g_scene_), my_ID(id)
{
}

Class_Tree_Widget::~Class_Tree_Widget()
{
}

void Class_Tree_Widget::show()
{
	core::rect<s32> pr(0, 0, getRelativePosition().getWidth(), getRelativePosition().getHeight());
	edit_panel = new gui::IGUIElement(gui::EGUIET_ELEMENT, Environment, this, -1, pr);

	OK_BUTTON_ID = my_ID + 1;
	STATIC_TEXT_ID = OK_BUTTON_ID + 1;

	my_widget = new Reflected_Widget_EditArea(Environment, edit_panel, g_scene, my_base, STATIC_TEXT_ID + 1, pr);
	my_widget->show(false, my_base->getObj());

	edit_panel->drop();
	my_widget->drop();

	onRefresh();
}

//the selection text and the button, below the tree
void Class_Tree_Widget::onRefresh()
{
	if (my_button)
		my_button->remove();

	if (my_static_text)
		my_static_text->remove();

	int ypos = my_widget->getEditAreaHeight() + 8;
	core::rect<s32> br = core::rect<s32>(getRelativePosition().getWidth() - 80, ypos, getRelativePosition().getWidth() - 8, ypos + 36);

	my_button = new Flat_Button(Environment, this, OK_BUTTON_ID, br);
	my_button->setText(my_base->button_label());
	my_button->drop();	//the widget owns it

	core::rect<s32> sr = core::rect<s32>(4, ypos, getRelativePosition().getWidth() - 90, ypos + 24);
	std::string str = my_base->getStaticString();
	std::wstring s(str.begin(), str.end());

	my_static_text = Environment->addStaticText(s.c_str(), sr, false, false, this);
}

void Class_Tree_Widget::refresh()
{
	if (my_widget)
	{
		my_widget->remove();
	}

	core::rect<s32> pr(0, 0, getRelativePosition().getWidth(), getRelativePosition().getHeight());
	my_widget = new Reflected_Widget_EditArea(Environment, edit_panel, g_scene, my_base, my_ID + 2, pr);

	my_base->build_struct();

	my_widget->show(false, my_base->getObj());
	my_widget->drop();

	onRefresh();
}

bool Class_Tree_Widget::OnEvent(const SEvent& event)
{
	if (event.EventType == EET_USER_EVENT)
	{
		if (event.UserEvent.UserData1 == USER_EVENT_REFLECTED_FORM_REFRESHED)
		{
			onRefresh();
			return true;
		}
	}
	else if (event.EventType == EET_GUI_EVENT)
	{
		s32 id = event.GUIEvent.Caller->getID();

		if (event.GUIEvent.EventType == EGET_BUTTON_CLICKED)
		{
			if (event.GUIEvent.Caller == my_button)
			{
				click_OK();
				return true;
			}
			else
			{
				FormField* field = my_widget->form->getFieldFromId(id);

				if (field)
				{
					if (field->getButtonType() == FORM_FIELD_LABEL)
					{
						std::vector<int> leaf = field->tree_pos;
						leaf.push_back(0); //node_class_item.id

						reflect::Member* m = my_widget->m_typeDesc->getTreeNode(leaf);
						size_t offset = my_widget->m_typeDesc->getTreeNodeOffset(leaf);

						int sel;
						
						m->type->copy(&sel, (char*)((char*)my_widget->temp_object) + offset);

						my_base->select(sel);

						my_widget->refresh();
						onRefresh();

						return true;
					}
				}
			}
		}
	}

	return IGUIElement::OnEvent(event);
}

void Class_Tree_Widget::click_OK()
{
	my_base->click_button();
}

//================================================================
// Class_Tree_Base
//

Class_Tree_Base::Class_Tree_Base(std::wstring name, int my_id, gui::IGUIEnvironment* env, multi_tool_panel* panel) :
	simple_reflected_tool_base(name, my_id, env, panel) 
{
	m_typeDescriptor = (reflect::TypeDescriptor_Struct*)reflect::TypeResolver<node_class_item>::get();
}

void Class_Tree_Base::init_member(reflect::TypeDescriptor_Struct* flat_typeDescriptor, std::vector<int> tree_pos)
{
	reflect::Member* m = flat_typeDescriptor->getTreeNode(tree_pos);
	m->readwrite = true;
}

std::string Class_Tree_Base::getStaticString()
{
	if (selected_type)
		return "Selection: " + type_label(selected_type);

	return std::string("Selection: none");
}

void Class_Tree_Base::select(int sel)
{
	if (sel < 0 || sel >= (int)types.size())
		return;

	selected_type = types[sel];

	m_struct.set_selected_recursive(this);
}

reflect::TypeDescriptor_Struct* Class_Tree_Base::getFlatTypeDescriptor()
{
	reflect::TypeDescriptor_Struct* tD = (reflect::TypeDescriptor_Struct*)m_typeDescriptor->get_flat_copy(getObj(), 0);
	return tD;
}

void Class_Tree_Base::write_attributes(reflect::TypeDescriptor_Struct* flat_typeDescriptor)
{
	m_struct.write_attributes_recursive(flat_typeDescriptor, std::vector<int>{});
}

void Class_Tree_Base::toggle_expanded_struct(reflect::TypeDescriptor_Struct* flat_typeDescriptor, std::vector<int> tree_pos)
{
	reflected_tool_base::toggle_expanded_struct(flat_typeDescriptor, tree_pos);
	m_struct.read_expanded(flat_typeDescriptor, std::vector<int>{});
}

void Class_Tree_Base::set_selected(node_class_item* item)
{
	if (item->typeDescriptor == selected_type)
		item->selected = true;
	else item->selected = false;
}

void Class_Tree_Base::widget_closing(Reflected_Widget_EditArea* widget)
{
	//the widget's flat copy, as in simple_reflected_tree_tool_base: tree positions are flat-copy
	//positions, and the static descriptor resolves a position inside sub_classes to the list member
	m_struct.read_expanded(widget->m_typeDesc, std::vector<int>{}, 0);
}

void Class_Tree_Base::show()
{
	core::rect<s32> client_rect(core::vector2di(0, 0),
		core::dimension2du(this->panel->getClientRect()->getAbsolutePosition().getWidth(),
			this->panel->getClientRect()->getAbsolutePosition().getHeight()));

	create_widget(this->panel->getClientRect(), my_ID, client_rect);
}

void Class_Tree_Base::create_widget(gui::IGUIElement* parent, s32 id, core::rect<s32> rect)
{
	Class_Tree_Widget* widget = new Class_Tree_Widget(env, parent, g_scene, this, id, rect);

	widget->show();
	widget->drop();
}

//type and, recursively, every listed type that inherits directly from it
node_class_item Class_Tree_Base::make_item(reflect::TypeDescriptor_Struct* type)
{
	node_class_item nc;
	nc.typeDescriptor = type;
	nc.id = (int)(std::find(types.begin(), types.end(), type) - types.begin());
	nc.class_name = type_label(type);
	nc.expanded = true;
	nc.selected = type == selected_type;
	nc.placeable = is_placeable(type);

	for (reflect::TypeDescriptor_Struct* sub : types)
	{
		if (sub->inherited_type == type)
			nc.sub_classes.push_back(make_item(sub));
	}

	return nc;
}

void Class_Tree_Base::build_struct()
{
	types = get_types();

	m_struct.sub_classes.clear();

	//top level: types with no parent in the list
	for (reflect::TypeDescriptor_Struct* type : types)
	{
		if (!type->inherited_type || std::find(types.begin(), types.end(), type->inherited_type) == types.end())
			m_struct.sub_classes.push_back(make_item(type));
	}
}

//================================================================
// Node_Classes_Base
//

Node_Classes_Base::Node_Classes_Base(std::wstring name, int my_id, gui::IGUIEnvironment* env, multi_tool_panel* panel) :
	Class_Tree_Base(name, my_id, env, panel)
{
	build_struct();
}

std::vector<reflect::TypeDescriptor_Struct*> Node_Classes_Base::get_types()
{
	return Reflected_SceneNode::factory.getAllTypes();
}

bool Node_Classes_Base::is_placeable(reflect::TypeDescriptor_Struct* type)
{
	return ((reflect::TypeDescriptor_SN_Struct*)type)->placeable;
}

void Node_Classes_Base::set_scene(geometry_scene* g_scene_)
{
	tool_base::set_scene(g_scene_);

	build_struct();
}
