# -*- coding: utf-8 -*-
import io

content = """# CtrlDeploy.dll

给 Yuri's Revenge 1.001 + Syringe 用的扩展 DLL。

让**拥有 `DeploysInto=` 的载具**（MCV 等）可以用 **Ctrl + 左键点地面** 指定位置：
载具会开往该格，到位后自动展开成建筑（建筑类型由 `DeploysInto` 决定）。

与 **Ares 3.0p1**、**Phobos v0.5-alpha2**、**Kratos** 共存，不修改游戏文件，
也**不需要改 rules**。

---

## 安装

1. 关掉游戏。
2. 把 `CtrlDeploy.dll` 复制到游戏根目录（和 `gamemd.exe`、`Phobos.dll`、`Ares.dll` 放一起）：

   ```
   D:\\Game\\RA2\\YRMOD\\CtrlDeploy.dll
   ```

3. 照常用 Syringe 启动游戏。Syringe 会自动扫描带 `.syhks00` 段的 DLL，不需要额外配置。
4. 正常加载后，游戏目录下会出现 `CtrlDeploy.log`。

卸载：删掉 `CtrlDeploy.dll` 即可，游戏其余文件不受影响。

---

## 使用

1. 选中一辆拥有 `DeploysInto` 的载具（例如 MCV）。
2. 按住 **Ctrl**，左键点击想部署的地面位置。
3. 载具会开向那个格子，到位后自动展开成建筑。

行为细节：

- **不需要任何 rules 配置**，也不需要给载具加武器。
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

---

## 日志

`CtrlDeploy.log` 和 DLL 同目录，每次启动覆盖重写。关键事件：

| 日志 | 含义 |
| --- | --- |
| `[boot]` | DLL 初始化，带编译日期 |
| `[boot] wndproc hooked hwnd=...` | 已接管游戏窗口过程（之后才会响应 Ctrl+左键） |
| `[click] unit=ID deploy at cell=(x, y)` | 识别到 Ctrl+左键部署点击 |
| `[resend] unit=ID -> (x, y)` | 移动命令被覆盖后重新下发 |
| `[deploy] unit=ID ... result=true/false` | 调用 `TryToDeploy()` 的结果 |
| `[intent] drop/timeout` | 意图被移除（单位没了、不可部署、超时） |

调试顺序：先看有没有 `[boot] wndproc hooked`，再看点击后有没有 `[click]`，
最后看 `[deploy]` 的 `result`。

---

## 实现要点

- 只用一个 Syringe hook，落在**没有其它 DLL 占用**的地址上：

  | 地址 | 大小 | 用途 |
  | --- | --- | --- |
  | `0x55D365` | 6 | `MainLoop` 内每帧（`sub esp,0x1b4`） |

  避开 `0x55D360`（Phobos 的 `MainLoop_FrameStep_Begin`）和
  `0x741970` / `0x741983`（Phobos 的一系列 `AssignDestination` hook）。

- 子类化游戏窗口（`EnumWindows` + `SetWindowLongPtr(GWLP_WNDPROC)`），
  只观察 `WM_LBUTTONUP`。Ctrl 状态取消息 `wParam` 的 `MK_CONTROL` 位，
  **不调用 `GetAsyncKeyState`**——那个 API 的低位是全局共享的“按下过”状态，
  每帧轮询会把它消耗掉，导致游戏收不到 Ctrl / 左键。
- 消息先交给原窗口过程（`CallWindowProcA`），让游戏内部按下/抬起状态完整配对；
  DLL 随后再补一条 `QueueMission(Move)` + `SetDestination`。
- 用 `DisplayClass::ProcessClickCoords`（`0x692300`）把客户区坐标换算成地图格；
  该函数只读，不修改游戏全局状态（反汇编确认）。
- 用 `UnitClass::SetDestination`（`0x741970`）直接下发移动命令。
- 每帧检查载具位置，曼哈顿距离 ≤ 2 格且已停住时调用
  `UnitClass::TryToDeploy()`（`0x7393C0`）。
- 已确认地址的函数用 `__thiscall` 函数指针直调，不依赖 YRpp 的 `JMP_THIS`
  宏（那个宏假设编译器生成 EBP 帧）。
- 依赖：`KERNEL32.dll` + `USER32.dll`（静态 CRT，无运行库依赖）。

---

## 编译

需要 VS2022 BuildTools（x86 工具链）和 YRpp 头文件。

```bat
build\\build.bat
```

或用现成命令：

```
cl /c /nologo /W3 /O2 /MT /GR- /GS- /Oy- /EHs-c- /std:c++20 /utf-8 ^
   /D SYR_VER=2 /D HAS_EXCEPTIONS=0 /D NOMINMAX ^
   /D _CRT_SECURE_NO_WARNINGS /D _WIN32_WINNT=0x0601 ^
   /I "<YRpp 目录>" /Fo"build\\CtrlDeploy.obj" src\\CtrlDeploy.cpp

link /DLL /NOLOGO /MACHINE:X86 /SUBSYSTEM:WINDOWS ^
   /OUT:"build\\CtrlDeploy.dll" build\\CtrlDeploy.obj kernel32.lib user32.lib
```

注意 **不要**加 `WIN32_LEAN_AND_MEAN`——它会让 `<windows.h>` 不再定义 `byte`，
YRpp 的 `GeneralDefinitions.h` 会编译失败。

---

## 已知限制

- 目标格如果是水面 / 坡地 / 已有建筑，部署会失败，载具停在原地，日志记 `result=false`。
- 一次点击只处理一辆载具。
- 依赖游戏窗口接收鼠标消息；如果运行在某种完全不经过窗口消息的输入模式下
  （极少见），子类化不会收到 `WM_LBUTTONUP`，此时需要改用窗口模式测试。
"""

with io.open(r"D:\Toos\DSH_Works\ctrl-deploy\README.md", "w", encoding="utf-8-sig", newline="\n") as f:
    f.write(content)
print("readme rewritten")
