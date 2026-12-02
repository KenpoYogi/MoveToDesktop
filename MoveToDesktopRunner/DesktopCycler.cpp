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

#define WIN32_LEAN_AND_MEAN

#include "DesktopCycler.h"
#include <dwmapi.h>
#include <vector>
#include "../Hook/VirtualDesktops.h"
#include "../shared.h"

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "dwmapi.lib")

#define HOLD_CHECK_INTERVAL 30 // ms between checks whether the hotkey's modifiers are still held
#define RECORD_DELAY 150       // ms to wait after the active window changes before noting the desktop

static BOOL comInitialized = FALSE;
static IServiceProvider *serviceProvider = nullptr;
static VirtualDesktopManagerInternal *desktopManager = nullptr;
static IID iidVirtualDesktop = {};

static std::vector<GUID> recentDesktops; // most recently used first
static std::vector<GUID> roundOrder;     // the order of the current round; roundOrder[0] is where it started
static size_t roundPosition = 0;
static BOOL inRound = FALSE;
static UINT roundModifiers = 0;
static UINT_PTR holdTimer = 0;
static UINT_PTR recordTimer = 0;
static HWINEVENTHOOK foregroundHook = NULL;
// Set during calls to the shell: COM handles some messages while it waits for an answer, and the
// timers must not start another call meanwhile.
static BOOL busy = FALSE;

static void Disconnect()
{
	if (desktopManager != nullptr)
	{
		desktopManager->Release();
		desktopManager = nullptr;
	}
	if (serviceProvider != nullptr)
	{
		serviceProvider->Release();
		serviceProvider = nullptr;
	}
}

static BOOL Connect()
{
	if (desktopManager != nullptr)
		return TRUE;
	if (!comInitialized)
		return FALSE;
	HRESULT hr = CoCreateInstance(CLSID_ImmersiveShell, NULL, CLSCTX_LOCAL_SERVER, __uuidof(IServiceProvider), (PVOID*)&serviceProvider);
	if (FAILED(hr))
	{
		Log("DesktopCycler: CoCreateInstance(ImmersiveShell) failed: %X", hr);
		serviceProvider = nullptr;
		return FALSE;
	}
	desktopManager = QueryVirtualDesktopManagerInternal(serviceProvider, &iidVirtualDesktop);
	if (desktopManager == nullptr)
	{
		Log("DesktopCycler: no known IVirtualDesktopManagerInternal");
		Disconnect();
		return FALSE;
	}
	return TRUE;
}

// Lists the desktops in Windows' order, with their IVirtualDesktop objects if desktops isn't NULL
// (the caller releases them), and finds the current one.
static HRESULT ListDesktops(std::vector<GUID> &ids, std::vector<IVirtualDesktop*> *desktops, GUID *current)
{
	ids.clear();
	IObjectArray *array = nullptr;
	HRESULT hr = desktopManager->GetDesktops(&array);
	if (FAILED(hr))
		return hr;
	UINT count = 0;
	hr = array->GetCount(&count);
	for (UINT i = 0; SUCCEEDED(hr) && i < count; i++)
	{
		IVirtualDesktop *desktop = nullptr;
		hr = array->GetAt(i, iidVirtualDesktop, (void**)&desktop);
		if (FAILED(hr))
			break;
		GUID id;
		hr = desktop->GetID(&id);
		if (SUCCEEDED(hr))
		{
			ids.push_back(id);
			if (desktops != NULL)
			{
				desktops->push_back(desktop);
				continue;
			}
		}
		desktop->Release();
	}
	array->Release();
	if (SUCCEEDED(hr) && current != NULL)
	{
		IVirtualDesktop *desktop = nullptr;
		hr = desktopManager->GetCurrentDesktop(&desktop);
		if (SUCCEEDED(hr))
		{
			hr = desktop->GetID(current);
			desktop->Release();
		}
	}
	return hr;
}

static void ReleaseAll(std::vector<IVirtualDesktop*> &desktops)
{
	for (IVirtualDesktop *desktop : desktops)
		desktop->Release();
	desktops.clear();
}

