# CtrlDeploy.dll

**English** | [简体中文](README.zh-CN.md)

An extension DLL for Yuri's Revenge 1.001 + Syringe.

It lets **any vehicle with `DeploysInto=`** (MCVs and friends) be sent to a chosen cell with
**Alt + Left Click**: the vehicle drives to that cell and deploys into its building
(the building type comes from `DeploysInto`).

Works alongside **Ares 3.0p1**, **Phobos v0.5-alpha2** and **Kratos**, and never modifies
game files.

The feature is **off by default**: add `AllowCtrlDeploy=yes` to the unit's section in your own
rules file and only that unit responds to Alt + Left Click. Units without the key behave exactly
as they did before the DLL was installed.

---

## Installation

1. Close the game.
2. Copy `CtrlDeploy.dll` into the game root folder (next to `gamemd.exe`, `Phobos.dll`, `Ares.dll`):

   ```
   D:\Games\Yuri's Revenge\CtrlDeploy.dll
   ```

3. Launch the game through Syringe as usual. Syringe scans DLLs carrying a `.syhks00` section,
   so no extra configuration is needed.
4. Once loaded, `CtrlDeploy.log` appears in the game folder.

To uninstall, delete `CtrlDeploy.dll`; nothing else is touched.

---

## Options (all off by default)

Add these to the unit's section in a rules file:

```ini
[AMCV]
AllowCtrlDeploy=yes
AllowCtrlDeploy.ShowBuilding=yes
AllowCtrlDeploy.ShowBuildingPlace=no
AllowCtrlDeploy.Translucency=75
AllowCtrlDeploy.AutoDeploy=yes
AllowCtrlDeploy.AutoDeployDelay=60
AllowCtrlDeploy.AutoDeployOnce=no
AllowCtrlDeploy.DeployOnArrive=no
AllowCtrlDeploy.RadialIndicator=no
AllowCtrlDeploy.RadialIndicatorRadius=5
AllowCtrlDeploy.DeployKey=alt
```

| Key | Default | Description |
| --- | --- | --- |
| `AllowCtrlDeploy` | `no` | Enables `DeployKey` + Left Click pathing for this unit: it drives to the cell but does **not** deploy on arrival (see `DeployOnArrive`). Can be set on the unit section or, for buildings that can pack up, on the building section; if the building section has no key, the configuration of the vehicle it unpacks into is used |
| `AllowCtrlDeploy.ShowBuilding` | `no` | While the trigger key is held, draw a ghost preview of the finished building at the mouse cursor |
| `AllowCtrlDeploy.ShowBuildingPlace` | `no` | Also draw the foundation cells in the preview (requires `ShowBuilding=yes`). Uses the stock `PLACE.SHP`: buildable cells green, blocked cells red |
| `AllowCtrlDeploy.Translucency` | `75` | Preview translucency, `0` / `25` / `50` / `75`, same meaning as Phobos' `PlacementPreview.Translucency` |
| `AllowCtrlDeploy.AutoDeploy` | `no` | Deploy automatically while the unit is idle (no move destination, no attack target, sitting on the same cell) |
| `AllowCtrlDeploy.AutoDeployDelay` | `60` | How many logic frames of idling before auto-deploy; 60 frames ≈ 4 seconds; valid range 1–3600 |
| `AllowCtrlDeploy.AutoDeployOnce` | `no` | Auto-deploy only once: after a successful `AutoDeploy`, that unit (and the new unit created when it packs up) no longer auto-deploys. Completely independent of `DeployOnArrive` |
| `AllowCtrlDeploy.DeployOnArrive` | `no` | Deploy on arrival: deploy as soon as the unit reaches the Alt-clicked cell. Works on its own (no `AllowCtrlDeploy=yes` needed) and is unrelated to `AutoDeploy`'s idle detection |
| `AllowCtrlDeploy.RadialIndicator` | `no` | Draw a ground circle centred on the mouse cell while previewing |
| `AllowCtrlDeploy.RadialIndicatorRadius` | `0` | Circle radius in cells; `0` uses the long side of the building foundation |
| `AllowCtrlDeploy.DeployKey` | `alt` | Trigger key: `ctrl` / `alt` / `shift`, or a raw VK number (`17` = Ctrl, `18` = Alt, `16` = Shift). Set on a unit section to override only that unit; otherwise the global default is used |

Global default trigger key (add a section to any scanned ini):

```ini
[AllowCtrlDeploy]
DeployKey=alt
```

This makes `alt` the default for every unit; a unit section can then override it individually.

- Booleans accept `yes` / `true` / `1` (case-insensitive).
- The preview snaps to whole cells and is anchored on the top-left cell of the building foundation,
  so the previewed footprint matches the real one after deployment.
- `AutoDeploy` only applies to the current player's units; AI units never deploy because of it.
  Each trigger writes `[autodeploy]` to the log.
