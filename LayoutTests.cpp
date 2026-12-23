// Checks what each keyboard layout sends to Windows, using the same engine as croskeyboard4.
//
// Results are written as the keys in the order Windows gets them: + is a press, - is a release,
// e0: is an extended key and hid:xx is a CROSKBHID_* report.

#include <cstdio>
#include <string>
#include <vector>
#include "kbmatrix.h"
#include "kbhid.h"
#include "LayoutTests.h"

static int checks = 0;
static int failures = 0;

static void Check(const char* board, const char* what, const std::string& actual, const std::string& expected) {
    checks++;
    if (actual != expected) {
        failures++;
        printf("FAILED %s: %s\n    expected \"%s\"\n    got      \"%s\"\n", board, what, expected.c_str(), actual.c_str());
    }
}

struct Key {
    USHORT code;
    USHORT flags;
};

static Key E0(USHORT code) { return { code, KEY_E0 }; }
static Key Plain(USHORT code) { return { code, 0 }; }

static const Key CTRL = Plain(K_LCTRL), ALT = Plain(K_LALT), SHIFT = Plain(K_LSHFT), SEARCH = E0(K_LWIN), FN = Plain(K_FN);
static const Key BACKSPACE = Plain(K_BACKSP), LETTER_A = Plain(0x1E);

static const char* const F[] = { "3b", "3c", "3d", "3e", "3f", "40", "41", "42", "43", "44", "57", "58", "64", "65", "66" };

static void Append(std::string& text, const KEYBOARD_INPUT_DATA* keys, int count) {
    for (int i = 0; i < count; i++) {
        char buf[32];
        snprintf(buf, sizeof(buf), "%s%c%s%02x", text.empty() ? "" : " ", (keys[i].Flags & KEY_BREAK) ? '-' : '+',
            (keys[i].Flags & KEY_E0) ? "e0:" : "", keys[i].MakeCode);
        text += buf;
    }
}

static std::string Process(KB_ENGINE& engine, KEYBOARD_INPUT_DATA* input, ULONG count) {
    KB_OUTPUT output;
    std::string text;

    for (ULONG i = 0; i < count; i++) {
        KbEngineProcess(&engine, &input[i], &output);
        if (output.hidKeys) {
            char buf[16];
            snprintf(buf, sizeof(buf), "%shid:%02x", text.empty() ? "" : " ", output.hidKeys);
            text += buf;
        }
        Append(text, output.before, output.beforeCount);
        Append(text, output.report, output.reportCount);
        Append(text, output.after, output.afterCount);
    }
    return text;
}

class Board {
public:
    KB_ENGINE engine;
    const char* name;

    Board(const char* name, KB_LAYOUT layout, PRemapCfgs settings, std::vector<UINT8> row = {}) : name(name) {
        KbEngineInit(&engine);
        engine.layout = layout;
        engine.remapCfgs = settings;

        KeySetting keys[KB_MAX_TOP_ROW] = {};
        for (size_t i = 0; i < row.size(); i++) {
            keys[i].MakeCode = row[i];
            keys[i].Flags = KEY_E0;
        }
        KbEngineSetFunctionRow(&engine, keys, (UINT32)row.size());
    }

    std::string Send(Key key, bool release) {
        KEYBOARD_INPUT_DATA data = {};
        data.MakeCode = key.code;
        data.Flags = key.flags | (release ? KEY_BREAK : 0);
        return Process(engine, &data, 1);
    }
    std::string Down(Key key) { return Send(key, false); }
    std::string Up(Key key) { return Send(key, true); }

    //Presses and releases key while holding others
    std::string Tap(std::vector<Key> held, Key key) {
        for (Key k : held) {
            Down(k);
        }
        std::string text = Down(key);
        text += " | " + Up(key);
        for (size_t i = held.size(); i > 0; i--) {
            Up(held[i - 1]);
        }
        CheckIdle();
        return text;
    }

    void Expect(const char* what, std::vector<Key> held, Key key, const std::string& expected) {
        Check(name, what, Tap(held, key), expected);
    }

    //Nothing may stay pressed once everything is released
    void CheckIdle() {
        bool idle = engine.lastKeyPressed.MakeCode == 0 && !engine.FnPressed && !engine.LeftCtrlPressed &&
            !engine.LeftAltPressed && !engine.LeftShiftPressed && !engine.SearchPressed;
        for (int i = 0; i < MAX_CURRENT_KEYS; i++) {
            idle = idle && engine.remappedKeys[i].origKey.MakeCode == 0 && engine.layoutKeys[i].origKey.MakeCode == 0 &&
                (engine.currentKeys[i].MakeCode == 0 || (engine.currentKeys[i].InternalFlags & INTFLAG_REMOVED));
        }
        Check(name, "all keys released", idle ? "idle" : "stuck", "idle");
    }
};

static std::string PressRelease(const std::string& key) {
    return "+" + key + " | -" + key;
}

static std::string Hex(USHORT code) {
    char buf[8];
    snprintf(buf, sizeof(buf), "%02x", code);
    return buf;
}

static const char* const CTRL_BACKSPACE = "-1d +e0:53 +1d | -e0:53";
static const char* const WIN_TAB = "+e0:5b +0f -e0:5b | -0f";
static const char* const SNIP = "+e0:5b +2a +1f -e0:5b -2a | -1f";

//Old settings: the top row is F keys, Left Ctrl + top row is the action
static void TestClassicTopRow(Board& board, const std::vector<Key>& sent) {
    for (size_t i = 0; i < sent.size(); i++) {
        board.Expect("top row key is an F key", {}, sent[i], PressRelease(F[i]));
    }
}

static void TestPeppy(PRemapCfgs settings) {
    Board board("Peppy", KbLayoutLegacy, settings);
    std::vector<Key> row;
    for (USHORT code = 0x3B; code <= 0x44; code++) {
        row.push_back(Plain(code));
    }
    TestClassicTopRow(board, row);
    board.Expect("Ctrl + Back", { CTRL }, row[0], PressRelease("e0:6a"));
    board.Expect("Ctrl + Fullscreen", { CTRL }, row[3], "-1d +57 +1d | -57");
    board.Expect("Ctrl + Brightness Up", { CTRL }, row[6], "hid:01 | ");
    board.Expect("Ctrl + Volume Up", { CTRL }, row[9], PressRelease("e0:30"));
    board.Expect("Ctrl + Backspace", { CTRL }, BACKSPACE, CTRL_BACKSPACE);
    board.Expect("Search", {}, SEARCH, PressRelease("e0:5b"));
}

static void TestBanshee(PRemapCfgs settings) {
    std::vector<UINT8> codes = { VIVALDI_BACK, VIVALDI_FWD, VIVALDI_REFRESH, VIVALDI_FULLSCREEN, VIVALDI_OVERVIEW, VIVALDI_SNAPSHOT,
        VIVALDI_BRIGHTNESSDN, VIVALDI_BRIGHTNESSUP, VIVALDI_PLAYPAUSE, VIVALDI_MUTE, VIVALDI_VOLDN, VIVALDI_VOLUP };
    Board board("Banshee", KbLayoutVivaldi, settings, codes);
    TestClassicTopRow(board, std::vector<Key>{ E0(0x6A), E0(0x69), E0(0x67), E0(0x11), E0(0x12), E0(0x13), E0(0x14), E0(0x15), E0(0x1A), E0(0x20), E0(0x2E), E0(0x30) });
    board.Expect("Ctrl + Play/Pause", { CTRL }, E0(VIVALDI_PLAYPAUSE), PressRelease("e0:22"));
    board.Expect("Ctrl + Overview", { CTRL }, E0(VIVALDI_OVERVIEW), "-1d +e0:5b +0f +1d -e0:5b | -0f");
    board.Expect("Ctrl + Left", { CTRL }, E0(K_LEFT), "-1d +e0:47 +1d | -e0:47");
    board.Expect("Lock", {}, Plain(K_LOCK), "+e0:5b +26 -e0:5b | -26");

    //Held keys keep repeating
    board.Down(CTRL);
    Check(board.name, "Ctrl + Backspace", board.Down(BACKSPACE), "-1d +e0:53 +1d");
    Check(board.name, "Ctrl + Backspace repeat", board.Down(BACKSPACE), "+e0:53");
    Check(board.name, "Ctrl + Backspace release", board.Up(BACKSPACE), "-e0:53");
    board.Up(CTRL);
}

static void TestScreebo(PRemapCfgs settings) {
    Board board("Screebo", KbLayoutVivaldi, settings, { VIVALDI_BACK, VIVALDI_REFRESH, VIVALDI_FULLSCREEN, VIVALDI_OVERVIEW, VIVALDI_SNAPSHOT,
        VIVALDI_BRIGHTNESSDN, VIVALDI_BRIGHTNESSUP, VIVALDI_MUTE, VIVALDI_VOLDN, VIVALDI_VOLUP });
    TestClassicTopRow(board, { E0(0x6A), E0(0x67), E0(0x11), E0(0x12), E0(0x13), E0(0x14), E0(0x15), E0(0x20), E0(0x2E), E0(0x30) });
    board.Expect("Ctrl + Snapshot", { CTRL }, E0(VIVALDI_SNAPSHOT), "-1d +e0:5b +2a +1f +1d -e0:5b -2a | -1f");
}

