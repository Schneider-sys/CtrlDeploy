#include "SwitchConfig.h"

#include <cstdlib>
#include <cstring>
#include <map>

#include "Core/Log.h"
#include "DeployKey.h"

namespace
{
    // 用来判断键是否存在：ReadString 找不到键时会把 pDefault 原样填进缓冲区。
    // INI 值不可能是这个哨兵，所以读出来还是哨兵就说明该键没有写。
    const char kMissingValue[] = "\x01";
    const char kGlobalSection[] = "AllowCtrlDeploy";
    const char kGlobalKey[] = "DeployKey";

    // 类型 ID 在引擎里不区分大小写；缓存用规范化（大写）后的 ID 作键。
    std::string CanonicalID(const char* pszID)
    {
        std::string key(pszID ? pszID : "");
        for (char& ch : key)
        {
            if (ch >= 'a' && ch <= 'z')
                ch = static_cast<char>(ch - 'a' + 'A');
        }
        return key;
    }

    typedef std::map<std::string, UnitSwitchEntry> SwitchMap;

    SwitchMap& Switches()
    {
        // 函数内静态对象：避免跨翻译单元静态初始化顺序问题
        static SwitchMap s_switches;
        return s_switches;
    }

    int  g_nDefaultDeployKey = VK_MENU;
    bool g_bDefaultDeployKeyLogged = false;

    bool ParseYesNo(const char* pszValue)
    {
        return pszValue && (_stricmp(pszValue, "yes") == 0 ||
                            _stricmp(pszValue, "true") == 0 ||
                            _stricmp(pszValue, "1") == 0);
    }

    // 从 CCINIClass 读一个键；键不存在返回 false（缓冲区内容未定义）。
    bool ReadIniKey(CCINIClass* pINI, const char* pszSection, const char* pszKey,
                    char* pBuffer, size_t nBufferSize)
    {
        if (!pINI || !pszSection || !pszKey || !pBuffer || nBufferSize < 2)
            return false;

        pBuffer[0] = kMissingValue[0];
        pBuffer[1] = '\0';
        pINI->ReadString(pszSection, pszKey, kMissingValue, pBuffer, nBufferSize);
        return !(pBuffer[0] == kMissingValue[0] && pBuffer[1] == '\0');
    }

    // 全局默认触发键：写在 [AllowCtrlDeploy] 段的 DeployKey；每次随 LoadFromINI
    // 的同一个 pINI 重新读取（rules 重载时也能跟上），段里没写就用 alt(VK_MENU)。
    void RefreshDefaultDeployKey(CCINIClass* pINI)
    {
        char szValue[256];
        int nKey = VK_MENU;
        if (ReadIniKey(pINI, kGlobalSection, kGlobalKey, szValue, sizeof(szValue)))
            nKey = ParseDeployKeyValue(szValue, VK_MENU);

        if (!g_bDefaultDeployKeyLogged || nKey != g_nDefaultDeployKey)
        {
            g_bDefaultDeployKeyLogged = true;
            g_nDefaultDeployKey = nKey;
            Log("[config] global [%s] %s=%d (from CCINIClass)",
                kGlobalSection, kGlobalKey, g_nDefaultDeployKey);
        }
        else
        {
            g_nDefaultDeployKey = nKey;
        }
    }
}

