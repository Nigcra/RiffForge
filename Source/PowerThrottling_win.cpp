// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "PowerThrottling.h"

#ifndef NOMINMAX
 #define NOMINMAX
#endif
#include <windows.h>

bool keepFullSpeedInBackground()
{
    // SetProcessInformation (Windows 8+) with ProcessPowerThrottling (Windows 10 1709+), looked up at
    // run time so RiffForge still starts on Windows that don't have it.
    struct ThrottlingState { ULONG version, controlMask, stateMask; };
    constexpr int processPowerThrottling = 4;
    constexpr ULONG executionSpeed = 0x1, ignoreTimerResolution = 0x4;   // (the timer flag: Windows 11)
    using SetInfo = BOOL (WINAPI*) (HANDLE, int, LPVOID, DWORD);
    auto* k32 = GetModuleHandleW (L"kernel32.dll");
    auto set = k32 != nullptr ? reinterpret_cast<SetInfo> (reinterpret_cast<void*> (GetProcAddress (k32, "SetProcessInformation"))) : nullptr;
    if (set == nullptr) return false;
    // controlMask: what we decide; stateMask 0: those throttlings off
    ThrottlingState s { 1, executionSpeed | ignoreTimerResolution, 0 };
    if (set (GetCurrentProcess(), processPowerThrottling, &s, sizeof (s))) return true;
    s.controlMask = executionSpeed;
    return set (GetCurrentProcess(), processPowerThrottling, &s, sizeof (s)) != FALSE;
}
