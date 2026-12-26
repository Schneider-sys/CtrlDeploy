#include "AutoDeploy.h"

#include <string>

#include "Config/SwitchConfig.h"
#include "Core/Frame.h"
#include "Core/Log.h"
#include "DeployIntent.h"
#include "Game/GameApi.h"

namespace
{
    const int AUTO_DEPLOY_IDLE_FRAMES = 60;   // 约 4 秒（延迟值非法/缺失时的兜底）
    const int MAX_AUTO_TRACKERS       = 64;
    const int MAX_ONCE_SPOTS          = 64;

    struct AutoDeployTracker
    {
        DWORD uniqueID;
        int   cellX;
        int   cellY;
        int   stillFrames;
    };

    AutoDeployTracker g_AutoTrackers[MAX_AUTO_TRACKERS];

    // -----------------------------------------------------------------------
    // AllowCtrlDeploy.AutoDeployOnce
    //   单位被自动部署后，记录“部署位置 + 单位类型”。之后同类型的单位如果
    //   出现在这个位置附近（建筑收起后生成的新单位就在原地），就不再自动部署。
    //   这样即使收起产生的是一个全新的 UnitClass（UniqueID 全变），也能拦住。
    // -----------------------------------------------------------------------
    struct AutoDeploySpot
    {
        std::string id;
        int   cellX;
        int   cellY;
        DWORD bldID;      // 自动部署产生的建筑
        int   phase;      // 0=等建筑出现 1=等建筑消失 2=等收起后的新单位 3=已完成
        int   waitFrame;  // 进入 phase 2 的帧号
    };

    AutoDeploySpot g_OnceSpots[MAX_ONCE_SPOTS];
    int            g_OnceSpotCount = 0;

    // AutoDeployOnce：已经自动部署过的载具 UniqueID
    // （收起产生的新载具出现在原地时，把它的 ID 记进来，之后它开到哪都不会再自动部署）
    DWORD g_OnceIDs[MAX_ONCE_SPOTS];
    int   g_OnceIDCount = 0;

    bool IsOnceIDBlocked(DWORD uniqueID)
    {
        for (int i = 0; i < g_OnceIDCount; ++i)
        {
            if (g_OnceIDs[i] == uniqueID)
                return true;
        }
        return false;
    }

    void AddOnceID(DWORD uniqueID)
    {
        if (uniqueID == 0 || g_OnceIDCount >= MAX_ONCE_SPOTS)
            return;
        for (int i = 0; i < g_OnceIDCount; ++i)
        {
            if (g_OnceIDs[i] == uniqueID)
                return;
        }
        g_OnceIDs[g_OnceIDCount++] = uniqueID;
    }

    bool IsOnceSpotBlocked(const char* pszID, int cellX, int cellY)
    {
        for (int i = 0; i < g_OnceSpotCount; ++i)
        {
            if (_stricmp(g_OnceSpots[i].id.c_str(), pszID) != 0)
                continue;

            const int dx = cellX - g_OnceSpots[i].cellX;
            const int dy = cellY - g_OnceSpots[i].cellY;

            // 允许 8 格误差：建筑收起时新单位可能落在建筑地基边缘外
            if (dx >= -8 && dx <= 8 && dy >= -8 && dy <= 8)
                return true;
        }

        return false;
    }

    void AddOnceSpot(const char* pszID, int cellX, int cellY)
    {
        if (g_OnceSpotCount >= MAX_ONCE_SPOTS)
            return;

        AutoDeploySpot* pSpot = &g_OnceSpots[g_OnceSpotCount++];
        pSpot->id        = pszID ? pszID : "";
        pSpot->cellX     = cellX;
        pSpot->cellY     = cellY;
        pSpot->bldID     = 0;
        pSpot->phase     = 0;
        pSpot->waitFrame = 0;
    }

