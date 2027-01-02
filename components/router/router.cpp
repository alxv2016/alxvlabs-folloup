// The screen stack: Init, SetRoot, Push, GoTo, Pop, PopToRoot, and deleting a screen once nothing on the call stack
// is inside it (router.h; APP_ARCHITECTURE §7). The routes are routes.cpp's.

#include "router/router.h"

#include <new>
#include <utility>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "lvgl_display.h"
#include "router_internal.h"

namespace router {
namespace {

constexpr const char *kTag = "router";

struct Entry {
    std::unique_ptr<Screen> screen;
    lv_obj_t *root = nullptr;
    lv_group_t *group = nullptr;
    detail::StatusBand band;  // the screen's status line, if it reserved one (status.cpp)
};

Entry s_stack[kMaxDepth];
size_t s_depth = 0;
bool s_ready = false;

// A popped screen, waiting for its deletion.
struct Retired {
    std::unique_ptr<Screen> screen;
    lv_obj_t *root;
    lv_group_t *group;
};

// One deferred call deletes the whole screen, in this order: the group first — it touches only objects that still exist,
// and leaves them in no group — then the root and everything in it, then the Screen. Deferred because a pop is reached from
// an event of an object inside the screen going: that event is still on the stack.
void FreeRetired(void *user)
{
    Retired *retired = static_cast<Retired *>(user);
    if (retired->group != nullptr) {
        lv_group_delete(retired->group);
    }
    if (retired->root != nullptr) {
        lv_obj_delete(retired->root);
    }
    delete retired;  // the Screen with it
}

// The buttons are never bound to a group being deleted: the caller has bound the next screen's first.
void Retire(Entry &&entry)
{
    // Taken out of the entry first, so a failed allocation below still has all three to delete.
    lv_obj_t *root = entry.root;
    lv_group_t *group = entry.group;
    std::unique_ptr<Screen> screen = std::move(entry.screen);
    entry = Entry{};
    Retired *retired = new (std::nothrow) Retired{std::move(screen), root, group};
    if (retired != nullptr && lv_async_call(FreeRetired, retired) == LV_RESULT_OK) {
        return;
    }
    // No room to defer it all in one call: the root is queued for LVGL to delete after this event, the group and the Screen
    // go now — the group touches only objects that still exist, and no code of the Screen's is on the stack here.
    ESP_LOGE(kTag, "no memory to defer a screen's deletion: its objects queued for after this event, its group and Screen deleted now");
    if (retired != nullptr) {
        screen = std::move(retired->screen);
        delete retired;
    }
    lv_group_delete(group);
    lv_obj_delete_async(root);
}  // the Screen with `screen`

void LogHeap(size_t depth)
{
    ESP_LOGI(kTag, "push to depth %u: internal RAM %u bytes free, largest block %u", static_cast<unsigned>(depth),
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
             static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)));
}

// A screen's root and group, both empty. The root is press-locked: LVGL sets the flag on every object with a parent and a
// screen has none, so a press that begins on the background would otherwise be handed to whatever the finger slides over.
// False with no memory, and nothing made.
bool MakeRoot(Entry *out)
{
    lv_obj_t *root = lv_obj_create(nullptr);
    lv_group_t *group = root != nullptr ? lv_group_create() : nullptr;
    if (group == nullptr) {
        ESP_LOGE(kTag, "no memory for a screen's root or group");
        if (root != nullptr) {
            lv_obj_delete(root);
        }
        return false;
    }
    lv_obj_set_press_lock(root, true);
    lv_group_set_wrap(group, true);  // UP past the first control reaches the last, DOWN past the last the first
    lv_group_set_editing(group, false);
    out->root = root;
    out->group = group;
    return true;
}

// Binds the group — so the controls OnCreate makes join it — and builds the screen on its root. A screen opens with no ring:
// the group still names the control lv_group_add_obj focused, and the ring a key press opening it put there is taken off
// (DESIGN → Focus and input).
void Build(Entry &entry)
{
    lvgl_display::SetGroup(entry.group);
    detail::BeginStatusBand();
    entry.screen->OnCreate(entry.root, entry.group);
    entry.band = detail::TakeStatusBand();
    lv_obj_t *named = lv_group_get_focused(entry.group);
    if (named != nullptr) {
        lv_obj_remove_state(named, LV_STATE_FOCUS_KEY);
    }
}

