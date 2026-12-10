#include <irrlicht.h>
#include "edit_env.h"
#include "LightSystemTool.h"
#include "GUI_tools.h"
#include "vkModules.h"
#include "edit_classes.h"
#include "ex_gui_elements.h"
#include "geometry_scene.h"
#include "vk_module_properties.h"
#include <map>
#include <set>
#include <functional>
#include <algorithm>

using namespace irr;
using namespace gui;

extern IrrlichtDevice* device;
extern IEventReceiver* ContextMenuOwner;

Light_System_Base* Light_System_Tool::base = NULL;
multi_tool_panel* Light_System_Tool::panel = NULL;




//======================================================
// System_GUI_Element
//



System_GUI_Element::System_GUI_Element(Light_System_Base* base, gui::IGUIEnvironment* environment, IGUIElement* parent, s32 id, core::rect<s32> rectangle)
    : IGUIElement(EGUIET_ELEMENT, environment, parent, id, rectangle), my_base{base}
{

}

System_GUI_Element::~System_GUI_Element()
{

}

void System_GUI_Element::draw()
{
    
    gui::IGUIElement::draw();

    my_base->draw_text();
    //my_base->draw_lines();
}

bool System_GUI_Element::OnEvent(const SEvent& event)
{
    return gui::IGUIElement::OnEvent(event);
}

//======================================================
// Module_GUI_Element
//



Module_GUI_Element::Module_GUI_Element(Light_System_Base* base, IGUIEnvironment* environment, IGUIElement* parent, s32 id, core::rect<s32> rectangle)
    : IGUIElement(EGUIET_ELEMENT, environment, parent, id, rectangle), my_base{base}
{

}

Module_GUI_Element::~Module_GUI_Element()
{

}

bool Module_GUI_Element::OnEvent(const SEvent& event)
{

    if(event.EventType == EET_MOUSE_INPUT_EVENT)
    {
        vector2di mouse_pos = vector2di{ event.MouseInput.X,event.MouseInput.Y };

        switch (event.MouseInput.Event)
        {
        case EMIE_LMOUSE_LEFT_UP:
            if (mouse_pos == click_pos)
            {
                bShiftClick = event.MouseInput.Shift;
                left_click();
            }
            else if (bDragging && my_base->graph())
            {
                my_base->graph()->node_moved(m_node);
            }
            bDragging = false;
            return true;
        case EMIE_LMOUSE_PRESSED_DOWN:
            if (!bMouseDown)
            {
                bDragging = true;
                click_pos = mouse_pos;
                drag_pos = mouse_pos;
            }
            return true;
        case EMIE_MOUSE_MOVED:
            if (bDragging)
            {
                move(mouse_pos - drag_pos);
                drag_pos = mouse_pos;
                return true;
            }
            break;
        default:
            break;
        }
    }

    //right / middle buttons, wheel, hover: bubble up to the ViewPanel. Irrlicht only moves focus
    //on a left press, so while this element has focus they'd otherwise be swallowed here
    //(no right-click, no camera pan)
    return IGUIElement::OnEvent(event);
}

void Module_GUI_Element::resize(core::dimension2di nsize)
{
    this->DesiredRect = recti{ this->RelativeRect.UpperLeftCorner,nsize };
    this->updateAbsolutePosition();
}

//select this node; shift toggles it in the current selection
void Module_GUI_Element::left_click()
{
    tkt_graph_presenter* gp = my_base->graph();
    if (!gp || !m_node)
        return;

    gp->select(m_node, bShiftClick);
}

void Module_GUI_Element::draw()
{
    if (!IsVisible)
        return;

    gui::IGUISkin* skin = Environment->getSkin();
    video::IVideoDriver* driver = Environment->getVideoDriver();

    skin->draw3DToolBar(this,
       AbsoluteRect,
        &AbsoluteClippingRect);

    if (my_base->isNodeSelected(m_node))
    {
        //2px highlight border, inside the rect so it isn't clipped
        const video::SColor col(255, 230, 160, 60);
        const s32 t = 2;
        const recti& r = AbsoluteRect;
        skin->draw2DRectangle(this, col, recti(r.UpperLeftCorner.X, r.UpperLeftCorner.Y, r.LowerRightCorner.X, r.UpperLeftCorner.Y + t), &AbsoluteClippingRect);
        skin->draw2DRectangle(this, col, recti(r.UpperLeftCorner.X, r.LowerRightCorner.Y - t, r.LowerRightCorner.X, r.LowerRightCorner.Y), &AbsoluteClippingRect);
        skin->draw2DRectangle(this, col, recti(r.UpperLeftCorner.X, r.UpperLeftCorner.Y, r.UpperLeftCorner.X + t, r.LowerRightCorner.Y), &AbsoluteClippingRect);
        skin->draw2DRectangle(this, col, recti(r.LowerRightCorner.X - t, r.UpperLeftCorner.Y, r.LowerRightCorner.X, r.LowerRightCorner.Y), &AbsoluteClippingRect);
    }

    IGUIElement::draw();
}

void Module_GUI_Element::move(vector2di d)
{
    m_node->pos.X += d.X;
    m_node->pos.Y += d.Y;

    my_base->cached_texts[0]->pos[module_index] += d;
    my_base->cached_texts[1]->pos[module_index] += d;
    //my_base->cached_texts->move(module_index, d);
    this->Parent->move(d);

    //IGUIElement::move(d);
}

//======================================================
// Hookup_GUI_Element
//



Hookup_GUI_Element::Hookup_GUI_Element(Light_System_Base* base, IGUIEnvironment* environment, IGUIElement* parent, s32 id, core::rect<s32> rectangle)
    : IGUIElement(EGUIET_ELEMENT, environment, parent, id, rectangle), my_base{ base }
{

}

