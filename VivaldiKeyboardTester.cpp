// VivaldiKeyboardTester.cpp : This file contains the 'main' function. Program execution begins and ends there.
//

#include <cstdio>
#include <cstdlib>
#include <cstddef>
#include <cassert>
#include "kbengine.h"
#include "kbdefaults.h"
#include "LayoutTests.h"

const UINT8 fnKeys_set1[] = {
    0x3B, 0x3C, 0x3D, 0x3E, 0x3F, 0x40, 0x41, 0x42, 0x43, 0x44, 0x57, 0x58
};

void ReceiveKeys_Guarded(PKEYBOARD_INPUT_DATA startPtr, PKEYBOARD_INPUT_DATA endPtr, PULONG InputDataConsumed);

class VivaldiTester {
    KB_ENGINE engine;
    PRemapCfgs fnRemapCfgs;

public:
    VivaldiTester();
    PRemapCfgs Settings() { return engine.remapCfgs; }
    PRemapCfgs FnSettings() { return fnRemapCfgs; }
    void ServiceCallback(PKEYBOARD_INPUT_DATA InputDataStart, PKEYBOARD_INPUT_DATA InputDataEnd, PULONG InputDataConsumed);
};

#define DbgPrint printf

VivaldiTester::VivaldiTester() {
    KbEngineInit(&engine);
    engine.layout = KbLayoutVivaldi;

    const UINT8 jinlon_keys[] = {VIVALDI_BACK, VIVALDI_REFRESH, VIVALDI_FULLSCREEN, VIVALDI_OVERVIEW, VIVALDI_SNAPSHOT,
        VIVALDI_BRIGHTNESSDN, VIVALDI_BRIGHTNESSUP, VIVALDI_KBD_BKLIGHT_DOWN, VIVALDI_KBD_BKLIGHT_UP, VIVALDI_PLAYPAUSE, 
        VIVALDI_MUTE, VIVALDI_VOLDN, VIVALDI_VOLUP};
    KeySetting row[sizeof(jinlon_keys)];
    for (int i = 0; i < sizeof(jinlon_keys); i++) {
        row[i].MakeCode = jinlon_keys[i];
        row[i].Flags = KEY_E0;
    }
    KbEngineSetFunctionRow(&engine, row, sizeof(jinlon_keys));

    { //Generate wilco keys
        size_t cfgSizeWilco = offsetof(RemapCfgs, cfg) + sizeof(RemapCfg) * 12;
        PRemapCfgs wilcoCfgs = (PRemapCfgs)malloc(cfgSizeWilco);
        RtlZeroMemory(wilcoCfgs, cfgSizeWilco);

        //Begin map wilco keys (Fn key and delete keys present, so minimal mappings)

        wilcoCfgs->magic = REMAP_CFG_MAGIC;
        wilcoCfgs->FlipSearchAndAssistantOnPixelbook = TRUE;
        wilcoCfgs->HasAssistantKey = RemapCfgOverrideAutoDetect;
        wilcoCfgs->IsNonChromeEC = RemapCfgOverrideAutoDetect;
        wilcoCfgs->remappings = 12;

        //Map Fullscreen -> F11

        wilcoCfgs->cfg[0].LeftCtrl = RemapCfgKeyStateNoDetect;
        wilcoCfgs->cfg[0].LeftShift = RemapCfgKeyStateNoDetect;
        wilcoCfgs->cfg[0].originalKey.MakeCode = WILCO_FULLSCREEN;
        wilcoCfgs->cfg[0].originalKey.Flags = KEY_E0;
        wilcoCfgs->cfg[0].remappedKey.MakeCode = fnKeys_set1[10];

        //Map Overview -> Windows + Tab

        wilcoCfgs->cfg[1].LeftCtrl = RemapCfgKeyStateNoDetect;
        wilcoCfgs->cfg[1].LeftShift = RemapCfgKeyStateEnforceNot;
        wilcoCfgs->cfg[1].Search = RemapCfgKeyStateEnforceNot;
        wilcoCfgs->cfg[1].originalKey.MakeCode = WILCO_OVERVIEW;
        wilcoCfgs->cfg[1].originalKey.Flags = KEY_E0;
        wilcoCfgs->cfg[1].remappedKey.MakeCode = 0x0F;
        wilcoCfgs->cfg[1].additionalKeys[0].MakeCode = K_LWIN;
        wilcoCfgs->cfg[1].additionalKeys[0].Flags = KEY_E0;

        wilcoCfgs->cfg[2].LeftCtrl = RemapCfgKeyStateNoDetect;
        wilcoCfgs->cfg[2].LeftShift = RemapCfgKeyStateEnforceNot;
        wilcoCfgs->cfg[2].Search = RemapCfgKeyStateEnforce;
        wilcoCfgs->cfg[2].originalKey.MakeCode = WILCO_OVERVIEW;
        wilcoCfgs->cfg[2].originalKey.Flags = KEY_E0;
        wilcoCfgs->cfg[2].remappedKey.MakeCode = 0x0F;

        //Map Shift + Overview -> Windows + Shift + S

        wilcoCfgs->cfg[3].LeftCtrl = RemapCfgKeyStateNoDetect;
        wilcoCfgs->cfg[3].LeftShift = RemapCfgKeyStateEnforce;
        wilcoCfgs->cfg[3].Search = RemapCfgKeyStateEnforceNot;
        wilcoCfgs->cfg[3].originalKey.MakeCode = WILCO_OVERVIEW;
        wilcoCfgs->cfg[3].originalKey.Flags = KEY_E0;
        wilcoCfgs->cfg[3].remappedKey.MakeCode = 0x1F;
        wilcoCfgs->cfg[3].additionalKeys[0].MakeCode = K_LWIN;
        wilcoCfgs->cfg[3].additionalKeys[0].Flags = KEY_E0;

        wilcoCfgs->cfg[4].LeftCtrl = RemapCfgKeyStateNoDetect;
        wilcoCfgs->cfg[4].LeftShift = RemapCfgKeyStateEnforce;
        wilcoCfgs->cfg[4].Search = RemapCfgKeyStateEnforce;
        wilcoCfgs->cfg[4].originalKey.MakeCode = WILCO_OVERVIEW;
        wilcoCfgs->cfg[4].originalKey.Flags = KEY_E0;
        wilcoCfgs->cfg[4].remappedKey.MakeCode = 0x1F;

        //Map Wilco Brightness -> Vivaldi Brightness
        wilcoCfgs->cfg[5].LeftCtrl = RemapCfgKeyStateNoDetect;
        wilcoCfgs->cfg[5].LeftShift = RemapCfgKeyStateEnforceNot;
        wilcoCfgs->cfg[5].Search = RemapCfgKeyStateNoDetect;
        wilcoCfgs->cfg[5].originalKey.MakeCode = WILCO_BRIGHTNESSDN;
        wilcoCfgs->cfg[5].originalKey.Flags = KEY_E0;
        wilcoCfgs->cfg[5].remappedKey.MakeCode = VIVALDI_BRIGHTNESSDN;
        wilcoCfgs->cfg[5].remappedKey.Flags = KEY_E0;

        wilcoCfgs->cfg[6].LeftCtrl = RemapCfgKeyStateNoDetect;
        wilcoCfgs->cfg[6].LeftShift = RemapCfgKeyStateEnforceNot;
        wilcoCfgs->cfg[6].Search = RemapCfgKeyStateNoDetect;
        wilcoCfgs->cfg[6].originalKey.MakeCode = WILCO_BRIGHTNESSUP;
        wilcoCfgs->cfg[6].originalKey.Flags = KEY_E0;
        wilcoCfgs->cfg[6].remappedKey.MakeCode = VIVALDI_BRIGHTNESSUP;
        wilcoCfgs->cfg[6].remappedKey.Flags = KEY_E0;

        //Map Shift + Wilco Brightness -> Vivaldi Keyboard Brightness

        wilcoCfgs->cfg[7].LeftCtrl = RemapCfgKeyStateNoDetect;
        wilcoCfgs->cfg[7].LeftShift = RemapCfgKeyStateEnforce;
        wilcoCfgs->cfg[7].Search = RemapCfgKeyStateNoDetect;
        wilcoCfgs->cfg[7].originalKey.MakeCode = WILCO_BRIGHTNESSDN;
        wilcoCfgs->cfg[7].originalKey.Flags = KEY_E0;
        wilcoCfgs->cfg[7].remappedKey.MakeCode = VIVALDI_KBD_BKLIGHT_DOWN;
        wilcoCfgs->cfg[7].remappedKey.Flags = KEY_E0;

        wilcoCfgs->cfg[8].LeftCtrl = RemapCfgKeyStateNoDetect;
        wilcoCfgs->cfg[8].LeftShift = RemapCfgKeyStateEnforce;
        wilcoCfgs->cfg[8].Search = RemapCfgKeyStateNoDetect;
        wilcoCfgs->cfg[8].originalKey.MakeCode = WILCO_BRIGHTNESSUP;
        wilcoCfgs->cfg[8].originalKey.Flags = KEY_E0;
        wilcoCfgs->cfg[8].remappedKey.MakeCode = VIVALDI_KBD_BKLIGHT_UP;
        wilcoCfgs->cfg[8].remappedKey.Flags = KEY_E0;

        //Map Project -> Windows + P

        wilcoCfgs->cfg[9].LeftCtrl = RemapCfgKeyStateNoDetect;
        wilcoCfgs->cfg[9].LeftShift = RemapCfgKeyStateNoDetect;
        wilcoCfgs->cfg[9].Search = RemapCfgKeyStateEnforceNot;
        wilcoCfgs->cfg[9].originalKey.MakeCode = WILCO_PROJECT;
        wilcoCfgs->cfg[9].originalKey.Flags = KEY_E0;
        wilcoCfgs->cfg[9].remappedKey.MakeCode = 0x19;
        wilcoCfgs->cfg[9].additionalKeys[0].MakeCode = K_LWIN;
        wilcoCfgs->cfg[9].additionalKeys[0].Flags = KEY_E0;

        wilcoCfgs->cfg[10].LeftCtrl = RemapCfgKeyStateNoDetect;
        wilcoCfgs->cfg[10].LeftShift = RemapCfgKeyStateNoDetect;
        wilcoCfgs->cfg[10].Search = RemapCfgKeyStateEnforce;
        wilcoCfgs->cfg[10].originalKey.MakeCode = WILCO_PROJECT;
        wilcoCfgs->cfg[10].originalKey.Flags = KEY_E0;
        wilcoCfgs->cfg[10].remappedKey.MakeCode = 0x19;

        //Map Assistant -> Caps Lock (Search was remapped to assistant)
        wilcoCfgs->cfg[11].LeftCtrl = RemapCfgKeyStateNoDetect;
        wilcoCfgs->cfg[11].LeftShift = RemapCfgKeyStateNoDetect;
        wilcoCfgs->cfg[11].Search = RemapCfgKeyStateNoDetect;
        wilcoCfgs->cfg[11].originalKey.MakeCode = K_ASSISTANT;
        wilcoCfgs->cfg[11].originalKey.Flags = KEY_E0;
        wilcoCfgs->cfg[11].remappedKey.MakeCode = 0x3A;

        FILE* dumpedSettingsFile;
        if (fopen_s(&dumpedSettingsFile, "croskbsettings-wilco.bin", "wb") == 0) {
            fwrite(wilcoCfgs, 1, cfgSizeWilco, dumpedSettingsFile);
            fclose(dumpedSettingsFile);

            DbgPrint("Wrote wilco settings to croskbsettings-wilco.bin!\n");
        }
        else {
            DbgPrint("Warning: Failed to write settings for croskeyboard4 (wilco)! Check that your permissions are correct!");
        }

        free(wilcoCfgs);
    }


    size_t cfgSize = KB_DEFAULT_SETTINGS_SIZE;

    if (offsetof(RemapCfgs, cfg) != 17) {
        DbgPrint("Warning: RemapCfgs prefix size is incorrect. Your settings file may not work in croskeyboard4!\n");
    }
    if (sizeof(RemapCfg) != 73) {
        DbgPrint("Warning: RemapCfg size is incorrect. Your settings file may not work in croskeyboard4!\n");
    }

    //Change these in kbdefaults.c
    PRemapCfgs remapCfgs = (PRemapCfgs)malloc(cfgSize);
    KbFillDefaultSettings(remapCfgs);

    engine.remapCfgs = remapCfgs;

    DbgPrint("Initialized\n");

    FILE* dumpedSettingsFile;
    if (fopen_s(&dumpedSettingsFile, "croskbsettings.bin", "wb") == 0) {
        fwrite(remapCfgs, 1, cfgSize, dumpedSettingsFile);
        fclose(dumpedSettingsFile);

        DbgPrint("Wrote active settings to croskbsettings.bin!\n");
    }
    else {
        DbgPrint("Warning: Failed to write settings for croskeyboard4! Check that your permissions are correct!");
    }

    //For keyboards with an Fn key. Change these in fnLayoutRemaps in kbengine.c
    fnRemapCfgs = (PRemapCfgs)malloc(KbDefaultFnSettingsSize());
    KbFillDefaultFnSettings(fnRemapCfgs);

    if (fopen_s(&dumpedSettingsFile, "croskbsettings-fn.bin", "wb") == 0) {
        fwrite(fnRemapCfgs, 1, KbDefaultFnSettingsSize(), dumpedSettingsFile);
        fclose(dumpedSettingsFile);

        DbgPrint("Wrote Fn keyboard settings to croskbsettings-fn.bin!\n");
    }
    else {
        DbgPrint("Warning: Failed to write Fn keyboard settings! Check that your permissions are correct!");
    }
}

