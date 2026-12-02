#include "screen_home.h"

#include "app_hooks.h"
#include "ui.h"
#include "lvgl.h"

namespace screen_home {

void Build(lv_obj_t *home, lv_group_t *, void *)
{
    ui::StyleScreen(home);  // the glass, a column, no scrolling

    // Home has no content of the shell's: every region on it — the device's status bar, the content, the footer — is a feature's, built in
    // registration order (APP_ARCHITECTURE §3). The shell requires no widget for any of them.
    app_hooks::BuildHome(home);
}

void Enter(void *)
{
    app_hooks::EnterHome();  // each feature that shows something on home refreshes it
}

}  // namespace screen_home