void Hookup_GUI_Element::draw()
{
    gui::IGUISkin* skin = Environment->getSkin();
    video::IVideoDriver* driver = Environment->getVideoDriver();

    if(bMouseDown)
    {
        ((MySkin*)skin)->draw3DButtonPanePressed(this,
            AbsoluteRect,
            &my_base->m_panel->getViewPanel()->getAbsoluteClippingRect());
    }
    else
    {
        ((MySkin*)skin)->draw3DButtonPaneStandard(this,
            AbsoluteRect,
            &my_base->m_panel->getViewPanel()->getAbsoluteClippingRect());
    }

    IGUIElement::draw();
}

//Left press starts a connection drag (Light_System_Base::begin_port_drag). Irrlicht gives the
//pressed element focus, so the moves and the release come here even off the port.
bool Hookup_GUI_Element::OnEvent(const SEvent& event)
{
    if (event.EventType == EET_MOUSE_INPUT_EVENT)
    {
        vector2di mouse_pos = vector2di{ event.MouseInput.X,event.MouseInput.Y };

        switch (event.MouseInput.Event)
        {
        case EMIE_LMOUSE_PRESSED_DOWN:
            click_pos = mouse_pos;
            bMouseDown = true;
            my_base->begin_port_drag(this, mouse_pos);
            return true;
        case EMIE_MOUSE_MOVED:
            if (bMouseDown)
            {
                my_base->update_port_drag(mouse_pos);
                return true;
            }
            break;
        case EMIE_LMOUSE_LEFT_UP:
            if (bMouseDown)
            {
                bMouseDown = false;
                if (mouse_pos == click_pos)
                    left_click();
                my_base->end_port_drag(mouse_pos);
            }
            return true;
        default:
            break;
        }
    }

    //right-click / pan: bubble up to the ViewPanel (see Module_GUI_Element::OnEvent)
    return IGUIElement::OnEvent(event);
}

void Hookup_GUI_Element::left_click()
{
}

/*
void Hookup_GUI_Element::move(vector2di d)
{
}
*/

//======================================================
// Graph view: node elements
//
// Built from what the presenter says to show; the graph's node types know
// nothing about the view.
//

tkt_graph_presenter* Light_System_Base::graph()
{
    return (presenter && presenter->has_graph()) ? presenter : NULL;
}

bool Light_System_Base::isNodeSelected(tkt_graph_node* node)
{
    tkt_graph_presenter* gp = graph();
    return gp && node && gp->is_selected(node);
}

int Light_System_Base::node_body_height(tkt_graph_node* node)
{
    int n_inputs = 0;
    int n_outputs = 0;

    graph()->for_each_visible_port(node,
        [&](reflect::input_type*, const reflect::Member&) { n_inputs++; },
        [&](reflect::output_type*, const reflect::Member&) { n_outputs++; });

    int h = 8 + 20 * n_inputs;
    if (n_inputs > 0)
        h += 8;
    h += 20 * n_outputs;
    h += 2;

    return h;
}

int Light_System_Base::add_port_elements(IGUIElement* node_base, CachedText& cache, vector2di node_pos, tkt_graph_node* node)
{
    const int width = 128;

    int h = 8;
    int n_inputs = 0;

    //inputs down the left side
    graph()->for_each_visible_port(node,
        [&](reflect::input_type* in, const reflect::Member& m)
        {
            std::string sname = graph()->port_label(node, m);

            position2di pos{ -18, h };

            Hookup_GUI_Element* hookup = new Hookup_GUI_Element(this, env, node_base, -1, recti(pos + position2di{ 16,16 }, dimension2di{ 16,16 }));
            hookup->drop();

            hookup->m_node = node;
            hookup->m_input = in;
            hookup->is_input = true;
            port_elements[in] = hookup;

            h += 20;
            n_inputs++;

            font->getCachedText(cache, std::wstring(sname.begin(), sname.end()).c_str(), node_pos + position2di{ 0, h }, dimension2di{ 128,32 }, TKT_ALIGN_LEFT);
        },
        [](reflect::output_type*, const reflect::Member&) {});

    if (n_inputs > 0)
        h += 8;

    //then outputs down the right side
    graph()->for_each_visible_port(node,
        [](reflect::input_type*, const reflect::Member&) {},
        [&](reflect::output_type* out, const reflect::Member& m)
        {
            std::string sname = graph()->port_label(node, m);

            position2di pos{ width + 2, h };

            Hookup_GUI_Element* hookup = new Hookup_GUI_Element(this, env, node_base, -1, recti(pos + position2di{ 16,16 }, dimension2di{ 16,16 }));
            hookup->drop();

            hookup->m_node = node;
            hookup->m_output = out;
            hookup->is_input = false;
            port_elements[out] = hookup;

            h += 20;

            font->getCachedText(cache, std::wstring(sname.begin(), sname.end()).c_str(), node_pos + position2di{ 0, h }, dimension2di{ 128,32 }, TKT_ALIGN_RIGHT);
        });

    h += 2;

    return h;
}

Module_GUI_Element* Light_System_Base::build_node_element(System_GUI_Element* system, tkt_graph_node* node)
{
    vector2di pos = vector2di{ node->pos };

    int h = node_body_height(node);

    //the base holds the box and its hookups, with a 16px margin for the hookups that stick out
    recti r0{ recti(pos - position2di{16,16}, dimension2du{128,(u32)h} + dimension2du{32,32}) };

    IGUIElement* node_base = new IGUIElement(EGUIET_ELEMENT, env, system, -1, r0);
    node_base->drop();

    Module_GUI_Element* element = new Module_GUI_Element(this, env, node_base, -1, recti(position2di{ 16,16 }, dimension2du{ 128,128 }));

    std::string label = graph()->node_label(node);
    wstring wname = wstring(label.begin(), label.end());

    CachedText cache0;
    font->getCachedText(cache0, wname.c_str(), pos, dimension2di{ 128,32 }, TKT_ALIGN_LEFT);

    CachedText cache1;
    add_port_elements(node_base, cache1, pos, node);
    element->resize(dimension2di{ 128, h });

    cached_texts[0]->cache(cache0, position2di{ 0,-24 });
    cached_texts[1]->cache(cache1, position2di{ 0,-24 });

    element->text = wname;
    element->m_node = node;
    element->drop();

    return element;
}

