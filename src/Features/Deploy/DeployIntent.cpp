#include "DeployIntent.h"

#include "Core/Frame.h"
#include "Core/Log.h"
#include "Game/GameApi.h"

namespace
{
    const int MAX_INTENTS          = 32;    // 同时记录的部署意图上限
    const int INTENT_TIMEOUT       = 1800;  // 意图超时（逻辑帧），约 2 分钟
    const int MIN_SETTLE_FRAMES    = 8;     // 设置意图后至少等待的帧数
    const int STAGNANT_FRAMES      = 30;    // 位置多久不变视为“已停住”（约 2 秒）
    const int MAX_DEPLOY_DISTANCE  = 0;     // 必须在目标格原地展开（1 格都不凑合）
    const int RESEND_INTERVAL      = 20;    // 重新下发移动命令的最小帧间隔

    struct DeployIntent
    {
        UnitClass* pUnit;            // 记录时的单位指针（仅用于一致性校验）
        DWORD      uniqueID;         // 单位唯一 ID（主索引）
        int        cellX;            // 目标格 X
        int        cellY;            // 目标格 Y
        int        startFrame;       // 意图建立的帧号
        int        lastCellX;        // 上一次观测到的所在格 X
        int        lastCellY;        // 上一次观测到的所在格 Y
        int        lastMoveFrame;    // 上一次位置变化的帧号
        int        lastCommandFrame; // 上一次重新下发移动命令的帧号
        int        cooldownFrame;    // 下一次允许尝试部署的帧号（失败/停车后延后）
        int        failedTries;      // 部署尝试失败次数
        bool       bDeployOnArrive;  // 到点是否展开（载具段或来源建筑段任一写了 DeployOnArrive）
    };

    DeployIntent g_Intents[MAX_INTENTS];
    int          g_IntentCount = 0;

    void RemoveIntentAt(int index)
    {
        if (index < 0 || index >= g_IntentCount)
            return;

        g_Intents[index] = g_Intents[--g_IntentCount];
    }
}

bool HasDeployIntent(DWORD uniqueID)
{
    for (int i = 0; i < g_IntentCount; ++i)
    {
        if (g_Intents[i].uniqueID == uniqueID)
            return true;
    }

    return false;
}

void AbandonAllIntents(const char* pszReason)
{
    if (g_IntentCount <= 0)
        return;

    Log("[intent] abandoning %d pending deploy(s) (%s)", g_IntentCount,
        pszReason ? pszReason : "?");
    g_IntentCount = 0;
}

void AddIntent(UnitClass* pUnit, int cellX, int cellY, bool bDeployOnArrive)
{
    if (!pUnit)
        return;

    const DWORD uniqueID = pUnit->UniqueID;

    // 已经为该单位记录过意图：更新目标格与计时
    for (int i = 0; i < g_IntentCount; ++i)
    {
        if (g_Intents[i].uniqueID != uniqueID)
            continue;

        DeployIntent& existing = g_Intents[i];
        const bool bMovedTarget = (existing.cellX != cellX || existing.cellY != cellY);

        existing.pUnit = pUnit;
        existing.cellX = cellX;
        existing.cellY = cellY;
        existing.bDeployOnArrive = bDeployOnArrive;

        // 只有目标格真的变了才重置计时；重复统一下发同一条移动命令
        // 不应该让超时 / 稳定判定被无限推迟。
        if (bMovedTarget)
        {
            existing.startFrame       = g_Frame;
            existing.lastMoveFrame    = g_Frame;
            existing.lastCommandFrame = g_Frame;
        }

        Log("[intent] updated unit=%u -> (%d, %d) frame=%d",
            uniqueID, cellX, cellY, g_Frame);
        return;
    }

    // 表满：丢掉最老的一条
    if (g_IntentCount >= MAX_INTENTS)
    {
        int oldest = 0;
        for (int i = 1; i < g_IntentCount; ++i)
        {
            if (g_Intents[i].startFrame < g_Intents[oldest].startFrame)
                oldest = i;
        }
        Log("[intent] table full, dropping unit=%u", g_Intents[oldest].uniqueID);
        RemoveIntentAt(oldest);
    }

    DeployIntent& intent = g_Intents[g_IntentCount++];
    intent.pUnit            = pUnit;
    intent.uniqueID         = uniqueID;
    intent.cellX            = cellX;
    intent.cellY            = cellY;
    intent.startFrame       = g_Frame;
    intent.lastCellX        = -1;
    intent.lastCellY        = -1;
    intent.lastMoveFrame    = g_Frame;
    intent.lastCommandFrame = g_Frame;
    intent.cooldownFrame    = g_Frame;
    intent.failedTries      = 0;
    intent.bDeployOnArrive  = bDeployOnArrive;

    Log("[intent] added unit=%u -> (%d, %d) frame=%d",
        uniqueID, cellX, cellY, g_Frame);
}

