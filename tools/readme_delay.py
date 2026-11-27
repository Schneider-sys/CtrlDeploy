# -*- coding: utf-8 -*-
import io
p = "README.md"
with io.open(p, "r", encoding="utf-8-sig", newline="") as f:
    t = f.read()

old = """AllowCtrlDeploy.AutoDeploy=yes
```"""
new = """AllowCtrlDeploy.AutoDeploy=yes
AllowCtrlDeploy.AutoDeployDelay=60
```"""
assert old in t
t = t.replace(old, new, 1)

old = """| `AllowCtrlDeploy.AutoDeploy` | `no` | 单位闲置时（没有移动目的地、没有攻击目标、所在格约 4 秒不变）自动部署 |"""
new = """| `AllowCtrlDeploy.AutoDeploy` | `no` | 单位闲置时（没有移动目的地、没有攻击目标、所在格连续停滞）自动部署 |
| `AllowCtrlDeploy.AutoDeployDelay` | `60` | 闲置多少逻辑帧后触发自动部署，约 60 帧 = 4 秒；有效范围 1–3600 |"""
assert old in t
t = t.replace(old, new, 1)

old = """| `[switch] 单位ID AllowCtrlDeploy=... ShowBuilding=... AutoDeploy=... Translucency=NN` | 首次查询某单位开关的结果（之后走缓存） |"""
new = """| `[switch] 单位ID AllowCtrlDeploy=... ShowBuilding=... AutoDeploy=... Delay=N Translucency=NN` | 首次查询某单位开关的结果（之后走缓存） |"""
assert old in t
t = t.replace(old, new, 1)

old = """- `AutoDeploy` 只对当前玩家的单位生效，AI 单位不会因为该开关自行展开；触发后写日志 `[autodeploy]`。"""
new = """- `AutoDeploy` 只对当前玩家的单位生效，AI 单位不会因为该开关自行展开；触发后写日志 `[autodeploy]`。
- `AutoDeployDelay` 单独控制每个单位的闲置阈值，默认 60 帧（约 4 秒），范围 1–3600。"""
assert old in t
t = t.replace(old, new, 1)

with io.open(p, "w", encoding="utf-8-sig", newline="") as f:
    f.write(t)
print("readme ok")