void Light_System_Base::clear_graph_elements()
{
    gui_connections.clear();
    port_elements.clear();
    drag_from = NULL;
}

void Light_System_Base::set_workflow(Vulkan_Workflow* wf)
{
    workflow = wf;

    if (!presenter)
        presenter = new Vulkan_Workflow_Presenter();
    presenter->set_graph(wf);
}


//======================================================
// Widget
//

void Light_System_Widget::show()
{
    core::rect<s32> pr(0, 0, getRelativePosition().getWidth(), getRelativePosition().getHeight());
    edit_panel = new gui::IGUIElement(gui::EGUIET_ELEMENT, Environment, this, -1, pr);

    OK_BUTTON_ID = my_ID + 1;

    my_widget = new Reflected_Widget_EditArea(Environment, edit_panel, g_scene, my_base, my_ID + 2, pr);
    my_widget->show(false, my_base->getObj());

    int ypos = my_widget->getEditAreaHeight() + 8;

    ypos += 24;


    my_base->setWidgetHeight(ypos);

    core::rect<s32> tr = core::rect<s32>(32, ypos, getRelativePosition().getWidth() - 80, ypos + 24);

    my_button = new Flat_Button(Environment, this, OK_BUTTON_ID, tr);
    my_button->setText(L"Ok");

    edit_panel->drop();
    my_widget->drop();

}

void Light_System_Widget::click_OK()
{
    my_base->save_workflow();
    cout << "click!\n";
}

void Light_System_Widget::onRefresh()
{
    //Display options

    int ypos = my_widget->getEditAreaHeight() + 8;

    core::rect<s32> pr2(0, ypos, getRelativePosition().getWidth(), ypos + 120);


    core::rect<s32> tr = core::rect<s32>(32, ypos, getRelativePosition().getWidth() - 80, ypos + 24);

    my_button = new Flat_Button(Environment, this, OK_BUTTON_ID, tr);
    my_button->setText(L"Ok");

    my_base->setWidgetHeight(ypos);
}

bool Light_System_Widget::OnEvent(const SEvent& event)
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
            if (event.GUIEvent.Caller == (gui::IGUIElement*)my_button)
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

                        //my_base->select(sel);

                        //my_widget->refresh();
                        //onRefresh();

                        MyEventReceiver* event_receiver = (MyEventReceiver*)device->getEventReceiver();
                        SEvent event;
                        event.EventType = EET_USER_EVENT;
                        event.UserEvent.UserData1 = USER_EVENT_MATERIAL_GROUP_SELECTION_CHANGED;
                        event_receiver->OnEvent(event);

                        return true;
                    }
                }
            }
            return true;
        }
        else if (event.GUIEvent.EventType == EGET_CHECKBOX_CHANGED)
        {
            //options_form->write(my_base->getOptions());
            my_base->refresh_panel_view();
        }
    }

    return IGUIElement::OnEvent(event);
}

Light_System_Widget::Light_System_Widget(gui::IGUIEnvironment* env, gui::IGUIElement* parent, Light_System_Base* base, s32 id, core::rect<s32> rect)
    : gui::IGUIElement(gui::EGUIET_ELEMENT, env, parent, id, rect), my_base(base), my_ID(id)
{
    MyEventReceiver* receiver = (MyEventReceiver*)device->getEventReceiver();
    receiver->Register(this);
}

Light_System_Widget::~Light_System_Widget()
{
    MyEventReceiver* receiver = (MyEventReceiver*)device->getEventReceiver();
    receiver->UnRegister(this);
}

//======================================================
// Sub-panels
//

void Light_System_Options_Tool::show()
{
    core::rect<s32> client_rect(core::vector2di(0, 0),
        core::dimension2du(panel->getClientRect()->getAbsolutePosition().getWidth(),
            panel->getClientRect()->getAbsolutePosition().getHeight()));

    Light_System_Widget* widget = new Light_System_Widget(env, panel->getClientRect(), my_base, GUI_ID_LIGHT_SYSTEM_BASE, client_rect);
    widget->show();
    widget->drop();
}

std::vector<reflect::TypeDescriptor_Struct*> Vk_Add_Module_Base::get_types()
{
    std::vector<reflect::TypeDescriptor_Struct*> all, listed;

    tkt_graph_presenter* gp = my_base->graph();
    if (gp)
    {
        gp->get_node_types(all);
        for (reflect::TypeDescriptor_Struct* type : all)
            if (gp->node_type_listed(type))
                listed.push_back(type);
    }
    return listed;
}

bool Vk_Add_Module_Base::is_placeable(reflect::TypeDescriptor_Struct* type)
{
    tkt_graph_presenter* gp = my_base->graph();
    return gp && gp->can_add_node_type(type);
}

void Vk_Add_Module_Base::click_button()
{
    if (selected_type)
        my_base->add_module(selected_type);
}

void Vk_Add_Module_Base::show()
{
    build_struct();
    Class_Tree_Base::show();
}

//the Lighting panel is closing: close the graph view with it, and remember which sub-panel was open
Light_System_Sub_Panels::~Light_System_Sub_Panels()
{
    my_base->active_sub_panel = active_tool;
    my_base->close_uv_panel();
}


//======================================================
// UV Editor Camera Panel
//

LM_System_Panel::LM_System_Panel(IGUIEnvironment* environment, video::IVideoDriver* driver, IGUIElement* parent, LM_Viewer_Window* win, s32 id, core::rect<s32> rectangle)
    : TestPanel_2D(environment, driver, parent, id, rectangle)
{
    bZoomAllowed = false;
    //my_window = win;
    vHorizontal = core::vector3df(0, 0, 1);
    vVertical = core::vector3df(1, 0, 0);
    vAxis = core::vector3df(0, 1, 0);

    // uv_scene = new geometry_scene(device->getVideoDriver(), (MyEventReceiver*)device->getEventReceiver());
    // uv_scene = new GeometryStack(NULL,Scen)
}

