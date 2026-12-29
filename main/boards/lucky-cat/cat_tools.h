#ifndef CAT_TOOLS_H
#define CAT_TOOLS_H

#include "cat_controller.h"
#include "cat_display.h"
#include "cat_reminders.h"

// Registers what the voice assistant may do; see part B of contracts/cat-interfaces.md. The
// arguments must live as long as the device runs.
void RegisterCatTools(CatController& cat, CatDisplay& display, CatReminders& reminders);

#endif  // CAT_TOOLS_H
