# -*- coding: utf-8 -*-
import io
p = "src/CtrlDeploy.cpp"
with io.open(p, "r", encoding="utf-8-sig", newline="") as f:
    t = f.read()

# 1) includes
old = '#include "YRpp.h"\n#include "Syringe.h"\n'
new = ('#include "YRpp.h"\n#include "Syringe.h"\n\n'
       '#include <WWMouseClass.h>\n'
       '#include <FileFormats/SHP.h>\n'
       '#include <stdlib.h>\n')
assert old in t
t = t.replace(old, new, 1)

# 2) 开关段整体替换
start = "static const int MAX_UNIT_SWITCHES = 128;"
end = """static bool IsCtrlDeployAllowed(UnitClass* pUnit)
{
    return pUnit && pUnit->Type && QueryAllowCtrlDeploy(pUnit->Type->ID);
}"""
i = t.index(start)
j = t.index(end) + len(end)

block = r'''static const int MAX_UNIT_SWITCHES = 128;

struct UnitSwitchEntry
{
    char szID[0x18];
    bool bAllow;          // AllowCtrlDeploy
    bool bShow;           // AllowCtrlDeploy.ShowBuilding
    int  nTranslucency;   // AllowCtrlDeploy.Translucency(0/25/50/75)
};

static UnitSwitchEntry g_UnitSwitches[MAX_UNIT_SWITCHES];
static int             g_UnitSwitchCount = 0;

static bool ParseYesNo(const char* pszValue)
{
    return pszValue && (_stricmp(pszValue, "yes") == 0 ||
                        _stricmp(pszValue, "true") == 0 ||
                        _stricmp(pszValue, "1") == 0);
}

static void ReadUnitSwitchFromINI(const char* pszSection, UnitSwitchEntry& entry)
{
    if (!g_GameDir[0])
        return;

    static const char* const s_pRuleFiles[] = { "rulesmd.ini", "rules.ini" };

    for (int i = 0; i < 2; ++i)
    {
        char szPath[MAX_PATH];
        snprintf(szPath, sizeof(szPath), "%s\\%s", g_GameDir, s_pRuleFiles[i]);

        if (GetFileAttributesA(szPath) == INVALID_FILE_ATTRIBUTES)
            continue;

        char szValue[32];

        if (!entry.bAllow)
        {
            szValue[0] = 0;
            GetPrivateProfileStringA(pszSection, "AllowCtrlDeploy", "no",
                                     szValue, sizeof(szValue), szPath);
            entry.bAllow = ParseYesNo(szValue);
        }

        if (!entry.bShow)
        {
            szValue[0] = 0;
            GetPrivateProfileStringA(pszSection, "AllowCtrlDeploy.ShowBuilding", "no",
                                     szValue, sizeof(szValue), szPath);
            entry.bShow = ParseYesNo(szValue);
        }

        szValue[0] = 0;
        GetPrivateProfileStringA(pszSection, "AllowCtrlDeploy.Translucency", "",
                                 szValue, sizeof(szValue), szPath);
        if (szValue[0])
        {
            const int nValue = atoi(szValue);

            if (nValue == 0 || nValue == 25 || nValue == 50 || nValue == 75)
                entry.nTranslucency = nValue;
        }
    }
}

static UnitSwitchEntry* FindOrLoadUnitSwitch(const char* pszUnitID)
{
    if (!pszUnitID || !*pszUnitID)
        return nullptr;

    for (int i = 0; i < g_UnitSwitchCount; ++i)
    {
        if (_stricmp(g_UnitSwitches[i].szID, pszUnitID) == 0)
            return &g_UnitSwitches[i];
    }

    if (g_UnitSwitchCount >= MAX_UNIT_SWITCHES)
        return nullptr;

    UnitSwitchEntry* pEntry = &g_UnitSwitches[g_UnitSwitchCount];
    strncpy_s(pEntry->szID, sizeof(pEntry->szID), pszUnitID, _TRUNCATE);
    pEntry->bAllow        = false;
    pEntry->bShow         = false;
    pEntry->nTranslucency = 75;   // 与 Phobos PlacementPreview.Translucency 默认一致

    ReadUnitSwitchFromINI(pszUnitID, *pEntry);
    ++g_UnitSwitchCount;

    Log("[switch] %s AllowCtrlDeploy=%s ShowBuilding=%s Translucency=%d",
        pszUnitID, pEntry->bAllow ? "yes" : "no",
        pEntry->bShow ? "yes" : "no", pEntry->nTranslucency);
    return pEntry;
}

static bool IsCtrlDeployAllowed(UnitClass* pUnit)
{
    UnitSwitchEntry* pEntry = (pUnit && pUnit->Type)
        ? FindOrLoadUnitSwitch(pUnit->Type->ID) : nullptr;

    return pEntry && pEntry->bAllow;
}'''
t = t[:i] + block + t[j:]