void LM_System_Panel::Initialize(geometry_scene* geo_scene)
{
    //uv_scene = new GeometryStack();
    //uv_scene->initialize(geo_scene->get_smgr(), (MyEventReceiver*)device->getEventReceiver());
    TestPanel::Initialize(geo_scene);
}

LM_System_Panel::~LM_System_Panel()
{
    if (ContextMenuOwner == static_cast<IEventReceiver*>(this))
        ContextMenuOwner = NULL;

    //if (uv_scene)
    //    delete uv_scene;
}

void LM_System_Panel::resize(core::dimension2d<u32> new_size)
{

    f32 ratio = (f32)this->Texture->getOriginalSize().Width / (f32)this->Texture->getOriginalSize().Height;
    core::matrix4 M;

    if (ratio >= 1.0)
    {
        M.buildProjectionMatrixOrthoLH(516 * ratio, 516, 0, 10000);

        viewSize = dimension2du(516 * ratio, 516);
    }
    else
    {
        M.buildProjectionMatrixOrthoLH(516, 516 / ratio, 0, 10000);

        viewSize = dimension2du(516, 516 / ratio);
    }

    getCamera()->setProjectionMatrix(M, true);
}

void LM_System_Panel::clear_childern()
{
    system_gui_element = NULL;

    if (!m_viewPanel)
        return;

    //removeChild erases from the list, so always take the front
    while (!m_viewPanel->getChildren().empty())
        m_viewPanel->removeChild(*m_viewPanel->getChildren().begin());
}

//The ViewPanel is shared with other tools: take the graph elements off it before
//letting go, or they keep drawing there with a NULL view panel
void LM_System_Panel::disconnect_panel()
{
    clear_childern();

    if (m_base)
        m_base->clear_graph_elements();

    TestPanel_2D::disconnect_panel();
}

void LM_System_Panel::startCameraPan(vector2di r)
{
    cameraDragStartPos = vector2di{ 0,0 };
}

void LM_System_Panel::cameraPan(vector2di mov)
{
    if (!system_gui_element)
        return;

    core::list<IGUIElement*>::ConstIterator it = system_gui_element->getChildren().begin();

    for (; it != system_gui_element->getChildren().end(); ++it)
    {
        (*it)->move(mov - cameraDragStartPos);
    }

    for(int i=0;i< m_base->cached_texts[0]->pos.size();i++)
    {
        m_base->cached_texts[0]->pos[i] += mov - cameraDragStartPos;
        m_base->cached_texts[1]->pos[i] += mov - cameraDragStartPos;
    }

    m_base->view_offset += mov - cameraDragStartPos;

    cameraDragStartPos = mov;
}

scene::ICameraSceneNode* LM_System_Panel::getCamera()
{
    if (this->camera == NULL)
    {
        if (this->smgr)
        {
            core::dimension2di texture_size(512, 512);
            core::matrix4 M;

            M.buildProjectionMatrixOrthoLH(512, 512, 0, 10000);
            this->camera = smgr->addCameraSceneNode(0, core::vector3df(-texture_size.Width * 0.5, 1000, -texture_size.Height * 0.5), core::vector3df(-texture_size.Width * 0.5, 0, -texture_size.Height * 0.5), -1, false);
            this->camera->setProjectionMatrix(M, true);
        }
    }
    return this->camera;
}
bool LM_System_Panel::OnEvent(const SEvent& event)
{
    switch (event.EventType)
    {
    case EET_USER_EVENT:
         break;
    }

    return TestPanel_2D::OnEvent(event);
}

//click on empty graph space: clear the module selection
//(clicks on a module are taken by its Module_GUI_Element and never reach here)
void LM_System_Panel::left_click(core::vector2di pos)
{
    if (m_base && m_base->graph())
        m_base->graph()->clear_selection();
}

//pos is in screen coords (ViewPanel::getClickPos). Right-clicks on graph elements bubble up
//to the ViewPanel and end up here too
void LM_System_Panel::right_click(core::vector2di pos)
{
    if (m_base)
        m_base->graph_right_click(pos);
}

void LM_System_Panel::drawGrid(video::IVideoDriver* driver, const video::SMaterial material)
{
    int far_value = this->getCamera()->getFarValue();
    far_value *= -1;

    {
        int interval = gridSpace;
        while (viewSize.Width / interval > 36 || viewSize.Height / interval > 36)
        {
            interval = interval << 1;
        }
        int h_lines = viewSize.Width / interval;
        int v_lines = viewSize.Height / interval;
        core::vector3df vDownLeft = this->getCamera()->getAbsolutePosition();
        vDownLeft.Z -= viewSize.Width / 2;
        vDownLeft.X -= viewSize.Height / 2;
        int start_x = interval * ((int)vDownLeft.Z / interval);
        int start_y = interval * ((int)vDownLeft.X / interval);

        video::SColor col = video::SColor(255, 128, 128, 128);
        /*
        for (int i = -1; i < h_lines + 2; i++)
        {
            if (start_x + i * interval >= 0)
                driver->draw3DLine(core::vector3df(0, far_value, start_x + i * interval), core::vector3df(vDownLeft.X + viewSize.Height, far_value, start_x + i * interval), col);
        }
        for (int i = -1; i < v_lines + 2; i++)
        {
            if (start_y + i * interval >= 0)
                driver->draw3DLine(core::vector3df(start_y + i * interval, far_value, 0), core::vector3df(start_y + i * interval, far_value, vDownLeft.Z + viewSize.Width), col);
        }*/

        driver->draw3DLine(core::vector3df(0, 0, 0), core::vector3df(0, 0, -512), col);
        driver->draw3DLine(core::vector3df(0, 0, 0), core::vector3df(-512, 0, 0), col);
        driver->draw3DLine(core::vector3df(-512, 0, -512), core::vector3df(0, 0, -512), col);
        driver->draw3DLine(core::vector3df(-512, 0, -512), core::vector3df(-512, 0, 0), col);
    }
}

