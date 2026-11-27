# -*- coding: utf-8 -*-
import io
p = "src/CtrlDeploy.cpp"
with io.open(p, "r", encoding="utf-8-sig", newline="") as f:
    t = f.read()

# 1) 结构体加字段
old = """struct UnitSwitchEntry
{
    char szID[0x18];
    bool bAllow;          // AllowCtrlDeploy
    bool bShow;           // AllowCtrlDeploy.ShowBuilding
    int  nTranslucency;   // AllowCtrlDeploy.Translucency(0/25/50/75)
};"""
new = """struct UnitSwitchEntry
{
    char szID[0x18];
    bool bAllow;          // AllowCtrlDeploy
    bool bShow;           // AllowCtrlDeploy.ShowBuilding
    bool bAutoDeploy;     // AllowCtrlDeploy.AutoDeploy
    int  nTranslucency;   // AllowCtrlDeploy.Translucency(0/25/50/75)
};"""
assert old in t
t = t.replace(old, new, 1)

# 2) 头部注释补子键说明
old = """// 只有写了这个键(且为 yes/true/1)的单位才会响应 Ctrl+左键指定位置部署。
// 不写就是关闭,游戏行为与没有本 DLL 时一致。
// 这里只读取 INI,不修改任何规则文件。"""
new = """// 只有写了这个键(且为 yes/true/1)的单位才会响应 Ctrl+左键指定位置部署。
// 不写就是关闭,游戏行为与没有本 DLL 时一致。
// 这里只读取 INI,不修改任何规则文件。
//
// 可选子键:
//   AllowCtrlDeploy.ShowBuilding=yes     指针处显示部署后建筑预览
//   AllowCtrlDeploy.Translucency=75      预览透明度 0/25/50/75
//   AllowCtrlDeploy.AutoDeploy=yes       单位闲置约 4 秒后自动部署"""
assert old in t
t = t.replace(old, new, 1)

# 3) 读取 AutoDeploy
old = """        if (!entry.bShow)
        {
            szValue[0] = 0;
            GetPrivateProfileStringA(pszSection, "AllowCtrlDeploy.ShowBuilding", "no",
                                     szValue, sizeof(szValue), szPath);
            entry.bShow = ParseYesNo(szValue);
        }"""
new = """        if (!entry.bShow)
        {
            szValue[0] = 0;
            GetPrivateProfileStringA(pszSection, "AllowCtrlDeploy.ShowBuilding", "no",
                                     szValue, sizeof(szValue), szPath);
            entry.bShow = ParseYesNo(szValue);
        }

        if (!entry.bAutoDeploy)
        {
            szValue[0] = 0;
            GetPrivateProfileStringA(pszSection, "AllowCtrlDeploy.AutoDeploy", "no",
                                     szValue, sizeof(szValue), szPath);
            entry.bAutoDeploy = ParseYesNo(szValue);
        }"""
assert old in t
t = t.replace(old, new, 1)

# 4) 初始化
old = """    pEntry->bAllow        = false;
    pEntry->bShow         = false;
    pEntry->nTranslucency = 75;"""
new = """    pEntry->bAllow        = false;
    pEntry->bShow         = false;
    pEntry->bAutoDeploy   = false;
    pEntry->nTranslucency = 75;"""
assert old in t
t = t.replace(old, new, 1)

# 5) 日志
old = """    Log("[switch] %s AllowCtrlDeploy=%s ShowBuilding=%s Translucency=%d",
        pszUnitID, pEntry->bAllow ? "yes" : "no",
        pEntry->bShow ? "yes" : "no", pEntry->nTranslucency);"""
new = """    Log("[switch] %s AllowCtrlDeploy=%s ShowBuilding=%s AutoDeploy=%s Translucency=%d",
        pszUnitID, pEntry->bAllow ? "yes" : "no",
        pEntry->bShow ? "yes" : "no",
        pEntry->bAutoDeploy ? "yes" : "no", pEntry->nTranslucency);"""
assert old in t
t = t.replace(old, new, 1)

# 6) 在 Hook B 注释前插入 PollAutoDeploy
anchor = """// ---------------------------------------------------------------------------
// Hook B: MainLoop 每逻辑帧执行一次"""
assert anchor in t

auto_code = """// ---------------------------------------------------------------------------
// AllowCtrlDeploy.AutoDeploy:闲置自动部署
//
// 单位满足以下全部条件时,连续闲置 AUTO_DEPLOY_IDLE_FRAMES 个逻辑帧后
// 自动调用 UnitClass::TryToDeploy():
//   - 属于当前玩家
//   - 有 DeploysInto,且单位段开启 AllowCtrlDeploy 与 AllowCtrlDeploy.AutoDeploy
//   - 不在 Ctrl 部署意图表中(由 PollIntents 处理)
//   - 没有移动目的地,也没有攻击目标
//   - 所在格连续若干帧不变
// 没有写 AutoDeploy 的单位完全不受影响。
// ---------------------------------------------------------------------------
static const int AUTO_DEPLOY_IDLE_FRAMES = 60;   // 约 4 秒
static const int MAX_AUTO_TRACKERS       = 64;

struct AutoDeployTracker
{
    DWORD uniqueID;
    int   cellX;
    int   cellY;
    int   stillFrames;
};

static AutoDeployTracker g_AutoTrackers[MAX_AUTO_TRACKERS];

static void ResetAutoTracker(AutoDeployTracker& tracker)
{
    tracker.uniqueID    = 0;
    tracker.cellX       = 0;
    tracker.cellY       = 0;
    tracker.stillFrames = 0;
}

static bool HasDeployIntent(DWORD uniqueID)
{
    for (int i = 0; i < g_IntentCount; ++i)
    {
        if (g_Intents[i].uniqueID == uniqueID)
            return true;
    }

    return false;
}

static AutoDeployTracker* FindOrCreateAutoTracker(DWORD uniqueID)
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

static void PollAutoDeploy()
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

        UnitSwitchEntry* pEntry = pUnit->Type
            ? FindOrLoadUnitSwitch(pUnit->Type->ID) : nullptr;

        if (!pEntry || !pEntry->bAllow || !pEntry->bAutoDeploy)
            continue;

        // 已经部署或正在部署:清掉计时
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

        AutoDeployTracker* pTracker = FindOrCreateAutoTracker(pUnit->UniqueID);
        if (!pTracker)
            continue;

        // 正在移动或正在攻击:不算闲置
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

        if (pTracker->stillFrames < AUTO_DEPLOY_IDLE_FRAMES)
            continue;

        pTracker->stillFrames = 0;

        if (GetTryToDeployFn()(pUnit))
        {
            Log("[autodeploy] unit=%u idle at (%d, %d), deployed",
                pUnit->UniqueID, cellX, cellY);
        }
    }
}

"""
t = t.replace(anchor, auto_code + anchor, 1)

# 7) Hook B 调用
old = """    // 维护已记录的部署意图(到达目标格后触发 TryToDeploy)
    if (g_IntentCount > 0)
        PollIntents();"""
new = """    // 闲置自动部署(AllowCtrlDeploy.AutoDeploy=yes)
    PollAutoDeploy();

    // 维护已记录的部署意图(到达目标格后触发 TryToDeploy)
    if (g_IntentCount > 0)
        PollIntents();"""
assert old in t
t = t.replace(old, new, 1)

with io.open(p, "w", encoding="utf-8-sig", newline="") as f:
    f.write(t)
print("patched")
