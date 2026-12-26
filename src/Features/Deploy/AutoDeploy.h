#pragma once

// AllowCtrlDeploy.AutoDeploy：单位满足全部条件时，连续闲置 AutoDeployDelay
// 个逻辑帧后自动调用 TryToDeploy()：
//   - 属于当前玩家
//   - 有 DeploysInto，且类型段开启 AllowCtrlDeploy.AutoDeploy（不要求 AllowCtrlDeploy=yes）
//   - 不在触发键部署意图表中（由 PollIntents 处理）
//   - 没有移动目的地、也没有攻击目标，所在格连续若干帧不变
// 没有写 AutoDeploy 的单位完全不受影响。
//
// 每逻辑帧调用一次（PollOnceSites 用于让 AutoDeployOnce 认出收起后生成的新单位）。
void PollAutoDeploy();
void PollOnceSites();