// False with no memory.
bool MakeEntry(std::unique_ptr<Screen> screen, Entry *out)
{
    if (!MakeRoot(out)) {
        return false;
    }
    out->screen = std::move(screen);
    Build(*out);
    return true;
}

// Where focus stands in a screen's walk, kept over a Rebuild: the objects are new, the order is the same.
struct Place {
    uint32_t index = 0;
    bool ringed = false;
};

Place PlaceIn(lv_group_t *group)
{
    lv_obj_t *focused = lv_group_get_focused(group);
    Place place;
    for (uint32_t i = 0; focused != nullptr && i < lv_group_get_obj_count(group); ++i) {
        if (lv_group_get_obj_by_index(group, i) == focused) {
            place = Place{i, lv_obj_has_state(focused, LV_STATE_FOCUS_KEY)};
        }
    }
    return place;
}

// A control that is no longer there, is hidden or cannot be used now leaves focus where the screen put it.
void FocusPlace(lv_group_t *group, const Place &place)
{
    lv_obj_t *obj = lv_group_get_obj_by_index(group, place.index);
    if (obj == nullptr || lv_obj_has_state(obj, LV_STATE_DISABLED) || lv_obj_is_hidden(obj)) {
        return;
    }
    lv_group_focus_obj(obj);
    lv_obj_remove_state(obj, LV_STATE_FOCUS_KEY);  // as it was, whichever input LVGL read last
    if (place.ringed) {
        Ring(obj);
    }
}

Entry &Top()
{
    return s_stack[s_depth - 1];
}

// `entry` goes on the glass: its group bound and its root loaded, before its OnEnter.
void Show(const Entry &entry)
{
    lvgl_display::SetGroup(entry.group);
    lv_screen_load(entry.root);
}

esp_err_t CheckPush(const std::unique_ptr<Screen> &screen, size_t depth_after)
{
    if (!s_ready || s_depth == 0) {
        return ESP_ERR_INVALID_STATE;
    }
    if (screen == nullptr) {
        return ESP_ERR_INVALID_ARG;
    }
    if (depth_after > kMaxDepth) {
        ESP_LOGW(kTag, "push refused: the stack is at its depth of %u", static_cast<unsigned>(kMaxDepth));
        return ESP_ERR_INVALID_STATE;
    }
    return ESP_OK;
}

}  // namespace

namespace detail {

Screen *TopScreen()
{
    return s_depth > 0 ? Top().screen.get() : nullptr;
}

}  // namespace detail

esp_err_t Init()
{
    if (s_ready) {
        return ESP_ERR_INVALID_STATE;
    }
    s_ready = true;
    lvgl_display::SetKeyReadHook(detail::KeyReadHook);      // the first press with no ring only shows it (focus.cpp)
    lvgl_display::SetTouchReadHook(detail::TouchReadHook);  // a touch drops the ring (touch.cpp)
    return ESP_OK;
}

esp_err_t SetRoot(std::unique_ptr<Screen> screen)
{
    if (!s_ready || s_depth != 0) {
        return ESP_ERR_INVALID_STATE;
    }
    if (screen == nullptr) {
        return ESP_ERR_INVALID_ARG;
    }
    Entry entry;
    if (!MakeEntry(std::move(screen), &entry)) {
        lvgl_display::SetGroup(nullptr);
        return ESP_ERR_NO_MEM;
    }
    s_stack[s_depth++] = std::move(entry);
    Show(Top());
    detail::StatusEntered(Top().band);
    Top().screen->OnEnter();
    return ESP_OK;
}

