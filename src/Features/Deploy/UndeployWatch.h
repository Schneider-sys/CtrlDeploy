#pragma once

#include "YRpp.h"

// 建筑反部署（卖成载具）后的跟踪：等 UndeploysInto 对应的载具在原建筑附近
// 出现，给它登记部署意图（载具会被原版 ArchiveTarget 导向目标格，这里再
// 兜底下发一次移动命令）。
void AddUndeployWatch(UnitTypeClass* pUnitType, int bldCellX, int bldCellY,
                      int dstCellX, int dstCellY, bool bDeployOnArrive);

// 每逻辑帧轮询（表为空时直接返回）。
void PollUndeployWatch();