void LM_System_Panel::render()
{
    //deferred graph rebuild (Light_System_Base::request_graph_rebuild). Runs from
    //RenderList::renderAll, outside any GUI event or draw traversal
    if (m_base && m_base->graph_dirty)
    {
        m_base->graph_dirty = false;
        m_base->rebuild_graph_view();
    }

    driver->setRenderTarget(getImage(), true, true, video::SColor(255, 4, 4, 4));
    smgr->setActiveCamera(getCamera());

    getCamera()->render();

    video::SMaterial someMaterial;
    someMaterial.Lighting = false;
    someMaterial.Thickness = 2.0;
    someMaterial.MaterialType = video::EMT_SOLID;
    //someMaterial.

    

    driver->setTransform(video::ETS_WORLD, core::IdentityMatrix);
    driver->setMaterial(someMaterial);

    this->m_base->draw_lines(driver);

    //if (bShowGrid)
    //this->drawGrid(driver, someMaterial);

    driver->setRenderTarget(0, true, true, video::SColor(0, 0, 0, 0));
}

//from the graph context menu (Light_System_Base::graph_right_click), via edit_env's
//OnMenuItemSelected -> ContextMenuOwner -> TestPanel_2D::OnEvent
void LM_System_Panel::OnMenuItemSelected(IGUIContextMenu* menu)
{
    if (!m_base || !menu)
        return;

    switch (menu->getItemCommandId(menu->getSelectedItem()))
    {
    case GUI_ID_LIGHT_SYSTEM_RIGHTCLICK_MENU_ITEM_DELETE_MODULE:
        m_base->delete_selected_modules();
        break;
    default:
        break;
    }
}


void LM_System_Panel::setGridSpacing(int spacing)
{
    gridSpace = spacing;
}

/*
void LM_System_Panel::centerCamera()
{
    this->getCamera()->setPosition(core::vector3df((int)texture_size.Width * 0.5, 5000, (int)texture_size.Height * 0.5));
    this->getCamera()->setTarget(core::vector3df((int)texture_size.Width * 0.5, 0, (int)texture_size.Height * 0.5));
}
*/

void LM_System_Panel::setAxis(int axis)
{
    if (axis == CAMERA_Y_AXIS)
    {
        core::dimension2du texture_size(128, 128);

        this->getCamera()->setPosition(core::vector3df((int)texture_size.Width * 0.5, 5000, (int)texture_size.Height * 0.5));
        this->getCamera()->setTarget(core::vector3df((int)texture_size.Width * 0.5, 0, (int)texture_size.Height * 0.5));

        this->getCamera()->updateAbsolutePosition();
        this->vHorizontal = core::vector3df(0, 0, 1);
        this->vVertical = core::vector3df(1, 0, 0);
        this->vAxis = core::vector3df(0, 1, 0);
    }
}

//============================================================================
// Light_System_Base
//

void Light_System_Base::initialize()
{
    m_typeDescriptor = (reflect::TypeDescriptor_Struct*)reflect::TypeResolver<lm_system_struct>::get();

    if (m_panel)
        delete m_panel;

    m_panel = new LM_System_Panel(env, device->getVideoDriver(), NULL, NULL, 0, core::recti());
    m_panel->Initialize(g_scene);
    m_panel->set_base(this);

    if (!options_tool)
        options_tool = new Light_System_Options_Tool(L"Lighting Options", GUI_ID_LIGHT_SYSTEM_BASE, env, this);

    if (!module_properties)
        module_properties = new VkModule_Properties_Base(L"Module Properties", GUI_ID_VK_MODULE_PROPERTIES_BASE, env, panel);
    module_properties->set_scene(g_scene);

    if (!add_module_tool)
        add_module_tool = new Vk_Add_Module_Base(L"Add Module", GUI_ID_VK_ADD_MODULE_BASE, env, this);
}

void Light_System_Base::add_module(reflect::TypeDescriptor_Struct* type)
{
    tkt_graph_presenter* gp = graph();
    if (!gp || !type)
        return;

    //top left of the visible part of the graph (screen = pos + view_offset), stepped down
    //and right each time so modules added in a row don't hide each other
    int step = 24 * (modules_added % 8);
    reflect::vector2i pos{ 48 + step - view_offset.X, 48 + step - view_offset.Y };

    if (!gp->add_node(type, pos))
    {
        cout << "can't add a " << (type->alias ? type->alias : type->name) << " module\n";
        return;
    }

    modules_added++;
    request_graph_rebuild();
}

void Light_System_Base::close_uv_panel()
{
    if (m_panel && m_panel->getViewPanel())
        m_panel->getViewPanel()->disconnect();
}

void Light_System_Base::refresh_panel_view()
{
    if (cameraQuad && m_panel)
    {
        if (m_panel->hooked_up() == false)
        {
            cameraQuad->hookup_fullscreen_panel(m_panel);
        }/*
        else if (mb_options.show_uv_view == false && m_panel->hooked_up() == true)
        {
            m_panel->getViewPanel()->disconnect();
        }*/

        if (m_panel->hooked_up() == true)
        {
            MyEventReceiver* event_receiver = (MyEventReceiver*)device->getEventReceiver();
            SEvent event;
            event.EventType = EET_USER_EVENT;
            event.UserEvent.UserData1 = USER_EVENT_MATERIAL_GROUP_SELECTION_CHANGED;
            event_receiver->OnEvent(event);
        }

        m_panel->clear_childern();
        clear_graph_elements(); //the hookup elements were just destroyed

        tkt_graph_presenter* gp = graph();

        if (m_panel->getViewPanel() && gp)
        {
            recti r{ position2di{0,0}, m_panel->getViewPanel()->getAbsoluteClippingRect().getSize() };

            System_GUI_Element* system_element = new System_GUI_Element(this, env, m_panel->getViewPanel(), -1, r);
            system_element->drop();

            m_panel->system_gui_element = system_element;

            std::vector<tkt_graph_node*> visible;
            gp->get_visible_nodes(visible);

            int i = 0;
            for (tkt_graph_node* node : visible)
            {
                Module_GUI_Element* element = build_node_element(system_element, node);
                element->module_index = i;
                i++;
            }

            //wires (the presenter follows connections through hidden nodes)
            std::vector<tkt_graph_presenter::edge> edges;
            gp->get_visible_edges(edges);

            for (const tkt_graph_presenter::edge& e : edges)
            {
                auto in_it = port_elements.find(e.in);
                auto out_it = port_elements.find(e.out);

                if (in_it != port_elements.end() && out_it != port_elements.end())
                    gui_connections.push_back(std::make_pair(in_it->second, out_it->second));
            }
        }
    }
}