esp_err_t Push(std::unique_ptr<Screen> screen)
{
    const esp_err_t check = CheckPush(screen, s_depth + 1);
    if (check != ESP_OK) {
        return check;
    }
    detail::StatusLeaving();  // before the overlays close, so news held under one is dropped, not drawn
    DismissOverlays();
    LogHeap(s_depth + 1);
    Entry entry;
    if (!MakeEntry(std::move(screen), &entry)) {
        lvgl_display::SetGroup(Top().group);
        detail::StatusEntered(Top().band);
        return ESP_ERR_NO_MEM;
    }
    Top().screen->OnExit();
    s_stack[s_depth++] = std::move(entry);
    Show(Top());
    detail::StatusEntered(Top().band);
    Top().screen->OnEnter();
    return ESP_OK;
}

esp_err_t GoTo(std::unique_ptr<Screen> screen)
{
    if (s_depth < 2) {
        return Push(std::move(screen));
    }
    const esp_err_t check = CheckPush(screen, 2);
    if (check != ESP_OK) {
        return check;
    }
    detail::StatusLeaving();
    DismissOverlays();
    LogHeap(2);
    Entry entry;
    if (!MakeEntry(std::move(screen), &entry)) {
        lvgl_display::SetGroup(Top().group);
        detail::StatusEntered(Top().band);
        return ESP_ERR_NO_MEM;
    }
    Top().screen->OnExit();
    // Bound and loaded first, so the buttons and the glass never point into a screen being retired.
    Show(entry);
    while (s_depth > 1) {
        Retire(std::move(s_stack[--s_depth]));
    }
    s_stack[s_depth++] = std::move(entry);
    detail::StatusEntered(Top().band);
    Top().screen->OnEnter();
    return ESP_OK;
}

void Pop()
{
    if (!s_ready || s_depth < 2) {
        return;
    }
    detail::StatusLeaving();
    DismissOverlays();
    Entry top = std::move(s_stack[--s_depth]);
    top.screen->OnExit();
    Show(Top());
    detail::StatusEntered(Top().band);
    Top().screen->OnEnter();
    Retire(std::move(top));
}

void PopToRoot()
{
    if (!s_ready) {
        return;
    }
    if (s_depth < 2) {
        DismissOverlays();  // at the root there is nothing to pop, but an overlay still goes, as router.h says
        return;
    }
    detail::StatusLeaving();
    DismissOverlays();
    Top().screen->OnExit();
    Show(s_stack[0]);
    while (s_depth > 1) {
        Retire(std::move(s_stack[--s_depth]));
    }
    detail::StatusEntered(Top().band);
    Top().screen->OnEnter();
}

esp_err_t Rebuild()
{
    if (!s_ready || s_depth == 0) {
        return ESP_ERR_INVALID_STATE;
    }
    // Every root and group first, so a failure is found while the old ones still stand.
    Entry fresh[kMaxDepth];
    for (size_t i = 0; i < s_depth; ++i) {
        if (!MakeRoot(&fresh[i])) {
            while (i > 0) {
                --i;
                lv_group_delete(fresh[i].group);
                lv_obj_delete(fresh[i].root);
            }
            return ESP_ERR_NO_MEM;
        }
    }
    detail::StatusLeaving();
    DismissOverlays();
    Top().screen->OnExit();
    Place places[kMaxDepth];
    Show(fresh[s_depth - 1]);  // the buttons and the glass never point into what is deleted below; nothing draws before the end
    for (size_t i = 0; i < s_depth; ++i) {
        places[i] = PlaceIn(s_stack[i].group);
        lv_group_delete(s_stack[i].group);
        lv_obj_delete(s_stack[i].root);
        fresh[i].screen = std::move(s_stack[i].screen);
        s_stack[i] = std::move(fresh[i]);
    }
    for (size_t i = 0; i < s_depth; ++i) {
        Build(s_stack[i]);
        FocusPlace(s_stack[i].group, places[i]);
    }
    Show(Top());
    detail::StatusEntered(Top().band);
    Top().screen->OnEnter();
    FocusPlace(Top().group, places[s_depth - 1]);  // again: a screen may fill its list as it is entered
    return ESP_OK;
}

size_t Depth()
{
    return s_depth;
}

}  // namespace router