void VivaldiTester::ServiceCallback(PKEYBOARD_INPUT_DATA InputDataStart, PKEYBOARD_INPUT_DATA InputDataEnd, PULONG InputDataConsumed) {
    KB_OUTPUT output;
    ULONG DataConsumed;

    DbgPrint("\tLegacy Keys\n");
    ReceiveKeys_Guarded(InputDataStart, InputDataEnd, &DataConsumed);

    *InputDataConsumed = (ULONG)(InputDataEnd - InputDataStart);
    for (PKEYBOARD_INPUT_DATA input = InputDataStart; input < InputDataEnd; input++) {
        KbEngineProcess(&engine, input, &output);

        DbgPrint("\tHID Consumer Keys: 0x%x\n", output.hidKeys);

        DbgPrint("\tHID translated Keys\n");
        if (output.beforeCount > 0) {
            ReceiveKeys_Guarded(output.before, output.before + output.beforeCount, &DataConsumed);
        }
        if (output.reportCount > 0) {
            ReceiveKeys_Guarded(output.report, output.report + output.reportCount, &DataConsumed);
        }
        if (output.afterCount > 0) {
            ReceiveKeys_Guarded(output.after, output.after + output.afterCount, &DataConsumed);
        }
    }
}

int CompareKeys(const void *raw1, const void *raw2) {
    PKEYBOARD_INPUT_DATA data1 = (PKEYBOARD_INPUT_DATA)raw1;
    PKEYBOARD_INPUT_DATA data2 = (PKEYBOARD_INPUT_DATA)raw2;
    return ((data1->MakeCode - data2->MakeCode) << 4) +
        (((data2->Flags & KEY_TYPES) - (data1->Flags & KEY_TYPES)));
}

