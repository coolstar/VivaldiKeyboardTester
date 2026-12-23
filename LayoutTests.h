#pragma once

#include "kbengine.h"

//settings is the default croskbsettings.bin and fnSettings the default croskbsettings-fn.bin.
//Returns false if any test failed.
bool RunLayoutTests(PRemapCfgs settings, PRemapCfgs fnSettings);