static void TestJinlon(PRemapCfgs settings) {
    std::vector<UINT8> row = { VIVALDI_BACK, VIVALDI_REFRESH, VIVALDI_FULLSCREEN, VIVALDI_OVERVIEW, VIVALDI_SNAPSHOT,
        VIVALDI_BRIGHTNESSDN, VIVALDI_BRIGHTNESSUP, VIVALDI_KBD_BKLIGHT_DOWN, VIVALDI_KBD_BKLIGHT_UP, VIVALDI_PLAYPAUSE,
        VIVALDI_MUTE, VIVALDI_VOLDN, VIVALDI_VOLUP };
    const Key volumeUp = E0(VIVALDI_VOLUP);

    //The side buttons send the same codes as the top row unless the EC reports them separately
    Board board("Jinlon", KbLayoutVivaldi, settings, row);
    board.Expect("Volume Up", {}, volumeUp, PressRelease("64"));
    board.Expect("Ctrl + Volume Up", { CTRL }, volumeUp, PressRelease("e0:30"));

    board.engine.tabletMode = TRUE;
    board.Expect("Volume Up in tablet mode", {}, volumeUp, PressRelease("e0:30"));
    Check(board.name, "other keys in tablet mode", board.Down(LETTER_A), "");
    board.Up(LETTER_A);

    //Folding the lid while a key is held must not get it stuck
    board.engine.tabletMode = FALSE;
    Check(board.name, "Volume Up", board.Down(volumeUp), "+64");
    board.engine.tabletMode = TRUE;
    Check(board.name, "Volume Up released in tablet mode", board.Up(volumeUp), "-64");
    board.CheckIdle();

    Board always("Jinlon, VolumeKeysAlwaysVolume", KbLayoutVivaldi, settings, row);
    always.engine.volumeKeysAlwaysVolume = TRUE;
    always.Expect("Volume Up", {}, volumeUp, PressRelease("e0:30"));
    always.Expect("Mute", {}, E0(VIVALDI_MUTE), PressRelease("57"));

    //Side buttons on a keyboard without volume keys used to be dropped
    Board noVolume("No volume keys on the top row", KbLayoutVivaldi, settings, { VIVALDI_BACK, VIVALDI_REFRESH });
    noVolume.Expect("Volume Up", {}, volumeUp, PressRelease("e0:30"));
}

static void TestFnCommon(Board& board) {
    board.Expect("Caps Lock position", {}, Plain(K_CAPSPOS), PressRelease("3a"));
    board.Expect("Caps Lock position, newer EC", {}, E0(K_CAPSPOS_E0), PressRelease("3a"));
    board.Expect("Real Caps Lock", {}, Plain(K_CAPSLOCK), PressRelease("3a"));
    board.Expect("G key", {}, SEARCH, PressRelease("e0:5b"));
    board.Expect("Lock", {}, Plain(K_LOCK), "+e0:5b +26 -e0:5b | -26");
    board.Expect("Screen lock", {}, E0(K_SCREENLOCK_E0), "+e0:5b +26 -e0:5b | -26");
    board.Expect("Ctrl + Backspace is not a shortcut", { CTRL }, BACKSPACE, PressRelease("0e"));
    board.Expect("Ctrl + Left is not a shortcut", { CTRL }, E0(K_LEFT), PressRelease("e0:4b"));
    board.Expect("Fn alone", {}, FN, " | ");
}

//Most ECs send Fn as a key and leave the rest to us
static void TestRull(PRemapCfgs settings) {
    std::vector<UINT8> row = { VIVALDI_BACK, VIVALDI_REFRESH, VIVALDI_FULLSCREEN, VIVALDI_OVERVIEW, VIVALDI_SNAPSHOT, VIVALDI_BRIGHTNESSDN,
        VIVALDI_BRIGHTNESSUP, VIVALDI_DICTATE, VIVALDI_ACCESSIBILITY, VIVALDI_PLAYPAUSE, VIVALDI_MICMUTE, VIVALDI_MUTE, VIVALDI_VOLDN, VIVALDI_VOLUP };
    const char* const actions[] = { "+e0:6a | -e0:6a", "+e0:67 | -e0:67", "+57 | -57", WIN_TAB, SNIP, "hid:02 | ", "hid:01 | ",
        "+e0:5b +23 -e0:5b | -23", "+e0:5b +16 -e0:5b | -16", "+e0:22 | -e0:22", "+e0:1b | -e0:1b", "+e0:20 | -e0:20", "+e0:2e | -e0:2e", "+e0:30 | -e0:30" };

    Board board("Rull", KbLayoutFn, settings, row);
    for (size_t i = 0; i < row.size(); i++) {
        board.Expect("top row key is an F key", {}, E0(row[i]), PressRelease(F[i]));
        board.Expect("Ctrl + top row key is Ctrl + F key", { CTRL }, E0(row[i]), PressRelease(F[i]));
        board.Expect("Fn + top row key is the action", { FN }, E0(row[i]), actions[i]);
    }
    TestFnCommon(board);

    board.Expect("Fn + Up", { FN }, E0(K_UP), PressRelease("e0:49"));
    board.Expect("Fn + Down", { FN }, E0(K_DOWN), PressRelease("e0:51"));
    board.Expect("Fn + Left", { FN }, E0(K_LEFT), PressRelease("e0:47"));
    board.Expect("Fn + Right", { FN }, E0(K_RIGHT), PressRelease("e0:4f"));
    board.Expect("Fn + Backspace", { FN }, BACKSPACE, PressRelease("e0:53"));
    board.Expect("Fn + letter", { FN }, LETTER_A, PressRelease("1e"));
    board.Expect("Fn + Alt + Brightness Up", { FN, ALT }, E0(VIVALDI_BRIGHTNESSUP), "hid:04 | ");
    board.Expect("Fn + Shift + Overview", { FN, SHIFT }, E0(VIVALDI_OVERVIEW), "+e0:5b +1f -e0:5b | -1f");
    board.Expect("Fn + Shift + Fullscreen", { FN, SHIFT }, E0(VIVALDI_FULLSCREEN), "-2a +e0:5b +19 +2a -e0:5b | -19");
    board.Expect("Fn + G + Overview", { FN, SEARCH }, E0(VIVALDI_OVERVIEW), PressRelease("0f"));

    //A key keeps its meaning until it's released
    board.Down(FN);
    Check(board.name, "Fn + Back", board.Down(E0(VIVALDI_BACK)), "+e0:6a");
    Check(board.name, "release Fn first", board.Up(FN), "");
    Check(board.name, "Back repeats", board.Down(E0(VIVALDI_BACK)), "+e0:6a");
    Check(board.name, "Back released", board.Up(E0(VIVALDI_BACK)), "-e0:6a");
    Check(board.name, "F1", board.Down(E0(VIVALDI_BACK)), "+3b");
    Check(board.name, "press Fn while holding F1", board.Down(FN), "");
    Check(board.name, "F1 released", board.Up(E0(VIVALDI_BACK)), "-3b");
    Check(board.name, "Fn released", board.Up(FN), "");
    board.CheckIdle();

    //Fn itself must not repeat another key
    Check(board.name, "A", board.Down(LETTER_A), "+1e");
    Check(board.name, "Fn while holding A", board.Down(FN), "");
    Check(board.name, "Fn repeat while holding A", board.Down(FN), "");
    board.Up(FN);
    Check(board.name, "A released", board.Up(LETTER_A), "-1e");

    //Only the L of Windows + L would repeat, on the lock screen
    board.Down(Plain(K_LOCK));
    Check(board.name, "Lock doesn't repeat", board.Down(Plain(K_LOCK)), "");
    board.Up(Plain(K_LOCK));

    board.engine.tabletMode = TRUE;
    board.Expect("Volume Up in tablet mode", {}, E0(VIVALDI_VOLUP), PressRelease("e0:30"));
}

//Some ECs handle Fn themselves: Fn + top row arrives as F1 - F15
static void TestRuby(PRemapCfgs settings) {
    std::vector<UINT8> row = { VIVALDI_BACK, VIVALDI_HOME, VIVALDI_OVERVIEW, VIVALDI_FULLSCREEN, VIVALDI_SNAPSHOT, VIVALDI_BRIGHTNESSDN, VIVALDI_BRIGHTNESSUP,
        VIVALDI_KBD_BKLIGHT_TOGGLE, VIVALDI_MICMUTE, VIVALDI_MUTE, VIVALDI_VOLDN, VIVALDI_VOLUP, VIVALDI_ACCESSIBILITY, VIVALDI_DICTATE };
    const char* const actions[] = { "+e0:6a | -e0:6a", "+e0:32 | -e0:32", WIN_TAB, "+57 | -57", SNIP, "hid:02 | ", "hid:01 | ", "hid:10 | ",
        "+e0:1b | -e0:1b", "+e0:20 | -e0:20", "+e0:2e | -e0:2e", "+e0:30 | -e0:30", "+e0:5b +16 -e0:5b | -16", "+e0:5b +23 -e0:5b | -23" };
    const USHORT fCodes[] = { 0x3B, 0x3C, 0x3D, 0x3E, 0x3F, 0x40, 0x41, 0x42, 0x43, 0x44, 0x57, 0x58, 0x59, 0x5A, 0x5B };

    Board board("Ruby", KbLayoutFn, settings, row);
    for (size_t i = 0; i < row.size(); i++) {
        board.Expect("top row key is an F key", {}, E0(row[i]), PressRelease(F[i]));
        board.Expect("Fn + top row key is the action", {}, Plain(fCodes[i]), actions[i]);
    }
    board.Expect("F15 without a top row key", {}, Plain(0x5B), PressRelease("66"));
    TestFnCommon(board);
}

static UINT32 MatrixKey(UINT32 row, UINT32 col, UINT32 code) {
    return (row << 24) | (col << 16) | code;
}

struct Cell {
    UINT32 row;
    UINT32 col;
};

class ArmBoard {
public:
    KB_ENGINE engine;
    KB_MATRIX matrix;
    UINT8 snapshot[KB_MATRIX_COLS] = {};
    const char* name;

    ArmBoard(const char* name, PRemapCfgs settings, std::vector<UINT32> keymap, std::vector<Cell> physmap, KB_LAYOUT layout) : name(name) {
        std::vector<UINT32> positions;
        for (Cell c : physmap) {
            positions.push_back(MatrixKey(c.row, c.col, 0));
        }
        for (UINT32 code : { MatrixKey(4, 1, 30), MatrixKey(2, 0, 29), MatrixKey(3, 0, 125), MatrixKey(3, 9, 142) }) {
            keymap.push_back(code);
        }

        KbEngineInit(&engine);
        engine.remapCfgs = settings;
        BOOLEAN loaded = KbMatrixLoadKeymap(&matrix, &engine, keymap.data(), (UINT32)keymap.size(), positions.data(), (UINT32)positions.size());
        Check(name, "keymap loads", loaded ? "yes" : "no", "yes");
        Check(name, "layout", std::to_string(engine.layout), std::to_string(layout));
    }