// Makes one call to the shell, reconnecting once if it fails: the connection breaks when Explorer
// restarts.
template <class F>
static HRESULT CallShell(F call)
{
	HRESULT hr = E_FAIL;
	busy = TRUE;
	for (int attempt = 0; attempt < 2; attempt++)
	{
		if (!Connect())
			break;
		hr = call();
		if (SUCCEEDED(hr))
			break;
		Log("DesktopCycler: shell call failed: %X", hr);
		Disconnect();
	}
	busy = FALSE;
	return hr;
}

static HRESULT GetDesktops(std::vector<GUID> &ids, GUID *current)
{
	return CallShell([&]() { return ListDesktops(ids, NULL, current); });
}

// Windows hides the windows of other desktops by cloaking them.
static BOOL IsCloaked(HWND hwnd)
{
	DWORD cloaked = 0;
	return SUCCEEDED(DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked != 0;
}

// Whether the window is one Alt+Tab would show, on the current desktop and not minimized.
// Like IsAltTabWindow in the hook.
static BOOL IsActivationTarget(HWND hwnd)
{
	if (!IsWindowVisible(hwnd) || IsIconic(hwnd) || IsCloaked(hwnd))
		return FALSE;
	HWND walk = NULL;
	HWND next = GetAncestor(hwnd, GA_ROOTOWNER);
	while (next != walk)
	{
		walk = next;
		next = GetLastActivePopup(walk);
		if (IsWindowVisible(next))
			break;
	}
	if (walk != hwnd)
		return FALSE;
	TITLEBARINFO titleBar = { sizeof(titleBar) };
	GetTitleBarInfo(hwnd, &titleBar);
	if (titleBar.rgstate[0] & STATE_SYSTEM_INVISIBLE)
		return FALSE;
	if (GetWindowLong(hwnd, GWL_EXSTYLE) & WS_EX_TOOLWINDOW)
		return FALSE;
	return GetWindowTextLength(hwnd) != 0;
}

static BOOL CALLBACK FindActivationTarget(HWND hwnd, LPARAM result)
{
	if (!IsActivationTarget(hwnd))
		return TRUE;
	*(HWND*)result = hwnd;
	return FALSE;
}

// SwitchDesktop leaves the keyboard focus on the window that had it, now hidden on the old desktop.
// Like Win+Ctrl+arrows, activate the frontmost window of the new desktop instead, or the taskbar if
// the desktop has none. The runner may do this: it just received the hotkey.
static void ActivateFrontWindow()
{
	HWND target = NULL;
	EnumWindows(FindActivationTarget, (LPARAM)&target); // from front to back
	if (target == NULL)
		target = FindWindowA("Shell_TrayWnd", NULL);
	if (target != NULL && target != GetForegroundWindow())
		SetForegroundWindow(target);
}

static HRESULT SwitchTo(const GUID &target)
{
	return CallShell([&]()
	{
		std::vector<GUID> ids;
		std::vector<IVirtualDesktop*> desktops;
		HRESULT hr = ListDesktops(ids, &desktops, NULL);
		if (SUCCEEDED(hr))
		{
			hr = S_FALSE; // the desktop is gone: nothing to do
			for (size_t i = 0; i < ids.size(); i++)
			{
				if (IsEqualGUID(ids[i], target))
				{
					hr = desktopManager->SwitchDesktop(desktops[i]);
					break;
				}
			}
		}
		ReleaseAll(desktops);
		return hr;
	});
}

static BOOL Contains(const std::vector<GUID> &list, const GUID &id)
{
	for (const GUID &item : list)
		if (IsEqualGUID(item, id))
			return TRUE;
	return FALSE;
}

static void MoveToFront(std::vector<GUID> &list, const GUID &id)
{
	for (size_t i = 0; i < list.size(); i++)
	{
		if (IsEqualGUID(list[i], id))
		{
			list.erase(list.begin() + i);
			break;
		}
	}
	list.insert(list.begin(), id);
}

static void RecordCurrentDesktop()
{
	GUID current;
	std::vector<GUID> ids;
	if (SUCCEEDED(GetDesktops(ids, &current)))
		MoveToFront(recentDesktops, current);
}

static BOOL IsKeyDown(int key)
{
	return (GetAsyncKeyState(key) & 0x8000) != 0;
}

static BOOL AreModifiersHeld(UINT modifiers)
{
	if ((modifiers & MOD_CONTROL) && !IsKeyDown(VK_CONTROL))
		return FALSE;
	if ((modifiers & MOD_ALT) && !IsKeyDown(VK_MENU))
		return FALSE;
	if ((modifiers & MOD_SHIFT) && !IsKeyDown(VK_SHIFT))
		return FALSE;
	if ((modifiers & MOD_WIN) && !IsKeyDown(VK_LWIN) && !IsKeyDown(VK_RWIN))
		return FALSE;
	return TRUE;
}

// Like Alt+Tab: the desktop the round ended on becomes the most recent, the one it started on the
// second most recent.
static void EndRound()
{
	if (holdTimer != 0)
	{
		KillTimer(NULL, holdTimer);
		holdTimer = 0;
	}
	if (!inRound)
		return;
	inRound = FALSE;
	recentDesktops = roundOrder;
	MoveToFront(recentDesktops, roundOrder[roundPosition]);
	Log("DesktopCycler: round ended at %d", (int)roundPosition);
}

static VOID CALLBACK HoldTimerProc(HWND, UINT, UINT_PTR, DWORD)
{
	if (!busy && !AreModifiersHeld(roundModifiers))
		EndRound();
}

static VOID CALLBACK RecordTimerProc(HWND, UINT, UINT_PTR id, DWORD)
{
	if (busy)
		return; // try again at the next tick
	KillTimer(NULL, id);
	recordTimer = 0;
	if (!inRound)
		RecordCurrentDesktop();
}

// Another window became active, possibly on another desktop (Win+Ctrl+arrows, Task View, the
// taskbar, ...). Waits a little, so that a burst of changes leads to only one call to the shell.
static VOID CALLBACK ForegroundChanged(HWINEVENTHOOK, DWORD, HWND, LONG, LONG, DWORD, DWORD)
{
	if (!inRound && recordTimer == 0)
		recordTimer = SetTimer(NULL, 0, RECORD_DELAY, RecordTimerProc);
}

void DesktopCyclerStart()
{
	if (comInitialized)
		return;
	comInitialized = SUCCEEDED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED));
	if (!comInitialized)
		return;
	// Out of context: Windows tells this thread about the changes; nothing is loaded into other apps.
	foregroundHook = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, NULL,
		ForegroundChanged, 0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
	RecordCurrentDesktop();
}

