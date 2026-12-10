#include <irrlicht.h>
#include <iostream>
#include <sstream>
#include "brush_selector.h"
#include "edit_env.h"
#include "ex_gui_elements.h"
#include "geometry_scene.h"

using namespace irr;
using namespace gui;

extern IrrlichtDevice* device;

Brush_Selector_Window* Brush_Selector_Window::instance = NULL;

//drops brushes that no longer exist (they can be deleted while the window is open)
static std::vector<int> existing_brushes(geometry_scene* g_scene, const std::vector<int>& brushes)
{
    std::vector<int> ret;
    int n = (int)g_scene->geoNode()->elements.size();

    for (int b : brushes)
        if (b > 0 && b < n)
            ret.push_back(b);

    return ret;
}

Brush_Selector_Window::Brush_Selector_Window(IGUIEnvironment* env, IGUIElement* parent, geometry_scene* g_scene_, s32 id, core::rect<s32> rect)
    : gui::CGUIWindow(env, parent, id, rect), g_scene(g_scene_)
{
}

Brush_Selector_Window::~Brush_Selector_Window()
{
    if (instance == this)
        instance = NULL;

    //put back the brush selection from before the session (while the panel is still frozen)
    if (g_scene)
    {
        g_scene->setBrushSelection(existing_brushes(g_scene, saved_brush_selection));
        g_scene->selectionChanged();
    }

    MyEventReceiver* receiver = (MyEventReceiver*)device->getEventReceiver();

    SEvent event;
    event.EventType = EET_USER_EVENT;
    event.UserEvent.UserData1 = USER_EVENT_NODE_SELECTION_ENDED;

    receiver->OnEvent(event);

    //the callback may have changed what the nodes show (eg a brush_reference count), but the
    //properties panel ignored changes while the session ran: refresh it now
    if (g_scene)
        g_scene->notifyItemsChanged();
}

bool Brush_Selector_Window::open(geometry_scene* g_scene, const std::wstring& title, const std::wstring& prompt,
    const std::vector<int>& initial, select_callback on_select, brush_filter filter)
{
    if (!g_scene)
        return false;

    //one session at a time; the panel is already frozen by the running one
    if (instance)
    {
        instance->getParent()->bringToFront(instance);
        return true;
    }

    IGUIEnvironment* env = device->getGUIEnvironment();

    Brush_Selector_Window* win = new Brush_Selector_Window(env, env->getRootGUIElement(), g_scene, -1,
        core::rect<s32>(500, 64, 500 + 340, 64 + 170));

    win->setText(title.c_str());
    win->on_select = on_select;
    win->filter = filter;
    win->saved_brush_selection = g_scene->getBrushSelection();

    core::rect<s32> cr = win->getClientRect();
    s32 x0 = cr.UpperLeftCorner.X + 12;
    s32 x1 = cr.LowerRightCorner.X - 12;
    s32 y = cr.UpperLeftCorner.Y + 10;

    env->addStaticText(prompt.c_str(), core::rect<s32>(x0, y, x1, y + 20), false, false, win);
    y += 28;

    win->count_text = env->addStaticText(L"", core::rect<s32>(x0, y, x1, y + 20), false, false, win);

    s32 by = cr.LowerRightCorner.Y - 44;

    win->cancel_button = new Flat_Button(env, win, -1, core::rect<s32>(x1 - 80, by, x1, by + 36));
    win->cancel_button->setText(L"Cancel");
    win->cancel_button->drop();

    win->select_button = new Flat_Button(env, win, -1, core::rect<s32>(x1 - 168, by, x1 - 88, by + 36));
    win->select_button->setText(L"Select");
    win->select_button->drop();

    instance = win;
    win->drop();

    g_scene->setBrushSelection(existing_brushes(g_scene, initial));
    g_scene->selectionChanged();

    win->update_count_text();

    return true;
}

std::vector<int> Brush_Selector_Window::get_valid_selection(int* n_ignored)
{
    std::vector<int> sel = existing_brushes(g_scene, g_scene->getBrushSelection());
    std::vector<int> ret;

    for (int b : sel)
        if (!filter || filter(b))
            ret.push_back(b);

    if (n_ignored)
        *n_ignored = (int)(sel.size() - ret.size());

    return ret;
}

void Brush_Selector_Window::update_count_text()
{
    if (!count_text || !g_scene)
        return;

    int n_ignored = 0;
    int n = (int)get_valid_selection(&n_ignored).size();

    if (n == last_count && n_ignored == last_ignored)
        return;

    last_count = n;
    last_ignored = n_ignored;

    std::wstringstream ss;
    ss << n << (n == 1 ? L" brush" : L" brushes") << L" selected";
    if (n_ignored > 0)
        ss << L" (" << n_ignored << L" not usable)";

    count_text->setText(ss.str().c_str());
}

void Brush_Selector_Window::draw()
{
    //brush selection is made in the views, so poll it
    update_count_text();

    gui::CGUIWindow::draw();
}

bool Brush_Selector_Window::OnEvent(const SEvent& event)
{
    if (event.EventType == EET_GUI_EVENT && event.GUIEvent.EventType == EGET_BUTTON_CLICKED)
    {
        if (event.GUIEvent.Caller == select_button)
        {
            if (on_select && g_scene)
                on_select(get_valid_selection());

            remove();
            return true;
        }
        else if (event.GUIEvent.Caller == cancel_button)
        {
            remove();
            return true;
        }
    }

    return gui::CGUIWindow::OnEvent(event);
}