    std::string Update() {
        std::string text;
        KEYBOARD_INPUT_DATA events[4]; //Small, to test splitting
        ULONG count;
        while ((count = KbMatrixUpdate(&matrix, snapshot, KB_MATRIX_COLS, events, ARRAYSIZE(events))) > 0) {
            std::string part = Process(engine, events, count);
            text += (text.empty() || part.empty() ? "" : " ") + part;
        }
        return text;
    }
    std::string Down(Cell c) { snapshot[c.col] |= 1 << c.row; return Update(); }
    std::string Up(Cell c) { snapshot[c.col] &= ~(1 << c.row); return Update(); }

    void Expect(const char* what, std::vector<Cell> held, Cell key, const std::string& expected) {
        for (Cell c : held) {
            Down(c);
        }
        std::string text = Down(key);
        text += " | " + Up(key);
        for (Cell c : held) {
            Up(c);
        }
        Check(name, what, text, expected);
    }
};

static const Cell ARM_CTRL = { 2, 0 }, ARM_A = { 4, 1 }, ARM_FN = { 0, 16 }, ARM_CAPS = { 6, 15 };
static const std::vector<Cell> ARM_ROW = { {0,2}, {3,2}, {2,2}, {1,2}, {3,4}, {2,4}, {1,4}, {2,9}, {1,9}, {0,4} };
static const std::vector<Cell> ARM_ROW_V30 = { {0,2}, {3,2}, {2,2}, {1,2}, {4,4}, {2,4}, {1,4}, {2,11}, {1,9}, {0,4}, {0,1}, {1,5}, {3,5}, {0,11}, {0,12} };
static const UINT32 F_KEYCODES[] = { 59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 87, 88, 183, 184, 185 };

static void AddRow(std::vector<UINT32>& keymap, const std::vector<Cell>& cells, const UINT32* codes, size_t count) {
    for (size_t i = 0; i < count; i++) {
        keymap.push_back(MatrixKey(cells[i].row, cells[i].col, codes[i]));
    }
}

static void TestArm(PRemapCfgs settings, PRemapCfgs fnSettings) {
    { //F1 - F10 only
        std::vector<UINT32> keymap;
        AddRow(keymap, ARM_ROW, F_KEYCODES, 10);
        ArmBoard board("Kappa", settings, keymap, {}, KbLayoutLegacy);
        for (size_t i = 0; i < 10; i++) {
            board.Expect("top row key is an F key", {}, ARM_ROW[i], PressRelease(F[i]));
        }
        board.Expect("Ctrl + Volume Up", { ARM_CTRL }, ARM_ROW[9], PressRelease("e0:30"));
    }
    { //Actions only
        const UINT32 actions[] = { 158, 159, 173, 372, 120, 224, 225, 113, 114, 115 };
        std::vector<UINT32> keymap;
        AddRow(keymap, ARM_ROW, actions, 10);
        keymap.push_back(MatrixKey(0, 1, 125)); //Search is listed twice
        ArmBoard board("Hayato", settings, keymap, ARM_ROW, KbLayoutVivaldi);
        for (size_t i = 0; i < 10; i++) {
            board.Expect("top row key is an F key", {}, ARM_ROW[i], PressRelease(F[i]));
        }
        board.Expect("Ctrl + Back", { ARM_CTRL }, ARM_ROW[0], PressRelease("e0:6a"));
        board.Expect("Ctrl + Brightness Up", { ARM_CTRL }, ARM_ROW[6], "hid:01 | ");
        Check(board.name, "Search", board.Down({ 3, 0 }), "+e0:5b");
        Check(board.name, "other Search position", board.Down({ 0, 1 }), "");
        Check(board.name, "release Search", board.Up({ 3, 0 }), "");
        Check(board.name, "release other Search position", board.Up({ 0, 1 }), "-e0:5b");
    }

    //KEY_BACK, REFRESH, ZOOM, SCALE, SYSRQ, BRIGHTNESSDOWN/UP, KBDILLUMTOGGLE, MICMUTE, MUTE, VOLUMEDOWN/UP, ACCESSIBILITY, DICTATE
    const UINT32 v30Actions[] = { 158, 173, 372, 120, 99, 224, 225, 228, 248, 113, 114, 115, 590, 586 };
    std::vector<UINT32> fnKeys = { MatrixKey(0, 16, 464), MatrixKey(6, 15, 583) };

    { //F keys only, as Navi's ACPI is today
        std::vector<UINT32> keymap = fnKeys;
        AddRow(keymap, ARM_ROW_V30, F_KEYCODES, 15);
        ArmBoard board("Navi", fnSettings, keymap, ARM_ROW_V30, KbLayoutFn);
        for (size_t i = 0; i < 15; i++) {
            board.Expect("top row key is an F key", {}, ARM_ROW_V30[i], PressRelease(F[i]));
            board.Expect("Fn + top row key without a known action", { ARM_FN }, ARM_ROW_V30[i], PressRelease(F[i]));
        }
        board.Expect("Caps Lock position", {}, ARM_CAPS, PressRelease("3a"));
        board.Expect("Lock", {}, { 3, 9 }, "+e0:5b +26 -e0:5b | -26");
    }
    { //F key first, then the action
        std::vector<UINT32> keymap = fnKeys;
        AddRow(keymap, ARM_ROW_V30, F_KEYCODES, 15);
        AddRow(keymap, ARM_ROW_V30, v30Actions, 14);
        ArmBoard board("F keys and actions", fnSettings, keymap, ARM_ROW_V30, KbLayoutFn);
        for (size_t i = 0; i < 15; i++) {
            board.Expect("top row key is an F key", {}, ARM_ROW_V30[i], PressRelease(F[i]));
        }
        board.Expect("Fn + Back", { ARM_FN }, ARM_ROW_V30[0], PressRelease("e0:6a"));
        board.Expect("Fn + Snapshot", { ARM_FN }, ARM_ROW_V30[4], SNIP);
        board.Expect("Fn + Volume Up", { ARM_FN }, ARM_ROW_V30[11], PressRelease("e0:30"));
        board.Expect("Fn + F15 without an action", { ARM_FN }, ARM_ROW_V30[14], PressRelease("66"));

        //Pressed in the same snapshot: Fn has to count first
        board.snapshot[16] |= 1;
        board.snapshot[2] |= 1;
        Check(board.name, "Fn and Back at once", board.Update(), "+e0:6a");
        board.snapshot[16] = 0;
        Check(board.name, "release Fn first", board.Update(), "");
        board.snapshot[2] = 0;
        Check(board.name, "release Back", board.Update(), "-e0:6a");
    }
    {
        KB_ENGINE engine;
        KB_MATRIX matrix;
        UINT32 outside = MatrixKey(0, KB_MATRIX_COLS, 30);
        KbEngineInit(&engine);
        Check("Bad keymap", "outside of the matrix", KbMatrixLoadKeymap(&matrix, &engine, &outside, 1, NULL, 0) ? "loads" : "fails", "fails");
        Check("Bad keymap", "empty", KbMatrixLoadKeymap(&matrix, &engine, &outside, 0, NULL, 0) ? "loads" : "fails", "fails");
    }
}

//ARM boards are HID devices. Reports are written as [modifiers keys] and {consumer keys}
class HidBoard : public ArmBoard {
public:
    KB_HID hid;
    KB_OUTPUT output;
    std::string text;

    HidBoard(const char* name, PRemapCfgs settings, std::vector<UINT32> keymap, std::vector<Cell> physmap, KB_LAYOUT layout)
        : ArmBoard(name, settings, keymap, physmap, layout) {
        KbHidInit(&hid, Receive, this);
    }

    static void Receive(void* context, const KB_HID_REPORT* report) {
        std::string& text = ((HidBoard*)context)->text;
        char buf[16];
        text += text.empty() ? "" : " ";
        if (report->isConsumer) {
            text += "{";
            //Usages in the order of croskeyboard3-arm's report descriptor
            const UINT16 usages[16] = { 0x6F, 0x70, 0x79, 0x7A, 0xEC, 0xB5, 0xB6, 0, 0x224, 0x225, 0x227, 0x223, 0xE2, 0xE9, 0xEA, 0xCD };
            for (int i = 0; i < 16; i++) {
                if (report->consumerKeys & (1 << i)) {
                    snprintf(buf, sizeof(buf), "%s%x", text.back() == '{' ? "" : " ", usages[i]);
                    text += buf;
                }
            }
            text += "}";
            return;
        }
        snprintf(buf, sizeof(buf), "[%02x", report->modifiers);
        text += buf;
        for (UINT8 key : report->keys) {
            if (key) {
                snprintf(buf, sizeof(buf), " %02x", key);
                text += buf;
            }
        }
        text += "]";
    }

    std::string Snapshot() {
        KEYBOARD_INPUT_DATA events[4];
        ULONG count;
        text = "";
        while ((count = KbMatrixUpdate(&matrix, snapshot, KB_MATRIX_COLS, events, ARRAYSIZE(events))) > 0) {
            for (ULONG i = 0; i < count; i++) {
                KbHidProcess(&hid, &engine, &events[i], &output);
            }
        }
        return text;
    }
    std::string Press(Cell c) { snapshot[c.col] |= 1 << c.row; return Snapshot(); }
    std::string Release(Cell c) { snapshot[c.col] &= ~(1 << c.row); return Snapshot(); }

    bool Idle() {
        bool idle = hid.modifiers == 0 && hid.hidKeys == 0 && hid.restoreCount == 0 && hid.keys[0] == 0 &&
            hid.lastKeyboard.modifiers == 0 && hid.lastKeyboard.keys[0] == 0;
        return idle && hid.lastConsumer.consumerKeys == 0;
    }