//Default layout for the module graph. Only applied when no visible module has a position yet
//(e.g. a workflow saved straight from make_default_workflow), so user arrangements are kept.
//
//  column X = 1 + highest column of any input (0 for modules with no inputs)
//  rows: each X=0 module starts a new band below everything placed so far; its downstream
//        modules take the lowest free row (from 0) in their own column
//
//Only visible nodes are placed, linked by the presenter's wires (which run through hidden nodes).
void Light_System_Base::auto_layout_modules()
{
    tkt_graph_presenter* gp = graph();
    if (!gp)
        return;

    std::vector<tkt_graph_node*> visible;
    gp->get_visible_nodes(visible);

    for (tkt_graph_node* node : visible)
        if (node->pos.X != 0 || node->pos.Y != 0)
            return;

    //visible upstream / downstream neighbours
    std::vector<tkt_graph_presenter::edge> edges;
    gp->get_visible_edges(edges);

    std::map<tkt_graph_node*, std::vector<tkt_graph_node*>> preds, succs;

    auto add_unique = [](std::vector<tkt_graph_node*>& v, tkt_graph_node* n) {
        if (std::find(v.begin(), v.end(), n) == v.end())
            v.push_back(n);
    };

    for (const tkt_graph_presenter::edge& e : edges)
    {
        tkt_graph_node* src = e.out->owner;
        tkt_graph_node* dst = e.in->owner;
        if (!src || !dst)
            continue;
        add_unique(preds[dst], src);
        add_unique(succs[src], dst);
    }

    //columns: longest path from a source (state 1 = in progress, guards against cycles)
    std::map<tkt_graph_node*, int> col;
    std::map<tkt_graph_node*, int> state;
    std::function<int(tkt_graph_node*)> get_col = [&](tkt_graph_node* node) -> int {
        if (state[node] == 2) return col[node];
        if (state[node] == 1) return -1;
        state[node] = 1;
        int a = -1;
        for (tkt_graph_node* p : preds[node])
            a = std::max(a, get_col(p));
        col[node] = a + 1;
        state[node] = 2;
        return col[node];
    };
    for (tkt_graph_node* node : visible)
        get_col(node);

    //rows
    std::map<tkt_graph_node*, int> row;
    std::map<int, std::set<int>> occupied; //column -> used rows
    int max_row = -1;

    auto place = [&](tkt_graph_node* node, int start) {
        int y = start;
        while (occupied[col[node]].count(y)) y++;
        row[node] = y;
        occupied[col[node]].insert(y);
        max_row = std::max(max_row, y);
    };

    auto place_chain = [&](tkt_graph_node* root, int root_row) {
        place(root, root_row);
        std::vector<tkt_graph_node*> queue{ root };
        for (size_t i = 0; i < queue.size(); i++)
        {
            for (tkt_graph_node* s : succs[queue[i]])
            {
                if (row.count(s)) continue;
                place(s, 0);
                queue.push_back(s);
            }
        }
    };

    for (tkt_graph_node* node : visible)
        if (col[node] == 0 && row.count(node) == 0)
            place_chain(node, max_row + 1);

    //anything left over (only reachable through a cycle)
    for (tkt_graph_node* node : visible)
        if (row.count(node) == 0)
            place_chain(node, 0);

    //grid -> screen space: node body is 128 wide plus 16px hookups each side, title sits 24px above
    int max_h = 0;
    for (tkt_graph_node* node : visible)
        max_h = std::max(max_h, node_body_height(node));

    const int col_spacing = 128 + 32 + 96;
    const int row_spacing = max_h + 24 + 32;
    const vector2di origin{ 48, 48 };

    for (tkt_graph_node* node : visible)
    {
        node->pos.X = origin.X + col[node] * col_spacing;
        node->pos.Y = origin.Y + row[node] * row_spacing;
    }
}

void Light_System_Base::init_member(reflect::TypeDescriptor_Struct* flat_typeDescriptor, std::vector<int> tree_pos)
{
}

void Light_System_Base::write_attributes(reflect::TypeDescriptor_Struct* flat_typeDescriptor)
{
}

void Light_System_Base::save_workflow()
{
    //the workflow belongs to the scene and is written with it (lm_workflow<n>.dat)
    cout << "lightmap workflow is saved with the scene\n";
}

Light_System_Base::~Light_System_Base()
{
    delete presenter;
    delete options_tool;
    delete add_module_tool;
}

//rebuilds the graph view for the current scene's workflow
void Light_System_Base::rebuild_graph_view()
{
    auto_layout_modules();

    for (int i = 0; i < 2; i++)
    {
        if (cached_texts[i])
            delete cached_texts[i];
        cached_texts[i] = new CachedText_Manager((AGG_TT_Font*)env->getSkin()->getFont());
    }

    refresh_panel_view();

    cached_texts[0]->fill_positions();
    cached_texts[1]->fill_positions();

    //elements are built at the modules' own positions; reapply the camera pan
    if (m_panel && m_panel->system_gui_element && (view_offset.X != 0 || view_offset.Y != 0))
    {
        const core::list<IGUIElement*>& children = m_panel->system_gui_element->getChildren();
        for (core::list<IGUIElement*>::ConstIterator it = children.begin(); it != children.end(); ++it)
            (*it)->move(view_offset);

        for (int i = 0; i < 2; i++)
            for (size_t j = 0; j < cached_texts[i]->pos.size(); j++)
                cached_texts[i]->pos[j] += view_offset;
    }
}