void PollIntents()
{
    for (int i = 0; i < g_IntentCount; )
    {
        DeployIntent& intent = g_Intents[i];

        UnitClass* pUnit = FindUnitByUniqueID(intent.uniqueID);

        // 单位已经不存在（被摧毁 / 已经变成建筑 / 单位 ID 失效）
        if (!pUnit || pUnit != intent.pUnit)
        {
            Log("[intent] drop unit=%u (gone)", intent.uniqueID);
            RemoveIntentAt(i);
            continue;
        }

        // 单位已经处于部署流程中，或已经不是可部署单位
        if (!IsDeployableUnit(pUnit))
        {
            Log("[intent] drop unit=%u (not deployable now)", intent.uniqueID);
            RemoveIntentAt(i);
            continue;
        }

        CellClass* pCell = pUnit->GetCell();
        if (!pCell)
        {
            RemoveIntentAt(i);
            continue;
        }

        const int curX = static_cast<int>(pCell->MapCoords.X);
        const int curY = static_cast<int>(pCell->MapCoords.Y);

        // 更新“最后一次移动”的帧号
        if (curX != intent.lastCellX || curY != intent.lastCellY)
        {
            intent.lastCellX     = curX;
            intent.lastCellY     = curY;
            intent.lastMoveFrame = g_Frame;
        }

        const int dx   = curX - intent.cellX;
        const int dy   = curY - intent.cellY;
        const int dist = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
        const int age  = g_Frame - intent.startFrame;

        const bool inRange = (dist <= MAX_DEPLOY_DISTANCE);

        // 游戏原生把 Ctrl+左键解释为“强制攻击”，会给单位下攻击命令，
        // 覆盖掉我们的 SetDestination。这里持续检查单位的目标格：
        // 只要它不再指向我们指定的格子，就重新下发移动命令。
        if (!inRange)
        {
            CellStruct targetCell;
            targetCell.X = static_cast<short>(intent.cellX);
            targetCell.Y = static_cast<short>(intent.cellY);

            AbstractClass* pCurDest = pUnit->Destination;
            bool bFollowing = false;

            if (pCurDest && pCurDest->WhatAmI() == AbstractType::Cell)
            {
                CellClass* pCurCell = static_cast<CellClass*>(pCurDest);
                bFollowing = (static_cast<int>(pCurCell->MapCoords.X) == intent.cellX &&
                              static_cast<int>(pCurCell->MapCoords.Y) == intent.cellY);
            }

            // 单位还在按“移动”任务走，才算真的在前往目标格。
            // 如果目的地被游戏改成了“攻击地面”（Ctrl+左键的原生语义），
            // 单位会停在射程边缘开火而不是走过去，所以这里也要重新下发。
            const bool bMoving = (pUnit->CurrentMission == Mission::Move);

            if ((!bFollowing || !bMoving) &&
                (g_Frame - intent.lastCommandFrame) >= RESEND_INTERVAL)
            {
                // 攻击任务会一直让车停在射程边缘。先把任务切回 Move，
                // 否则 SetDestination 只是设了个到不了的目的地。
                if (!bMoving)
                {
                    if (pUnit->QueueMission(Mission::Move, true))
                    {
                        Log("[mission] unit=%u -> Move", intent.uniqueID);
                    }
                }

                CellClass* pTargetCell = MapClass::Instance.GetCellAt(targetCell);
                if (pTargetCell)
                {
                    SetUnitDestination(pUnit, pTargetCell);
                    intent.lastCommandFrame = g_Frame;

                    Log("[resend] unit=%u -> (%d, %d) frame=%d",
                        intent.uniqueID, intent.cellX, intent.cellY, g_Frame);
                }
            }
        }

        const bool stopped  = (pUnit->Destination == nullptr);
        const bool stagnant = (g_Frame - intent.lastMoveFrame) > STAGNANT_FRAMES;

        // 到点是否展开只由 DeployOnArrive 决定（载具段或来源建筑段任一写了都算）：
        //   AllowCtrlDeploy=yes 只负责“走到指定位置”；
        //   DeployOnArrive=yes  才让单位在到达后展开。
        const bool bDeployOnArrive = intent.bDeployOnArrive;

        // 到点了但没开 DeployOnArrive：停在这儿，任务结束
        // （仍要求单位真正停下，否则单位被挡在容差边缘时会被误判成“已到”）
        if (inRange && (stopped || stagnant) && !bDeployOnArrive)
        {
            if (!stopped)
            {
                ++i;
                continue;
            }

            Log("[arrive] unit=%u at (%d, %d) (no DeployOnArrive, staying)",
                intent.uniqueID, curX, curY);
            RemoveIntentAt(i);
            continue;
        }

        const bool canDeploy = bDeployOnArrive && (age >= MIN_SETTLE_FRAMES) && inRange && (stopped || stagnant);

        if (canDeploy)
        {
            // 原版 TryToDeploy 只在单位真正静止（没有寻路目的地）时成功。
            // 单位被挡住停在容差内时 Destination 仍非空，直接调用会返回 false，
            // 所以先把目的地清掉、任务切到原地守备，等它停稳（下一帧起）再展开。
            if (!stopped)
            {
                Log("[stop] unit=%u at (%d, %d) still has destination, halting",
                    intent.uniqueID, curX, curY);

                SetUnitDestination(pUnit, nullptr);
                if (pUnit->CurrentMission == Mission::Move)
                    pUnit->QueueMission(Mission::Guard, true);

                intent.lastCommandFrame = g_Frame;
                intent.cooldownFrame    = g_Frame + 10;
                ++i;
                continue;
            }

            if (g_Frame < intent.cooldownFrame)
            {
                ++i;
                continue;
            }

            Log("[deploy] unit=%u at (%d, %d) target (%d, %d) dist=%d age=%d stopped=%d deploying=%d",
                intent.uniqueID, curX, curY, intent.cellX, intent.cellY,
                dist, age, stopped ? 1 : 0, pUnit->Deploying ? 1 : 0);

            const bool ok = TryToDeployUnit(pUnit);

            Log("[deploy] unit=%u result=%s", intent.uniqueID, ok ? "true" : "false");

            // 展开失败（常见：旁边还有单位/障碍，建筑地基放不下）时保留意图，
            // 隔一段时间再试，而不是一次失败就放弃。
            if (!ok)
            {
                // TryToDeploy 内部可能已经把车转交成建筑（这时函数返回值不可靠），
                // 车没了就当它已经展开，别再重试。
                if (!FindUnitByUniqueID(intent.uniqueID))
                {
                    Log("[deploy] unit=%u result=false but unit gone (turned into building)",
                        intent.uniqueID);
                    RemoveIntentAt(i);
                    continue;
                }

                ++intent.failedTries;

                if (intent.failedTries < 10)
                {
                    intent.cooldownFrame = g_Frame + 60;
                    ++i;
                    continue;
                }

                Log("[deploy] unit=%u giving up after %d tries",
                    intent.uniqueID, intent.failedTries);
            }

            RemoveIntentAt(i);
            continue;
        }

        if (age > INTENT_TIMEOUT)
        {
            Log("[intent] timeout unit=%u dist=%d age=%d", intent.uniqueID, dist, age);
            RemoveIntentAt(i);
            continue;
        }

        ++i;
    }
}
