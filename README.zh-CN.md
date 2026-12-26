# CtrlDeploy.dll

[English](README.md) | **简体中文**

给 Yuri's Revenge 1.001 + Syringe 用的扩展 DLL。

让**拥有 `DeploysInto=` 的载具**（MCV 等）可以用 **Alt + 左键点地面** 指定位置：
载具会开往该格，到位后自动展开成建筑（建筑类型由 `DeploysInto` 决定）。

与 **Ares 3.0p1**、**Phobos v0.5-alpha2**、**Kratos** 共存，不修改游戏文件。

功能**默认关闭**：需要在你自己的规则文件里给对应单位段加 `AllowCtrlDeploy=yes`，
该单位才响应 Alt+左键。没写的单位行为与装 DLL 前一致。

---

## 安装

1. 关掉游戏。
2. 把 `CtrlDeploy.dll` 复制到游戏根目录。
3. 照常用 Syringe 启动游戏。Syringe 会自动扫描带 `.syhks00` 段的 DLL，不需要额外配置。
4. 正常加载后，游戏目录下会出现 `CtrlDeploy.log`。

卸载：删掉 `CtrlDeploy.dll` 即可，游戏其余文件不受影响。

---

## 开关配置（默认全部关闭）

在规则文件（`rulesmd.ini`，或它通过 Ares `[#include]` / Phobos `$Include` 引入的文件）
的**拥有 `DeploysInto=` 的载具单位段**里加（把 `[Unit]` 换成你的单位段名）：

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

配置**只从引擎加载的 `CCINIClass` 读取**：四个 `TypeClass::LoadFromINI` hook 把
传入的 `pINI` 中对应类型段的键值读入内存缓存，之后运行期只查缓存。DLL 不再扫描
游戏目录、不自己解析任何 `.ini` 文件，也不会读取没有被引擎加载的规则文件。

| 键 | 默认 | 说明 |
| --- | --- | --- |
| `AllowCtrlDeploy` | `no` | 该单位是否启用 `DeployKey`+左键指定位置：单位会开过去，但**不会**到位展开（展开看 `DeployOnArrive`）。写在该单位段或（对能收回的建筑）建筑段都行；建筑段不写则自动沿用收回后载具的配置 |
| `AllowCtrlDeploy.ShowBuilding` | `no` | 按住触发键时是否在鼠标指针处显示部署后建筑的幽灵预览 |
| `AllowCtrlDeploy.ShowBuildingPlace` | `no` | 预览时是否同时画出建造格子（需要 `ShowBuilding=yes`）。用原版 `PLACE.SHP` 绘制：可建格绿色、不可建格红色 |
| `AllowCtrlDeploy.Translucency` | `75` | 预览透明度，取值 `0` / `25` / `50` / `75`，与 Phobos 的 `PlacementPreview.Translucency` 相同 |
| `AllowCtrlDeploy.AutoDeploy` | `no` | 单位闲置时（没有移动目的地、没有攻击目标、所在格连续停滞）自动部署；自成一路，单独写即可生效，不要求 `AllowCtrlDeploy=yes` |
| `AllowCtrlDeploy.AutoDeployDelay` | `60` | 闲置多少逻辑帧后触发自动部署，约 60 帧 = 4 秒；有效范围 1–3600 |
| `AllowCtrlDeploy.AutoDeployOnce` | `no` | 闲置自动部署只做一次：`AutoDeploy` 触发成功后，该单位（以及它收起后生成的新单位）不再自动部署。与 `DeployOnArrive` 完全独立 |
| `AllowCtrlDeploy.DeployOnArrive` | `no` | 到点展开：单位到达 Alt 指定的位置后立刻展开。单独写它也能响应「指定位置」（不需要 `AllowCtrlDeploy=yes`），与 `AutoDeploy` 的闲置检测无关 |
| `AllowCtrlDeploy.RadialIndicator` | `no` | 预览时是否绘制视觉指示器（以鼠标格为圆心的地面圆环） |
| `AllowCtrlDeploy.RadialIndicatorRadius` | `0` | 指示器半径，单位格；`0` 表示自动取建筑地基的长边；有效范围 0–200 |
| `AllowCtrlDeploy.DeployKey` | `alt` | 触发键：`ctrl` / `alt` / `shift`，或直接写 VK 数字（如 `17`=Ctrl、`18`=Alt）。写在单位段里只覆盖该单位；不写则用全局段的默认值 |

