// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

// Windows 11 (and 10, on laptops especially) slows programs that aren't in the foreground ("power
// throttling" / efficiency mode): their threads move to slower cores and their timers get coarser.
// Playback dragged ("slow-mo") whenever another window was in front. Audio programs opt out, and so
// does RiffForge, at start-up. Returns whether Windows took it (always true elsewhere: nothing to do).
#if defined (_WIN32)
bool keepFullSpeedInBackground();
#else
inline bool keepFullSpeedInBackground() { return true; }
#endif
