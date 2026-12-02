/**
* MoveToDesktop
*
* Copyright (C) 2015-2016 by Tobias Salzmann
* Copyright (C) 2008-2011 by Manuel Meitinger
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

#include <Windows.h>
#include <tchar.h>
#include <stdlib.h>
#include <stdio.h>
#include <VersionHelpers.h>
#include "KeyMapping.h"
#include "DesktopCycler.h"
#include "../shared.h"
#include <ShellAPI.h>
#include <TlHelp32.h>

#ifdef _WIN64
#define MUTEX_NAME TEXT("{92B297B9-7430-4BB0-B77B-EB6D36DCF8F2}")
#define TITLE "MoveToDesktop x64"
#define HOOK_DLL_DEFAULT "hook.x64.dll"
#else
#define MUTEX_NAME TEXT("{4EF85FA7-55CB-4BD9-AD73-15EDA3BB149C}")
#define TITLE "MoveToDesktop"
#define HOOK_DLL_DEFAULT "hook.x86.dll"
#endif

// build.ps1 names each build's hook DLL after its content, such as hook.x64.1a2b3c4d.dll, and passes the
// name in HOOK_DLL_NAME. Programs can keep a hook DLL loaded after MoveToDesktop exits, and Windows gives
// such a program its old copy when a hook asks for the same path again: a new build under the old name
// would run its code at the wrong places in the old DLL and crash the program.
#ifdef HOOK_DLL_NAME
#define HOOK_DLL HOOK_DLL_NAME
#else
#define HOOK_DLL HOOK_DLL_DEFAULT
#endif

// IDs of the hotkeys the runner handles itself (the others are hook commands, see shared.h).
#define HOTKEY_CYCLE_DESKTOPS 1
#define HOTKEY_CYCLE_DESKTOPS_BACK 2 // the same hotkey with Shift

// After UnhookWindowsHookEx, Windows unloads the hook DLL from a program only when one of its
// threads next handles a message, so idle programs can keep it (and the install folder) locked
// for a long time. Post a harmless WM_NULL to every thread in this session so they let go now.
// Threads a broadcast doesn't reach (no top-level window) are covered by PostThreadMessage.
static void WakeAllThreads()
{
	PostMessage(HWND_BROADCAST, WM_NULL, 0, 0);

	DWORD self = GetCurrentProcessId();
	DWORD session = 0;
	if (!ProcessIdToSessionId(self, &session))
		return;
	HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
	if (snapshot == INVALID_HANDLE_VALUE)
		return;
	THREADENTRY32 entry = { sizeof(entry) };
	DWORD lastProcess = 0;
	BOOL inSession = FALSE;
	for (BOOL ok = Thread32First(snapshot, &entry); ok; ok = Thread32Next(snapshot, &entry))
	{
		if (entry.th32OwnerProcessID != lastProcess)
		{
			DWORD processSession;
			lastProcess = entry.th32OwnerProcessID;
			inSession = lastProcess != self && ProcessIdToSessionId(lastProcess, &processSession) && processSession == session;
		}
		if (inSession)
			PostThreadMessage(entry.th32ThreadID, WM_NULL, 0, 0);
	}
	CloseHandle(snapshot);
}

// The hook DLL inside other programs checks for this window to tell whether the runner still runs,
// and removes its hooks from a program once the window is gone.
static HWND CreateRunnerWindow(HINSTANCE instance)
{
	WNDCLASSA wc = {};
	wc.lpfnWndProc = DefWindowProcA;
	wc.hInstance = instance;
	wc.lpszClassName = RUNNER_WINDOW_CLASS;
	RegisterClassA(&wc);
	return CreateWindowExA(0, RUNNER_WINDOW_CLASS, TITLE, 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, instance, NULL);
}

// The hook adds itself to a program's thread when one of the thread's windows is activated or gets a
// system command. The window in front may have had neither since MoveToDesktop started. To wake its
// thread, send it the command of the "Move To" submenu itself, which does nothing: the window passes it
// to DefWindowProc, which calls the hook.
static void WakeThreadOf(HWND hwnd)
{
	PostMessage(hwnd, WM_SYSCOMMAND, MOVETOMENU_ID, 0);
}

// For the hotkeys. Posted messages arrive in order, so the hook is in place when the command arrives.
static void PostCommandToForegroundWindow(WPARAM command)
{
	HWND hwnd = GetForegroundWindow();
	Log("Sending %X to %X", command, hwnd);
	WakeThreadOf(hwnd);
	PostMessage(hwnd, WM_SYSCOMMAND, command, 0);
}

// Message for a failed SetWindowsHookEx (static: it is thrown and shown after this frame is gone).
// Error 126 there means Windows' table of hook DLLs is full: programs that can't exit or idle
// still hold old entries. Restarting Windows clears it.
static char *HookError(const char *hook, DWORD error)
{
	static char buffer[512];
	sprintf_s(buffer, sizeof(buffer), "Error on calling SetWindowsHookEx(%s)!\nErrorCode: %lu%s", hook, error,
		error == ERROR_MOD_NOT_FOUND
			? "\n\nWindows' list of hook DLLs is full, usually because other programs still hold old ones. Restarting Windows clears it."
			: "");
	return buffer;
}

// Parses a hotkey such as "WIN+CTRL+ALT+LEFT". The modifiers and the key may come in any
// order; returns FALSE if there is no key.
BOOL GetHotKey(PTCHAR setting, SIZE_T size, PINT modifiers, PINT keycode)
{
	*modifiers = 0;
	*keycode = 0;
	if (setting == NULL || size == 0)
		return FALSE;
	SIZE_T start = 0;
	for (SIZE_T i = 0; i <= size; i++)
	{
		if (i < size && setting[i] != '+')
			continue;
		SIZE_T nLen = i - start;
		BOOL found = FALSE;
		for (INT j = 0; j < nKeyModifiersSize && !found; j++)
		{
			if (_tcslen(keyModifiers[j].Name) == nLen && _strnicmp(&setting[start], keyModifiers[j].Name, nLen) == 0)
			{
				*modifiers |= keyModifiers[j].Value;
				found = TRUE;
			}
		}
		for (INT j = 0; j < nKeyKeysSize && !found; j++)
		{
			if (_tcslen(keyKeys[j].Name) == nLen && _strnicmp(&setting[start], keyKeys[j].Name, nLen) == 0)
			{
				*keycode = keyKeys[j].Value;
				found = TRUE;
			}
		}
		start = i + 1;
	}
	return *keycode != 0;
}

#ifndef _WIN64
static void AppendHotKeyError(char *buffer, size_t size, const char *action, const char *keys, DWORD error)
{
	char line[MAX_HOTKEY_SIZE + 128];
	if (error == ERROR_HOTKEY_ALREADY_REGISTERED)
		sprintf_s(line, sizeof(line), "- %s (%s) is already used by Windows or another program.\n", action, keys);
	else
		sprintf_s(line, sizeof(line), "- %s (%s) could not be registered (error %lu).\n", action, keys, error);
	strcat_s(buffer, size, line);
}

static DWORD WINAPI HotKeyWarningThread(LPVOID text)
{
	MessageBox(NULL, (LPCSTR)text, TITLE, MB_OK | MB_ICONWARNING | MB_SETFOREGROUND);
	free(text);
	return 0;
}

// Shown on its own thread so the hotkey that did register keeps working meanwhile.
static void ShowHotKeyWarning(const char *errors)
{
	char message[1024];
	sprintf_s(message, sizeof(message),
		"MoveToDesktop can't use these hotkeys:\n\n%s\n"
		"Everything else works as usual, including the Move To menu when you right-click a title bar.\n\n"
		"To use the hotkeys, choose other keys for them in the MoveToDesktop settings window and click Apply.", errors);
	char *text = _strdup(message);
	HANDLE thread = (text != NULL) ? CreateThread(NULL, 0, HotKeyWarningThread, text, 0, NULL) : NULL;
	if (thread != NULL)
		CloseHandle(thread);
	else
		free(text);
}
#endif

INT WINAPI WinMain(HINSTANCE instance, HINSTANCE prevInstance, LPSTR cmdLine, INT cmdShow)
{

	if (!IsWindows10OrGreater())
	{
		MessageBox(0, "This application is for Windows 10 only!", TITLE, MB_OK | MB_ICONERROR);
		return 1;
	}

	// The hook DLL ships next to this executable. It is not extracted to %TEMP%:
	// Windows loads it into every application, and a copy in a folder that any
	// process of the user can write to could be swapped, even while MoveToDesktop
	// runs as administrator.
	TCHAR hookPath[MAX_PATH] = { 0 };
	DWORD pathLen = GetModuleFileName(NULL, hookPath, _countof(hookPath));
	TCHAR *lastSlash = (pathLen > 0 && pathLen < _countof(hookPath)) ? _tcsrchr(hookPath, '\\') : NULL;
	size_t dirLen = (lastSlash != NULL) ? (size_t)(lastSlash - hookPath) + 1 : 0;
	if (lastSlash == NULL || dirLen + _countof(HOOK_DLL) > _countof(hookPath))
	{
		MessageBox(0, "Could not determine the folder of MoveToDesktop!", TITLE, MB_OK | MB_ICONERROR);
		return 1;
	}
	_tcscpy_s(hookPath + dirLen, _countof(hookPath) - dirLen, HOOK_DLL);

	Log("Reading Ini");
	TCHAR iniFile[MAX_PATH] = { 0 };
	ExpandEnvironmentStrings(INIFILE, iniFile, _countof(iniFile));
	TCHAR MutexName[MAX_HOTKEY_SIZE] = { 0 };
	INT MutexNameSize;
	
#ifdef _WIN64
	MutexNameSize = GetPrivateProfileString("Advanced", "Mutex_x64", MUTEX_NAME, MutexName, 40, iniFile);
#else
	MutexNameSize = GetPrivateProfileString("Advanced", "Mutex_x86", MUTEX_NAME, MutexName, 40, iniFile);
#endif
	SECURITY_ATTRIBUTES sa = { sizeof(sa) };
	SECURITY_DESCRIPTOR SD;
	InitializeSecurityDescriptor(&SD, SECURITY_DESCRIPTOR_REVISION);
	SetSecurityDescriptorDacl(&SD, TRUE, NULL, FALSE);
	sa.lpSecurityDescriptor = &SD;
	// ensure that only one instance is running (but don't fail if the test fails)
	HANDLE mutex = CreateMutex(&sa, FALSE, MutexName);

	if (mutex != NULL && GetLastError() == ERROR_ALREADY_EXISTS)
	{
		MessageBox(0, "MoveToDesktop is already running!", TITLE, MB_OK | MB_ICONERROR);
		return 1;
	}

	DWORD error;
	HMODULE library;
	// load the hook library
	if ((library = LoadLibrary(hookPath)) == NULL)
	{
		error = GetLastError();
		char buffer[MAX_PATH + 64] = "";
		sprintf_s(buffer, sizeof(buffer), "Could not load hook!\n%s\nErrorCode: %d", hookPath, error);
		MessageBox(0, buffer, TITLE, MB_OK | MB_ICONERROR);
		return error;
	}
	HWND runnerWindow = CreateRunnerWindow(instance);
	if (runnerWindow == NULL)
	{
		error = GetLastError();
		char buffer[128] = "";
		sprintf_s(buffer, sizeof(buffer), "Could not create the runner window!\nErrorCode: %lu", error);
		MessageBox(0, buffer, TITLE, MB_OK | MB_ICONERROR);
		FreeLibrary(library);
		return error;
	}
	try
	{
		HOOKPROC cbtProc;
		HHOOK cbtHook;

		if ((cbtProc = (HOOKPROC)GetProcAddress(library, "CBTProc")) == NULL)
		{
			error = GetLastError();
			throw "Could not find CBTProc in hook!";
		}
		if ((cbtHook = SetWindowsHookExA(WH_CBT, cbtProc, library, 0)) == NULL)
		{
			error = GetLastError();
			throw HookError("WH_CBT", error);
		}
		// Other windows get the hook when they are activated (clicking a title bar activates it).
		WakeThreadOf(GetForegroundWindow());

		try
		{
			#ifndef _WIN64
				BOOL bGotLeftHotKey = FALSE;
				BOOL bGotRightHotKey = FALSE;
				
				TCHAR MoveLeftKey[MAX_HOTKEY_SIZE] = { 0 };
				TCHAR MoveRightKey[MAX_HOTKEY_SIZE] = { 0 };
				
				INT MoveLeftKeySize = GetPrivateProfileString("HotKeys", "MoveLeft", "WIN+ALT+LEFT", MoveLeftKey, MAX_HOTKEY_SIZE, iniFile);
				INT MoveRightKeySize = GetPrivateProfileString("HotKeys", "MoveRight", "WIN+ALT+RIGHT", MoveRightKey, MAX_HOTKEY_SIZE, iniFile);
				INT MoveLeftKeyModifiers = 0;
				INT MoveRightKeyModifiers = 0;
				INT MoveLeftKeyCode = 0;
				INT MoveRightKeyCode = 0;
				bGotLeftHotKey = GetHotKey(MoveLeftKey, MoveLeftKeySize, &MoveLeftKeyModifiers, &MoveLeftKeyCode);
				bGotRightHotKey = GetHotKey(MoveRightKey, MoveRightKeySize, &MoveRightKeyModifiers, &MoveRightKeyCode);

				// A hotkey that can't be registered (usually because another program already
				// uses it) is not fatal: the hooks don't depend on it, so keep running.
				char hotKeyErrors[1024] = "";
				if (bGotLeftHotKey)
				{
					Log("Ini: MoveLeft Modifiers=%d, Key=%d", MoveLeftKeyModifiers, MoveLeftKeyCode);
					if (!RegisterHotKey(NULL, MOVETOMENU_LEFT, MoveLeftKeyModifiers| MOD_NOREPEAT, MoveLeftKeyCode))
					{
						AppendHotKeyError(hotKeyErrors, sizeof(hotKeyErrors), "Move left", MoveLeftKey, GetLastError());
						bGotLeftHotKey = FALSE;
					}
				}

				if (bGotRightHotKey)
				{
					Log("Ini: MoveRight Modifiers=%d, Key=%d", MoveRightKeyModifiers, MoveRightKeyCode);
					if (!RegisterHotKey(NULL, MOVETOMENU_RIGHT, MoveRightKeyModifiers | MOD_NOREPEAT, MoveRightKeyCode))
					{
						AppendHotKeyError(hotKeyErrors, sizeof(hotKeyErrors), "Move right", MoveRightKey, GetLastError());
						bGotRightHotKey = FALSE;
					}
				}

				// Switching desktops like Alt+Tab switches windows. The runner does it itself; the
				// hook isn't involved.
				BOOL bGotCycleHotKey = FALSE;
				BOOL bGotCycleBackHotKey = FALSE;
				TCHAR CycleKey[MAX_HOTKEY_SIZE] = { 0 };
				INT CycleKeySize = GetPrivateProfileString("HotKeys", "CycleDesktops", "CTRL+TAB", CycleKey, MAX_HOTKEY_SIZE, iniFile);
				INT CycleKeyModifiers = 0;
				INT CycleKeyCode = 0;
				if (GetHotKey(CycleKey, CycleKeySize, &CycleKeyModifiers, &CycleKeyCode))
				{
					Log("Ini: CycleDesktops Modifiers=%d, Key=%d", CycleKeyModifiers, CycleKeyCode);
					bGotCycleHotKey = RegisterHotKey(NULL, HOTKEY_CYCLE_DESKTOPS, CycleKeyModifiers | MOD_NOREPEAT, CycleKeyCode);
					if (!bGotCycleHotKey)
					{
						AppendHotKeyError(hotKeyErrors, sizeof(hotKeyErrors), "Cycle desktops", CycleKey, GetLastError());
					}
					// With Shift it goes the other way, like Alt+Shift+Tab. Optional, so no warning
					// if another program has it.
					else if ((CycleKeyModifiers & MOD_SHIFT) == 0)
					{
						bGotCycleBackHotKey = RegisterHotKey(NULL, HOTKEY_CYCLE_DESKTOPS_BACK, CycleKeyModifiers | MOD_SHIFT | MOD_NOREPEAT, CycleKeyCode);
					}
					if (bGotCycleHotKey)
					{
						DesktopCyclerStart();
					}
				}

				if (hotKeyErrors[0] != '\0')
				{
					ShowHotKeyWarning(hotKeyErrors);
				}
			#endif

			try
			{
				MSG msg;
				BOOL ret;

				// pump the messages until the end of the session
				while ((ret = GetMessage(&msg, NULL, 0, 0)) != 0)
				{
					if (ret == -1)
					{
						return GetLastError();
					}
					if (msg.message == WM_HOTKEY)
					{
						if (msg.wParam == MOVETOMENU_LEFT || msg.wParam == MOVETOMENU_RIGHT)
						{
							PostCommandToForegroundWindow(msg.wParam);
						}
						#ifndef _WIN64
						else if (msg.wParam == HOTKEY_CYCLE_DESKTOPS || msg.wParam == HOTKEY_CYCLE_DESKTOPS_BACK)
						{
							DesktopCyclerStep(msg.wParam == HOTKEY_CYCLE_DESKTOPS_BACK, CycleKeyModifiers);
						}
						#endif
					}
					TranslateMessage(&msg);
					DispatchMessage(&msg);
				}
			}
			catch(char *buffer)
			{
				MessageBox(0, buffer, TITLE, MB_OK | MB_ICONERROR);
			}
			#ifndef _WIN64
				if (bGotLeftHotKey)
					UnregisterHotKey(NULL, MOVETOMENU_LEFT);
				if (bGotRightHotKey)
					UnregisterHotKey(NULL, MOVETOMENU_RIGHT);
				if (bGotCycleHotKey)
					UnregisterHotKey(NULL, HOTKEY_CYCLE_DESKTOPS);
				if (bGotCycleBackHotKey)
					UnregisterHotKey(NULL, HOTKEY_CYCLE_DESKTOPS_BACK);
				DesktopCyclerStop();
			#endif
		}
		catch (char *buffer)
		{
			MessageBox(0, buffer, TITLE, MB_OK | MB_ICONERROR);
		}
		UnhookWindowsHookEx(cbtHook);
	}
	catch (char *buffer)
	{
		MessageBox(0, buffer, TITLE, MB_OK | MB_ICONERROR);
	}

	// The global hook is gone. The hooks inside other programs remove themselves when they see that
	// this window is gone; get the programs to handle a message now, so they unload the hook DLL.
	DestroyWindow(runnerWindow);
	WakeAllThreads();

	FreeLibrary(library);

	ReleaseMutex(mutex);

	// return success
	return ERROR_SUCCESS;
}