void LoadUnitSwitchFromINI(CCINIClass* pINI, const char* pszUnitID, const char* pszKind)
{
    if (!pINI || !pszUnitID || !*pszUnitID)
        return;

    // 1) 全局默认触发键：与该类型读的是同一个 CCINIClass。
    RefreshDefaultDeployKey(pINI);

    // 2) 类型段全部开关：每一项都以“默认值”为起点，键存在时覆盖。
    UnitSwitchEntry entry;
    entry.id = pszUnitID;
    entry.nDeployKey = g_nDefaultDeployKey;   // 全局默认，单位段可覆盖

    char szValue[256];

    if (ReadIniKey(pINI, pszUnitID, "AllowCtrlDeploy", szValue, sizeof(szValue)))
        entry.bAllow = ParseYesNo(szValue);

    if (ReadIniKey(pINI, pszUnitID, "AllowCtrlDeploy.ShowBuilding", szValue, sizeof(szValue)))
        entry.bShow = ParseYesNo(szValue);

    if (ReadIniKey(pINI, pszUnitID, "AllowCtrlDeploy.ShowBuildingPlace", szValue, sizeof(szValue)))
        entry.bShowPlace = ParseYesNo(szValue);

    if (ReadIniKey(pINI, pszUnitID, "AllowCtrlDeploy.AutoDeploy", szValue, sizeof(szValue)))
        entry.bAutoDeploy = ParseYesNo(szValue);

    if (ReadIniKey(pINI, pszUnitID, "AllowCtrlDeploy.AutoDeployOnce", szValue, sizeof(szValue)))
        entry.bAutoOnce = ParseYesNo(szValue);

    if (ReadIniKey(pINI, pszUnitID, "AllowCtrlDeploy.DeployOnArrive", szValue, sizeof(szValue)))
        entry.bDeployOnArrive = ParseYesNo(szValue);

    if (ReadIniKey(pINI, pszUnitID, "AllowCtrlDeploy.RadialIndicator", szValue, sizeof(szValue)))
        entry.bRadial = ParseYesNo(szValue);

    if (ReadIniKey(pINI, pszUnitID, "AllowCtrlDeploy.RadialIndicatorRadius", szValue, sizeof(szValue)))
    {
        const int nValue = atoi(szValue);
        if (nValue >= 0 && nValue <= 200)
            entry.nRadialRadius = nValue;
    }

    if (ReadIniKey(pINI, pszUnitID, "AllowCtrlDeploy.AutoDeployDelay", szValue, sizeof(szValue)))
    {
        const int nValue = atoi(szValue);
        if (nValue > 0 && nValue <= 3600)
            entry.nAutoDeployDelay = nValue;
    }

    if (ReadIniKey(pINI, pszUnitID, "AllowCtrlDeploy.Translucency", szValue, sizeof(szValue)))
    {
        const int nValue = atoi(szValue);
        if (nValue == 0 || nValue == 25 || nValue == 50 || nValue == 75)
            entry.nTranslucency = nValue;
    }

    if (ReadIniKey(pINI, pszUnitID, "AllowCtrlDeploy.DeployKey", szValue, sizeof(szValue)))
        entry.nDeployKey = ParseDeployKeyValue(szValue, entry.nDeployKey);

    // 3) 写入缓存（覆盖已有项：rules 重载/重复读取时以最新一次为准）。
    const std::string key = CanonicalID(pszUnitID);
    entry.id = pszUnitID;
    const UnitSwitchEntry& stored = (Switches()[key] = entry);

    g_bDefaultDeployKeyLogged = true;

    Log("[switch] %s AllowCtrlDeploy=%s ShowBuilding=%s ShowBuildingPlace=%s AutoDeploy=%s Once=%s Arrive=%s Delay=%d Radial=%s Radius=%d Translucency=%d Key=%d (%s, from CCINIClass)",
        stored.id.c_str(), stored.bAllow ? "yes" : "no",
        stored.bShow ? "yes" : "no",
        stored.bShowPlace ? "yes" : "no",
        stored.bAutoDeploy ? "yes" : "no",
        stored.bAutoOnce ? "yes" : "no",
        stored.bDeployOnArrive ? "yes" : "no",
        stored.nAutoDeployDelay,
        stored.bRadial ? "yes" : "no", stored.nRadialRadius,
        stored.nTranslucency, stored.nDeployKey,
        pszKind ? pszKind : "?");
}

const UnitSwitchEntry* FindUnitSwitch(const char* pszUnitID)
{
    if (!pszUnitID || !*pszUnitID)
        return nullptr;

    const SwitchMap& switches = Switches();
    const auto it = switches.find(CanonicalID(pszUnitID));
    if (it == switches.end())
        return nullptr;

    return &it->second;
}

bool IsDeploySwitchEnabled(const UnitSwitchEntry* pEntry)
{
    return pEntry && (pEntry->bAllow || pEntry->bDeployOnArrive);
}