    void ExpectReports(const char* what, std::vector<Cell> held, Cell key, const std::string& expected) {
        for (Cell c : held) {
            Press(c);
        }
        std::string result = Press(key);
        result += " | " + Release(key);
        for (Cell c : held) {
            Release(c);
        }
        Check(name, what, result, expected);
        Check(name, "nothing left pressed", Idle() ? "idle" : "stuck", "idle");
    }
};

//With reload, croskbreload adds and removes the settings while keys are held
static void TestHidRandom(HidBoard& board, const std::vector<Cell>& cells, PRemapCfgs reload = NULL) {
    unsigned seed = 7;
    int stuck = 0, wrongModifiers = 0;
    const Cell shift = { 7, 7 };

    for (int round = 0; round < 3000; round++) {
        for (int step = 0; step < 40; step++) {
            //Several keys can change in one snapshot
            do {
                seed = seed * 1103515245 + 12345;
                Cell c = cells[((seed >> 16) & 0x7FFF) % cells.size()];
                board.snapshot[c.col] ^= 1 << c.row;
            } while ((seed >> 28) == 0);
            if (reload && ((seed >> 20) & 7) == 0) {
                board.engine.remapCfgs = board.engine.remapCfgs ? NULL : reload;
            }
            board.Snapshot();

            //Unless a shortcut released it, Shift has to match the key
            bool shiftHeld = (board.snapshot[shift.col] >> shift.row) & 1;
            if (board.hid.restoreCount == 0 && ((board.hid.modifiers & 2) != 0) != shiftHeld) {
                wrongModifiers++;
            }
        }
        memset(board.snapshot, 0, sizeof(board.snapshot));
        board.Snapshot();
        stuck += board.Idle() ? 0 : 1;
    }
    Check(board.name, "random typing with stuck keys", std::to_string(stuck), "0");
    Check(board.name, "random typing with wrong Shift", std::to_string(wrongModifiers), "0");
}

static void TestHid(PRemapCfgs settings) {
    const Cell ARM_ALT = { 6, 10 };
    const Cell up = { 1, 7 }, left = { 2, 7 }, backspace = { 6, 7 }, shift = { 7, 7 }, search = { 3, 0 }, lock = { 3, 9 };
    const std::vector<UINT32> common = { MatrixKey(1, 7, 103), MatrixKey(2, 7, 105), MatrixKey(6, 7, 14), MatrixKey(7, 7, 42) };
    const char* const usageF[] = { "3a", "3b", "3c", "3d", "3e", "3f", "40", "41", "42", "43", "44", "45", "68", "69", "6a" };

    {
        const UINT32 actions[] = { 158, 159, 173, 372, 120, 224, 225, 113, 114, 115 };
        std::vector<UINT32> keymap = common;
        AddRow(keymap, ARM_ROW, actions, 10);
        HidBoard board("Hayato HID", settings, keymap, ARM_ROW, KbLayoutVivaldi);

        for (size_t i = 0; i < 10; i++) {
            board.ExpectReports("top row key is an F key", {}, ARM_ROW[i], std::string("[00 ") + usageF[i] + "] | [00]");
        }
        board.ExpectReports("letter", {}, ARM_A, "[00 04] | [00]");
        board.ExpectReports("Search", {}, search, "[08] | [00]");
        board.ExpectReports("Ctrl + Back", { ARM_CTRL }, ARM_ROW[0], "{224} | {}");
        board.ExpectReports("Ctrl + Refresh", { ARM_CTRL }, ARM_ROW[2], "{227} | {}");
        board.ExpectReports("Ctrl + Fullscreen", { ARM_CTRL }, ARM_ROW[3], "[00] [00 44] | [00] [01]");
        board.ExpectReports("Ctrl + Overview is tapped", { ARM_CTRL }, ARM_ROW[4], "[08] [08 2b] [08] [01] | ");
        board.ExpectReports("Ctrl + Brightness Down", { ARM_CTRL }, ARM_ROW[5], "{70} | {}");
        board.ExpectReports("Ctrl + Brightness Up", { ARM_CTRL }, ARM_ROW[6], "{6f} | {}");
        board.ExpectReports("Ctrl + Mute", { ARM_CTRL }, ARM_ROW[7], "{e2} | {}");
        board.ExpectReports("Ctrl + Volume Down", { ARM_CTRL }, ARM_ROW[8], "{ea} | {}");
        board.ExpectReports("Ctrl + Volume Up", { ARM_CTRL }, ARM_ROW[9], "{e9} | {}");
        board.ExpectReports("Lock is tapped", {}, lock, "[08] [08 0f] [08] [00] | ");

        //Ctrl stays released while Windows repeats Delete
        board.ExpectReports("Ctrl + Backspace", { ARM_CTRL }, backspace, "[00] [00 4c] | [00] [01]");
        board.Press(ARM_CTRL);
        board.Press(backspace);
        Check(board.name, "release Ctrl before Backspace", board.Release(ARM_CTRL), "");
        Check(board.name, "then Backspace", board.Release(backspace), "[00]");
        board.Press(ARM_CTRL);
        board.Press(left);
        Check(board.name, "Ctrl + A while Ctrl + Left is held", board.Press(ARM_A), "[01 4a] [01 4a 04]");
        board.Release(left);
        board.Release(ARM_A);
        Check(board.name, "Ctrl is still pressed", board.Release(ARM_CTRL), "[00]");

        //More than 6 keys
        std::string last;
        for (size_t i = 0; i < 7; i++) {
            last = board.Press(ARM_ROW[i]);
        }
        Check(board.name, "7 keys", last, "[00 01 01 01 01 01 01]");
        Check(board.name, "back to 6 keys", board.Release(ARM_ROW[0]), "[00 3b 3c 3d 3e 3f 40]");
        memset(board.snapshot, 0, sizeof(board.snapshot));
        board.Snapshot();

        board.text = "";
        KbHidResend(&board.hid);
        Check(board.name, "resend after sleep", board.text, "[00] {}");

        std::vector<Cell> cells = ARM_ROW;
        cells.insert(cells.end(), { ARM_CTRL, ARM_A, up, left, backspace, shift, search, lock });
        TestHidRandom(board, cells);
        TestHidRandom(board, cells, settings);
    }
}

//settings is croskbsettings-fn.bin, or NULL for the built-in shortcuts
static void TestFnHid(PRemapCfgs settings) {
    const Cell ARM_ALT = { 6, 10 };
    const Cell up = { 1, 7 }, left = { 2, 7 }, backspace = { 6, 7 }, shift = { 7, 7 }, search = { 3, 0 }, lock = { 3, 9 };
    const std::vector<UINT32> common = { MatrixKey(1, 7, 103), MatrixKey(2, 7, 105), MatrixKey(6, 7, 14), MatrixKey(7, 7, 42) };
    const char* const usageF[] = { "3a", "3b", "3c", "3d", "3e", "3f", "40", "41", "42", "43", "44", "45", "68", "69", "6a" };

    {
        const UINT32 actions[] = { 158, 173, 372, 120, 99, 224, 225, 228, 248, 113, 114, 115, 590, 586 };
        std::vector<UINT32> keymap = common;
        keymap.push_back(MatrixKey(0, 16, 464));
        keymap.push_back(MatrixKey(6, 15, 583));
        keymap.push_back(MatrixKey(ARM_ALT.row, ARM_ALT.col, 56));
        AddRow(keymap, ARM_ROW_V30, F_KEYCODES, 15);
        AddRow(keymap, ARM_ROW_V30, actions, 14);
        HidBoard board("Fn HID", settings, keymap, ARM_ROW_V30, KbLayoutFn);

        for (size_t i = 0; i < 15; i++) {
            board.ExpectReports("top row key is an F key", {}, ARM_ROW_V30[i], std::string("[00 ") + usageF[i] + "] | [00]");
        }
        board.ExpectReports("Fn alone", {}, ARM_FN, " | ");
        board.ExpectReports("Caps Lock position", {}, ARM_CAPS, "[00 39] | [00]");
        board.ExpectReports("Fn + Back", { ARM_FN }, ARM_ROW_V30[0], "{224} | {}");
        board.ExpectReports("Fn + Snapshot is tapped", { ARM_FN }, ARM_ROW_V30[4], "[0a] [0a 16] [0a] [00] | ");
        board.ExpectReports("Fn + Brightness Up", { ARM_FN }, ARM_ROW_V30[6], "{6f} | {}");
        board.ExpectReports("Fn + Volume Up", { ARM_FN }, ARM_ROW_V30[11], "{e9} | {}");
        board.ExpectReports("Fn + Keyboard Backlight", { ARM_FN }, ARM_ROW_V30[7], "{ec} | {}");
        board.ExpectReports("Alt + Fn + Brightness Up", { ARM_ALT, ARM_FN }, ARM_ROW_V30[6], "{79} | {}");
        board.ExpectReports("Fn + Up", { ARM_FN }, up, "[00 4b] | [00]");
        board.ExpectReports("Fn + Backspace", { ARM_FN }, backspace, "[00 4c] | [00]");
        board.ExpectReports("Ctrl + F5", { ARM_CTRL }, ARM_ROW_V30[4], "[01 3e] | [01]");

        board.Press(ARM_FN);
        board.Press(ARM_ROW_V30[6]);
        Check(board.name, "release Fn before Brightness Up", board.Release(ARM_FN), "");
        Check(board.name, "then Brightness Up", board.Release(ARM_ROW_V30[6]), "{}");

        std::vector<Cell> cells = ARM_ROW_V30;
        cells.insert(cells.end(), { ARM_CTRL, ARM_A, ARM_FN, ARM_CAPS, up, left, backspace, shift, search, lock });
        TestHidRandom(board, cells);
    }
}