void ReceiveKeys_Guarded(PKEYBOARD_INPUT_DATA startPtr, PKEYBOARD_INPUT_DATA endPtr, PULONG InputDataConsumed) {
    qsort(startPtr, endPtr - startPtr, sizeof(*startPtr), CompareKeys);

    ULONG consumedCount = 0;

    printf("\t\t==Frame Start==\n");
    for (ULONG i = 0; i < endPtr - startPtr; i++) {
        printf("\t\t\tKey %d: Code 0x%x, Flags 0x%x\n", i, startPtr[i].MakeCode, startPtr[i].Flags);
        consumedCount++;
    }
    printf("\t\t==Frame End==\n");

    for (ULONG i = 0; i < (endPtr - 1) - startPtr; i++) {
        assert(startPtr[i].MakeCode != startPtr[i + 1].MakeCode ||
            (startPtr[i].Flags & KEY_TYPES) != (startPtr[i + 1].Flags & KEY_TYPES));
    }

    *InputDataConsumed = consumedCount;
}

void SubmitKeys_Guarded(VivaldiTester *test, PKEYBOARD_INPUT_DATA start, UINT32 count) {
    PKEYBOARD_INPUT_DATA newData = (PKEYBOARD_INPUT_DATA)malloc(sizeof(KEYBOARD_INPUT_DATA) * count);
    assert(newData != 0);

    RtlCopyMemory(newData, start, sizeof(KEYBOARD_INPUT_DATA) * count);

    ULONG consumedCount = 0;
    test->ServiceCallback(newData, newData + count, &consumedCount);

    assert(consumedCount == count); //Weird breakage can happen if this isn't equal
    free(newData);
}

