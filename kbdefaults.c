/*++

Module Name:

    kbdefaults.c

Abstract:

    The default shortcuts for both kinds of keyboards. See kbdefaults.h.

--*/

#include "kbdefaults.h"
#include <string.h>

#define ANY RemapCfgKeyStateNoDetect
#define YES RemapCfgKeyStateEnforce
#define NOT RemapCfgKeyStateEnforceNot

#define REMAP(ctrl, alt, search, shift, code, flags, newCode, newFlags, ...) \
    { ctrl, alt, search, ANY, shift, ANY, ANY, ANY, { code, flags }, FALSE, { newCode, newFlags }, { __VA_ARGS__ } }

//Without Left Ctrl, the top row is F keys
#define F_KEY(code) \
    { NOT, ANY, ANY, ANY, ANY, ANY, ANY, ANY, { code, KEY_E0 }, TRUE, { 0, 0 }, { { 0, 0 } } }

#define NO_EXTRA    { 0, 0 }
#define WITH_WIN    { K_LWIN, KEY_E0 }
#define WITH_SHIFT  { K_LSHFT, 0 }
#define DROP_CTRL   { K_LCTRL, KEY_BREAK }
#define DROP_ALT    { K_LALT, KEY_BREAK }
#define DROP_SHIFT  { K_LSHFT, KEY_BREAK }