全局默认按键（写在同一份规则 INI 或其 include 文件里，单独一段）：

```ini
[AllowCtrlDeploy]
DeployKey=alt
```

这样所有单位默认按 `alt`；某个单位段再写 `AllowCtrlDeploy.DeployKey=shift`，就只给那个单位单独改。
全局段是普通的自定义段，引擎的 `CCINIClass` 会原样保留它；Ares `[#include]` / Phobos `$Include`
合并进来的同名段同样可读。DLL 在每个类型首次经过 `LoadFromINI` 时用同一个 `pINI` 读取/刷新这个值，
rules 重载后也会跟着更新；段或键不存在时用 `alt`。

- 布尔值支持 `yes` / `true` / `1`（大小写不敏感），其余视为关闭。
- `Translucency` 只接受 `0` / `25` / `50` / `75`，写其它值保持默认 `75`；`RadialIndicatorRadius`
  只接受 0–200，`AutoDeployDelay` 只接受 1–3600，越界值忽略并保持各自默认值（不夹取）。
- 预览按**整格吸附**移动，并以建筑地基左上角为锚点绘制，因此预览占地与部署后的实际占地一致。
- `AutoDeploy` 只对当前玩家的单位生效，AI 单位不会因为该开关自行展开；触发后写日志 `[autodeploy]`。
- 四个开关各管一件事，互不控制：`AllowCtrlDeploy=yes` 管「能按触发键指定位置并走过去」；`AutoDeploy=yes` 管「闲置检测，闲着就自己展开」；`DeployOnArrive=yes` 管「走到指定位置后就地展开」；`AutoDeployOnce=yes` 管「闲置自动部署只做一次」。只写 `AllowCtrlDeploy=yes` 时单位会走到目标格然后停住不展开；再补 `DeployOnArrive=yes` 才会到点展开；`AutoDeployOnce` 只影响 `AutoDeploy`，不影响上面两条——`AutoDeploy=yes` + `AutoDeployOnce=yes` 就是「闲着展开一次，之后收起/移动都不再自动展开」。
- `DeployKey` 决定按住哪个键点击地面才触发部署，默认 `alt`；写 `ctrl` / `shift` 或 VK 数字（`17`=Ctrl、`18`=Alt、`16`=Shift）都行。它按单位段生效，可以给不同单位配不同触发键。注意：`DeployKey=ctrl` 与游戏原生「Ctrl+左键=强制攻击」是同一组合，点到单位上仍按原版攻击处理（见 `DeployTarget.cpp` 里的 `pTarget` 检查）。默认 `alt` 不冲突。
- 预览（`ShowBuilding` / `ShowBuildingPlace` / `RadialIndicator`）只在单位/建筑已启用「指定位置」（`AllowCtrlDeploy=yes` 或 `DeployOnArrive=yes`）且对应触发键按住时生效。
- `ShowBuildingPlace` 是 `ShowBuilding` 的子功能：只有 `ShowBuilding=yes` 且 `ShowBuildingPlace=yes` 时才会画格子。格子直接用原版放置建筑的 `PLACE.SHP`（`frame 0` 绿色可建 / `frame SlopeIndex+2` 红色不可建）。
- 格子可建判定按格独立进行：建筑占用（`OccupationFlags & 0x80`）→ 单位/步兵/飞机（`FirstObject` 链）→ 树/石头等 Terrain → 矿石/道路等 Overlay → 水面/岩石/围墙 → 斜坡，全部通过才是绿格。
- `RadialIndicator` 默认关闭；打开后在鼠标格中心画一圈地面圆环，半径由 `RadialIndicatorRadius` 控制（格），`0` 时自动用建筑地基长边。
- 不写或写 `no`：该单位完全不受影响。
- 运行期新增、或从未经过 `LoadFromINI` 的类型不在缓存里，查询返回空，按「未启用」处理；DLL 不会在运行期补读磁盘。