void Light_System_Base::show()
{
    set_workflow(g_scene ? g_scene->get_lightmap_workflow() : NULL);

    core::rect<s32> client_rect(core::vector2di(0, 0),
        core::dimension2du(this->panel->getClientRect()->getAbsolutePosition().getWidth(),
            this->panel->getClientRect()->getAbsolutePosition().getHeight()));

    //every sub-panel at once, under its own header; clicking a header shows that one.
    //The sub-panels' tools outlive the panel, so they're pointed at the new one each time
    Light_System_Sub_Panels* sub_panels = new Light_System_Sub_Panels(this, env, this->panel->getClientRect(), GUI_ID_LIGHT_SYSTEM_SUB_PANELS, client_rect);

    std::vector<tool_base*> tools;
    for (tool_base* tool : std::initializer_list<tool_base*>{ options_tool, module_properties, add_module_tool })
    {
        if (tool)
        {
            tool->set_panel(sub_panels);
            tools.push_back(tool);
        }
    }
    sub_panels->set_fixed_tools(tools, active_sub_panel);
    sub_panels->drop();

    rebuild_graph_view();
}

s32 Light_System_Base::getWidgetHeight()
{
    return widget_total_height;
}

void Light_System_Base::setWidgetHeight(s32 h)
{
    widget_total_height = h;
}

void Light_System_Base::draw_text()
{
    const rect<s32> panel_rect = m_panel->getViewPanel()->getAbsoluteClippingRect();
    cached_texts[0]->draw(panel_rect.UpperLeftCorner, video::SColor(255, 80, 80, 80), &panel_rect);
    cached_texts[1]->draw(panel_rect.UpperLeftCorner, video::SColor(255, 70, 70, 160), &panel_rect);
}


void Light_System_Base::draw_lines(video::IVideoDriver* driver)
{
    typedef std::pair<Hookup_GUI_Element*, Hookup_GUI_Element*> hookup_pair;

    for (hookup_pair& hookup : gui_connections)
    {
        vector3df pos0;
        vector3df pos1;

       // this->m_panel->Get3DPosFromScreenCoords(hookup.first->getRelativePosition().UpperLeftCorner, pos0);
       // this->m_panel->Get3DPosFromScreenCoords(hookup.first->getRelativePosition().UpperLeftCorner, pos1);
        if(hookup.first && hookup.second)
        {
            vector2di panel_offset = m_panel->getViewPanel()->getAbsolutePosition().UpperLeftCorner;
            vector2di pos0 = hookup.first->getAbsolutePosition().UpperLeftCorner + vector2di{ 8,8 } - panel_offset;
            vector2di pos1 = hookup.second->getAbsolutePosition().UpperLeftCorner + vector2di{ 8,8 } - panel_offset;
            driver->draw2DLine(pos0, pos1, video::SColor(255, 180, 100, 120));
          //driver->draw3DLine(vector3df{ (f32)pos0.X+100,-100,(f32)pos0.Y+100 }, vector3df{ (f32)pos1.X-100,-100,(f32)pos1.Y-100 }, video::SColor(50, 150, 100, 255));
        }
    }

    //connection being dragged out of a port
    if (drag_from && drag_moved)
    {
        vector2di panel_offset = m_panel->getViewPanel()->getAbsolutePosition().UpperLeftCorner;
        vector2di pos0 = drag_from->getAbsolutePosition().UpperLeftCorner + vector2di{ 8,8 } - panel_offset;
        vector2di pos1 = drag_end - panel_offset;

        video::SColor col(255, 200, 200, 200);
        if (drag_target_state > 0)
            col = video::SColor(255, 100, 220, 100);
        else if (drag_target_state < 0)
            col = video::SColor(255, 220, 70, 70);

        driver->draw2DLine(pos0, pos1, col);
    }
}

//================================================================
// Editing connections
//

//sorts two ports into (output, input); false unless there's exactly one of each
static bool get_port_pair(Hookup_GUI_Element* a, Hookup_GUI_Element* b, reflect::output_type*& out, reflect::input_type*& in)
{
    if (!a || !b || a->is_input == b->is_input)
        return false;

    Hookup_GUI_Element* h_out = a->is_input ? b : a;
    Hookup_GUI_Element* h_in = a->is_input ? a : b;

    out = h_out->get_output();
    in = h_in->get_input();
    return out && in;
}

static Hookup_GUI_Element* find_hookup_in(IGUIElement* e, vector2di pos)
{
    const core::list<IGUIElement*>& children = e->getChildren();
    for (core::list<IGUIElement*>::ConstIterator it = children.begin(); it != children.end(); ++it)
    {
        IGUIElement* c = *it;
        if (!c->isVisible())
            continue;

        Hookup_GUI_Element* h = dynamic_cast<Hookup_GUI_Element*>(c);
        if (h && h->getAbsolutePosition().isPointInside(pos))
            return h;

        if (Hookup_GUI_Element* found = find_hookup_in(c, pos))
            return found;
    }
    return NULL;
}

Hookup_GUI_Element* Light_System_Base::find_hookup_at(vector2di pos)
{
    if (!m_panel || !m_panel->system_gui_element || !m_panel->getViewPanel())
        return NULL;

    //ports scrolled out of the view can't be hit
    if (!m_panel->getViewPanel()->getAbsoluteClippingRect().isPointInside(pos))
        return NULL;

    return find_hookup_in(m_panel->system_gui_element, pos);
}

