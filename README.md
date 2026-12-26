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
2. Copy `CtrlDeploy.dll` into the game root folder.
3. Launch the game through Syringe as usual. Syringe scans DLLs carrying a `.syhks00` section,
   so no extra configuration is needed.
4. Once loaded, `CtrlDeploy.log` appears in the game folder.

To uninstall, delete `CtrlDeploy.dll`; nothing else is touched.

---

## Options (all off by default)

Add these to the section of the **vehicle that has `DeploysInto=`** in your rules file
(`rulesmd.ini`, or a file it includes via Ares `[#include]` / Phobos `$Include`).
Replace `[Unit]` with your unit's section name:

```ini
[Unit]
DeploysInto=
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

Options are read **only from the `CCINIClass` loaded by the engine**: four `TypeClass::LoadFromINI`
hooks read the keys of the matching type section from the `pINI` passed in and store them in an
in-memory cache; everything at runtime queries that cache. The DLL no longer scans the game folder,
does not parse any `.ini` file itself, and never reads rules files that the engine did not load.

| Key | Default | Description |
| --- | --- | --- |
| `AllowCtrlDeploy` | `no` | Enables `DeployKey` + Left Click pathing for this unit: it drives to the cell but does **not** deploy on arrival (see `DeployOnArrive`). Can be set on the unit section or, for buildings that can pack up, on the building section; if the building section has no key, the configuration of the vehicle it unpacks into is used |
| `AllowCtrlDeploy.ShowBuilding` | `no` | While the trigger key is held, draw a ghost preview of the finished building at the mouse cursor |
| `AllowCtrlDeploy.ShowBuildingPlace` | `no` | Also draw the foundation cells in the preview (requires `ShowBuilding=yes`). Uses the stock `PLACE.SHP`: buildable cells green, blocked cells red |
| `AllowCtrlDeploy.Translucency` | `75` | Preview translucency, `0` / `25` / `50` / `75`, same meaning as Phobos' `PlacementPreview.Translucency` |
| `AllowCtrlDeploy.AutoDeploy` | `no` | Deploy automatically while the unit is idle (no move destination, no attack target, sitting on the same cell). Independent switch: works on its own, `AllowCtrlDeploy=yes` is not required |
| `AllowCtrlDeploy.AutoDeployDelay` | `60` | How many logic frames of idling before auto-deploy; 60 frames ≈ 4 seconds; valid range 1–3600 |
| `AllowCtrlDeploy.AutoDeployOnce` | `no` | Auto-deploy only once: after a successful `AutoDeploy`, that unit (and the new unit created when it packs up) no longer auto-deploys. Completely independent of `DeployOnArrive` |
| `AllowCtrlDeploy.DeployOnArrive` | `no` | Deploy on arrival: deploy as soon as the unit reaches the Alt-clicked cell. Works on its own (no `AllowCtrlDeploy=yes` needed) and is unrelated to `AutoDeploy`'s idle detection |
| `AllowCtrlDeploy.RadialIndicator` | `no` | Draw a ground circle centred on the mouse cell while previewing |
| `AllowCtrlDeploy.RadialIndicatorRadius` | `0` | Circle radius in cells; `0` uses the long side of the building foundation; valid range 0–200 |
| `AllowCtrlDeploy.DeployKey` | `alt` | Trigger key: `ctrl` / `alt` / `shift`, or a raw VK number (`17` = Ctrl, `18` = Alt, `16` = Shift). Set on a unit section to override only that unit; otherwise the global default is used |

Global default trigger key (a separate section in the same rules INI or in a file it includes):

```ini
[AllowCtrlDeploy]
DeployKey=alt
```

This makes `alt` the default for every unit; a unit section can then override it individually
with `AllowCtrlDeploy.DeployKey=shift`. The global section is an ordinary custom section that the
engine's `CCINIClass` keeps verbatim; sections merged in through Ares `[#include]` / Phobos
`$Include` are readable the same way. The DLL reads/refreshes this value with the same `pINI`
the first time each type goes through `LoadFromINI` (so it follows rules reloads); if the section
or key is absent, `alt` is used.

- Booleans accept `yes` / `true` / `1` (case-insensitive); anything else is off.
- `Translucency` accepts only `0` / `25` / `50` / `75` (other values keep the default `75`);
  `RadialIndicatorRadius` accepts 0–200 and `AutoDeployDelay` accepts 1–3600. Out-of-range values
  are ignored and the default is kept (no clamping).
- The preview snaps to whole cells and is anchored on the top-left cell of the building foundation,
  so the previewed footprint matches the real one after deployment.
- `AutoDeploy` only applies to the current player's units; AI units never deploy because of it.
  Each trigger writes `[autodeploy]` to the log.
- The four switches each own one behaviour and never control each other:
  `AllowCtrlDeploy=yes` = "can be sent to a clicked cell"; `AutoDeploy=yes` = "deploy when idle";
  `DeployOnArrive=yes` = "deploy when the destination is reached"; `AutoDeployOnce=yes` = "auto-deploy
  only once". With only `AllowCtrlDeploy=yes` the unit drives to the cell and stops;
  add `DeployOnArrive=yes` to deploy there; `AutoDeployOnce` only affects `AutoDeploy`, so
  `AutoDeploy=yes` + `AutoDeployOnce=yes` means "deploy once when idle, never again after packing".
- `DeployKey` decides which key must be held while clicking the ground; default `alt`.
  `DeployKey=ctrl` collides with the game's native Ctrl + Left Click (force attack); clicks on a
  unit/building are still handled by the original attack logic (the `pTarget` check in
  `DeployTarget.cpp`). The default `alt` does not conflict with any native binding.
- Preview (`ShowBuilding` / `ShowBuildingPlace` / `RadialIndicator`) only shows when the unit or
  building has location orders enabled (`AllowCtrlDeploy=yes` or `DeployOnArrive=yes`) and the
  matching trigger key is held.
- `ShowBuildingPlace` is a sub-feature of `ShowBuilding`: cells are only drawn when both keys are
  `yes`. It draws the stock `PLACE.SHP` (`frame 0` = buildable/green, `frame SlopeIndex+2` =
  blocked/red).
- Cell buildability is checked per cell: building occupation (`OccupationFlags & 0x80`) →
  unit/infantry/aircraft (`FirstObject` chain) → terrain objects such as trees and rocks → overlays
  such as ore and roads → water / rock / wall → slopes. Only a cell that passes all of them is green.
- `RadialIndicator` is off by default; when enabled it draws a ground circle centred on the mouse
  cell, radius in cells from `RadialIndicatorRadius` (`0` = long side of the foundation).
- Missing key or `no`: the unit is completely unaffected.
- Types added at runtime, or types that never went through `LoadFromINI`, are not in the cache;
  looking them up returns null and they are treated as "not enabled". The DLL never falls back to
  reading a file at runtime.

---

## Usage

1. Select a vehicle that has `DeploysInto` (an MCV, for example).
2. Hold **Alt** and left-click the ground cell where you want it.
3. The vehicle drives there and deploys on arrival.

Already deployed buildings can be relocated the same way:

1. Select a building deployed from a vehicle with `AllowCtrlDeploy=yes`.
2. Hold **Alt** and left-click the new ground position.
3. The building packs up into its vehicle through the normal game flow, the vehicle drives to the
   target cell and deploys again on arrival.

Behaviour details:

- **The option must be enabled first**: add `AllowCtrlDeploy=yes`; default is off.
  No weapon is needed on the vehicle.
- Building relocation requires that the building has `UndeploysInto` and that the vehicle it
  unpacks into (or the building section itself) has `AllowCtrlDeploy=yes`. If the building section
  has no key, the vehicle's setting is used.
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

`CtrlDeploy.log` sits next to the DLL and is cleared on every launch. Key events:

| Line | Meaning |
| --- | --- |
| `[CtrlDeploy] attached (date time)` | DLL initialised, with build date and time |
| `[CtrlDeploy] hooks: ...` | The 6 registered hook addresses |
| `[config] global [AllowCtrlDeploy] DeployKey=N (from CCINIClass)` | Global default trigger key read from `pINI` (first time or when it changes) |
| `[switch] UNIT AllowCtrlDeploy=... ShowBuilding=... ShowBuildingPlace=... AutoDeploy=... Once=... Arrive=... Delay=N Radial=... Radius=N Translucency=NN Key=N (kind, from CCINIClass)` | Options of a type read from `pINI` into the cache during `LoadFromINI` |
| `[boot] wndproc hooked hwnd=...` | Game window procedure subclassed (Alt + Left Click works from this point) |
| `[autodeploy] unit=ID idle at (x, y), deployed` | Idle auto-deploy triggered |
| `[click] unit=ID deploy at cell=(x, y)` | Alt + Left Click deploy click recognised |
| `[resend] unit=ID -> (x, y)` | Move order re-issued after being overridden |
| `[deploy] unit=ID ... result=true/false` | Result of `TryToDeploy()` |
| `[intent] drop/timeout` | Pending intent removed (unit gone, not deployable, timed out) |

Debugging order: first check for `[switch] ID ... (from CCINIClass)` (missing = wrong section name,
or the rules were not loaded by the engine / include), then `[boot] wndproc hooked`, whether a
click produced `[click]`, then the `result` of `[deploy]`. `[switch] unknown DeployKey` means an
unrecognised key name was written and the default was used.

---

## Implementation notes

The project is split by responsibility under `src/`:

```
src/
  Core/        Log (Win32 file log), Frame (frame counter), Plugin (DllMain)
  Config/      DeployKey (key parsing), SwitchConfig (CCINIClass reading + cache)
  Game/        GameApi (direct gamemd calls), GameWindow (window subclassing)
  Features/
    Deploy/    DeployIntent, DeployTarget, UndeployWatch, AutoDeploy
    Preview/   DeployPreview
  Hooks/       ConfigHooks (4x LoadFromINI), RuntimeHooks (render / main loop)
```

- **Six** Syringe hooks in total. The four config hooks share their addresses with Ares/Phobos
  and their handlers **return 0** so Syringe keeps calling the chain:

  | Address | Size | Original instruction(s) | Handler | Same-site extensions |
  | --- | --- | --- | --- | --- |
  | `0x52473F` | 5 | `mov al,1; pop edi; pop esi; pop ebp` | `CtrlDeploy_InfantryType_LoadFromINI` | Phobos, TurretIdleSway |
  | `0x747E90` | 5 | `pop esi; pop ebp; pop edi; mov al,1` | `CtrlDeploy_UnitType_LoadFromINI` | Phobos, TurretIdleSway |
  | `0x41CD82` | 7 | `pop edi; mov [esi+0xE0C],al` | `CtrlDeploy_AircraftType_LoadFromINI` | Phobos, TurretIdleSway |
  | `0x464A49` | 10 | `pop edi; mov al,1; pop ebp; add esp,0x358` | `CtrlDeploy_BuildingType_LoadFromINI` | Ares, Phobos, TurretIdleSway |
  | `0x4F451B` | 5 | `mov al, byte ptr [0xB0B519]` | `CtrlDeploy_DrawPreview` | none (exclusive) |
  | `0x55D365` | 6 | `sub esp,0x1B4` | `CtrlDeploy_MainLoop_Poll` | none (exclusive) |

  `LoadFromINI` arguments are taken with `GET` / `GET_STACK`, verified against Phobos sources and
  disassembly: Infantry `ESI` + `[esp+0xD0]`; Unit `ESI` + `[esp+0x154]`; Aircraft `ESI` +
  `[esp+0x98]`; Building `EBP` + `[esp+0x364]`; the type section is located via `pItem->ID`.
  The runtime hooks avoid `0x55D360` (Phobos `MainLoop_FrameStep_Begin`), `0x6D528A`
  (Phobos `TacticalClass_DrawPlacement`) and `0x741970` / `0x741983`.

- Config: `SwitchConfig.cpp` calls `pINI->ReadString(section, key, sentinel, buf, size)` to detect
  whether a key exists (the sentinel `"\x01"` coming back unchanged means "not written"). It only
  reads the passed `CCINIClass*` and opens no file. Values are stored in
  `std::map<std::string, UnitSwitchEntry>` keyed by the upper-cased `pItem->ID`; a later read of the
  same ID overwrites the earlier one. `FindUnitSwitch` only queries that map; a miss returns
  `nullptr` (disabled). There is no `fopen` / `ifstream` / `FindFirstFile` / disk INI parsing left
  in the sources; the only file I/O is writing `CtrlDeploy.log`.
- Global `[AllowCtrlDeploy] DeployKey`: refreshed in the same `LoadUnitSwitchFromINI` call from the
  same `pINI`; a type-section `DeployKey` overrides it for that type.
- The game window is subclassed (`EnumWindows` + `SetWindowLongPtr(GWLP_WNDPROC)`) and only
  `WM_LBUTTONUP` is observed. The modifier (`Ctrl` / `Alt` / `Shift`) is read with `GetKeyState`
  (`wParam` carries no modifier bit), and which key counts comes from `DeployKey`.
  `GetAsyncKeyState` is deliberately **not** used: its low bit is global "pressed since last call"
  state, and polling it every frame eats it, which makes the game miss Ctrl / left clicks.
- Messages go to the original window procedure first (`CallWindowProcA`) so the game's
  press/release state stays consistent; the DLL then appends `QueueMission(Move)` + `SetDestination`.
- `DisplayClass::ProcessClickCoords` (`0x692300`) converts client coordinates to a map cell;
  disassembly confirms it is read-only and does not touch global game state.
- Every frame the vehicle's position is checked; at Manhattan distance ≤ 2 cells and standing still,
  `UnitClass::TryToDeploy()` (`0x7393C0`) is called.
- Preview: `DrawDeployPreview()` looks up the selected deployable unit in the render hook, gets the
  mouse cell via `WWMouseClass::GetCoords` + `DisplayClass::ProcessClickCoords` (`0x692300`), draws
  the building SHP with `CC_Draw_Shape` (`0x4AED70`), the foundation with the stock `PLACE.SHP`
  (pointer at `0x8A03FC`), and the indicator circle with `DSurface::DrawLine`.
- Functions with known addresses are called through `__thiscall` function pointers instead of YRpp's
  `JMP_THIS` macro, which assumes the compiler generated an EBP frame.
- Runtime dependencies: only the Windows-shipped `KERNEL32.dll` / `USER32.dll`. The C runtime is
  statically linked, so no VC++ redistributable is needed.

---

## Building

Requires VS2022 (x86 toolchain) and the YRpp headers (the `YRpp` subdirectory of the
[Phobos](https://github.com/Phobos-developers/Phobos) repository).
Use a YRpp copy whose `CCINIClass.h` renames the `default` parameter (the current upstream uses
`default` as a parameter name, which fails with C2321).

```bat
set YRPP_DIR=..\Phobos\YRpp
build\build.bat
```

`YRPP_DIR` may be relative (to the project root; the script `pushd`s there first) or omitted:
the script tries `%YRPP_DIR%`, then `YRpp`, `deps\YRpp`, `..\_tmp\gh\Phobos-YRpp`.
It locates `vcvarsall.bat` via `vswhere` (override with the `VCVARS` environment variable),
compiles every `.cpp` under `src/` into `build\obj\`, and produces `build\CtrlDeploy.dll`.

Verification (read-only, after building):

```bat
python tools\verify_hooks.py --exe <path to gamemd.exe> --mod-dir <mod folder>
```

The script reads `.syhks00` back with pefile and checks every address/size; uses capstone to confirm
each address is an instruction start in `gamemd.exe` and the declared size covers exactly whole
instructions; and lists the other DLLs in the mod folder that occupy the same sites, with their sizes.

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
- Options are only read when a type goes through `LoadFromINI`. Types added at runtime by scripts
  that never call `LoadFromINI` stay disabled.
- Only sections that the engine actually loaded into `pINI` are visible: keys in a standalone `.ini`
  that is neither loaded nor included no longer take effect.

---

[简体中文版 README](README.zh-CN.md) · [中文详细说明书](说明书.md)
