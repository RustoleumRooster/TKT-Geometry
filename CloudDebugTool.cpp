#include <irrlicht.h>
#include "CloudDebugTool.h"
#include "geometry_scene.h"
#include "material_groups.h"
#include "ex_gui_elements.h"
#include "CMeshSceneNode.h"

using namespace irr;
using namespace gui;

extern SceneCoordinator* gs_coordinator;

Cloud_Debug_Base* Cloud_Debug_Tool::base = NULL;
multi_tool_panel* Cloud_Debug_Tool::panel = NULL;

//===================================================
// Cloud Debug Widget
//

Cloud_Debug_Widget::Cloud_Debug_Widget(IGUIEnvironment* env, IGUIElement* parent, Cloud_Debug_Base* base, s32 id, core::rect<s32> rect)
    : IGUIElement(EGUIET_ELEMENT, env, parent, id, rect), my_base(base)
{
}

void Cloud_Debug_Widget::show()
{
    const int width = getRelativePosition().getWidth();
    const int text_height = Environment->getSkin()->getFont()->getDimension(L"A").Height;
    int ypos = 4;

    Environment->addStaticText(L"Cloud shader:", core::rect<s32>(6, ypos, width - 4, ypos + text_height + 4), false, false, this);
    ypos += text_height + 4;

    for (int i = 0; i < my_base->get_n_views(); i++)
    {
        core::rect<s32> r(4, ypos, width - 6, ypos + text_height + 8);

        Flat_Button* button = new Flat_Button(Environment, this, getID() + 1 + i, r);

        buttons.push_back(button);
        button->drop();

        ypos += text_height + 10;
    }

    refresh();
}

void Cloud_Debug_Widget::refresh()
{
    for (size_t i = 0; i < buttons.size(); i++)
    {
        std::wstring text = my_base->get_selected_view() == (int)i ? L"> " : L"";
        text += my_base->get_view_name(i);

        if (!my_base->is_valid_view(i))
            text += L" (failed to compile)";

        buttons[i]->setText(text.c_str());
    }
}

bool Cloud_Debug_Widget::OnEvent(const SEvent& event)
{
    if (event.EventType == EET_GUI_EVENT && event.GUIEvent.EventType == EGET_BUTTON_CLICKED)
    {
        for (size_t i = 0; i < buttons.size(); i++)
        {
            if (event.GUIEvent.Caller == buttons[i])
            {
                my_base->select_view(i);
                refresh();
                return true;
            }
        }
    }

    return IGUIElement::OnEvent(event);
}

//===================================================
// Cloud Debug Base
//

void Cloud_Debug_Base::show()
{
    core::rect<s32> client_rect(core::vector2di(0, 0), panel->getClientRect()->getAbsolutePosition().getSize());

    Cloud_Debug_Widget* widget = new Cloud_Debug_Widget(env, panel->getClientRect(), this, my_ID, client_rect);
    widget->show();
    widget->drop();
}

void Cloud_Debug_Base::add_view(std::wstring name, s32 material_type)
{
    views.push_back(cloud_view{ name, (video::E_MATERIAL_TYPE)material_type });
}

void Cloud_Debug_Base::select_view(int n)
{
    if (n < 0 || n >= get_n_views() || !is_valid_view(n))
        return;

    Material_Groups_Base* material_groups_base = Material_Groups_Tool::get_base();

    const video::E_MATERIAL_TYPE old_type = material_groups_base->Material_Clouds_Type;
    const video::E_MATERIAL_TYPE new_type = views[n].type;

    selected = n;
    material_groups_base->Material_Clouds_Type = new_type;

    //Cloud nodes only read Material_Clouds_Type when the scene begins, so change the buffers which are already in use
    geometry_scene* geo_scene = NULL;
    for (int i = 0; (geo_scene = gs_coordinator->get_scene(i)) != NULL; i++)
    {
        scene::CMeshSceneNode* mesh_node = geo_scene->getMeshNode();

        if (!mesh_node || !mesh_node->getMesh())
            continue;

        bool changed = false;

        for (u32 j = 0; j < mesh_node->getMesh()->getMeshBufferCount(); j++)
        {
            video::SMaterial& material = mesh_node->getMesh()->getMeshBuffer(j)->getMaterial();

            if (material.MaterialType == old_type)
            {
                material.MaterialType = new_type;
                changed = true;
            }
        }

        if (changed)
            mesh_node->copyMaterials();
    }
}
