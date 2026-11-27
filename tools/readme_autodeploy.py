# -*- coding: utf-8 -*-
import io
p = "README.md"
with io.open(p, "r", encoding="utf-8-sig", newline="") as f:
    t = f.read()

old = """AllowCtrlDeploy.Translucency=75
```"""
new = """AllowCtrlDeploy.Translucency=75
AllowCtrlDeploy.AutoDeploy=yes
```"""
assert old in t
t = t.replace(old, new, 1)

old = """| `AllowCtrlDeploy.Translucency` | `75` | 预览透明度，取值 `0` / `25` / `50` / `75`，与 Phobos 的 `PlacementPreview.Translucency` 相同 |"""
new = """| `AllowCtrlDeploy.Translucency` | `75` | 预览透明度，取值 `0` / `25` / `50` / `75`，与 Phobos 的 `PlacementPreview.Translucency` 相同 |
| `AllowCtrlDeploy.AutoDeploy` | `no` | 单位闲置时（没有移动目的地、没有攻击目标、所在格约 4 秒不变）自动部署 |"""
assert old in t
t = t.replace(old, new, 1)

old = """- 预览按**整格吸附**移动，并以建筑地基左上角为锚点绘制，因此预览占地与部署后的实际占地一致。"""
new = """- 预览按**整格吸附**移动，并以建筑地基左上角为锚点绘制，因此预览占地与部署后的实际占地一致。
- `AutoDeploy` 只对当前玩家的单位生效，AI 单位不会因为该开关自行展开；触发后写日志 `[autodeploy]`。"""
assert old in t
t = t.replace(old, new, 1)

old = """| `[switch] 单位ID AllowCtrlDeploy=yes/no ShowBuilding=yes/no Translucency=NN` | 首次查询某单位开关的结果（之后走缓存） |"""
new = """| `[switch] 单位ID AllowCtrlDeploy=... ShowBuilding=... AutoDeploy=... Translucency=NN` | 首次查询某单位开关的结果（之后走缓存） |
| `[autodeploy] unit=ID idle at (x, y), deployed` | 闲置自动部署触发 |"""
assert old in t
t = t.replace(old, new, 1)

with io.open(p, "w", encoding="utf-8-sig", newline="") as f:
    f.write(t)
print("readme ok")
