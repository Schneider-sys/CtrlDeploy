#pragma once

#include <windows.h>

#include "YRpp.h"
#include "Config/SwitchConfig.h"

// 当前选中里“可以用来指定位置部署”的目标：
//   载具 -> 它自己的开关与部署后的建筑
//   建筑 -> 收回后那个载具的开关，以及再次部署后的建筑
struct DeployTarget
{
    UnitClass*             pUnit    = nullptr;
    BuildingClass*         pBld     = nullptr;
    const UnitSwitchEntry* pEntry   = nullptr;
    BuildingTypeClass*     pBldType = nullptr;
};

// 只看缓存里的开关（不读盘）。bLog=true 时记录建筑被跳过的原因（调试用）。
DeployTarget FindSelectedDeployTarget(bool bLog = false);

// 把一次触发键+左键抬起解释成“前往该处部署”。
// 返回 true 表示这次点击已被接管（窗口过程不再交给游戏）。
bool HandleDeployClick(LPARAM lParam);
