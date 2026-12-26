#include "UndeployWatch.h"

#include <cstring>

#include "Core/Frame.h"
#include "Core/Log.h"
#include "DeployIntent.h"
#include "Game/GameApi.h"

namespace
{
    const int MAX_UNDEPLOY_WATCH     = 16;
    const int UNDEPLOY_WATCH_TIMEOUT = 1800;   // 约 2 分钟

    struct UndeployWatch
    {
        UnitTypeClass* pUnitType;      // 反部署后得到的载具类型
        int            bldCellX;       // 建筑所在地基中心格
        int            bldCellY;
        int            dstCellX;       // 玩家指定的目标格
        int            dstCellY;
        bool           bDeployOnArrive; // 到点是否展开（建筑段或载具段写 DeployOnArrive）
        int            expireFrame;
    };

    UndeployWatch g_UndeployWatch[MAX_UNDEPLOY_WATCH];
    int           g_UndeployWatchCount = 0;
}

void AddUndeployWatch(UnitTypeClass* pUnitType, int bldCellX, int bldCellY,
                      int dstCellX, int dstCellY, bool bDeployOnArrive)
{
    if (!pUnitType)
        return;

    if (g_UndeployWatchCount >= MAX_UNDEPLOY_WATCH)
    {
        memmove(&g_UndeployWatch[0], &g_UndeployWatch[1],
                sizeof(UndeployWatch) * (MAX_UNDEPLOY_WATCH - 1));
        --g_UndeployWatchCount;
    }

    UndeployWatch& watch = g_UndeployWatch[g_UndeployWatchCount++];
    watch.pUnitType      = pUnitType;
    watch.bldCellX       = bldCellX;
    watch.bldCellY       = bldCellY;
    watch.dstCellX       = dstCellX;
    watch.dstCellY       = dstCellY;
    watch.bDeployOnArrive = bDeployOnArrive;
    watch.expireFrame    = g_Frame + UNDEPLOY_WATCH_TIMEOUT;
}

void PollUndeployWatch()
{
    for (int i = 0; i < g_UndeployWatchCount; )
    {
        UndeployWatch& watch = g_UndeployWatch[i];

        if (g_Frame > watch.expireFrame)
        {
            Log("[undeploy] watch expired type=%s", watch.pUnitType->ID);
            g_UndeployWatch[i] = g_UndeployWatch[--g_UndeployWatchCount];
            continue;
        }

        UnitClass* pFound = nullptr;
        const int  count  = TechnoClass::Array.Count;

        for (int j = 0; j < count; ++j)
        {
            TechnoClass* pTechno = TechnoClass::Array.GetItem(j);
            if (!pTechno || pTechno->WhatAmI() != AbstractType::Unit)
                continue;

            UnitClass* pUnit = static_cast<UnitClass*>(pTechno);
            if (pUnit->Type != watch.pUnitType)
                continue;

            if (pUnit->Owner != HouseClass::CurrentPlayer)
                continue;

            if (!IsDeployableUnit(pUnit))
                continue;

            if (HasDeployIntent(pUnit->UniqueID))
                continue;

            CellClass* pCell = pUnit->GetCell();
            if (!pCell)
                continue;

            // 只认出现在原建筑附近的那一辆，避免抓到别的同型车
            const int dx = static_cast<int>(pCell->MapCoords.X) - watch.bldCellX;
            const int dy = static_cast<int>(pCell->MapCoords.Y) - watch.bldCellY;
            if (dx < -6 || dx > 6 || dy < -6 || dy > 6)
                continue;

            pFound = pUnit;
            break;
        }

        if (!pFound)
        {
            ++i;
            continue;
        }

        const CellStruct dst = { static_cast<short>(watch.dstCellX),
                                 static_cast<short>(watch.dstCellY) };

        AddIntent(pFound, watch.dstCellX, watch.dstCellY, watch.bDeployOnArrive);

        if (CellClass* pDstCell = MapClass::Instance.TryGetCellAt(dst))
        {
            pFound->QueueMission(Mission::Move, true);
            SetUnitDestination(pFound, pDstCell);
        }

        Log("[undeploy] unit=%u spawned, deploy at cell=(%d, %d)",
            pFound->UniqueID, watch.dstCellX, watch.dstCellY);

        g_UndeployWatch[i] = g_UndeployWatch[--g_UndeployWatchCount];
    }
}
