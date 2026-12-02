<p align="center"><img src="docs/images/icon.png" width="96" alt="MoveToDesktop icon: two overlapping desktops with an arrow"></p>

MoveToDesktop
=============
Adds **Move To** to the window menu, so you can move any window to another virtual desktop by right-clicking its title bar.

<p align="center"><img src="docs/images/menu.png" width="614" alt="A window's title bar menu with Move To open, listing Desktop 1 (checked), Desktop 2, Desktop 3 and New Desktop"></p>

This is an updated fork of [Eun/MoveToDesktop](https://github.com/Eun/MoveToDesktop) by Tobias Salzmann. The original works on Windows 10 but not on Windows 11. This version works on Windows 11 24H2 and later (tested on 26H2, build 26300) and on Windows 10 version 1607 and later.

Usage
=====
* Right-click a window's title bar, choose **Move To**, then a desktop or **New Desktop**. <kbd>Alt</kbd>+<kbd>Space</kbd> opens the same menu. The current desktop has a check mark.
* <kbd>Win</kbd>+<kbd>Alt</kbd>+<kbd>Left</kbd> or <kbd>Right</kbd> moves the active window to the desktop on its left or right. You can choose other keys in the [settings](#settings).
* <kbd>Ctrl</kbd>+<kbd>Tab</kbd> switches desktops the way <kbd>Alt</kbd>+<kbd>Tab</kbd> switches windows. Press it once to go back to the desktop you used last. Keep <kbd>Ctrl</kbd> held and press <kbd>Tab</kbd> again to go further back through the desktops you used recently, and let go of <kbd>Ctrl</kbd> on the one you want. <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>Tab</kbd> goes the other way. The window you used last on that desktop gets the focus.

While MoveToDesktop runs, <kbd>Ctrl</kbd>+<kbd>Tab</kbd> and <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>Tab</kbd> no longer reach other apps, so they don't switch tabs in web browsers or editors. If you need them there, choose other keys under **Hotkey Cycle Desktops** in the [settings](#settings), or **None** to turn it off.

Apps that draw their own title bar, such as web browsers, may show their own menu when you right-click it. Try <kbd>Alt</kbd>+<kbd>Space</kbd> in those.

Installation
============
1. Build MoveToDesktop (see [Building](#building)). This creates the folder `dist\MoveToDesktop`.
2. Copy that `MoveToDesktop` folder to `C:\Program Files`.
3. Run `MoveToDesktop.exe`. The first time, it opens its settings window. After that it starts in the notification area: click its icon there to open the settings, or right-click it for **Open MoveToDesktop** and **Exit**.

Minimizing the settings window keeps MoveToDesktop running in the notification area. Closing the window exits MoveToDesktop.

Keep the files of the folder together. `MoveToDesktop.exe` starts `MoveToDesktop.x86.exe` and `MoveToDesktop.x64.exe` from the same folder, and those load their hook DLLs (`hook.x86.<id>.dll` and `hook.x64.<id>.dll`) from it.

> **Apps running as administrator**
> To move the windows of apps that run as administrator, MoveToDesktop must run as administrator too. **Install Scheduled Task** in the settings window starts it as administrator when you sign in.
> Only do this with MoveToDesktop in `C:\Program Files`. In a folder you can change without admin rights, such as Downloads, any program could replace its files and so gain admin rights. MoveToDesktop warns you if you try.

Updating
========
1. Right-click the MoveToDesktop icon in the notification area and choose **Exit**.
2. Copy the new `MoveToDesktop` folder over the installed one.
3. Start `MoveToDesktop.exe` again.

Each build names its hook DLLs after their content, so a new build adds its own instead of replacing the old ones. Other programs can keep an old hook DLL loaded for a while, and a new DLL under the same name would crash them. Delete the old `hook.*.dll` files once Windows no longer says they're in use (after a restart at the latest).

Uninstalling
============
1. If you installed the scheduled task, click **Remove Scheduled Task** in the settings window.
2. Right-click the MoveToDesktop icon in the notification area and choose **Exit**.
3. Delete the `MoveToDesktop` folder, and `MoveToDesktop.ini` from `%AppData%`.

When it exits, MoveToDesktop removes its hook from the other programs, so you can usually delete the folder right away. A program that Windows has suspended keeps the hook until it resumes. If Windows says the folder is in use, sign out or restart and try again.

Settings
========
<p align="center"><img src="docs/images/settings.png" width="464" alt="The MoveToDesktop settings window with the default settings"></p>

* **Hotkey Left** / **Hotkey Right**: up to three modifiers (WIN, CTRL, ALT, SHIFT) and a key, picked in any order. If Windows or another program already uses a hotkey, MoveToDesktop tells you and keeps running without it.
* **Hotkey Cycle Desktops**: the keys that switch desktops like Alt+Tab (<kbd>Ctrl</kbd>+<kbd>Tab</kbd> by default, see [Usage](#usage)). Holding its modifiers keeps the round going. The same keys with <kbd>Shift</kbd> go the other way.
* **Switch desktop after move**: go to the desktop the window was moved to.
* **Create new desktops on move**: pressing the Hotkey Right keys on the last desktop creates a new desktop for the window.
* **Remove empty Desktops**: remove the desktop a window was moved away from when no windows are left on it.
* **Hide tray icon**: don't show MoveToDesktop in the notification area. Minimizing then keeps it in the taskbar.
* **Install Scheduled Task**: start MoveToDesktop as administrator when you sign in (see [Apps running as administrator](#installation)).
* **Apply**: restart MoveToDesktop's hotkeys and hook with the new settings.

The settings are saved in `%AppData%\MoveToDesktop.ini`. You can also edit that file. [MoveToDesktop.ini](MoveToDesktop.ini) describes the options, and [help/keys.md](help/keys.md) lists the key names. Leave a hotkey empty to turn it off. After editing the file, click **Apply** or restart MoveToDesktop.

How it works
============
```mermaid
flowchart LR
    app["MoveToDesktop.exe<br/>settings window and tray icon"]
    x64["MoveToDesktop.x64.exe"]
    x86["MoveToDesktop.x86.exe<br/>also registers the hotkeys"]
    apps64["64-bit apps<br/>with hook.x64.dll"]
    apps32["32-bit apps<br/>with hook.x86.dll"]
    app -->|starts| x64
    app -->|starts| x86
    x64 -->|hook| apps64
    x86 -->|hook| apps32
```

Each runner installs a global hook that Windows calls only for rare events, such as a window being activated. Windows then loads the hook DLL into that app, and the hook starts watching the messages of the thread that owns the window. It adds **Move To** to the window menu when the menu opens, and moves the window when you pick a desktop or press a hotkey, using Windows' internal virtual desktop interfaces. Other apps' messages aren't watched, so they aren't slowed down. When MoveToDesktop exits, the runners remove their hooks and get the apps to unload the DLL.

**Hotkey Cycle Desktops** doesn't need the hook. `MoveToDesktop.x86.exe` switches the desktops itself through the same Windows interfaces, then focuses the front window of the new desktop. To know which desktops you used recently, it asks Windows to tell it when another window becomes active, which doesn't load anything into other apps.

Troubleshooting
===============
**There's no Move To in an app's menu.** Apps that draw their own title bar may show their own menu; try <kbd>Alt</kbd>+<kbd>Space</kbd>. Apps that run as administrator need MoveToDesktop to run as administrator too (see [Installation](#installation)). Some apps, such as Firefox, refuse to load other programs' DLLs, so MoveToDesktop can't add its menu to them or move them with the hotkeys.

**"Error on calling SetWindowsHookEx ... ErrorCode: 126" when MoveToDesktop starts.** Windows' list of hook DLLs is full, usually because other programs still hold old ones. Restart Windows.

**Move To stopped appearing after a Windows update.** MoveToDesktop uses undocumented Windows interfaces for virtual desktops, and Microsoft changes them between Windows releases. The interface definitions in [Hook/VirtualDesktops.h](Hook/VirtualDesktops.h) then need updating for the new release.

Building
========
You can work in **Visual Studio 2026** or **VS Code**. Either way, the compilers come from Visual Studio 2026 or, if you use VS Code, the free [Build Tools for Visual Studio 2026](https://visualstudio.microsoft.com/downloads/). Install them with:
* the **Desktop development with C++** workload (MSVC v145 and a Windows 11 SDK)
* the **.NET Framework 4.8 targeting pack**

Then run build.ps1 from a terminal in the repository folder (in VS Code: **Terminal > New Terminal**):

```powershell
powershell -ExecutionPolicy Bypass -File build.ps1
```

The app is written to `dist\MoveToDesktop`, and a zip of it to `dist\MoveToDesktop.zip`.

The parts depend on each other, so build.ps1 builds them in order: `hook.dll` for Win32 and x64, which it names after their content (such as `hook.x64.1a2b3c4d.dll`, see [Updating](#updating)), then the runners, which load the DLL by that name, then the settings app, which copies them all next to `MoveToDesktop.exe`. Building the solution in Visual Studio without build.ps1 uses the plain names `hook.x86.dll` and `hook.x64.dll`, which is fine for development. In VS Code, the C/C++ and C# extensions help with editing but aren't needed to build.

The app icon is drawn by [tools/make-icon.ps1](tools/make-icon.ps1), which writes `MoveToDesktop\Resources\icon.ico`.

Changelog
=========
1.7:
* Windows 11 24H2 and later (tested on 26H2, build 26300)
* New hotkey to switch desktops like Alt+Tab switches windows, <kbd>Ctrl</kbd>+<kbd>Tab</kbd> by default
* Fix web browsers, File Explorer and other apps slowing down while MoveToDesktop runs. The hook used to see every message of every app, and in apps that refuse to load it (such as Firefox) or can't read it (sandboxed processes), Windows tried to load it again for each message. It now starts only for the windows you use.
* Each build's hook DLLs have their own file names, so updating MoveToDesktop while other programs still hold the old DLL no longer crashes them
* MoveToDesktop no longer copies its runners and hook into `%TEMP%`. It runs them from its own folder, so they can't be swapped by other programs while it runs as administrator.
* Fix apps hanging when they exit after the menu was used
* Fix **Move To** doing nothing in some apps, such as File Explorer and Notepad
* Closing MoveToDesktop removes its hook from the other programs right away, so its folder isn't left in use
* A hotkey that another program already uses no longer stops MoveToDesktop: it shows a warning and keeps running
* Hotkeys: a modifier picked after the key is no longer dropped, and a turned-off hotkey shows as **None**
* Explain error 126 at startup (Windows' list of hook DLLs is full)
* Warn before installing the administrator startup task outside `C:\Program Files`
* The settings window shows the default hotkeys and the "Create new desktops on move" default correctly
* Builds with Visual Studio 2026 or its Build Tools (also from VS Code); new build.ps1
* Removed unused code, the import disguise in the runner, and support for the 2015 Windows 10 releases (before 1607)
* New icon, also on the executables
* The tray icon has a menu with **Open MoveToDesktop** and **Exit**
* With the tray icon turned off ("Hide tray icon", formerly "Hide in Tray"), minimizing keeps MoveToDesktop in the taskbar instead of hiding it with no way back. The setting takes effect right away.
* After the first run, MoveToDesktop starts in the background instead of opening its settings window every time

1.4:
* Update for Windows 10 Anniversary (14393)

1.3:
* Delete empty desktops
* Bugfix Issue #8
* No Redistributable needed anymore #12
* Setting for new Desktops #10

1.2:
* Configurable Hotkeys
* Mutex bugfix

1.1:
* Hotkey
* Keyboard accelerators
* Switch desktop after move
* Settings Ini File

1.0:
* Release

License
=======
GNU General Public License, version 2 or later. See [LICENSE](LICENSE).
Original work Copyright (C) 2015-2016 Tobias Salzmann.
