# Changelog

本项目从首个公开版本起的所有重要变更。

## [2.0.0] — 2026-12-26 — 配置改为从引擎 CCINIClass 读取 + 工程模块化

### 变更（Breaking / 行为说明）

- **配置不再读磁盘 INI**：删除自研的磁盘规则扫描/解析（目录扫描、规则文件缓存、INI 键值表、
  `ScanIniDir` / `ParseRuleFile` / `AddRuleKV` / `FindRuleValue` 及所有 `fopen` 读盘代码）。
  所有开关改为从引擎 `TypeClass::LoadFromINI` 传入的 `CCINIClass* pINI` 读取，读入按类型 ID 索引的内存缓存；
  运行期（主循环、预览、自动部署、查找开关）只查缓存，不再有任何磁盘访问。
- **支持 include**：写入 `rulesmd.ini` 或被 `[#include]` / `$Include` 合并进同一个 `CCINIClass` 的规则文件均可生效；
  写在未被引擎加载、也未被 include 的独立 ini 里的键不再被读取。
- **链式共存 hook**：新增 4 个 `LoadFromINI` hook，handler 一律 `return 0`，与同址的 Ares / Phobos / TurretIdleSway 链式共存：

  | 地址 | 大小 | 类型 | 同址已有 |
  | --- | --- | --- | --- |
  | `0x52473F` | 5 | `InfantryTypeClass::LoadFromINI` | Phobos、TurretIdleSway |
  | `0x747E90` | 5 | `UnitTypeClass::LoadFromINI` | Phobos、TurretIdleSway |
  | `0x41CD82` | 7 | `AircraftTypeClass::LoadFromINI` | Phobos、TurretIdleSway |
  | `0x464A49` | 10 | `BuildingTypeClass::LoadFromINI` | Ares、Phobos、TurretIdleSway |

  原有运行期 hook 保留：`0x55D365`（6 字节，主循环，独占）、`0x4F451B`（5 字节，渲染/预览，独占）。

- **运行期回退**：`FindOrLoadUnitSwitch` 对从未经过 `LoadFromINI` 的类型（运行期新增等）不再尝试读盘，
  直接返回「未启用」的安全默认值。
- **全局触发键**：`[AllowCtrlDeploy]` 段的 `DeployKey` 仍在同一 `pINI` 中读取（首次 `LoadFromINI` 时读取并缓存默认值），
  未迁移到 `[General]`，原写法 `[AllowCtrlDeploy] DeployKey=alt` 继续可用；段或键缺失时默认 `alt`。

### 保留的配置键与语义（键名、段名、默认值、范围、语义均未变）

- 单位段：`AllowCtrlDeploy`、`AllowCtrlDeploy.ShowBuilding`、`.AutoDeploy`、`.AutoDeployOnce`、`.DeployOnArrive`、
  `.ShowBuildingPlace`、`.RadialIndicator`、`.RadialIndicatorRadius`（0..200）、`.AutoDeployDelay`（1..3600）、
  `.Translucency`（0/25/50/75）、`.DeployKey`。
- 全局段 `[AllowCtrlDeploy]`：`DeployKey`（默认 `alt`）。
- 越界数值保持默认值不夹取；布尔值 `yes/true/1` 为开，其余为关。

### 工程整理

- 1977 行的单文件拆分为按职责分层的目录结构（主干 PascalCase）：
  - `src/Core/`：`Log`、`Frame`、`Plugin`
  - `src/Config/`：`DeployKey`、`SwitchConfig`
  - `src/Game/`：`GameApi`、`GameWindow`
  - `src/Features/Deploy/`：`DeployIntent`、`DeployTarget`、`UndeployWatch`、`AutoDeploy`
  - `src/Features/Preview/`：`DeployPreview`
  - `src/Hooks/`：`ConfigHooks`、`RuntimeHooks`
- `build/build.bat` 保持一键构建（只用相对路径）；产物 `build/CtrlDeploy.dll`，中间文件到 `build/obj/`。
- 新增 `tools/verify_hooks.py`：pefile 回读 `.syhks00` 核对 addr/size，capstone 校验指令边界，只读列出同址占用的其它 DLL。
- 同步更新 `README.md`、`README.zh-CN.md`、`说明书.md`、`example/AllowCtrlDeploy.example.ini`：
  安装说明只写「把 `CtrlDeploy.dll` 复制到游戏根目录」；示例单位段使用通用 `[Unit]` 并带 `DeploysInto=`；文档与示例不含本机绝对路径。
- `.gitignore` 补充构建中间产物与压缩包忽略规则。

### 未变

- 功能语义、日志前缀与关键日志格式、窗口过程拦截、预览绘制、部署/闲置自动部署/建筑搬家流程保持不变。
- 未新增任何对 `mod` 目录或其它工程的改动；未执行 git commit/push。

## [1.0.0] — 首个版本

- Alt+左键指定位置部署、部署预览（建筑 SHP / 建造格 / 指示圆环）、闲置自动部署、建筑搬家。
- 单文件 `src/CtrlDeploy.cpp`；配置由自研磁盘 INI 扫描/解析读取。
