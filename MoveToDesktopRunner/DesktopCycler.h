/**
* MoveToDesktop
*
* This program is free software: you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation, either version 2 of the License, or
* (at your option) any later version.
*
* This program is distributed in the hope that it will be useful,
* but WITHOUT ANY WARRANTY; without even the implied warranty of
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
* GNU General Public License for more details.
*
* You should have received a copy of the GNU General Public License
* along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#pragma once

#include <Windows.h>

// Switches between virtual desktops the way Alt+Tab switches between windows: a quick press of the
// hotkey goes back to the desktop used last, and pressing its key again while holding its modifiers
// steps further back through the recently used desktops. Letting go of the modifiers ends the round.
//
// The runner does this itself, without the hook: it only switches desktops, so it doesn't need to
// run inside the app in front. All functions must be called on the thread that pumps messages, since
// the cycler uses thread timers and a WinEvent hook.

// Starts following which desktops are used. Call before the first DesktopCyclerStep.
void DesktopCyclerStart();

// For each press of the hotkey. holdModifiers are the hotkey's modifiers (MOD_CONTROL, ...): while
// they are held, presses continue the round. backward steps the other way (the hotkey with Shift).
void DesktopCyclerStep(BOOL backward, UINT holdModifiers);

// Stops following the desktops and releases the connection to the shell.
void DesktopCyclerStop();