//Without croskbsettings.bin, keys are sent as they are and the top row is actions
static void TestNoSettings() {
    {
        Board board("Banshee, no settings", KbLayoutVivaldi, NULL, { VIVALDI_BACK, VIVALDI_FWD, VIVALDI_REFRESH, VIVALDI_FULLSCREEN, VIVALDI_OVERVIEW });
        board.Expect("Back", {}, E0(VIVALDI_BACK), PressRelease("e0:6a"));
        board.Expect("Ctrl + Back", { CTRL }, E0(VIVALDI_BACK), PressRelease("e0:6a"));
        board.Expect("Ctrl + Backspace", { CTRL }, BACKSPACE, PressRelease("0e"));
        board.Expect("Ctrl + Left", { CTRL }, E0(K_LEFT), PressRelease("e0:4b"));
        board.Expect("Lock", {}, Plain(K_LOCK), PressRelease("5d"));
    }

    const Cell left = { 2, 7 }, backspace = { 6, 7 };
    const std::vector<UINT32> common = { MatrixKey(2, 7, 105), MatrixKey(6, 7, 14) };
    const char* const usages[] = { "{224}", "{225}", "{227}", "", "", "{70}", "{6f}", "{e2}", "{ea}", "{e9}" };
    const UINT32 actions[] = { 158, 159, 173, 372, 120, 224, 225, 113, 114, 115 };

    for (int legacy = 0; legacy < 2; legacy++) {
        std::vector<UINT32> keymap = common;
        AddRow(keymap, ARM_ROW, legacy ? F_KEYCODES : actions, 10);
        HidBoard board(legacy ? "Kappa HID, no settings" : "Hayato HID, no settings", NULL, keymap,
            legacy ? std::vector<Cell>() : ARM_ROW, legacy ? KbLayoutLegacy : KbLayoutVivaldi);
        for (size_t i = 0; i < 10; i++) {
            std::string expected = std::string(usages[i]) + " | " + (usages[i][0] ? "{}" : "");
            board.ExpectReports("top row key is an action", {}, ARM_ROW[i], expected);
            board.ExpectReports("Ctrl + top row key is an action", { ARM_CTRL }, ARM_ROW[i], expected);
        }
        board.ExpectReports("Ctrl + Backspace", { ARM_CTRL }, backspace, "[01 2a] | [01]");
        board.ExpectReports("Ctrl + Left", { ARM_CTRL }, left, "[01 50] | [01]");

        std::vector<Cell> cells = ARM_ROW;
        cells.insert(cells.end(), { ARM_CTRL, ARM_A, left, backspace });
        TestHidRandom(board, cells);
    }
}

//What the driver does when the keyboard loses power
static std::string ReleaseAll(KB_ENGINE& engine) {
    KB_OUTPUT output;
    std::string text;
    KbEngineReleaseAll(&engine, &output);
    Append(text, output.report, output.reportCount);
    return text;
}

static void TestReleaseAll(PRemapCfgs settings, PRemapCfgs fnSettings) {
    {
        Board board("Fn, power off", KbLayoutFn, fnSettings, { VIVALDI_BACK, VIVALDI_PLAYPAUSE, VIVALDI_BRIGHTNESSUP });
        Check(board.name, "nothing held", ReleaseAll(board.engine), "");
        board.Down(FN);
        board.Down(E0(VIVALDI_BACK));
        board.Down(E0(VIVALDI_PLAYPAUSE));
        board.Down(E0(VIVALDI_BRIGHTNESSUP));
        Check(board.name, "Fn and actions held", ReleaseAll(board.engine), "-e0:6a -e0:22");
        board.CheckIdle();
        board.Expect("Fn isn't held any more", {}, E0(VIVALDI_BACK), PressRelease(F[0]));

        board.Down(LETTER_A);
        ReleaseAll(board.engine);
        Check(board.name, "late release", board.Up(LETTER_A), "");
        board.Expect("letter afterwards", {}, LETTER_A, PressRelease("1e"));
    }
    {
        Board board("Vivaldi, power off", KbLayoutVivaldi, settings, { VIVALDI_BACK });
        board.Down(CTRL);
        board.Down(E0(K_LEFT));
        Check(board.name, "Ctrl + Left held", ReleaseAll(board.engine), "-1d -e0:47");
        board.CheckIdle();
        board.Expect("Ctrl isn't held any more", {}, E0(K_LEFT), PressRelease("e0:4b"));
    }
}

//Settings that say there's an Assistant key only matter without an Fn key
static void TestAssistantSetting(PRemapCfgs settings) {
    RemapCfgs flip = {};
    flip.magic = REMAP_CFG_MAGIC;
    flip.FlipSearchAndAssistantOnPixelbook = TRUE;
    Board fn("Fn, Assistant setting", KbLayoutFn, &flip, { VIVALDI_BACK });
    fn.engine.hasAssistantKey = TRUE;
    fn.Expect("G key is Windows", {}, SEARCH, PressRelease("e0:5b"));

    Board pixelbook("Pixelbook", KbLayoutLegacy, settings);
    pixelbook.engine.hasAssistantKey = TRUE;
    Check(pixelbook.name, "Search is flipped", pixelbook.Tap({}, SEARCH), PressRelease("e0:58"));
    Check(pixelbook.name, "Assistant is flipped", pixelbook.Tap({}, E0(K_ASSISTANT)), PressRelease("e0:5b"));
}

static void TestIncompleteKeymaps(PRemapCfgs settings, PRemapCfgs fnSettings) {
    { //No function-row-physmap
        std::vector<UINT32> keymap = { MatrixKey(0, 16, 464) };
        AddRow(keymap, ARM_ROW_V30, F_KEYCODES, 15);
        ArmBoard board("Fn, unknown top row", fnSettings, keymap, {}, KbLayoutFn);
        for (size_t i = 0; i < 15; i++) {
            board.Expect("top row key is an F key", {}, ARM_ROW_V30[i], PressRelease(F[i]));
            board.Expect("Fn + top row key is still an F key", { ARM_FN }, ARM_ROW_V30[i], PressRelease(F[i]));
        }
    }
    { //No function-row-physmap, but some cells are listed as both an F key and an action
        const UINT32 actions[] = { 158, 173, 372 };
        const Cell more[] = { ARM_ROW_V30[11], ARM_ROW_V30[13] };
        const UINT32 moreActions[] = { 115, 586 };
        const char* const expected[] = { "e0:6a", "e0:67", "57" };
        std::vector<UINT32> keymap = { MatrixKey(0, 16, 464) };
        AddRow(keymap, ARM_ROW_V30, F_KEYCODES, 15);
        AddRow(keymap, ARM_ROW_V30, actions, 3);
        AddRow(keymap, { more[0], more[1] }, moreActions, 2);
        ArmBoard board("Fn, top row from F keys", fnSettings, keymap, {}, KbLayoutFn);
        for (size_t i = 0; i < 15; i++) {
            board.Expect("top row key is an F key", {}, ARM_ROW_V30[i], PressRelease(F[i]));
        }
        for (size_t i = 0; i < 3; i++) {
            board.Expect("Fn + top row key is the action", { ARM_FN }, ARM_ROW_V30[i], PressRelease(expected[i]));
        }
        board.Expect("Fn + F4 without an action", { ARM_FN }, ARM_ROW_V30[3], PressRelease(F[3]));
        board.Expect("Fn + Volume Up", { ARM_FN }, more[0], PressRelease("e0:30"));
        board.Expect("Fn + Dictate", { ARM_FN }, more[1], "+e0:5b +23 -e0:5b | -23");
    }
    for (PRemapCfgs cfgs : { settings, (PRemapCfgs)NULL }) { //Home on the top row, without an Fn key
        const UINT32 actions[] = { 158, 172 };
        std::vector<UINT32> keymap;
        AddRow(keymap, ARM_ROW, actions, 2);
        HidBoard board("Home key HID", cfgs, keymap, { ARM_ROW[0], ARM_ROW[1] }, KbLayoutVivaldi);
        board.ExpectReports("Ctrl + Home", { ARM_CTRL }, ARM_ROW[1], "{223} | {}");
        board.ExpectReports("Home", {}, ARM_ROW[1], "{223} | {}");
    }
}

//croskbsettings-fn.bin replaces the built-in shortcuts, but not the layout
static void TestFnSettingsFile() {
    const std::vector<UINT8> row = { VIVALDI_BACK, VIVALDI_OVERVIEW, VIVALDI_SNAPSHOT, VIVALDI_BRIGHTNESSUP };

    RemapCfgs settings = {};
    settings.magic = REMAP_CFG_MAGIC;
    for (UINT32 count = 0; count < 2; count++) {
        settings.remappings = count;
        settings.cfg[0].LeftCtrl = RemapCfgKeyStateEnforceNot;
        settings.cfg[0].originalKey = { VIVALDI_OVERVIEW, KEY_E0 };
        settings.cfg[0].remappedKey = { 0x20, 0 }; //Windows + D
        settings.cfg[0].additionalKeys[0] = { K_LWIN, KEY_E0 };

        Board board(count ? "Fn, one shortcut" : "Fn, no shortcuts", KbLayoutFn, &settings, row);
        board.Expect("Fn + Overview", { FN }, E0(VIVALDI_OVERVIEW), count ? "+e0:5b +20 -e0:5b | -20" : PressRelease("e0:" + Hex(VIVALDI_OVERVIEW)));
        board.Expect("Fn + Snapshot", { FN }, E0(VIVALDI_SNAPSHOT), PressRelease("e0:" + Hex(VIVALDI_SNAPSHOT)));
        board.Expect("Ctrl + Fn + Overview", { CTRL, FN }, E0(VIVALDI_OVERVIEW), PressRelease("e0:" + Hex(VIVALDI_OVERVIEW)));
        board.Expect("Lock", {}, Plain(K_LOCK), PressRelease(Hex(K_LOCK)));
        for (size_t i = 0; i < row.size(); i++) {
            board.Expect("top row key is an F key", {}, E0(row[i]), PressRelease(F[i]));
        }
        board.Expect("Fn + Back", { FN }, E0(VIVALDI_BACK), PressRelease("e0:6a"));
        board.Expect("Fn + Brightness Up", { FN }, E0(VIVALDI_BRIGHTNESSUP), "hid:01 | ");
        board.Expect("Fn + Up", { FN }, E0(K_UP), PressRelease("e0:49"));
        board.Expect("Fn + Backspace", { FN }, BACKSPACE, PressRelease("e0:53"));
        board.Expect("Caps Lock position", {}, Plain(K_CAPSPOS), PressRelease("3a"));
    }

    //Each kind of keyboard has its own file
    auto file = [](KB_LAYOUT layout) {
        std::wstring path = KbSettingsPath(layout);
        path = path.substr(path.rfind(L'\\') + 1);
        std::string name;
        for (wchar_t c : path) {
            name += (char)c;
        }
        return name;
    };
    Check("Settings file", "not known", file(KbLayoutAuto), "croskbsettings.bin");
    Check("Settings file", "legacy", file(KbLayoutLegacy), "croskbsettings.bin");
    Check("Settings file", "Vivaldi", file(KbLayoutVivaldi), "croskbsettings.bin");
    Check("Settings file", "Fn", file(KbLayoutFn), "croskbsettings-fn.bin");
}