# 3) 插入绘制函数与渲染 hook(在 Hook B 注释前)
marker = """// ---------------------------------------------------------------------------
// Hook B: MainLoop 每逻辑帧执行一次"""
draw = r'''// ---------------------------------------------------------------------------
// 渲染 hook:在鼠标指针处显示“部署后建筑”的幽灵 SHP
//
//   0x4F451B  mov al, byte ptr [0xb0b519]   <-- 本 DLL(5 字节)
//
// 该点位于主渲染循环第三次 TacticalClass::Render 调用之后、上屏之前,
// 每帧必经;Phobos 的放置预览走 0x6D528A,那条路径只在玩家正放建筑时
// 才会执行,普通 Ctrl+左键场景不会经过。
// ---------------------------------------------------------------------------
static void DrawDeployPreview()
{
    // 找一辆选中的、可部署的、属于玩家的、已开启本功能的载具
    UnitClass* pUnit = nullptr;

    const int selCount = ObjectClass::CurrentObjects.Count;
    for (int i = 0; i < selCount; ++i)
    {
        ObjectClass* pObj = ObjectClass::CurrentObjects.GetItem(i);
        if (!pObj || pObj->WhatAmI() != AbstractType::Unit)
            continue;

        UnitClass* pCandidate = static_cast<UnitClass*>(pObj);
        if (!IsDeployableUnit(pCandidate))
            continue;

        if (pCandidate->Owner != HouseClass::CurrentPlayer)
            continue;

        UnitSwitchEntry* pEntry = FindOrLoadUnitSwitch(pCandidate->Type->ID);
        if (!pEntry || !pEntry->bAllow)
            continue;

        pUnit = pCandidate;
        break;
    }

    if (!pUnit)
        return;

    UnitSwitchEntry* pEntry = FindOrLoadUnitSwitch(pUnit->Type->ID);
    if (!pEntry || !pEntry->bShow)
        return;

    // Ctrl 必须按住。GetKeyState 只读当前状态,不像 GetAsyncKeyState 那样
    // 清掉游戏要读的按键边沿。
    if ((GetKeyState(VK_CONTROL) & 0x8000) == 0)
        return;

    BuildingTypeClass* pBldType = pUnit->Type->DeploysInto;
    if (!pBldType)
        return;

    if (!WWMouseClass::Instance)
        return;

    Point2D mousePt = { 0, 0 };
    WWMouseClass::Instance->GetCoords(&mousePt);

    CellStruct cell = { 0, 0 };
    CoordStruct coords = {};
    ObjectClass* pTarget = nullptr;
    BYTE a5 = 0;
    BYTE a6 = 0;

    if (!CallProcessClickCoords(&mousePt, &cell, &coords, &pTarget, &a5, &a6))
        return; // 鼠标在 UI 上

    if (pTarget)
        return; // 指着单位/建筑,不是选址

    // 游戏自己正在放建筑时不重复画
    if (DisplayClass::Instance.CurrentBuilding)
        return;

    const int width  = pBldType->GetFoundationWidth();
    const int height = pBldType->GetFoundationHeight(false);
    if (width <= 0 || height <= 0)
        return;

    // 建筑以鼠标格为地基中心;预览以地基左上角为锚点,
    // 这样预览占地与部署后的实际占地一致。
    CellStruct topLeft = { 0, 0 };
    topLeft.X = static_cast<short>(cell.X - (width - 1) / 2);
    topLeft.Y = static_cast<short>(cell.Y - (height - 1) / 2);

    CellClass* pCell = MapClass::Instance.TryGetCellAt(topLeft);
    if (!pCell)
        return;

    SHPStruct* pImage = pBldType->GetImage();
    if (!pImage || pImage->Frames <= 0)
        return;

    DSurface* pSurface = DSurface::Temp;
    if (!pSurface)
        return;

    const int floorHeight = pCell->GetFloorHeight(Point2D { 0, 0 });
    const CoordStruct cellCoords = CellClass::Cell2Coord(pCell->MapCoords, floorHeight);
    Point2D point = TacticalClass::Instance->CoordsToClient(cellCoords).first;

    RectangleStruct rect = pSurface->GetRect();
    rect.Height -= 32; // 底部 UI 栏

    BlitterFlags flags = BlitterFlags::Centered | BlitterFlags::Nonzero | BlitterFlags::MultiPass;
    switch (pEntry->nTranslucency)
    {
    case 25: flags |= BlitterFlags::TransLucent25; break;
    case 50: flags |= BlitterFlags::TransLucent50; break;
    case 75: flags |= BlitterFlags::TransLucent75; break;
    default: break;
    }

    CC_Draw_Shape(pSurface, FileSystem::UNITx_PAL, pImage, 0, &point, &rect, flags,
                  0, 0, ZGradient::Ground, 1000, 0, nullptr, 0, 0, 0);
}

DEFINE_HOOK(0x4F451B, CtrlDeploy_DrawPreview, 0x5)
{
    DrawDeployPreview();
    return 0;
}

'''
assert marker in t
t = t.replace(marker, draw + marker, 1)

with io.open(p, "w", encoding="utf-8-sig", newline="") as f:
    f.write(t)
print("patched")