---

## 使用

1. 选中一辆拥有 `DeploysInto` 的载具（例如 MCV）。
2. 按住 **Alt**，左键点击想部署的地面位置。
3. 载具会开向那个格子，到位后自动展开成建筑。

已经部署好的建筑也能用同样的操作搬走：

1. 选中一座由 `AllowCtrlDeploy=yes` 的载具部署出来的建筑（例如基地车展开的建造厂）。
2. 按住 **Alt**，左键点击新的地面位置。
3. 建筑先按原版流程**正常收回成载具**，载具开向目标格，到位后再展开成建筑。

行为细节：

- **需要先开启开关**：在单位段里写 `AllowCtrlDeploy=yes`（见下一节），默认关闭。
  不需要给载具加武器。
- 建筑搬家的前提是：该建筑带 `UndeploysInto`，且它收回后的那个载具类型（或建筑段本身）写了
  `AllowCtrlDeploy=yes`。建筑段没写时看收回后的载具。
- 选中建筑按住 Alt 时，`ShowBuilding` / `ShowBuildingPlace` / `Translucency` /
  `RadialIndicator` / `RadialIndicatorRadius` 同样生效（预览的就是收回后再展开的样子）。
- 建筑搬家走的是原版“卖出/收回”流程（`Sell`），所以会按原版规则扣钱/走动画；
  建造中、正在出售的建筑不会被处理。
- 不吞鼠标消息：点击先交给游戏正常处理，DLL 只额外补一条移动命令，
  因此 Ctrl 的原有功能（编队、强制攻击、框选）不受影响。
- 一次点击只指挥**一辆**选中的载具（选中列表里第一辆符合条件的）。
  要部署多辆，逐个选中后分别点击。
- 如果中途被别的指令打断（手动右键、被攻击后反击），DLL 会周期性重新下发
  移动命令，把车拉回目标格。
- 目标格必须可建造；位置不合法时 `TryToDeploy()` 失败，日志记
  `[deploy] ... result=false`，载具停在原地。
- 点敌方单位、建筑时不触发（交给游戏原本的攻击逻辑）。
- 点侧边栏 / UI 区域时忽略（`ProcessClickCoords` 返回 false）。
- 建筑搬家的日志是 `[click] building=... undeploy -> cell=(x, y)` 与
  `[undeploy] unit=... spawned, deploy at cell=(x, y)`。

---

## 日志

`CtrlDeploy.log` 和 DLL 同目录，每次启动清空重写。关键事件：

| 日志 | 含义 |
| --- | --- |
| `[CtrlDeploy] attached (date time)` | DLL 初始化，带编译日期与时间 |
| `[CtrlDeploy] hooks: ...` | 已注册的 6 个 hook 地址列表 |
| `[config] global [AllowCtrlDeploy] DeployKey=N (from CCINIClass)` | 从 `pINI` 读到的全局默认触发键（值变化或首次时记录） |
| `[switch] 单位ID AllowCtrlDeploy=... ShowBuilding=... ShowBuildingPlace=... AutoDeploy=... Once=... Arrive=... Delay=N Radial=... Radius=N Translucency=NN Key=N (类型, from CCINIClass)` | 某类型在 `LoadFromINI` 时从 `pINI` 读入缓存的开关结果 |
| `[boot] wndproc hooked hwnd=...` | 已接管游戏窗口过程（之后才会响应 Alt+左键） |
| `[autodeploy] unit=ID idle at (x, y), deployed` | 闲置自动部署触发 |
| `[click] unit=ID deploy at cell=(x, y)` | 识别到 Alt+左键部署点击 |
| `[resend] unit=ID -> (x, y)` | 移动命令被覆盖后重新下发 |
| `[deploy] unit=ID ... result=true/false` | 调用 `TryToDeploy()` 的结果 |
| `[intent] drop/timeout` | 意图被移除（单位没了、不可部署、超时） |