//Only the held key itself repeats. Events that are ignored must not repeat it
static void TestRepeat(PRemapCfgs settings) {
    const Key volumeUp = E0(VIVALDI_VOLUP);
    {
        Board board("Repeat, tablet mode", KbLayoutVivaldi, settings, { VIVALDI_BACK, VIVALDI_VOLUP });
        board.engine.tabletMode = TRUE;
        Check(board.name, "Volume Up", board.Down(volumeUp), "+e0:30");
        Check(board.name, "Volume Up repeats", board.Down(volumeUp), "+e0:30");
        Check(board.name, "A pressed", board.Down(LETTER_A), "");
        Check(board.name, "A released", board.Up(LETTER_A), "");
        Check(board.name, "Volume Up still repeats", board.Down(volumeUp), "+e0:30");
        Check(board.name, "Volume Up released", board.Up(volumeUp), "-e0:30");
        board.CheckIdle();
    }
    {
        Board board("Repeat, after power off", KbLayoutVivaldi, settings, { VIVALDI_BACK });
        const Key letterS = Plain(0x1F);
        board.Down(LETTER_A);
        ReleaseAll(board.engine);
        board.Down(letterS);
        Check(board.name, "late release", board.Up(LETTER_A), "");
        Check(board.name, "S repeats", board.Down(letterS), "+1f");
        board.Up(letterS);
        board.CheckIdle();
    }
    { //Remapped keys and shortcuts
        Board board("Repeat, remapped", KbLayoutVivaldi, settings, { VIVALDI_BACK, VIVALDI_BRIGHTNESSUP });
        board.Down(E0(VIVALDI_BACK));
        Check(board.name, "F1 repeats", board.Down(E0(VIVALDI_BACK)), "+3b");
        board.Up(E0(VIVALDI_BACK));
        board.Down(CTRL);
        board.Down(BACKSPACE);
        Check(board.name, "Ctrl + Backspace repeats Delete", board.Down(BACKSPACE), "+e0:53");
        board.Up(BACKSPACE);
        board.Down(E0(VIVALDI_BRIGHTNESSUP));
        Check(board.name, "Brightness Up repeats", board.Down(E0(VIVALDI_BRIGHTNESSUP)), "hid:01");
        board.Up(E0(VIVALDI_BRIGHTNESSUP));
        board.Up(CTRL);
        board.CheckIdle();
    }
}

//Keyboard backlight keys are in one report per press, as crosecservice acts on every report
static void TestBacklightReports() {
    const UINT32 actions[] = { 228, 115, 229, 230, 225 };
    std::vector<UINT32> keymap;
    AddRow(keymap, ARM_ROW, actions, 5);
    HidBoard board("Backlight HID", NULL, keymap, std::vector<Cell>(ARM_ROW.begin(), ARM_ROW.begin() + 5), KbLayoutVivaldi);

    Check(board.name, "toggle", board.Press(ARM_ROW[0]), "{ec}");
    Check(board.name, "Volume Up while holding it", board.Press(ARM_ROW[1]), "{} {e9}");
    Check(board.name, "Volume Up released", board.Release(ARM_ROW[1]), "{}");
    Check(board.name, "letter while holding it", board.Press(ARM_A), "[00 04]");
    board.Release(ARM_A);
    board.text = "";
    KbHidResend(&board.hid);
    Check(board.name, "resend after sleep while holding it", board.text, "[00] {}");
    Check(board.name, "toggle released", board.Release(ARM_ROW[0]), "");
    board.ExpectReports("toggle again", {}, ARM_ROW[0], "{ec} | {}");
    board.ExpectReports("down", {}, ARM_ROW[2], "{7a} | {}");
    board.ExpectReports("up", {}, ARM_ROW[3], "{79} | {}");
    board.Press(ARM_ROW[4]);
    Check(board.name, "Brightness Up stays pressed", board.Press(ARM_ROW[1]), "{6f e9}");
    board.Release(ARM_ROW[1]);
    board.Release(ARM_ROW[4]);
    Check(board.name, "nothing left pressed", board.Idle() ? "idle" : "stuck", "idle");
}

//Like croskeyboard3-arm: what the EC reports isn't always what is pressed
static void TestMatrixFilters() {
    //Q, W and E on row 1, A and S on row 5. Row 5, column 8 has no key
    const Cell q = { 1, 5 }, w = { 1, 6 }, e = { 1, 8 }, a = { 5, 5 }, s = { 5, 6 }, d = { 5, 8 }, other = { 7, 12 };
    std::vector<UINT32> keymap = { MatrixKey(1, 5, 16), MatrixKey(1, 6, 17), MatrixKey(5, 5, 30), MatrixKey(5, 6, 31), MatrixKey(1, 8, 18), MatrixKey(7, 12, 25) };
    ArmBoard board("Matrix filters", NULL, keymap, {}, KbLayoutLegacy);

    auto set = [&board](std::vector<Cell> cells, bool afterSleep) {
        memset(board.snapshot, 0, sizeof(board.snapshot));
        for (Cell c : cells) {
            board.snapshot[c.col] |= 1 << c.row;
        }
        if (afterSleep) {
            KbMatrixKeepHeld(&board.matrix, board.snapshot, KB_MATRIX_COLS);
        }
        KbMatrixRemoveGhosts(&board.matrix, board.snapshot, KB_MATRIX_COLS);

        //One at a time, like KbHidProcess
        std::string text;
        KEYBOARD_INPUT_DATA event;
        while (KbMatrixUpdate(&board.matrix, board.snapshot, KB_MATRIX_COLS, &event, 1) > 0) {
            text += (text.empty() ? "" : " ") + Process(board.engine, &event, 1);
        }
        return text;
    };

    Check(board.name, "two corners and another key", set({ q, w, other }, false), "+10 +11 +19");
    Check(board.name, "third corner looks like a fourth", set({ q, w, a, s, other }, false), "");
    Check(board.name, "other key released", set({ q, w, a, s }, false), "-19");
    Check(board.name, "other key pressed", set({ q, w, a, s, other }, false), "+19");
    Check(board.name, "corner released", set({ q, a, other }, false), "-11 +1e");
    Check(board.name, "all released", set({}, false), "-10 -1e -19");
    Check(board.name, "fourth corner without a key", set({ q, e, a, d }, false), "+10 +1e +12");
    set({}, false);

    set({ q, w }, false);
    Check(board.name, "after sleep, one released and one new", set({ w, other }, true), "-10");
    Check(board.name, "its event arrives", set({ w, other }, false), "+19");

    //Columns missing from a short reply read as 0xFF
    memset(board.snapshot, 0xFF, sizeof(board.snapshot));
    KbMatrixKeepHeld(&board.matrix, board.snapshot, KB_MATRIX_COLS);
    Check(board.name, "short reply after sleep", board.Update(), "");
    set({}, false);
}

//The Caps Lock position is Caps Lock even if the keymap has no Fn key
static void TestCapsPosition() {
    for (UINT32 keycode : { 583, 597 }) {
        std::vector<UINT32> keymap = { MatrixKey(ARM_CAPS.row, ARM_CAPS.col, keycode) };
        ArmBoard legacy("Caps position, no actions", NULL, keymap, {}, KbLayoutLegacy);
        legacy.Expect("Caps Lock", {}, ARM_CAPS, PressRelease("3a"));

        keymap.push_back(MatrixKey(ARM_ROW[0].row, ARM_ROW[0].col, 158));
        HidBoard vivaldi("Caps position, actions", NULL, keymap, { ARM_ROW[0] }, KbLayoutVivaldi);
        vivaldi.ExpectReports("Caps Lock", {}, ARM_CAPS, "[00 39] | [00]");
    }
}

//Windows can deliver several events at once
static void TestSeveralEvents() {
    Board board("Several events", KbLayoutLegacy, NULL);
    KEYBOARD_INPUT_DATA events[4] = {};
    const USHORT codes[] = { 0x1E, 0x10, 0x19, 0x1E };

    for (int i = 0; i < 3; i++) {
        events[i].MakeCode = codes[i];
    }
    Check(board.name, "3 presses", Process(board.engine, events, 3), "+1e +10 +19");
    for (int i = 0; i < 3; i++) {
        events[i].MakeCode = codes[i];
        events[i].Flags = KEY_BREAK;
    }
    events[3].MakeCode = codes[3];
    events[3].Flags = 0;
    Check(board.name, "3 releases and a press", Process(board.engine, events, 4), "-1e -10 -19 +1e");
    Check(board.name, "last release", board.Up({ 0x1E, 0 }), "-1e");
    board.CheckIdle();
}

