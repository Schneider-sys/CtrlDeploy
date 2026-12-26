#include "DeployTarget.h"

#include "Config/DeployKey.h"
#include "Core/Log.h"
#include "DeployIntent.h"
#include "Game/GameApi.h"
#include "UndeployWatch.h"

DeployTarget FindSelectedDeployTarget(bool bLog)
{
    DeployTarget target;

    const int selCount = ObjectClass::CurrentObjects.Count;
    for (int i = 0; i < selCount; ++i)
    {
        ObjectClass* pObj = ObjectClass::CurrentObjects.GetItem(i);
        if (!pObj)
            continue;

        // 载具优先：选中里只要有符合条件的载具，就按“开过去再部署”处理
        if (!target.pUnit && pObj->WhatAmI() == AbstractType::Unit)
        {
            UnitClass* pCandidate = static_cast<UnitClass*>(pObj);
            if (IsDeployableUnit(pCandidate)
                && pCandidate->Owner == HouseClass::CurrentPlayer)
            {
                const UnitSwitchEntry* pEntry = FindUnitSwitch(pCandidate->Type->ID);
                if (IsDeploySwitchEnabled(pEntry) && IsDeployKeyDown(pEntry->nDeployKey))
                {
                    target.pUnit    = pCandidate;
                    target.pEntry   = pEntry;
                    target.pBldType = pCandidate->Type->DeploysInto;
                    continue;
                }
            }
        }

        if (target.pUnit || target.pBld || pObj->WhatAmI() != AbstractType::Building)
            continue;

        // 建筑：必须能收回成载具，且建筑段或收回后的载具段写了 AllowCtrlDeploy=yes
        BuildingClass* pCandidate = static_cast<BuildingClass*>(pObj);
        if (!pCandidate->Type || !pCandidate->Type->UndeploysInto)
        {
            if (bLog) Log("[bld] skip %s (no UndeploysInto)",
                          pCandidate->Type ? pCandidate->Type->ID : "?");
            continue;
        }

        if (pCandidate->Owner != HouseClass::CurrentPlayer)
        {
            if (bLog) Log("[bld] skip %s (not current player)", pCandidate->Type->ID);
            continue;
        }

        if (pCandidate->CurrentMission == Mission::Construction
            || pCandidate->CurrentMission == Mission::Selling)
        {
            if (bLog) Log("[bld] skip %s (mission=%d busy)",
                          pCandidate->Type->ID, static_cast<int>(pCandidate->CurrentMission));
            continue;
        }

        // 建筑段自己写了 AllowCtrlDeploy 就按建筑段算；
        // 没写则退回“收回后那个载具”的配置（兼容旧写法）。
        const UnitSwitchEntry* pEntry = FindUnitSwitch(pCandidate->Type->ID);
        if (!IsDeploySwitchEnabled(pEntry))
            pEntry = FindUnitSwitch(pCandidate->Type->UndeploysInto->ID);
        if (!IsDeploySwitchEnabled(pEntry))
        {
            if (bLog) Log("[bld] skip %s (no AllowCtrlDeploy on %s nor %s)",
                          pCandidate->Type->ID, pCandidate->Type->ID,
                          pCandidate->Type->UndeploysInto->ID);
            continue;
        }

        if (!IsDeployKeyDown(pEntry->nDeployKey))
        {
            if (bLog) Log("[bld] skip %s (key %d not down)",
                          pCandidate->Type->ID, pEntry->nDeployKey);
            continue;
        }

        // 不检查 CanBeSold：Unsellable=yes 的建筑（例如 NAFIST 机动战车工厂）
        // 照样能靠 UndeploysInto 收回成载具，游戏内部就是用这条路径卖出去的。
        if (!pCandidate->CanBeSold())
            Log("[bld] %s Unsellable, selling anyway (-> %s)",
                pCandidate->Type->ID, pCandidate->Type->UndeploysInto->ID);

        target.pBld   = pCandidate;
        target.pEntry = pEntry;

        // 预览用“收回后的载具再部署会变成什么建筑”，正常就是它自己
        target.pBldType = pCandidate->Type->UndeploysInto->DeploysInto
            ? pCandidate->Type->UndeploysInto->DeploysInto
            : pCandidate->Type;
    }

    return target;
}