调试顺序：先看有没有 `[switch] 单位ID ... (from CCINIClass)`（没有说明段名写错，或规则没被引擎/被 include 加载），
再看 `[boot] wndproc hooked`、点击后的 `[click]`，最后看 `[deploy]` 的 `result`。
如果出现 `[switch] unknown DeployKey`，说明写了无法识别的键名，已回退到默认值。

---

## 实现要点

工程按职责模块化（`src/`）：

```
src/
  Core/        Log（Win32 文件日志）、Frame（帧计数）、Plugin（DllMain）
  Config/      DeployKey（触发键解析）、SwitchConfig（CCINIClass 读取与缓存）
  Game/        GameApi（gamemd 内部函数直调）、GameWindow（窗口子类化）
  Features/
    Deploy/    DeployIntent、DeployTarget、UndeployWatch、AutoDeploy
    Preview/   DeployPreview
  Hooks/       ConfigHooks（4 个 LoadFromINI）、RuntimeHooks（渲染/主循环）
```

- 共 **6 个 Syringe hook**。4 个配置 hook 与 Ares/Phobos 同址，handler **return 0** 链式共存：

  | 地址 | 大小 | 原指令 | handler | 同址扩展 |
  | --- | --- | --- | --- | --- |
  | `0x52473F` | 5 | `mov al,1; pop edi; pop esi; pop ebp` | `CtrlDeploy_InfantryType_LoadFromINI` | Phobos、TurretIdleSway |
  | `0x747E90` | 5 | `pop esi; pop ebp; pop edi; mov al,1` | `CtrlDeploy_UnitType_LoadFromINI` | Phobos、TurretIdleSway |
  | `0x41CD82` | 7 | `pop edi; mov [esi+0xE0C],al` | `CtrlDeploy_AircraftType_LoadFromINI` | Phobos、TurretIdleSway |
  | `0x464A49` | 10 | `pop edi; mov al,1; pop ebp; add esp,0x358` | `CtrlDeploy_BuildingType_LoadFromINI` | Ares、Phobos、TurretIdleSway |
  | `0x4F451B` | 5 | `mov al, byte ptr [0xB0B519]` | `CtrlDeploy_DrawPreview` | 无（独占） |
  | `0x55D365` | 6 | `sub esp,0x1B4` | `CtrlDeploy_MainLoop_Poll` | 无（独占） |

  `LoadFromINI` 的参数用 `GET` / `GET_STACK` 取得，已与 Phobos 源码及反汇编核对：
  Infantry `ESI` + `[esp+0xD0]`；Unit `ESI` + `[esp+0x154]`；Aircraft `ESI` + `[esp+0x98]`；
  Building `EBP` + `[esp+0x364]`，均通过 `pItem->ID` 定位类型段。
  运行期 hook 避开 `0x55D360`（Phobos `MainLoop_FrameStep_Begin`）、`0x6D528A`
  （Phobos `TacticalClass_DrawPlacement`）和 `0x741970` / `0x741983`。

- 配置：`SwitchConfig.cpp` 用 `pINI->ReadString(section, key, 哨兵, buf, size)` 判断键是否存在（哨兵
  `"\x01"` 原样回来即视为未写），只读传入的 `CCINIClass*`，不打开任何文件。读到后按
  `pItem->ID` 规范化成大写写入 `std::map<std::string, UnitSwitchEntry>`，同一 ID 后写覆盖先写。
  `FindUnitSwitch` 只查该 map；查不到返回 `nullptr`（未启用）。项目源码中没有任何 `fopen` / `ifstream` /
  `FindFirstFile` 等读盘 ini 的代码，唯一文件 I/O 是写 `CtrlDeploy.log`。
- 全局 `[AllowCtrlDeploy] DeployKey`：与类型开关同一个 `pINI`、同一次 `LoadUnitSwitchFromINI` 中刷新；
  类型段写了 `DeployKey` 则以类型段为准。