//Linux keymaps can have what a key does with Fn 8 rows further down
static void TestFnLayer() {
    const Cell a = { 5, 5 };
    const UINT32 actions[] = { 158, 173, 372, 120, 99, 224, 225, 228, 248, 113, 114, 115, 590, 586 };
    std::vector<UINT32> fnLayer, base = { MatrixKey(5, 5, 31) };
    for (size_t i = 0; i < ARRAYSIZE(actions); i++) {
        fnLayer.push_back(MatrixKey(ARM_ROW_V30[i].row + 8, ARM_ROW_V30[i].col, actions[i]));
    }
    fnLayer.push_back(MatrixKey(a.row + 8, a.col, 115)); //Not in the top row
    AddRow(base, ARM_ROW_V30, F_KEYCODES, 15);

    for (bool layerFirst : { false, true }) {
        std::vector<UINT32> keymap = base;
        keymap.push_back(MatrixKey(ARM_FN.row, ARM_FN.col, 464));
        keymap.insert(layerFirst ? keymap.begin() : keymap.end(), fnLayer.begin(), fnLayer.end());

        ArmBoard board("Fn layer", NULL, keymap, ARM_ROW_V30, KbLayoutFn);
        for (size_t i = 0; i < 15; i++) {
            board.Expect("top row key is an F key", {}, ARM_ROW_V30[i], PressRelease(F[i]));
        }
        board.Expect("Fn + Back", { ARM_FN }, ARM_ROW_V30[0], PressRelease("e0:6a"));
        board.Expect("Fn + Snapshot", { ARM_FN }, ARM_ROW_V30[4], SNIP);
        board.Expect("Fn + Volume Up", { ARM_FN }, ARM_ROW_V30[11], PressRelease("e0:30"));
        board.Expect("Fn + F15 without an action", { ARM_FN }, ARM_ROW_V30[14], PressRelease("66"));
        board.Expect("letter with an Fn entry", {}, a, PressRelease("1f"));
    }
    { //Without an Fn key nothing can use them
        std::vector<UINT32> keymap = base;
        keymap.insert(keymap.end(), fnLayer.begin(), fnLayer.end());
        ArmBoard board("Fn layer without Fn", NULL, keymap, ARM_ROW_V30, KbLayoutLegacy);
        for (size_t i = 0; i < 10; i++) {
            Check(board.name, "top row cell", std::to_string(board.matrix.keymap[ARM_ROW_V30[i].row][ARM_ROW_V30[i].col].MakeCode), std::to_string(F_KEYCODES[i]));
        }
    }
    {
        KB_ENGINE engine;
        KB_MATRIX matrix;
        KbEngineInit(&engine);
        std::vector<UINT32> keymap = base;
        keymap.push_back(MatrixKey(15, 0, 158));
        Check("Fn layer", "row 15", KbMatrixLoadKeymap(&matrix, &engine, keymap.data(), (UINT32)keymap.size(), NULL, 0) ? "loads" : "fails", "loads");
        keymap.push_back(MatrixKey(16, 0, 158));
        Check("Fn layer", "row 16", KbMatrixLoadKeymap(&matrix, &engine, keymap.data(), (UINT32)keymap.size(), NULL, 0) ? "loads" : "fails", "fails");
    }
}

static void TestDetection() {
    //coreboot: scancode << 16 | keycode
    const UINT32 back = 0xEA009E, f1 = 0x3B003B, assistant = 0x5C0247, a = 0x1E001E;
    auto detect = [](std::vector<UINT32> keymap, UINT32 physmapCount) {
        return std::to_string(KbLayoutFromPs2Keymap(keymap.data(), (UINT32)keymap.size(), physmapCount));
    };
    Check("ACPI", "Fn keyboard", detect({ back, f1, assistant, a }, 14), std::to_string(KbLayoutFn));
    Check("ACPI", "Fn key listed", detect({ back, 0x5E01D0, a }, 14), std::to_string(KbLayoutFn));
    Check("ACPI", "Vivaldi keyboard", detect({ back, a }, 12), std::to_string(KbLayoutVivaldi));
    Check("ACPI", "F keys but no Caps position key", detect({ back, f1, a }, 12), std::to_string(KbLayoutVivaldi));
    Check("ACPI", "only the top row", detect({}, 10), std::to_string(KbLayoutVivaldi));
    Check("ACPI", "no top row", detect({ f1, a }, 0), std::to_string(KbLayoutLegacy));

    KeySetting row[KB_MAX_TOP_ROW];
    const UINT32 physmap[] = { 0xEA, 0xE7, 0x91 };
    UINT32 count = KbFunctionRowFromPs2Physmap(physmap, 3, row);
    Check("ACPI", "top row", std::to_string(count) + (row[0].MakeCode == VIVALDI_BACK && row[1].MakeCode == VIVALDI_REFRESH &&
        row[2].MakeCode == VIVALDI_FULLSCREEN && row[2].Flags == KEY_E0 && row[3].MakeCode == 0 ? " ok" : " wrong"), "3 ok");
}

//Fn keyboards whose top row is actions, and F keys with Fn
static void TestActionsFirst(PRemapCfgs settings) {
    const std::vector<UINT8> row = { VIVALDI_BACK, VIVALDI_HOME, VIVALDI_FULLSCREEN, VIVALDI_OVERVIEW, VIVALDI_SNAPSHOT, VIVALDI_BRIGHTNESSDN,
        VIVALDI_BRIGHTNESSUP, VIVALDI_DICTATE, VIVALDI_ACCESSIBILITY, VIVALDI_PLAYPAUSE, VIVALDI_MICMUTE, VIVALDI_MUTE, VIVALDI_VOLDN, VIVALDI_VOLUP };
    const char* const actions[] = { "+e0:6a | -e0:6a", "+e0:32 | -e0:32", "+57 | -57", WIN_TAB, SNIP, "hid:02 | ", "hid:01 | ",
        "+e0:5b +23 -e0:5b | -23", "+e0:5b +16 -e0:5b | -16", "+e0:22 | -e0:22", "+e0:1b | -e0:1b", "+e0:20 | -e0:20", "+e0:2e | -e0:2e", "+e0:30 | -e0:30" };
    const USHORT fCodes[] = { 0x3B, 0x3C, 0x3D, 0x3E, 0x3F, 0x40, 0x41, 0x42, 0x43, 0x44, 0x57, 0x58, 0x59, 0x5A, 0x5B };

    { //Most ECs send Fn as a key
        Board board("Actions first", KbLayoutFn, settings, row);
        board.engine.topRowActionsFirst = TRUE;
        for (size_t i = 0; i < row.size(); i++) {
            board.Expect("top row key is the action", {}, E0(row[i]), actions[i]);
            board.Expect("Fn + top row key is an F key", { FN }, E0(row[i]), PressRelease(F[i]));
            board.Expect("Ctrl + Fn + top row key is Ctrl + F key", { CTRL, FN }, E0(row[i]), PressRelease(F[i]));
        }
        TestFnCommon(board);

        //The rest of the Fn key stays the same
        board.Expect("Up", {}, E0(K_UP), PressRelease("e0:48"));
        board.Expect("Fn + Up", { FN }, E0(K_UP), PressRelease("e0:49"));
        board.Expect("Fn + Left", { FN }, E0(K_LEFT), PressRelease("e0:47"));
        board.Expect("Backspace", {}, BACKSPACE, PressRelease("0e"));
        board.Expect("Fn + Backspace", { FN }, BACKSPACE, PressRelease("e0:53"));
        board.Expect("Alt + Brightness Up", { ALT }, E0(VIVALDI_BRIGHTNESSUP), "hid:04 | ");
        board.Expect("Shift + Overview", { SHIFT }, E0(VIVALDI_OVERVIEW), "+e0:5b +1f -e0:5b | -1f");
        board.Expect("G + Overview", { SEARCH }, E0(VIVALDI_OVERVIEW), PressRelease("0f"));

        //A key keeps its meaning until it's released
        board.Down(FN);
        Check(board.name, "Fn + Back", board.Down(E0(VIVALDI_BACK)), "+3b");
        Check(board.name, "release Fn first", board.Up(FN), "");
        Check(board.name, "F1 repeats", board.Down(E0(VIVALDI_BACK)), "+3b");
        Check(board.name, "F1 released", board.Up(E0(VIVALDI_BACK)), "-3b");
        Check(board.name, "Back", board.Down(E0(VIVALDI_BACK)), "+e0:6a");
        Check(board.name, "press Fn while holding Back", board.Down(FN), "");
        Check(board.name, "Back released", board.Up(E0(VIVALDI_BACK)), "-e0:6a");
        Check(board.name, "Fn released", board.Up(FN), "");
        board.CheckIdle();

        board.engine.tabletMode = TRUE;
        board.Expect("Volume Up in tablet mode", {}, E0(VIVALDI_VOLUP), PressRelease("e0:30"));
    }
    { //Some ECs handle Fn themselves, and send F codes with it
        Board board("Actions first, EC handles Fn", KbLayoutFn, settings, row);
        board.engine.topRowActionsFirst = TRUE;
        for (size_t i = 0; i < row.size(); i++) {
            board.Expect("top row key is the action", {}, E0(row[i]), actions[i]);
            board.Expect("Fn + top row key is an F key", {}, Plain(fCodes[i]), PressRelease(F[i]));
            board.Expect("also if Fn is sent too", { FN }, Plain(fCodes[i]), PressRelease(F[i]));
        }
        board.Expect("F15 without a top row key", {}, Plain(0x5B), PressRelease("66"));
    }
    { //Only for keyboards with an Fn key
        Board board("Actions first without Fn", KbLayoutVivaldi, NULL, row);
        board.engine.topRowActionsFirst = TRUE;
        board.Expect("Back", {}, E0(VIVALDI_BACK), PressRelease("e0:6a"));
        board.Expect("F1", {}, Plain(0x3B), PressRelease("e0:6a"));
    }
}

