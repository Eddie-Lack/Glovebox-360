/* A libFuzzer target for the practice menu's settings file (src/client/prbind.c, pr_settings_parse), as it may be on
 * disk. Every value it reads must be in range, and the settings must write and read back the same.
 *
 * Build and run: make fuzz-prsettings (clang with -fsanitize=fuzzer). */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "../../src/client/prbind.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static char text[8192];
    pr_settings s, again;
    int i, n;
    pr_settings_default(&s);
    pr_settings_parse(&s, (const char *)data, size);
    if (s.ballNormal > 1 || s.menuPauses > 1 || s.hudShadow > 1 || s.timerFrames > 1 || s.inputHistory > 1 ||
        s.menuOpacity < 1 || s.menuOpacity > PR_OPACITY_STEPS || s.menuAcross < 1 || s.menuAcross > 3 ||
        s.menuDown < 1 || s.menuDown > 3 || s.trainerHold < 1 || s.trainerHold > PR_HOLD_STEPS)
        abort();
    for (i = 0; i < PR_HUD_COUNT; i++)
        if (s.hud[i].on > 1 || s.hud[i].x > 160 || s.hud[i].y > 120)
            abort();
    for (i = 0; i < PR_ACTIONS; i++)
        if ((s.bindWhere[i] >> PR_BIND_STICK_SHIFT) > PR_STICK_RIGHT)
            abort();
    n = pr_settings_write(&s, text, sizeof text);
    if (n < 0)
        abort();
    pr_settings_default(&again);
    if (pr_settings_parse(&again, text, (size_t)n) < 0 || !pr_settings_equal(&s, &again))
        abort();
    return 0;
}