//the topmost module element under pos (later children draw on top). Each module element sits
//inside its node's base element (build_node_element), a child of the system element
Module_GUI_Element* Light_System_Base::find_module_at(vector2di pos)
{
    if (!m_panel || !m_panel->system_gui_element || !m_panel->getViewPanel())
        return NULL;

    if (!m_panel->getViewPanel()->getAbsoluteClippingRect().isPointInside(pos))
        return NULL;

    Module_GUI_Element* found = NULL;
    const core::list<IGUIElement*>& bases = m_panel->system_gui_element->getChildren();
    for (core::list<IGUIElement*>::ConstIterator it = bases.begin(); it != bases.end(); ++it)
    {
        if (!(*it)->isVisible())
            continue;

        const core::list<IGUIElement*>& children = (*it)->getChildren();
        for (core::list<IGUIElement*>::ConstIterator jt = children.begin(); jt != children.end(); ++jt)
        {
            Module_GUI_Element* m = dynamic_cast<Module_GUI_Element*>(*jt);
            if (m && m->isVisible() && m->getAbsolutePosition().isPointInside(pos))
                found = m;
        }
    }
    return found;
}

void Light_System_Base::delete_selected_modules()
{
    tkt_graph_presenter* gp = graph();
    if (!gp)
        return;

    std::vector<tkt_graph_node*> sel;
    gp->get_selected_nodes(sel);

    //remove_node also deletes neighbouring transition nodes, which are never selected
    //(they're hidden), so the copied selection can't go stale
    bool removed = false;
    for (tkt_graph_node* node : sel)
        if (gp->remove_node(node))
            removed = true;

    if (!removed)
        return;

    //rebuild now rather than at the next render: until then the graph elements would still
    //point at the deleted modules' ports. Safe here, since this comes from the context
    //menu, not from a graph element's OnEvent
    request_graph_rebuild(); //moves focus off the graph elements
    if (cached_texts[0] && m_panel && m_panel->hooked_up())
    {
        graph_dirty = false;
        rebuild_graph_view();
    }
}

void Light_System_Base::begin_port_drag(Hookup_GUI_Element* from, vector2di pos)
{
    drag_from = from;
    drag_end = pos;
    drag_moved = false;
    drag_target_state = 0;
}

void Light_System_Base::update_port_drag(vector2di pos)
{
    if (!drag_from)
        return;

    drag_end = pos;
    drag_moved = true;

    drag_target_state = 0;

    reflect::output_type* out = NULL;
    reflect::input_type* in = NULL;
    if (graph() && get_port_pair(drag_from, find_hookup_at(pos), out, in))
        drag_target_state = graph()->check_connection(out, in) ? -1 : 1;
}

void Light_System_Base::end_port_drag(vector2di pos)
{
    Hookup_GUI_Element* from = drag_from;
    bool moved = drag_moved;

    drag_from = NULL;
    drag_moved = false;
    drag_target_state = 0;

    //a plain click on a port does nothing
    if (!from || !moved || !graph())
        return;

    Hookup_GUI_Element* target = find_hookup_at(pos);

    reflect::output_type* out = NULL;
    reflect::input_type* in = NULL;

    if (get_port_pair(from, target, out, in))
    {
        if (graph()->connect(out, in))
            request_graph_rebuild();
    }
    else if (!target && from->is_input && from->get_input() && from->get_input()->src_output
        && m_panel->getViewPanel() && m_panel->getViewPanel()->getAbsoluteClippingRect().isPointInside(pos))
    {
        //pulled a connected input's wire off into empty graph space (not off the panel)
        graph()->disconnect(from->get_input());
        request_graph_rebuild();
    }
}

void Light_System_Base::graph_right_click(vector2di pos)
{
    if (!graph())
        return;

    Hookup_GUI_Element* h = find_hookup_at(pos);
    if (!h)
    {
        Module_GUI_Element* mod = find_module_at(pos);
        if (!mod || !mod->m_node)
            return;

        //the menu acts on the selection: right-clicking outside it selects just that module
        if (!graph()->is_selected(mod->m_node))
            graph()->select(mod->m_node, false);

        std::vector<tkt_graph_node*> sel;
        graph()->get_selected_nodes(sel);

        int n_removable = 0;
        for (tkt_graph_node* node : sel)
            if (graph()->can_remove_node(node))
                n_removable++;

        std::wstring txt = n_removable > 1 ? L"Delete " + std::to_wstring(n_removable) + L" Modules" : std::wstring(L"Delete Module");

        gui::IGUIContextMenu* menu = env->addContextMenu(core::rect<s32>(pos, core::vector2di(256, 256)), 0, -1);
        menu->addItem(txt.c_str(), GUI_ID_LIGHT_SYSTEM_RIGHTCLICK_MENU_ITEM_DELETE_MODULE, n_removable > 0, false, false, false);
        ContextMenuOwner = m_panel;
        return;
    }

    if (h->is_input)
    {
        reflect::input_type* in = h->get_input();
        if (!in || !in->src_output)
            return;
        graph()->disconnect(in);
    }
    else
    {
        reflect::output_type* out = h->get_output();
        if (!out || out->dest_inputs.empty())
            return;
        graph()->disconnect_output(out);
    }

    request_graph_rebuild();
}

void Light_System_Base::request_graph_rebuild()
{
    graph_dirty = true;

    //the focused graph element is about to be destroyed; Irrlicht would keep sending it mouse
    //events, which can't bubble to the ViewPanel once it has no parent
    if (m_panel && m_panel->getViewPanel())
    {
        IGUIElement* focus = env->getFocus();
        if (dynamic_cast<Hookup_GUI_Element*>(focus) || dynamic_cast<Module_GUI_Element*>(focus))
            env->setFocus(m_panel->getViewPanel());
    }
}

void Light_System_Base::set_scene(geometry_scene* gs)
{
    tool_base::set_scene(gs);

    if (m_panel)
        m_panel->set_scene(gs);

    //the old workflow may be gone (file load deletes the scenes), so never keep pointing at it
    set_workflow(gs ? gs->get_lightmap_workflow() : NULL);

    if (module_properties)
        module_properties->set_scene(gs);

    //graph view already open: show the new scene's workflow
    if (cached_texts[0] && m_panel && m_panel->hooked_up())
        rebuild_graph_view();
}

REFLECT_STRUCT_BEGIN(lm_system_struct)
    REFLECT_STRUCT_MEMBER(aVariable)
REFLECT_STRUCT_END()