bool HandleDeployClick(LPARAM lParam)
{
    DeployTarget target = FindSelectedDeployTarget(true);

    UnitClass*     pUnit = target.pUnit;
    BuildingClass* pBld  = target.pBld;

    if (!pUnit && !pBld)
        return false;   // 没有可部署单位/建筑，这次点击与原版一致

    // WM_LBUTTONUP 的 lParam 是客户区坐标，和游戏内部点击处理用的坐标一致
    Point2D pt;
    pt.X = static_cast<int>(static_cast<short>(LOWORD(lParam)));
    pt.Y = static_cast<int>(static_cast<short>(HIWORD(lParam)));

    CellStruct clickedCell = { 0, 0 };
    CoordStruct unusedCoord = {};
    ObjectClass* pTarget = nullptr;
    BYTE a5 = 0;
    BYTE a6 = 0;

    // 点在 UI 上（侧边栏等）直接忽略
    if (!CallProcessClickCoords(&pt, &clickedCell, &unusedCoord, &pTarget, &a5, &a6))
        return false;

    // 点在单位/建筑上不是“指定位置部署”，交给游戏的攻击逻辑
    if (pTarget)
        return false;

    CellClass* pTargetCell = MapClass::Instance.TryGetCellAt(clickedCell);
    if (!pTargetCell)
        return false;

    if (pUnit)
    {
        Log("[click] unit=%u deploy at cell=(%d, %d)",
            pUnit->UniqueID,
            static_cast<int>(clickedCell.X), static_cast<int>(clickedCell.Y));

        AddIntent(pUnit,
                  static_cast<int>(clickedCell.X),
                  static_cast<int>(clickedCell.Y),
                  target.pEntry && target.pEntry->bDeployOnArrive);

        // 紧跟着游戏这次的点击处理，确保单位处于 Move 任务后立刻出发。
        // 需要这个功能的单位（MCV、基地车之类）一般没有武器，Ctrl+左键不会
        // 让游戏下出真正的攻击命令，所以这里通常只是幂等地把任务确认成 Move；
        // 真出现攻击任务时，PollIntents 也会在下一轮把它纠正回来。
        pUnit->QueueMission(Mission::Move, true);
        SetUnitDestination(pUnit, pTargetCell);

        return true;
    }

    // 建筑：先正常反部署成载具（本质是“卖”出去），再让载具开往目标格。
    // ArchiveTarget 是原版“反部署后去哪”的落点，载具生成后会自己往那边走。
    const CellStruct bldCell = pBld->GetMapCoords();

    Log("[click] building=%u undeploy -> cell=(%d, %d)",
        pBld->UniqueID,
        static_cast<int>(clickedCell.X), static_cast<int>(clickedCell.Y));

    const UnitSwitchEntry* pBldEntry = FindUnitSwitch(pBld->Type->ID);
    const UnitSwitchEntry* pCarEntry = FindUnitSwitch(pBld->Type->UndeploysInto->ID);
    const bool bDeployOnArrive = (pBldEntry && pBldEntry->bDeployOnArrive)
                              || (pCarEntry && pCarEntry->bDeployOnArrive);

    SetBuildingArchiveTarget(pBld, pTargetCell);
    AddUndeployWatch(pBld->Type->UndeploysInto,
                     static_cast<int>(bldCell.X), static_cast<int>(bldCell.Y),
                     static_cast<int>(clickedCell.X), static_cast<int>(clickedCell.Y),
                     bDeployOnArrive);

    pBld->Sell(-1);

    return true;
}
