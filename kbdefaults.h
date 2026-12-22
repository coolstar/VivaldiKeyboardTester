/*++

Module Name:

    kbdefaults.h

Abstract:

    The default shortcuts for keyboards without an Fn key, which are written to
    croskbsettings.bin. The drivers don't remap those keyboards without that file.

    Also the ones for keyboards with an Fn key, for croskbsettings-fn.bin. These
    are the same as the ones built into kbengine.c.

--*/

#ifndef KBDEFAULTS_H
#define KBDEFAULTS_H

#include "kbengine.h"

#ifdef __cplusplus
extern "C" {
#endif

#define KB_DEFAULT_REMAPS 41
#define KB_DEFAULT_SETTINGS_SIZE (FIELD_OFFSET(RemapCfgs, cfg) + sizeof(RemapCfg) * KB_DEFAULT_REMAPS)

//settings must have room for KB_DEFAULT_SETTINGS_SIZE bytes
void KbFillDefaultSettings(PRemapCfgs settings);

size_t KbDefaultFnSettingsSize(void);

//settings must have room for KbDefaultFnSettingsSize() bytes
void KbFillDefaultFnSettings(PRemapCfgs settings);

#ifdef __cplusplus
}
#endif

#endif  // KBDEFAULTS_H