- `AutoDeployDelay` is per unit, defaults to 60 frames (≈ 4 seconds), valid range 1–3600.
- The four switches each own one behaviour and never control each other:
  `AllowCtrlDeploy=yes` = "can be sent to a clicked cell"; `AutoDeploy=yes` = "deploy when idle";
  `DeployOnArrive=yes` = "deploy when the destination is reached"; `AutoDeployOnce=yes` = "auto-deploy
  only once". With only `AllowCtrlDeploy=yes` the unit drives to the cell and stops;
  add `DeployOnArrive=yes` to deploy there; `AutoDeployOnce` only affects `AutoDeploy`, so
  `AutoDeploy=yes` + `AutoDeployOnce=yes` means "deploy once when idle, never again after packing".
- `DeployKey` decides which key must be held while clicking the ground; default `alt`.
  Writing `DeployKey=ctrl` collides with the game's native Ctrl + Left Click (force attack):
  the DLL intercepts the message before the game sees it, but clicks on a unit/building are still
  left to the original attack logic (the `pTarget` check in `HandleDeployClick`). The default `alt`
  does not conflict with any native binding.
- `ShowBuildingPlace` is a sub-feature of `ShowBuilding`: cells are only drawn when both keys are
  `yes`. It draws the stock `PLACE.SHP` (`frame 0` = buildable/green, `frame SlopeIndex+2` =
  blocked/red).
- Cell buildability is checked per cell: building occupation (`OccupationFlags & 0x80`) →
  unit/infantry/aircraft (`FirstObject` chain) → terrain objects such as trees and rocks → overlays
  such as ore and roads → water / rock / wall → slopes. Only a cell that passes all of them is green.
- `RadialIndicator` is off by default; when enabled it draws a ground circle centred on the mouse
  cell, radius in cells from `RadialIndicatorRadius` (`0` = long side of the foundation).
- Missing key or `no`: the unit is completely unaffected.
- The DLL scans every `*.ini` in the game root and one level of subdirectories
  (`rulesmd.ini` / `rules.ini` first), so keys placed in Ares `[#include]` files are found too.
  It only reads; rules files are never written.

---

## Usage

1. Select a vehicle that has `DeploysInto` (an MCV, for example).
2. Hold **Alt** and left-click the ground cell where you want it.
3. The vehicle drives there and deploys on arrival.

Already deployed buildings can be relocated the same way:

1. Select a building that was deployed from a vehicle with `AllowCtrlDeploy=yes`.
2. Hold **Alt** and left-click the new ground position.
3. The building packs up into its vehicle through the normal game flow, the vehicle drives to the
   target cell and deploys again on arrival.

Behaviour details:

- **The option must be enabled first**: add `AllowCtrlDeploy=yes` (see above); default is off.
  No weapon is needed on the vehicle.
- Building relocation requires that the building has `UndeploysInto` and that the vehicle it
  unpacks into has `AllowCtrlDeploy=yes`. The vehicle's setting is what matters, not the building's.
- While a building is selected and Alt is held, `ShowBuilding` / `ShowBuildingPlace` /
  `Translucency` / `RadialIndicator` / `RadialIndicatorRadius` all work for it as well
  (the preview shows how it will look after unpacking and deploying again).
- Relocation uses the stock pack-up/sell flow (`Sell`), so it costs money and plays the normal
  animation; buildings still under construction or being sold are skipped.
- Mouse messages are not swallowed: the click is passed to the game first and the DLL only adds a
  move order afterwards, so native Ctrl behaviour (groups, force attack, drag selection) is untouched.
- One click moves **one** selected vehicle (the first eligible one in the selection list).
  Select and click again for more.
- If the order gets overridden (right-click, counter-attack while being shot), the DLL periodically
  re-issues the move order and pulls the vehicle back to the target cell.
- The target cell must be buildable; if not, `TryToDeploy()` fails, the log records
  `[deploy] ... result=false`, and the vehicle stays where it is.
