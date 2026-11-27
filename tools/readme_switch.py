# -*- coding: utf-8 -*-
import io
p = "README.md"
with io.open(p, "r", encoding="utf-8-sig", newline="") as f:
    t = f.read()

t = t.replace(
"""与 **Ares 3.0p1**、**Phobos v0.5-alpha2**、**Kratos** 共存，不修改游戏文件，
也**不需要改 rules**。""",
"""与 **Ares 3.0p1**、**Phobos v0.5-alpha2**、**Kratos** 共存，不修改游戏文件。

功能**默认关闭**：需要在你自己的规则文件里给对应单位段加一句
`AllowCtrlDeploy=yes`，该单位才响应 Ctrl+左键。没写的单位行为与装 DLL 前一致。""")

t = t.replace(
"""- **不需要任何 rules 配置**，也不需要给载具加武器。""",
"""- **需要先开启开关**：在单位段里写 `AllowCtrlDeploy=yes`（见下一节），默认关闭。
  不需要给载具加武器。""")

t = t.replace(
"""| `[boot]` | DLL 初始化，带编译日期 |""",
"""| `[boot]` | DLL 初始化，带编译日期 |
| `[switch] 单位ID AllowCtrlDeploy=yes/no` | 首次查询某单位开关的结果（之后走缓存） |""")

t = t.replace(
"""- 用 `UnitClass::SetDestination`（`0x741970`）直接下发移动命令。""",
"""- 用 `UnitClass::SetDestination`（`0x741970`）直接下发移动命令。
- 单位开关 `AllowCtrlDeploy` 从 `rulesmd.ini` / `rules.ini` 按单位 ID 查询一次并缓存
  （`GetPrivateProfileStringA`，只读不写）；没写、或写了 no，就完全不触发。""")

# 在“使用”章节前插入“开关配置”章节
marker = "## 使用\n"
cfg = """## 开关配置（默认关闭）

在规则文件的单位段里加一行：

```ini
[AMCV]
AllowCtrlDeploy=yes
```

- 只有写了这个键、且值为 `yes` / `true` / `1` 的单位才会响应 Ctrl+左键。
- 不写或写 `no`：该单位完全不受影响。
- 所有 MCV 类单位（`DeploysInto` 非空）都可以各自加这一行。
- DLL 只读取 `rulesmd.ini` / `rules.ini`，不会写入或修改规则文件。

---

## 使用
"""
t = t.replace(marker, cfg, 1)

with io.open(p, "w", encoding="utf-8-sig", newline="") as f:
    f.write(t)
print("readme ok")