- 子类化游戏窗口（`EnumWindows` + `SetWindowLongPtr(GWLP_WNDPROC)`），
  只观察 `WM_LBUTTONUP`。修饰键（`Ctrl` / `Alt` / `Shift` 任一）用 `GetKeyState`
  读取（`wParam` 没有修饰键标志位），具体哪个键由单位段/全局 `DeployKey` 决定，
  **不调用 `GetAsyncKeyState`**——那个 API 的低位是全局共享的“按下过”状态，
  每帧轮询会把它消耗掉，导致游戏收不到 Ctrl / 左键。
- 消息先交给原窗口过程（`CallWindowProcA`），让游戏内部按下/抬起状态完整配对；
  DLL 随后再补一条 `QueueMission(Move)` + `SetDestination`。
- 用 `DisplayClass::ProcessClickCoords`（`0x692300`）把客户区坐标换算成地图格；
  该函数只读，不修改游戏全局状态（反汇编确认）。
- 每帧检查载具位置，曼哈顿距离 ≤ 2 格且已停住时调用
  `UnitClass::TryToDeploy()`（`0x7393C0`）。
- 预览：`DrawDeployPreview()` 在渲染 hook 里查选中的可部署单位，用
  `WWMouseClass::GetCoords` + `DisplayClass::ProcessClickCoords`（`0x692300`）
  得到鼠标格；建筑 SHP 用 `CC_Draw_Shape`（`0x4AED70`）绘制，建造格用原版
  `PLACE.SHP`（指针 `0x8A03FC`），指示器用 `DSurface::DrawLine` 画圆环。
- 已确认地址的函数用 `__thiscall` 函数指针直调，不依赖 YRpp 的 `JMP_THIS`
  宏（那个宏假设编译器生成 EBP 帧）。
- 运行环境：只用 Windows 自带的 `KERNEL32.dll` / `USER32.dll`，C 运行库静态链接，不需要安装 VC++ 运行库。

---

## 编译

需要 VS2022（x86 工具链）和 YRpp 头文件（[Phobos](https://github.com/Phobos-developers/Phobos) 仓库的 `YRpp` 子目录）。
建议使用带 `defValue` 参数名修正的 YRpp 版本（新版原始 YRpp 在 `CCINIClass.h` 里把 `default` 用作参数名，会触发 C2321）。

```bat
set YRPP_DIR=..\Phobos\YRpp
build\build.bat
```

`YRPP_DIR` 可写相对路径（相对工程根目录，脚本会先 `pushd` 到工程根）或省略：
脚本依次尝试 `%YRPP_DIR%`、`YRpp`、`deps\YRpp`、`..\_tmp\gh\Phobos-YRpp`。
脚本用 `vswhere` 自动定位 VS 的 `vcvarsall.bat`（找不到时可用 `VCVARS` 环境变量指定），
逐个编译 `src/` 下各 `.cpp` 到 `build\obj\`，产物是 `build\CtrlDeploy.dll`。

验证（构建后，只读）：

```bat
python tools\verify_hooks.py --exe <gamemd.exe 路径> --mod-dir <mod 目录>
```

脚本用 pefile 回读 `.syhks00`，逐条核对地址/大小；用 capstone 确认每个地址是 `gamemd.exe` 的指令起点、
声明大小恰好覆盖整数条完整指令；并列出 mod 目录里同址占用的其它 DLL 及大小。

注意 **不要**加 `WIN32_LEAN_AND_MEAN`——它会让 `<windows.h>` 不再定义 `byte`，
YRpp 的 `GeneralDefinitions.h` 会编译失败。

---

## 已知限制

- 目标格如果是水面 / 坡地 / 已有建筑，部署会失败，载具停在原地，日志记 `result=false`。
- 一次点击只处理一辆载具。
- 依赖游戏窗口接收鼠标消息；如果运行在某种完全不经过窗口消息的输入模式下
  （极少见），子类化不会收到 `WM_LBUTTONUP`，此时需要改用窗口模式测试。
- 配置只在类型经过 `LoadFromINI` 时读入。运行期脚本/动态新增、从未调用 `LoadFromINI` 的类型不会启用功能。
- 只有引擎真正加载进 `pINI` 的段才可读：写在未被 include、也未被加载的独立 `.ini` 里的键不再生效。

---

[English README](README.md) · [中文详细说明书](说明书.md)