int main()
{
    VivaldiTester test;

    KEYBOARD_INPUT_DATA testData[2];
    RtlZeroMemory(testData, sizeof(testData)); //Reset test data

    /*testData[0].MakeCode = K_LCTRL;
    printf("Ctrl\n");
    SubmitKeys_Guarded(&test, testData, 1);

    printf("Ctrl Repeat\n");
    SubmitKeys_Guarded(&test, testData, 1);

    testData[0].MakeCode = VIVALDI_MUTE;
    testData[0].Flags = KEY_E0;
    printf("Mute\n");
    SubmitKeys_Guarded(&test, testData, 1);

    testData[0].Flags |= KEY_BREAK;
    printf("Mute Release\n");
    SubmitKeys_Guarded(&test, testData, 1);

    testData[0].MakeCode = K_LCTRL;
    testData[0].Flags = 0;
    printf("Ctrl Repeat\n");
    SubmitKeys_Guarded(&test, testData, 1);

    testData[0].Flags |= KEY_BREAK;
    printf("Ctrl Release\n");
    SubmitKeys_Guarded(&test, testData, 1);

    testData[0].MakeCode = VIVALDI_MUTE;
    testData[0].Flags = KEY_E0;
    printf("Mute\n");
    SubmitKeys_Guarded(&test, testData, 1);

    testData[0].Flags |= KEY_BREAK;
    printf("Mute Release\n");
    SubmitKeys_Guarded(&test, testData, 1);

    RtlZeroMemory(testData, sizeof(testData)); //Reset test data

    testData[0].MakeCode = 0x1E;
    testData[0].Flags = 0;
    printf("A Press\n");
    SubmitKeys_Guarded(&test, testData, 1);

    printf("A Hold\n");
    SubmitKeys_Guarded(&test, testData, 1);

    printf("A Hold\n");
    SubmitKeys_Guarded(&test, testData, 1);

    testData[0].MakeCode = 0x1F;
    testData[0].Flags = 0;
    printf("S Press + A Hold\n");
    SubmitKeys_Guarded(&test, testData, 1);

    printf("S + A Hold\n");
    SubmitKeys_Guarded(&test, testData, 1);

    printf("S + A Hold\n");
    SubmitKeys_Guarded(&test, testData, 1);

    printf("S + A Hold\n");
    SubmitKeys_Guarded(&test, testData, 1);

    testData[0].MakeCode = 0x1E;
    testData[0].Flags = KEY_BREAK;
    printf("A Release\n");
    SubmitKeys_Guarded(&test, testData, 1);

    testData[0].MakeCode = 0x1F;
    testData[0].Flags = 0;
    printf("S Hold\n");
    SubmitKeys_Guarded(&test, testData, 1);

    printf("S Hold\n");
    SubmitKeys_Guarded(&test, testData, 1);

    testData[0].MakeCode = 0x1F;
    testData[0].Flags = KEY_BREAK;
    printf("S Release\n");
    SubmitKeys_Guarded(&test, testData, 1);

    RtlZeroMemory(testData, sizeof(testData)); //Reset test data

    testData[0].MakeCode = K_LCTRL;
    printf("Ctrl\n");
    SubmitKeys_Guarded(&test, testData, 1);

    testData[0].MakeCode = K_LALT;
    printf("Alt\n");
    SubmitKeys_Guarded(&test, testData, 1);

    testData[0].MakeCode = K_BACKSP;
    printf("Backspace\n");
    SubmitKeys_Guarded(&test, testData, 1);

    testData[0].MakeCode = K_LCTRL;
    testData[0].Flags = KEY_BREAK;
    printf("Release Ctrl\n");
    SubmitKeys_Guarded(&test, testData, 1);

    testData[0].MakeCode = K_LALT;
    testData[0].Flags = KEY_BREAK;
    printf("Release Alt\n");
    SubmitKeys_Guarded(&test, testData, 1);

    testData[0].MakeCode = K_BACKSP;
    testData[0].Flags = KEY_BREAK;
    printf("Release Backspace\n");
    SubmitKeys_Guarded(&test, testData, 1);

    testData[0].MakeCode = K_BACKSP;
    testData[0].Flags = 0;
    printf("Backspace\n");
    SubmitKeys_Guarded(&test, testData, 1);

    testData[0].MakeCode = K_BACKSP;
    testData[0].Flags = KEY_BREAK;
    printf("Release Backspace\n");
    SubmitKeys_Guarded(&test, testData, 1);

    testData[0].MakeCode = K_LCTRL;
    testData[0].Flags = 0;
    printf("Ctrl\n");
    SubmitKeys_Guarded(&test, testData, 1);

    testData[0].MakeCode = VIVALDI_BRIGHTNESSUP;
    testData[0].Flags = KEY_E0;
    printf("Brightness Up\n");
    SubmitKeys_Guarded(&test, testData, 1);

    testData[0].MakeCode = VIVALDI_BRIGHTNESSUP;
    testData[0].Flags = KEY_E0 | KEY_BREAK;
    printf("Release Brightness Up\n");
    SubmitKeys_Guarded(&test, testData, 1);

    testData[0].MakeCode = K_LCTRL;
    testData[0].Flags = KEY_BREAK;
    printf("Release Ctrl\n");
    SubmitKeys_Guarded(&test, testData, 1);*/

    testData[0].MakeCode = VIVALDI_VOLUP;
    testData[0].Flags = KEY_E0;
    printf("Volume Up\n");
    SubmitKeys_Guarded(&test, testData, 1);

    testData[0].MakeCode = VIVALDI_VOLUP;
    testData[0].Flags = KEY_E0 | KEY_BREAK;
    printf("Release Volume Up\n");
    SubmitKeys_Guarded(&test, testData, 1);

    return RunLayoutTests(test.Settings(), test.FnSettings()) ? 0 : 1;
}
