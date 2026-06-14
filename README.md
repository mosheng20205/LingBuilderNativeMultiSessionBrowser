# LingBuilder Native Multi-Session Browser

LingBuilder Native Multi-Session Browser is a standalone C++ / Win64 native HWND desktop client for running multiple isolated WebView2 browser sessions.

This repository contains the generated native browser client source code. It is not a WPF shell and it is not embedded inside the LingBuilder IDE.

## Features

- Standalone Win64(x64) Windows executable.
- Native Win32 / HWND self-drawn dark UI.
- Real WebView2 browser hosts through `cnbrowser.dll`.
- One browser host per session, with independent profile directories.
- Manual browser startup: sessions do not create WebView2 instances until opened.
- Session list persistence under `%LOCALAPPDATA%\LingBuilder\NativeMultiSessionBrowser`.
- Cookie import/export using browser-style JSON arrays.
- Cookie snapshot restore after closing and reopening a session.
- Full session package export/import:
  - `manifest.json`
  - `sessions.json`
  - `cookies/*.json`
- Collapsible session sidebar with `Ctrl+B`.
- Session actions: open, close, rename, move up/down, pin to top, move to bottom, delete with confirmation.

## Runtime Layout

The app depends on the LingBuilder browser runtime:

- `cnbrowser.dll`
- `cnbrowser.lib`
- `cnbrowser.h`

The Release folder for running the app should contain at least:

```text
LingBuilderNativeMultiSessionBrowser.exe
cnbrowser.dll
welcome.html
```

The app stores user data outside the executable folder:

```text
%LOCALAPPDATA%\LingBuilder\NativeMultiSessionBrowser
```

That folder contains session metadata, profile directories, and cookie snapshots. Copying the three runtime files to another computer copies the program, but not the current login state. Use the built-in session package export/import to migrate sessions and cookies.

## UI Architecture

### Left Session List

The left session list is a self-drawn region inside the main window HWND.

- Each session card is not a separate HWND.
- Cards, card buttons, status dots, hover states, selected borders, and the scrollbar are drawn in `WM_PAINT`.
- Hit testing is done by `HitTest` and `HitTestCardButtonOnly`.
- This behaves like a prototype `SessionListControl`, but it has not yet been extracted into a standalone `cnui` component.

### Right Browser Container

The right browser area uses a real native `BrowserHost HWND`.

- `BrowserHost` is created by `cnbrowser.dll`.
- The browser engine is WebView2.
- Main calls include:
  - `CnBrowser_CreateHost`
  - `CnBrowser_SetBounds`
  - `CnBrowser_SetVisible`
  - `CnBrowser_DestroyHost`

### Browser Switching

Each session owns a `CnBrowserHost* host`.

- Opening a session creates its independent WebView2 host if it does not already exist.
- Switching sessions marks one session active and hides the other hosts.
- `LayoutBrowsers()` updates all browser host bounds and visibility.
- This is not browser tab switching. It is multiple real browser HWNDs sharing one visible browser area.

## Build

Requirements:

- Windows 10/11 x64
- Visual Studio 2022 Build Tools with MSVC
- CMake 3.20+
- Microsoft Edge WebView2 Runtime
- LingBuilder `cnbrowser` runtime headers and Win64 library/DLL

Configure and build:

```powershell
cmake -S . -B build/win64-release -A x64 `
  -DCNBROWSER_INCLUDE_DIR=T:\github\LingBuilder\src\Runtime\cnbrowser\include `
  -DCNBROWSER_LIB=T:\github\LingBuilder\runtime\win64\cnbrowser.lib `
  -DCNBROWSER_DLL=T:\github\LingBuilder\runtime\win64\cnbrowser.dll

cmake --build build/win64-release --config Release
```

Output:

```text
build\win64-release\Release\LingBuilderNativeMultiSessionBrowser.exe
```

## Cookie Format

Cookie JSON import/export uses an array of objects:

```json
[
  {
    "domain": "www.baidu.com",
    "expirationDate": 1782278457,
    "hostOnly": true,
    "httpOnly": false,
    "name": "BD_UPN",
    "path": "/",
    "sameSite": null,
    "secure": false,
    "session": false,
    "storeId": null,
    "value": "12314753"
  }
]
```

`name` and `value` are preserved as strings.

## Session Package

The current session package format is a `.lbsession` directory package, not a single zip file.

Example:

```text
MySessions.lbsession/
|-- manifest.json
|-- sessions.json
`-- cookies/
    |-- profile-1.json
    `-- profile-2.json
```

Future work can wrap this directory format into a single `.lbsessionzip` file.

## Notes

- The project is intended for Win64(x64). Do not confuse CMake `WIN32` GUI subsystem with the Visual Studio `Win32` x86 platform.
- The UI is DPI-aware and uses Per-Monitor DPI Awareness V2.
- The application is Chinese-first in visible UI text.
- Browser automation should use WebView2/DOM/script channels rather than simulated mouse and keyboard input.
