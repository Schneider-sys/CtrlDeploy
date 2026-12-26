#pragma once

#include "YRpp.h"

// ---------------------------------------------------------------------------
// 部署意图表：玩家用触发键+左键给某辆载具指定了目标格后，这里记录
// “哪辆车（UniqueID）要去哪一格、到点是否展开”。每逻辑帧由 PollIntents
// 维护：目标格丢失/被游戏改成攻击时重新下发移动命令；满足停车+到点条件
// 且 DeployOnArrive=yes 时调用 TryToDeploy 展开。
// ---------------------------------------------------------------------------
void AddIntent(UnitClass* pUnit, int cellX, int cellY, bool bDeployOnArrive);
bool HasDeployIntent(DWORD uniqueID);

// 玩家不带修饰键点击地图（重新指挥）时放弃所有挂着的意图。
void AbandonAllIntents(const char* pszReason);

// 每逻辑帧轮询所有部署意图（表为空时直接返回）。
void PollIntents();