//Keymaps with the actions in the base layer, and the F keys on the Fn layer. The top row
//is still F keys, unless the user swaps it
static void TestActionsFirstKeymap(PRemapCfgs settings) {
    const UINT32 actions[] = { 158, 173, 372, 120, 99, 224, 225, 228, 248, 113, 114, 115, 590, 586 };
    const char* const expected[] = { "+e0:6a | -e0:6a", "+e0:67 | -e0:67", "+57 | -57", WIN_TAB, SNIP, "hid:02 | ", "hid:01 | ", "hid:10 | ",
        "+e0:1b | -e0:1b", "+e0:20 | -e0:20", "+e0:2e | -e0:2e", "+e0:30 | -e0:30", "+e0:5b +16 -e0:5b | -16", "+e0:5b +23 -e0:5b | -23" };
    const UINT32 fn = MatrixKey(ARM_FN.row, ARM_FN.col, 464);
    const Cell up = { 1, 7 };
    std::vector<Cell> layerCells;
    for (Cell c : ARM_ROW_V30) {
        layerCells.push_back({ c.row + 8, c.col });
    }

    std::vector<UINT32> base = { MatrixKey(up.row, up.col, 103) }, layer;
    AddRow(base, ARM_ROW_V30, actions, 14);
    base.push_back(MatrixKey(ARM_ROW_V30[14].row, ARM_ROW_V30[14].col, 185)); //F15 has no action
    AddRow(layer, layerCells, F_KEYCODES, 14);

    for (bool layerFirst : { false, true }) {
        for (bool physmap : { true, false }) {
            std::vector<UINT32> keymap = base;
            keymap.push_back(fn);
            keymap.insert(layerFirst ? keymap.begin() : keymap.end(), layer.begin(), layer.end());

            ArmBoard board(physmap ? "Actions first keymap" : "Actions first keymap, no physmap", settings, keymap,
                physmap ? ARM_ROW_V30 : std::vector<Cell>(), KbLayoutFn);
            for (size_t i = 0; i < 14; i++) {
                board.Expect("top row key is an F key", {}, ARM_ROW_V30[i], PressRelease(F[i]));
                board.Expect("Fn + top row key is the action", { ARM_FN }, ARM_ROW_V30[i], expected[i]);
            }

            board.engine.topRowActionsFirst = TRUE;
            for (size_t i = 0; i < 14; i++) {
                board.Expect("top row key is the action", {}, ARM_ROW_V30[i], expected[i]);
                board.Expect("Fn + top row key is an F key", { ARM_FN }, ARM_ROW_V30[i], PressRelease(F[i]));
            }
            board.Expect("F15 without an action", {}, ARM_ROW_V30[14], PressRelease("66"));
            board.Expect("Fn + F15 without an action", { ARM_FN }, ARM_ROW_V30[14], PressRelease("66"));
            board.Expect("Fn + Up", { ARM_FN }, up, PressRelease("e0:49"));

            Check(board.name, "Fn", board.Down(ARM_FN), "");
            Check(board.name, "Fn + Back", board.Down(ARM_ROW_V30[0]), "+3b");
            Check(board.name, "release Fn first", board.Up(ARM_FN), "");
            Check(board.name, "F1 released", board.Up(ARM_ROW_V30[0]), "-3b");
        }
    }
    {
        std::vector<UINT32> keymap = base;
        keymap.push_back(fn);
        keymap.insert(keymap.end(), layer.begin(), layer.end());
        HidBoard board("Actions first HID", settings, keymap, ARM_ROW_V30, KbLayoutFn);
        board.engine.topRowActionsFirst = TRUE;
        board.ExpectReports("Back", {}, ARM_ROW_V30[0], "{224} | {}");
        board.ExpectReports("Fn + Back", { ARM_FN }, ARM_ROW_V30[0], "[00 3a] | [00]");
        board.ExpectReports("Volume Up", {}, ARM_ROW_V30[11], "{e9} | {}");

        std::vector<Cell> cells = ARM_ROW_V30;
        cells.insert(cells.end(), { ARM_CTRL, ARM_A, ARM_FN, up });
        TestHidRandom(board, cells);
    }

    //The same for every keymap that lists both
    auto check = [&](const char* name, std::vector<UINT32> keymap) {
        for (bool swapped : { false, true }) {
            ArmBoard board(name, settings, keymap, ARM_ROW_V30, KbLayoutFn);
            board.engine.topRowActionsFirst = swapped;
            for (size_t i = 0; i < 14; i++) {
                board.Expect("top row key", {}, ARM_ROW_V30[i], swapped ? expected[i] : PressRelease(F[i]));
                board.Expect("Fn + top row key", { ARM_FN }, ARM_ROW_V30[i], swapped ? PressRelease(F[i]) : expected[i]);
            }
        }
    };
    std::vector<UINT32> keymap = base;
    keymap.push_back(fn);
    check("Only actions", keymap);
    AddRow(keymap, ARM_ROW_V30, F_KEYCODES, 14);
    check("Actions and F keys without an Fn layer", keymap);

    keymap = base;
    keymap.push_back(fn);
    keymap.push_back(MatrixKey(up.row + 8, up.col, 59)); //Not an action
    keymap.push_back(MatrixKey(ARM_A.row + 8, ARM_A.col, 60));
    check("F keys on the Fn layer of other keys", keymap);

    keymap = { fn };
    AddRow(keymap, ARM_ROW_V30, F_KEYCODES, 15);
    AddRow(keymap, layerCells, actions, 14);
    AddRow(keymap, layerCells, F_KEYCODES, 14);
    check("Actions and F keys on the Fn layer", keymap);
}

//Random typing: whatever was pressed, Windows must see every key released in the end
static void TestRandom(const char* name, KB_LAYOUT layout, PRemapCfgs settings, bool actionsFirst = false) {
    const std::vector<UINT8> row = { VIVALDI_BACK, VIVALDI_REFRESH, VIVALDI_FULLSCREEN, VIVALDI_OVERVIEW, VIVALDI_SNAPSHOT, VIVALDI_BRIGHTNESSDN,
        VIVALDI_BRIGHTNESSUP, VIVALDI_DICTATE, VIVALDI_ACCESSIBILITY, VIVALDI_PLAYPAUSE, VIVALDI_MICMUTE, VIVALDI_MUTE, VIVALDI_VOLDN, VIVALDI_VOLUP };
    std::vector<Key> keys = { CTRL, ALT, SHIFT, SEARCH, BACKSPACE, LETTER_A, Plain(K_RSHFT), E0(K_RCTRL), E0(K_RALT), E0(K_UP), E0(K_LEFT), E0(K_DELETE), Plain(K_LOCK) };
    if (layout == KbLayoutFn) {
        keys.push_back(FN);
        keys.push_back(Plain(K_CAPSPOS));
    }
    for (UINT8 code : row) {
        keys.push_back(E0(code));
    }

    unsigned seed = 1;
    auto random = [&seed](size_t max) {
        seed = seed * 1103515245 + 12345;
        return (size_t)((seed >> 16) & 0x7FFF) % max;
    };

    int stuck = 0;
    for (int round = 0; round < 2000; round++) {
        Board board(name, layout, settings, row);
        board.engine.topRowActionsFirst = actionsFirst;
        std::vector<Key> held;
        std::vector<Key> windows;

        for (int step = 0; step < 60 || !held.empty(); step++) {
            KEYBOARD_INPUT_DATA data = {};
            KB_OUTPUT output;

            if (!held.empty() && (step >= 60 || held.size() > 5 || random(10) < 4)) {
                size_t i = random(held.size());
                data.MakeCode = held[i].code;
                data.Flags = held[i].flags | KEY_BREAK;
                held.erase(held.begin() + i);
            }
            else {
                Key key = keys[random(keys.size())];
                bool isHeld = false;
                for (Key k : held) {
                    isHeld = isHeld || (k.code == key.code && k.flags == key.flags);
                }
                if (isHeld) {
                    continue;
                }
                held.push_back(key);
                data.MakeCode = key.code;
                data.Flags = key.flags;
            }

            KbEngineProcess(&board.engine, &data, &output);

            auto deliver = [&windows](const KEYBOARD_INPUT_DATA* sent, int count) {
                for (int i = 0; i < count; i++) {
                    USHORT flags = sent[i].Flags & KEY_TYPES;
                    for (size_t j = 0; j < windows.size(); j++) {
                        if (windows[j].code == sent[i].MakeCode && windows[j].flags == flags) {
                            windows.erase(windows.begin() + j);
                            break;
                        }
                    }
                    if (!(sent[i].Flags & KEY_BREAK)) {
                        windows.push_back({ sent[i].MakeCode, flags });
                    }
                }
            };
            deliver(output.before, output.beforeCount);
            deliver(output.report, output.reportCount);
            deliver(output.after, output.afterCount);
        }

        if (!windows.empty()) {
            if (stuck == 0) {
                printf("%s: round %d left %d keys pressed, first %x/%x\n", name, round, (int)windows.size(), windows[0].code, windows[0].flags);
            }
            stuck++;
        }
    }
    Check(name, "rounds of random typing with stuck keys", std::to_string(stuck), "0");
}

bool RunLayoutTests(PRemapCfgs settings, PRemapCfgs fnSettings) {
    printf("\nLayout tests\n");

    TestDetection();
    TestPeppy(settings);
    TestBanshee(settings);
    TestScreebo(settings);
    TestJinlon(settings);
    TestHid(settings);
    for (PRemapCfgs fn : { fnSettings, (PRemapCfgs)NULL }) { //The default file must match the built-in shortcuts
        TestRull(fn);
        TestRuby(fn);
        TestFnHid(fn);
        TestArm(settings, fn);
        TestReleaseAll(settings, fn);
        TestIncompleteKeymaps(settings, fn);
        TestRandom("Random typing, Fn", KbLayoutFn, fn);
        TestActionsFirst(fn);
        TestActionsFirstKeymap(fn);
        TestRandom("Random typing, actions first", KbLayoutFn, fn, true);
    }
    TestFnSettingsFile();
    TestRepeat(settings);
    TestBacklightReports();
    TestMatrixFilters();
    TestCapsPosition();
    TestSeveralEvents();
    TestFnLayer();
    TestNoSettings();
    TestAssistantSetting(settings);
    TestRandom("Random typing, Vivaldi", KbLayoutVivaldi, settings);

    printf("%d checks, %d failed\n", checks, failures);
    return failures == 0;
}
