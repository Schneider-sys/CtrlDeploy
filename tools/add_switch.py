# -*- coding: utf-8 -*-
import io
p = "src/CtrlDeploy.cpp"
with io.open(p, "r", encoding="utf-8-sig", newline="") as f:
    t = f.read()

anchor = "// ---------------------------------------------------------------------------\n// 常量\n// ---------------------------------------------------------------------------"
assert anchor in t

switch_code = '''// ---------------------------------------------------------------------------
// 单位 type 段的开关:AllowCtrlDeploy(默认关闭)
//
// 在 rules(md).ini 的单位段里写:
//     [AMCV]
//     AllowCtrlDeploy=yes
//
// 只有写了这个键(且为 yes/true/1)的单位才会响应 Ctrl+左键指定位置部署。
// 不写就是关闭,游戏行为与没有本 DLL 时一致。
// 这里只读取 INI,不修改任何规则文件。
// ---------------------------------------------------------------------------
static const int MAX_UNIT_SWITCHES = 128;

struct UnitSwitchEntry
{
    char szID[0x18];
    bool bAllow;
};

static UnitSwitchEntry g_UnitSwitches[MAX_UNIT_SWITCHES];
static int             g_UnitSwitchCount = 0;

static bool QueryAllowCtrlDeploy(const char* pszUnitID)
{
    if (!pszUnitID || !*pszUnitID)
        return false;

    for (int i = 0; i < g_UnitSwitchCount; ++i)
    {
        if (_stricmp(g_UnitSwitches[i].szID, pszUnitID) == 0)
            return g_UnitSwitches[i].bAllow;
    }

    bool bAllow = false;

    if (g_GameDir[0])
    {
        static const char* const s_pRuleFiles[] = { "rulesmd.ini", "rules.ini" };

        for (int i = 0; i < 2; ++i)
        {
            char szPath[MAX_PATH];
            snprintf(szPath, sizeof(szPath), "%s\\\\%s", g_GameDir, s_pRuleFiles[i]);

            if (GetFileAttributesA(szPath) == INVALID_FILE_ATTRIBUTES)
                continue;

            char szValue[16] = { 0 };
            GetPrivateProfileStringA(pszUnitID, "AllowCtrlDeploy", "no",
                                     szValue, sizeof(szValue), szPath);

            if (_stricmp(szValue, "yes") == 0 ||
                _stricmp(szValue, "true") == 0 ||
                _stricmp(szValue, "1") == 0)
            {
                bAllow = true;
                break;
            }
        }
    }

    if (g_UnitSwitchCount < MAX_UNIT_SWITCHES)
    {
        strncpy_s(g_UnitSwitches[g_UnitSwitchCount].szID,
                  sizeof(g_UnitSwitches[0].szID), pszUnitID, _TRUNCATE);
        g_UnitSwitches[g_UnitSwitchCount].bAllow = bAllow;
        ++g_UnitSwitchCount;
    }

    Log("[switch] %s AllowCtrlDeploy=%s", pszUnitID, bAllow ? "yes" : "no");
    return bAllow;
}

static bool IsCtrlDeployAllowed(UnitClass* pUnit)
{
    return pUnit && pUnit->Type && QueryAllowCtrlDeploy(pUnit->Type->ID);
}

'''

t = t.replace(anchor, switch_code + anchor, 1)

old = """        if (pCandidate->Owner != HouseClass::CurrentPlayer)
            continue;"""
new = """        if (pCandidate->Owner != HouseClass::CurrentPlayer)
            continue;

        // 单位 type 是否写了 AllowCtrlDeploy=yes(默认关闭)
        if (!IsCtrlDeployAllowed(pCandidate))
            continue;"""
assert old in t
t = t.replace(old, new, 1)

with io.open(p, "w", encoding="utf-8-sig", newline="") as f:
    f.write(t)
print("patched")