    BuildingClass* FindBuildingAtCell(int cellX, int cellY)
    {
        for (int i = 0; i < BuildingClass::Array.Count; ++i)
        {
            BuildingClass* pBld = BuildingClass::Array.GetItem(i);
            if (!pBld || !pBld->Type) continue;
            if (pBld->Owner != HouseClass::CurrentPlayer) continue;

            CellClass* pCell = pBld->GetCell();
            if (!pCell) continue;
            if (pCell->MapCoords.X == cellX && pCell->MapCoords.Y == cellY)
                return pBld;
        }
        return nullptr;
    }

    bool IsBuildingAlive(DWORD uniqueID)
    {
        if (uniqueID == 0) return false;
        for (int i = 0; i < BuildingClass::Array.Count; ++i)
        {
            BuildingClass* pBld = BuildingClass::Array.GetItem(i);
            if (pBld && pBld->UniqueID == uniqueID)
                return true;
        }
        return false;
    }

    void ResetAutoTracker(AutoDeployTracker& tracker)
    {
        tracker.uniqueID    = 0;
        tracker.cellX       = 0;
        tracker.cellY       = 0;
        tracker.stillFrames = 0;
    }

    AutoDeployTracker* FindOrCreateAutoTracker(DWORD uniqueID)
    {
        for (int i = 0; i < MAX_AUTO_TRACKERS; ++i)
        {
            if (g_AutoTrackers[i].uniqueID == uniqueID)
                return &g_AutoTrackers[i];
        }

        for (int i = 0; i < MAX_AUTO_TRACKERS; ++i)
        {
            if (g_AutoTrackers[i].uniqueID == 0)
            {
                ResetAutoTracker(g_AutoTrackers[i]);
                g_AutoTrackers[i].uniqueID = uniqueID;
                return &g_AutoTrackers[i];
            }
        }

        return nullptr;
    }
}

// 把「自动部署出来的那栋建筑」和它收起后生成的载具绑起来：
// 建筑消失的那一刻，在它原来的格子上找同型载具，把它的 UniqueID 记进已用名单。
void PollOnceSites()
{
    for (int i = 0; i < g_OnceSpotCount; ++i)
    {
        AutoDeploySpot& site = g_OnceSpots[i];
        if (site.phase >= 3) continue;

        if (site.phase == 0)
        {
            BuildingClass* pBld = FindBuildingAtCell(site.cellX, site.cellY);
            if (pBld)
            {
                site.bldID = pBld->UniqueID;
                site.phase = 1;
                Log("[once] tracking building=%u at (%d, %d)",
                    site.bldID, site.cellX, site.cellY);
            }
            continue;
        }

        if (site.phase == 1)
        {
            if (!IsBuildingAlive(site.bldID))
            {
                site.phase     = 2;
                site.waitFrame = g_Frame;
                Log("[once] building=%u gone, waiting for unit", site.bldID);
            }
            continue;
        }

        // phase 2：建筑已收起，在它原来的位置找新载具
        for (int k = 0; k < TechnoClass::Array.Count; ++k)
        {
            TechnoClass* pTechno = TechnoClass::Array.GetItem(k);
            if (!pTechno || pTechno->WhatAmI() != AbstractType::Unit) continue;
            if (pTechno->Owner != HouseClass::CurrentPlayer) continue;
            UnitClass* pUnit = static_cast<UnitClass*>(pTechno);
            if (!pUnit->Type || _stricmp(pUnit->Type->ID, site.id.c_str()) != 0) continue;

            CellClass* pCell = pTechno->GetCell();
            if (!pCell) continue;

            const int dx = pCell->MapCoords.X - site.cellX;
            const int dy = pCell->MapCoords.Y - site.cellY;
            if (dx < -3 || dx > 3 || dy < -3 || dy > 3) continue;

            AddOnceID(pTechno->UniqueID);
            site.phase = 3;
            Log("[once] adopt unit=%u at (%d, %d) from building=%u",
                pTechno->UniqueID, pCell->MapCoords.X, pCell->MapCoords.Y, site.bldID);
            break;
        }

        if (site.phase == 2 && (g_Frame - site.waitFrame) > 90)
            site.phase = 3;   // 90 帧内没等到，放弃
    }
}

