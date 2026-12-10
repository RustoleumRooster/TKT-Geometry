#ifndef _BRUSH_SELECTOR_H_
#define _BRUSH_SELECTOR_H_

#include <irrlicht.h>
#include <vector>
#include <string>
#include <functional>
#include "CGUIWindow.h"

using namespace irr;

class geometry_scene;
class Flat_Button;

//"Select Brushes" session window: the brush counterpart of the Select Nodes window.
//The user selects brushes in the view windows as usual, then presses Select (the callback gets
//the selected brushes) or Cancel. The brush selection from before the session is restored when
//the window closes.
//
//Typically opened from Reflected_SceneNode::onActionButton (return open()'s result from it):
//closing the window, by any means, sends USER_EVENT_NODE_SELECTION_ENDED, which ends the
//properties panel's session and restores its node selection.
class Brush_Selector_Window : public gui::CGUIWindow
{
public:
    //brushes are element indices (GeometryStack::elements)
    typedef std::function<void(const std::vector<int>& brushes)> select_callback;
    typedef std::function<bool(int brush)> brush_filter;

    Brush_Selector_Window(gui::IGUIEnvironment* env, gui::IGUIElement* parent, geometry_scene* g_scene, s32 id, core::rect<s32> rect);
    ~Brush_Selector_Window();

    //initial:   the brush selection the session starts with
    //filter:    optional; brushes it rejects are counted as ignored, and never passed to on_select
    //Returns true if a session is now running (if one already is, it is brought to the front instead)
    static bool open(geometry_scene* g_scene, const std::wstring& title, const std::wstring& prompt,
        const std::vector<int>& initial, select_callback on_select, brush_filter filter = nullptr);

    virtual void draw() override;
    virtual bool OnEvent(const SEvent& event) override;

private:
    std::vector<int> get_valid_selection(int* n_ignored = NULL);
    void update_count_text();

    geometry_scene* g_scene = NULL;

    select_callback on_select;
    brush_filter filter;

    std::vector<int> saved_brush_selection;

    gui::IGUIStaticText* count_text = NULL;
    Flat_Button* select_button = NULL;
    Flat_Button* cancel_button = NULL;

    int last_count = -1;
    int last_ignored = -1;

    static Brush_Selector_Window* instance;
};

#endif