void DesktopCyclerStep(BOOL backward, UINT holdModifiers)
{
	if (!comInitialized || busy)
		return;
	if (!inRound)
	{
		std::vector<GUID> ids;
		GUID current;
		if (FAILED(GetDesktops(ids, &current)))
			return;
		// The round goes through the desktops from the most recently used one; desktops never used
		// yet follow in Windows' order. Desktops removed since are left out.
		MoveToFront(recentDesktops, current);
		roundOrder.clear();
		for (const GUID &id : recentDesktops)
			if (Contains(ids, id))
				roundOrder.push_back(id);
		for (const GUID &id : ids)
			if (!Contains(roundOrder, id))
				roundOrder.push_back(id);
		recentDesktops = roundOrder;
		if (roundOrder.size() < 2)
			return;
		roundPosition = 0;
		roundModifiers = holdModifiers;
		inRound = TRUE;
		if (recordTimer != 0)
		{
			KillTimer(NULL, recordTimer);
			recordTimer = 0;
		}
	}

	size_t count = roundOrder.size();
	roundPosition = backward ? (roundPosition + count - 1) % count : (roundPosition + 1) % count;
	Log("DesktopCycler: switching to position %d of %d", (int)roundPosition, (int)count);
	if (SwitchTo(roundOrder[roundPosition]) == S_OK)
		ActivateFrontWindow();

	// Ends when the modifiers are let go; a hotkey without modifiers only toggles.
	if (holdModifiers == 0 || !AreModifiersHeld(holdModifiers))
		EndRound();
	else if (holdTimer == 0)
		holdTimer = SetTimer(NULL, 0, HOLD_CHECK_INTERVAL, HoldTimerProc);
}

void DesktopCyclerStop()
{
	EndRound();
	if (recordTimer != 0)
	{
		KillTimer(NULL, recordTimer);
		recordTimer = 0;
	}
	if (foregroundHook != NULL)
	{
		UnhookWinEvent(foregroundHook);
		foregroundHook = NULL;
	}
	Disconnect();
	if (comInitialized)
	{
		CoUninitialize();
		comInitialized = FALSE;
	}
}
