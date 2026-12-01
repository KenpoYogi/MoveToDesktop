MoveToDesktop
=============
Adds **Move To** to the window menu, so you can move any window to another virtual desktop by right-clicking its title bar.

![](https://raw.githubusercontent.com/Eun/MoveToDesktop/res/screenshot1.png)

This is an updated fork of [Eun/MoveToDesktop](https://github.com/Eun/MoveToDesktop) by Tobias Salzmann. The original works on Windows 10 but not on Windows 11. This version works on Windows 11 24H2 and later (tested on 26H2, build 26300) and on Windows 10 version 1607 and later.

Usage
=====
* Right-click a window's title bar, choose **Move To**, then a desktop or **New Desktop**. <kbd>Alt</kbd>+<kbd>Space</kbd> opens the same menu.
* <kbd>Win</kbd>+<kbd>Alt</kbd>+<kbd>Left</kbd> or <kbd>Right</kbd> moves the active window to the desktop on its left or right.

Apps that draw their own title bar, such as web browsers, may show their own menu when you right-click it. Try <kbd>Alt</kbd>+<kbd>Space</kbd> in those.

Installation
============
1. Build MoveToDesktop (see [Building](#building)). This creates the folder `dist\MoveToDesktop`.
2. Copy that `MoveToDesktop` folder to `C:\Program Files`.
3. Run `MoveToDesktop.exe`. It shows its settings window the first time and then runs in the notification area. Click its icon there to open the settings; right-click it to exit.

Keep the files of the folder together. `MoveToDesktop.exe` starts `MoveToDesktop.x86.exe` and `MoveToDesktop.x64.exe` from the same folder, and those load `hook.x86.dll` and `hook.x64.dll` from it.

> **Apps running as administrator**
> To move the windows of apps that run as administrator, MoveToDesktop must run as administrator too. **Install Scheduled Task** in the settings window starts it as administrator when you sign in.
> Only do this with MoveToDesktop in `C:\Program Files`. In a folder you can change without admin rights, such as Downloads, any program could replace its files and so gain admin rights. MoveToDesktop warns you if you try.

Settings
========
Change the settings in the settings window, or place [MoveToDesktop.ini](MoveToDesktop.ini) in `%AppData%` and edit it. Restart MoveToDesktop (or click **Apply**) after changing settings.

Building
========
You need Visual Studio 2026 or the Build Tools for Visual Studio 2026, with:
* the **Desktop development with C++** workload (MSVC v145 and a Windows 11 SDK)
* the **.NET Framework 4.8 targeting pack**

Then run:

```powershell
powershell -ExecutionPolicy Bypass -File build.ps1
```

The app is written to `dist\MoveToDesktop`, and a zip of it to `dist\MoveToDesktop.zip`.

The parts depend on each other, so build.ps1 builds them in order: `hook.dll` and the runner for Win32 and x64, then the settings app, which copies them next to `MoveToDesktop.exe`.

The app icon is drawn by [tools/make-icon.ps1](tools/make-icon.ps1), which writes `MoveToDesktop\Resources\icon.ico`.

After a Windows update
======================
MoveToDesktop uses undocumented Windows interfaces for virtual desktops, and Microsoft changes them between Windows releases. If **Move To** stops appearing after an update, the interface definitions in [Hook/VirtualDesktops.h](Hook/VirtualDesktops.h) need updating for the new release.

Changelog
=========
1.7:
* Windows 11 24H2 and later (tested on 26H2, build 26300)
* MoveToDesktop no longer copies its runners and hook into `%TEMP%`. It runs them from its own folder, so they can't be swapped by other programs while it runs as administrator.
* Fix apps hanging when they exit after the menu was used
* A hotkey that another program already uses no longer stops MoveToDesktop: it shows a warning and keeps running
* Warn before installing the administrator startup task outside `C:\Program Files`
* The settings window shows the default hotkeys and the "Create new desktops on move" default correctly
* Builds with Visual Studio 2026; new build.ps1
* Removed unused code, the import disguise in the runner, and support for the 2015 Windows 10 releases (before 1607)
* New icon, also on the executables
* The tray icon has a menu with **Open** and **Exit**
* With the tray icon turned off ("Hide tray icon", formerly "Hide in Tray"), minimizing keeps MoveToDesktop in the taskbar instead of hiding it with no way back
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