void PollAutoDeploy()
{
    // 清理已经不存在或已被处理的单位记录
    for (int i = 0; i < MAX_AUTO_TRACKERS; ++i)
    {
        if (g_AutoTrackers[i].uniqueID != 0 &&
            !FindUnitByUniqueID(g_AutoTrackers[i].uniqueID))
        {
            ResetAutoTracker(g_AutoTrackers[i]);
        }
    }

    const int count = TechnoClass::Array.Count;

    for (int i = 0; i < count; ++i)
    {
        TechnoClass* pTechno = TechnoClass::Array.GetItem(i);
        if (!pTechno || pTechno->WhatAmI() != AbstractType::Unit)
            continue;

        UnitClass* pUnit = static_cast<UnitClass*>(pTechno);

        if (pUnit->Owner != HouseClass::CurrentPlayer)
            continue;

        // 只查 LoadFromINI 填好的缓存；运行期绝不读盘。
        const UnitSwitchEntry* pEntry = pUnit->Type
            ? FindUnitSwitch(pUnit->Type->ID) : nullptr;

        // AutoDeploy 自成一路：只认自己的开关，不要求 AllowCtrlDeploy=yes。
        if (!pEntry || !pEntry->bAutoDeploy)
            continue;

        // 已经部署或正在部署：清掉计时
        if (!IsDeployableUnit(pUnit))
        {
            AutoDeployTracker* pTracker = FindOrCreateAutoTracker(pUnit->UniqueID);
            if (pTracker)
                ResetAutoTracker(*pTracker);
            continue;
        }

        // 交给 PollIntents 处理
        if (HasDeployIntent(pUnit->UniqueID))
            continue;

        CellClass* pCell = pUnit->GetCell();
        if (!pCell)
            continue;

        // AutoDeployOnce：自动部署过一次之后，同一个单位（含收起后生成的新单位）
        // 不再参与闲置自动部署。与 DeployOnArrive 完全独立。
        if (pEntry->bAutoOnce)
        {
            if (IsOnceIDBlocked(pUnit->UniqueID))
            {
                if ((g_Frame % 120) == 0)
                    Log("[once] skip unit=%u (already auto-deployed once)", pUnit->UniqueID);
                continue;
            }

            // 出现在曾经自动部署过的位置，且同类型：这是收起生成的新单位，认领它
            if (IsOnceSpotBlocked(pEntry->id.c_str(), pCell->MapCoords.X, pCell->MapCoords.Y))
            {
                AddOnceID(pUnit->UniqueID);
                Log("[once] adopt unit=%u at (%d, %d) - undeployed from auto-deployed site",
                    pUnit->UniqueID, pCell->MapCoords.X, pCell->MapCoords.Y);
                continue;
            }
        }

        AutoDeployTracker* pTracker = FindOrCreateAutoTracker(pUnit->UniqueID);
        if (!pTracker)
            continue;

        // 正在移动或正在攻击：不算闲置
        if (pUnit->Destination || pUnit->Target)
        {
            pTracker->stillFrames = 0;
            continue;
        }

        const int cellX = pCell->MapCoords.X;
        const int cellY = pCell->MapCoords.Y;

        if (pTracker->cellX != cellX || pTracker->cellY != cellY)
        {
            pTracker->cellX       = cellX;
            pTracker->cellY       = cellY;
            pTracker->stillFrames = 0;
            continue;
        }

        ++pTracker->stillFrames;

        const int delay = (pEntry->nAutoDeployDelay > 0)
            ? pEntry->nAutoDeployDelay : AUTO_DEPLOY_IDLE_FRAMES;

        if (pTracker->stillFrames < delay)
            continue;

        pTracker->stillFrames = 0;

        if (TryToDeployUnit(pUnit))
        {
            if (pEntry->bAutoOnce)
            {
                AddOnceSpot(pEntry->id.c_str(), cellX, cellY);
                AddOnceID(pUnit->UniqueID);
                Log("[autodeploy] unit=%u idle at (%d, %d), deployed (only once)",
                    pUnit->UniqueID, cellX, cellY);
            }
            else
            {
                Log("[autodeploy] unit=%u idle at (%d, %d), deployed",
                    pUnit->UniqueID, cellX, cellY);
            }
        }
    }
}
