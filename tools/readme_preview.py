# -*- coding: utf-8 -*-
import io
p = "README.md"
with io.open(p, "r", encoding="utf-8-sig", newline="") as f:
    t = f.read()

old_cfg_start = "## 开关配置（默认关闭）"
old_cfg_end = "## 使用\n"
i = t.index(old_cfg_start)
j = t.index(old_cfg_end, i)

new_cfg = """## 开关配置（默认全部关闭）

在规则文件的单位段里加：

```ini
[AMCV]
AllowCtrlDeploy=yes
AllowCtrlDeploy.ShowBuilding=yes
AllowCtrlDeploy.Translucency=75
```

| 键 | 默认 | 说明 |
| --- | --- | --- |
| `AllowCtrlDeploy` | `no` | 该单位是否启用 Ctrl+左键指定位置部署 |
| `AllowCtrlDeploy.ShowBuilding` | `no` | 按住 Ctrl 时是否在鼠标指针处显示部署后建筑的幽灵预览 |
| `AllowCtrlDeploy.Translucency` | `75` | 预览透明度，取值 `0` / `25` / `50` / `75`，与 Phobos 的 `PlacementPreview.Translucency` 相同 |

- 布尔值支持 `yes` / `true` / `1`（大小写不敏感）。
- 预览按**整格吸附**移动，并以建筑地基左上角为锚点绘制，因此预览占地与部署后的实际占地一致。
- 不写或写 `no`：该单位完全不受影响。
- DLL 只读取 `rulesmd.ini` / `rules.ini`，不会修改规则文件。

---

"""
t = t[:i] + new_cfg + t[j:]

# 日志表补充
t = t.replace("| `[switch] 单位ID AllowCtrlDeploy=yes/no` | 首次查询某单位开关的结果（之后走缓存） |",
"| `[switch] 单位ID AllowCtrlDeploy=yes/no ShowBuilding=yes/no Translucency=NN` | 首次查询某单位开关的结果（之后走缓存） |")

with io.open(p, "w", encoding="utf-8-sig", newline="") as f:
    f.write(t)
print("readme ok")