- Clicking enemy units or buildings does nothing (the game's own attack logic handles it).
- Clicks on the sidebar / UI are ignored (`ProcessClickCoords` returns false).
- Relocation writes `[click] building=... undeploy -> cell=(x, y)` and
  `[undeploy] unit=... spawned, deploy at cell=(x, y)` to the log.

---

## Log

`CtrlDeploy.log` sits next to the DLL and is rewritten on every launch. Key events:

| Line | Meaning |
| --- | --- |
| `[boot]` | DLL initialised, with build date |
| `[switch] UNIT AllowCtrlDeploy=... ShowBuilding=... ShowBuildingPlace=... AutoDeploy=... Delay=N Radial=... Radius=N Translucency=NN` | Result of the first query for a unit (cached afterwards) |
| `[autodeploy] unit=ID idle at (x, y), deployed` | Idle auto-deploy triggered |
| `[boot] wndproc hooked hwnd=...` | Game window procedure subclassed (Alt + Left Click works from this point) |
| `[click] unit=ID deploy at cell=(x, y)` | Alt + Left Click deploy click recognised |
| `[resend] unit=ID -> (x, y)` | Move order re-issued after being overridden |
| `[deploy] unit=ID ... result=true/false` | Result of `TryToDeploy()` |
| `[intent] drop/timeout` | Pending intent removed (unit gone, not deployable, timed out) |

Debugging order: first check `[boot] wndproc hooked`, then whether a click produced `[click]`,
then the `result` of `[deploy]`.

---

## Implementation notes

- Only two Syringe hooks, both at addresses no other DLL uses:

  | Address | Size | Purpose |
  | --- | --- | --- |
  | `0x55D365` | 6 | Every frame inside `MainLoop` (`sub esp,0x1b4`); input, intents and auto-deploy |
  | `0x4F451B` | 5 | After the third `TacticalClass::Render` call; draws preview and indicator |

  Avoided: `0x55D360` (Phobos `MainLoop_FrameStep_Begin`), `0x6D528A` (Phobos
  `TacticalClass_DrawPlacement`), and `0x741970` / `0x741983` (Phobos `AssignDestination` hooks).

- The game window is subclassed (`EnumWindows` + `SetWindowLongPtr(GWLP_WNDPROC)`) and only
  `WM_LBUTTONUP` is observed. The modifier (`Ctrl` / `Alt` / `Shift`) is read with `GetKeyState`
  (`wParam` carries no modifier bit), and which key counts comes from `DeployKey`.
  `GetAsyncKeyState` is deliberately **not** used: its low bit is global "pressed since last call"
  state, and polling it every frame eats it, which makes the game miss Ctrl / left clicks.
- Messages go to the original window procedure first (`CallWindowProcA`) so the game's
  press/release state stays consistent; the DLL then appends `QueueMission(Move)` + `SetDestination`.
- `DisplayClass::ProcessClickCoords` (`0x692300`) converts client coordinates to a map cell;
  disassembly confirms it is read-only and does not touch global game state.
- `UnitClass::SetDestination` (`0x741970`) issues the move order directly.
- Unit options are queried once per unit ID from the scanned rules files and cached
  (own INI parser, read-only; `rulesmd.ini` / `rules.ini` first, then other `*.ini` in the root and
  one level of subdirectories); missing or `no` means the unit is never touched.
- The log line `[rules] scanned N ini files, M keys` shows how many files were scanned and how many
  keys collected.
- Every frame the vehicle's position is checked; at Manhattan distance ≤ 2 cells and standing still,
  `UnitClass::TryToDeploy()` (`0x7393C0`) is called.
- Preview: `DrawDeployPreview()` looks up the selected deployable unit in the render hook, gets the
  mouse cell via `WWMouseClass::GetCoords` + `DisplayClass::ProcessClickCoords` (`0x692300`), draws
  the building SHP with `CC_Draw_Shape` (`0x4AED70`), the foundation with the stock `PLACE.SHP`
  (pointer at `0x8A03FC`), and the indicator circle with `DSurface::DrawLine`.
- Functions with known addresses are called through `__thiscall` function pointers instead of YRpp's
  `JMP_THIS` macro, which assumes the compiler generated an EBP frame.
- Runtime dependencies: only the Windows-shipped `KERNEL32.dll` / `USER32.dll` (the latter for
  mouse messages). The C runtime is statically linked, so no VC++ redistributable is needed.

---

## Building

Requires VS2022 (x86 toolchain) and the [YRpp](https://github.com/Phobos-developers/Phobos/tree/develop/YRpp)
headers (YRpp is a subdirectory of the Phobos repository; copy it out).

```bat
set YRPP_DIR=D:\path\to\Phobos\YRpp
build\build.bat
```

The script locates `vcvarsall.bat` via `vswhere` (override with the `VCVARS` environment variable)
and produces `build\CtrlDeploy.dll`.

Or run the commands manually:

```
cl /c /nologo /W3 /O2 /MT /GR- /GS- /Oy- /EHs-c- /std:c++20 /utf-8 ^
   /D SYR_VER=2 /D HAS_EXCEPTIONS=0 /D NOMINMAX ^
   /D _CRT_SECURE_NO_WARNINGS /D _WIN32_WINNT=0x0601 ^
   /I "<YRpp dir>" /Fo"build\CtrlDeploy.obj" src\CtrlDeploy.cpp

link /DLL /NOLOGO /MACHINE:X86 /SUBSYSTEM:WINDOWS ^
   /OUT:"build\CtrlDeploy.dll" build\CtrlDeploy.obj kernel32.lib user32.lib
```

Do **not** add `WIN32_LEAN_AND_MEAN`: it stops `<windows.h>` from defining `byte`, which breaks
YRpp's `GeneralDefinitions.h`.

---

## Known limitations

- If the target cell is water, a slope or already occupied by a building, deployment fails, the
  vehicle stays put and the log records `result=false`.
- One click handles one vehicle.
- The DLL depends on the game window receiving mouse messages; in an input mode that bypasses
  window messages entirely (very rare) the subclassed procedure never sees `WM_LBUTTONUP`, and
  windowed mode would be required for testing.

---

[简体中文版 README](README.zh-CN.md) · [中文详细说明书](说明书.md)