static const RemapCfg defaultRemaps[KB_DEFAULT_REMAPS] = {
    F_KEY(VIVALDI_BACK),
    F_KEY(VIVALDI_FWD),
    F_KEY(VIVALDI_REFRESH),
    F_KEY(VIVALDI_FULLSCREEN),
    F_KEY(VIVALDI_OVERVIEW),
    F_KEY(VIVALDI_SNAPSHOT),
    F_KEY(VIVALDI_BRIGHTNESSDN),
    F_KEY(VIVALDI_BRIGHTNESSUP),
    F_KEY(VIVALDI_PRIVACY_TOGGLE),
    F_KEY(VIVALDI_KBD_BKLIGHT_DOWN),
    F_KEY(VIVALDI_KBD_BKLIGHT_UP),
    F_KEY(VIVALDI_KBD_BKLIGHT_TOGGLE),
    F_KEY(VIVALDI_PLAYPAUSE),
    F_KEY(VIVALDI_MUTE),
    F_KEY(VIVALDI_VOLDN),
    F_KEY(VIVALDI_VOLUP),
    F_KEY(VIVALDI_NEXT_TRACK),
    F_KEY(VIVALDI_PREV_TRACK),
    F_KEY(VIVALDI_MICMUTE),

    //Ctrl + Alt + Backspace -> Ctrl + Alt + Delete
    REMAP(YES, YES, ANY, ANY, K_BACKSP, 0, K_DELETE, KEY_E0, NO_EXTRA),
    //Ctrl + Backspace -> Delete
    REMAP(YES, NOT, ANY, ANY, K_BACKSP, 0, K_DELETE, KEY_E0, DROP_CTRL),

    //Ctrl + Fullscreen -> F11
    REMAP(YES, ANY, ANY, NOT, VIVALDI_FULLSCREEN, KEY_E0, 0x57, 0, DROP_CTRL),
    //Ctrl + Shift + Fullscreen -> Windows + P
    REMAP(YES, ANY, NOT, YES, VIVALDI_FULLSCREEN, KEY_E0, 0x19, 0, DROP_CTRL, DROP_SHIFT, WITH_WIN),
    REMAP(YES, ANY, YES, YES, VIVALDI_FULLSCREEN, KEY_E0, 0x19, 0, DROP_CTRL, DROP_SHIFT),

    //Ctrl + Overview -> Windows + Tab
    REMAP(YES, ANY, NOT, NOT, VIVALDI_OVERVIEW, KEY_E0, K_TAB, 0, DROP_CTRL, WITH_WIN),
    REMAP(YES, ANY, YES, NOT, VIVALDI_OVERVIEW, KEY_E0, K_TAB, 0, DROP_CTRL),
    //Ctrl + Shift + Overview -> Windows + Shift + S
    REMAP(YES, ANY, NOT, YES, VIVALDI_OVERVIEW, KEY_E0, 0x1F, 0, DROP_CTRL, WITH_WIN),
    REMAP(YES, ANY, YES, YES, VIVALDI_OVERVIEW, KEY_E0, 0x1F, 0, DROP_CTRL),

    //Ctrl + Snapshot -> Windows + Shift + S
    REMAP(YES, ANY, NOT, NOT, VIVALDI_SNAPSHOT, KEY_E0, 0x1F, 0, DROP_CTRL, WITH_WIN, WITH_SHIFT),
    REMAP(YES, ANY, YES, NOT, VIVALDI_SNAPSHOT, KEY_E0, 0x1F, 0, DROP_CTRL, WITH_SHIFT),
    REMAP(YES, ANY, NOT, YES, VIVALDI_SNAPSHOT, KEY_E0, 0x1F, 0, DROP_CTRL, WITH_WIN),
    REMAP(YES, ANY, YES, YES, VIVALDI_SNAPSHOT, KEY_E0, 0x1F, 0, DROP_CTRL),

    //Ctrl + Alt + Brightness -> Keyboard brightness
    REMAP(YES, YES, ANY, ANY, VIVALDI_BRIGHTNESSDN, KEY_E0, VIVALDI_KBD_BKLIGHT_DOWN, KEY_E0, NO_EXTRA),
    REMAP(YES, YES, ANY, ANY, VIVALDI_BRIGHTNESSUP, KEY_E0, VIVALDI_KBD_BKLIGHT_UP, KEY_E0, NO_EXTRA),

    //Ctrl + arrows -> Home, End, Page Up, Page Down
    REMAP(YES, ANY, ANY, ANY, K_LEFT, KEY_E0, K_HOME, KEY_E0, DROP_CTRL),
    REMAP(YES, ANY, ANY, ANY, K_RIGHT, KEY_E0, K_END, KEY_E0, DROP_CTRL),
    REMAP(YES, ANY, ANY, ANY, K_UP, KEY_E0, K_PGUP, KEY_E0, DROP_CTRL),
    REMAP(YES, ANY, ANY, ANY, K_DOWN, KEY_E0, K_PGDN, KEY_E0, DROP_CTRL),

    //Lock -> Windows + L
    REMAP(ANY, ANY, NOT, ANY, K_LOCK, 0, 0x26, 0, WITH_WIN),
    REMAP(ANY, ANY, YES, ANY, K_LOCK, 0, 0x26, 0, NO_EXTRA),

    //Alt + Delete -> Num Lock
    REMAP(ANY, YES, ANY, ANY, K_DELETE, KEY_E0, K_NUMLCK, 0, DROP_ALT),
};

void KbFillDefaultSettings(PRemapCfgs settings) {
    memset(settings, 0, FIELD_OFFSET(RemapCfgs, cfg));
    settings->magic = REMAP_CFG_MAGIC;
    settings->remappings = KB_DEFAULT_REMAPS;
    settings->FlipSearchAndAssistantOnPixelbook = TRUE;
    settings->HasAssistantKey = RemapCfgOverrideAutoDetect;
    settings->IsNonChromeEC = RemapCfgOverrideAutoDetect;
    memcpy(settings->cfg, defaultRemaps, sizeof(defaultRemaps));
}

size_t KbDefaultFnSettingsSize(void) {
    const RemapCfg* shortcuts;
    return FIELD_OFFSET(RemapCfgs, cfg) + sizeof(RemapCfg) * KbEngineGetFnShortcuts(&shortcuts);
}

void KbFillDefaultFnSettings(PRemapCfgs settings) {
    const RemapCfg* shortcuts;
    UINT32 count = KbEngineGetFnShortcuts(&shortcuts);

    memset(settings, 0, FIELD_OFFSET(RemapCfgs, cfg));
    settings->magic = REMAP_CFG_MAGIC;
    settings->remappings = count;
    memcpy(settings->cfg, shortcuts, sizeof(RemapCfg) * count);
}
