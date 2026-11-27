// ============================================================================
//  CtrlDeploy.dll
//  ---------------------------------------------------------------------------
//  为 Yuri's Revenge 1.001 + Syringe 提供:
//      拥有 DeploysInto 的载具(例如 MCV)。玩家选中后按住 Alt 左键点击
//      地面指定落点,载具会开往该位置,到达后自动部署成建筑
//      (建筑类型由 DeploysInto 决定)。
//
//      不需要改 rules:触发条件只看触发键(默认 Alt)+左键和选中单位,与武器无关。
//
//  兼容性:
//      - 与 Phobos(Ares/Phobos 均通过 Syringe 注入)共存,只使用未被占用的
//        hook 地址:
//          * 0x55D365  MainLoop 内部 6 字节指令(帧轮询)
//        (0x741970 / 0x741983 一带被 Phobos 占用,0x55D360 被 Phobos 占用,
//        均避开)
//      - 不依赖 Ares / Phobos 的额外导出函数。
//
//  编译:
//      vcvarsall.bat x86
//      cl /c /O2 /MT /GR- /GS- /Oy- /EHs-c- /std:c++20 /D SYR_VER=2 ...
//         /I <YRpp> CtrlDeploy.cpp
//      link /DLL CtrlDeploy.obj
// ============================================================================

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>

#include "YRpp.h"
#include "Syringe.h"

#include <WWMouseClass.h>
#include <FileFormats/SHP.h>
#include <stdlib.h>
#include <math.h>

// ---------------------------------------------------------------------------
// 调试日志(写 CtrlDeploy.log,位置与 DLL 相同)
// ---------------------------------------------------------------------------
static char g_LogPath[MAX_PATH] = { 0 };
static char g_GameDir[MAX_PATH] = { 0 };   // 游戏根目录(DLL 所在目录)

static void LogInit(HMODULE hModule)
{
    if (!hModule)
        return;

    if (!GetModuleFileNameA(hModule, g_LogPath, MAX_PATH))
    {
        g_LogPath[0] = '\0';
        return;
    }

    // 先记下游戏目录:去掉文件名部分
    strncpy_s(g_GameDir, g_LogPath, _TRUNCATE);
    char* pSlash = strrchr(g_GameDir, '\\');
    if (pSlash)
        *pSlash = '\0';
    else
        g_GameDir[0] = '\0';

    char* pDot = strrchr(g_LogPath, '.');
    if (pDot)
        *pDot = '\0';

    if (strlen(g_LogPath) + 5 < MAX_PATH)
        strcat_s(g_LogPath, MAX_PATH, ".log");

    FILE* f = nullptr;
    if (fopen_s(&f, g_LogPath, "w") == 0 && f)
        fclose(f);
}

static void Log(const char* pszFormat, ...)
{
    char szBuffer[1024];
    va_list args;

    va_start(args, pszFormat);
    vsnprintf_s(szBuffer, sizeof(szBuffer), _TRUNCATE, pszFormat, args);
    va_end(args);

    if (g_LogPath[0])
    {
        FILE* f = nullptr;
        if (fopen_s(&f, g_LogPath, "a") == 0 && f)
        {
            fputs(szBuffer, f);
            fputc('\n', f);
            fclose(f);
        }
    }
}

// ---------------------------------------------------------------------------
// 单位 type 段的开关:AllowCtrlDeploy(默认关闭)
//
// 在 rules(md).ini 的单位段里写:
//     [AMCV]
//     AllowCtrlDeploy=yes
//
// 写了 AllowCtrlDeploy=yes(或 DeployOnArrive=yes)的单位才会响应 Alt+左键。
// 不写就是关闭,游戏行为与没有本 DLL 时一致。
// 这里只读取 INI,不修改任何规则文件。
//
// 几个开关各管一件事,互不控制:
//   AllowCtrlDeploy=yes         允许按下触发键+左键指定位置并预览,单位会走到该格,但不展开
//   AutoDeploy=yes              持续检查单位是否闲着,闲置满 AutoDeployDelay 帧就自己展开
//   DeployOnArrive=yes          走到指定位置后展开(与 AutoDeploy 的闲置检测无关)
//   AutoDeployOnce=yes          闲置自动部署只做一次(收起后不再自动部署,与 DeployOnArrive 无关)
//
// 可选子键:
//   AllowCtrlDeploy.ShowBuilding=yes     指针处显示部署后建筑预览
//   AllowCtrlDeploy.ShowBuildingPlace=no 预览时同时画出建造格子(默认关闭)
//   AllowCtrlDeploy.Translucency=75      预览透明度 0/25/50/75
//   AllowCtrlDeploy.AutoDeploy=yes       单位闲置后自动部署
//   AllowCtrlDeploy.AutoDeployDelay=60   闲置多少逻辑帧后部署(默认 60 帧)
//   AllowCtrlDeploy.DeployOnArrive=no    到达指定位置后展开(到点即展开)
//   AllowCtrlDeploy.AutoDeployOnce=no    闲置自动部署只做一次
//   AllowCtrlDeploy.RadialIndicator=yes  预览时绘制视觉指示器(默认关闭)
//   AllowCtrlDeploy.RadialIndicatorRadius=5  指示器半径(格)
//   AllowCtrlDeploy.DeployKey=alt        触发键:alt/ctrl/shift 或 VK 数字(默认 alt)
// ---------------------------------------------------------------------------
static const int MAX_UNIT_SWITCHES = 128;

struct UnitSwitchEntry
{
    char szID[0x18];
    bool bAllow;          // AllowCtrlDeploy
    bool bShow;           // AllowCtrlDeploy.ShowBuilding
    bool bShowPlace;      // AllowCtrlDeploy.ShowBuildingPlace
    bool bAutoDeploy;     // AllowCtrlDeploy.AutoDeploy
    bool bAutoOnce;       // AllowCtrlDeploy.AutoDeployOnce(闲置自动部署只做一次)
    bool bDeployOnArrive; // AllowCtrlDeploy.DeployOnArrive(到达指定位置后展开)
    bool bRadial;         // AllowCtrlDeploy.RadialIndicator
    int  nRadialRadius;   // AllowCtrlDeploy.RadialIndicatorRadius(格)
    int  nAutoDeployDelay; // AllowCtrlDeploy.AutoDeployDelay(逻辑帧,默认 60)
    int  nTranslucency;   // AllowCtrlDeploy.Translucency(0/25/50/75)
    int  nDeployKey;      // AllowCtrlDeploy.DeployKey(触发键 VK,默认 VK_MENU)
};

static UnitSwitchEntry g_UnitSwitches[MAX_UNIT_SWITCHES];
static int             g_UnitSwitchCount = 0;

static bool ParseYesNo(const char* pszValue)
{
    return pszValue && (_stricmp(pszValue, "yes") == 0 ||
                        _stricmp(pszValue, "true") == 0 ||
                        _stricmp(pszValue, "1") == 0);
}

// 触发键解析:ctrl/alt/shift 三个名字,或直接写 VK 数字(如 17=Ctrl、18=Alt)
static int ParseDeployKeyValue(const char* pszValue, int nDefault)
{
    if (!pszValue || !*pszValue)
        return nDefault;

    if (_stricmp(pszValue, "ctrl") == 0 || _stricmp(pszValue, "control") == 0)
        return VK_CONTROL;
    if (_stricmp(pszValue, "alt") == 0 || _stricmp(pszValue, "menu") == 0)
        return VK_MENU;
    if (_stricmp(pszValue, "shift") == 0)
        return VK_SHIFT;

    const int nValue = atoi(pszValue);
    if (nValue > 0 && nValue < 256)
        return nValue;

    Log("[switch] unknown DeployKey '%s', using %d", pszValue, nDefault);
    return nDefault;
}

// 该键当前是否按住(GetKeyState 不清按键边沿,游戏还能正常读到)
static bool IsDeployKeyDown(int nVk)
{
    return nVk > 0 && nVk < 256 && (GetKeyState(nVk) & 0x8000) != 0;
}

// 触发键的候选集合:窗口过程里只有这几个键抬起左键时才去解释这次点击,
// 具体用哪个键由单位段的 DeployKey 决定。
static bool IsAnyDeployModifierDown()
{
    return IsDeployKeyDown(VK_CONTROL)
        || IsDeployKeyDown(VK_MENU)
        || IsDeployKeyDown(VK_SHIFT);
}

// ---------------------------------------------------------------------------
// rules 文件扫描与解析
//   支持 Ares 的 [#include] 子文件（文件名任意）：扫描游戏根目录及一层子目录
//   下的所有 *.ini，把其中的 AllowCtrlDeploy* 键收集起来。
//   rulesmd.ini / rules.ini 优先，其余按文件名顺序；同名键先到先得。
// ---------------------------------------------------------------------------
static const int MAX_RULE_FILES = 128;
static char  g_RuleFiles[MAX_RULE_FILES][MAX_PATH];
static int   g_RuleFileCount = 0;
static bool  g_RuleFilesScanned = false;

struct RuleKV { char sec[0x30]; char key[0x30]; char val[0x40]; };
static const int MAX_RULE_KV = 8192;
static RuleKV g_RuleKV[MAX_RULE_KV];
static int    g_RuleKVCount = 0;
static bool   g_RulesParsed = false;

static void AddRuleFile(const char* pszPath)
{
    if (g_RuleFileCount >= MAX_RULE_FILES) return;
    for (int i = 0; i < g_RuleFileCount; ++i)
        if (_stricmp(g_RuleFiles[i], pszPath) == 0) return;
    strncpy_s(g_RuleFiles[g_RuleFileCount++], pszPath, _TRUNCATE);
}

static void ScanIniDir(const char* pszDir, int nDepth)
{
    char szPattern[MAX_PATH];
    WIN32_FIND_DATAA fd;

    snprintf(szPattern, sizeof(szPattern), "%s\\*.ini", pszDir);
    HANDLE h = FindFirstFileA(szPattern, &fd);
    if (h != INVALID_HANDLE_VALUE)
    {
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            char szFull[MAX_PATH];
            snprintf(szFull, sizeof(szFull), "%s\\%s", pszDir, fd.cFileName);
            AddRuleFile(szFull);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }

    if (nDepth <= 0) return;
    snprintf(szPattern, sizeof(szPattern), "%s\\*", pszDir);
    h = FindFirstFileA(szPattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
        if (fd.cFileName[0] == '.') continue;
        if (_stricmp(fd.cFileName, "tmp") == 0) continue;
        char szSub[MAX_PATH];
        snprintf(szSub, sizeof(szSub), "%s\\%s", pszDir, fd.cFileName);
        ScanIniDir(szSub, nDepth - 1);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

static void ScanRuleFiles()
{
    if (g_RuleFilesScanned) return;
    g_RuleFilesScanned = true;

    static const char* const s_pMaster[] = { "rulesmd.ini", "rules.ini" };
    for (int i = 0; i < 2; ++i)
    {
        char szPath[MAX_PATH];
        snprintf(szPath, sizeof(szPath), "%s\\%s", g_GameDir, s_pMaster[i]);
        if (GetFileAttributesA(szPath) != INVALID_FILE_ATTRIBUTES)
            AddRuleFile(szPath);
    }
    ScanIniDir(g_GameDir, 1);
}

static bool IsOurKey(const char* pszKey)
{
    return _strnicmp(pszKey, "AllowCtrlDeploy", 15) == 0;
}

static char* Trim(char* p)
{
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') ++p;
    char* e = p + strlen(p);
    while (e > p && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r' || e[-1] == '\n')) --e;
    *e = 0;
    return p;
}

static void AddRuleKV(const char* pszSec, const char* pszKey, const char* pszVal)
{
    if (g_RuleKVCount >= MAX_RULE_KV) return;
    for (int i = 0; i < g_RuleKVCount; ++i)
        if (_stricmp(g_RuleKV[i].sec, pszSec) == 0 &&
            _stricmp(g_RuleKV[i].key, pszKey) == 0)
            return; // 先到先得
    RuleKV* p = &g_RuleKV[g_RuleKVCount++];
    strncpy_s(p->sec, pszSec, _TRUNCATE);
    strncpy_s(p->key, pszKey, _TRUNCATE);
    strncpy_s(p->val, pszVal, _TRUNCATE);
}

static void ParseRuleFile(const char* pszPath)
{
    FILE* f = nullptr;
    if (fopen_s(&f, pszPath, "rb") != 0 || !f) return;
    fseek(f, 0, SEEK_END);
    long nSize = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (nSize <= 0 || nSize > 16 * 1024 * 1024) { fclose(f); return; }

    char* pBuf = (char*)malloc(nSize + 2);
    if (!pBuf) { fclose(f); return; }
    size_t nRead = fread(pBuf, 1, nSize, f);
    fclose(f);
    pBuf[nRead] = 0;

    if ((unsigned char)pBuf[0] == 0xFF && (unsigned char)pBuf[1] == 0xFE)
    {
        char* pDst = pBuf;
        for (size_t i = 2; i + 1 < nRead; i += 2) *pDst++ = pBuf[i];
        *pDst = 0;
    }

    char szSection[0x20] = { 0 };
    char* pLine = pBuf;
    while (pLine && *pLine)
    {
        char* pNext = strchr(pLine, '\n');
        if (pNext) *pNext++ = 0;

        char* p = Trim(pLine);
        if (*p == '[')
        {
            char* pEnd = strchr(p, ']');
            if (pEnd)
            {
                *pEnd = 0;
                strncpy_s(szSection, Trim(p + 1), _TRUNCATE);
            }
        }
        else if (*p && *p != ';' && *p != '/' && *p != '#')
        {
            char* pEq = strchr(p, '=');
            if (pEq)
            {
                *pEq = 0;
                char* pKey = Trim(p);
                char* pVal = Trim(pEq + 1);
                // 单位段里写 AllowCtrlDeploy.*；全局段 [AllowCtrlDeploy] 里直接写裸键名。
                if (szSection[0] && (IsOurKey(pKey)
                    || _stricmp(szSection, "AllowCtrlDeploy") == 0))
                    AddRuleKV(szSection, pKey, pVal);
            }
        }
        pLine = pNext;
    }
    free(pBuf);
}

static void ParseRuleFiles()
{
    if (g_RulesParsed) return;
    g_RulesParsed = true;
    ScanRuleFiles();
    for (int i = 0; i < g_RuleFileCount; ++i)
        ParseRuleFile(g_RuleFiles[i]);
    Log("[rules] scanned %d ini files, %d keys", g_RuleFileCount, g_RuleKVCount);
}

static const char* FindRuleValue(const char* pszSection, const char* pszKey)
{
    ParseRuleFiles();
    for (int i = 0; i < g_RuleKVCount; ++i)
        if (_stricmp(g_RuleKV[i].sec, pszSection) == 0 &&
            _stricmp(g_RuleKV[i].key, pszKey) == 0)
            return g_RuleKV[i].val;
    return nullptr;
}

// 全局默认触发键:写在 [AllowCtrlDeploy] 段,单位段里写了 AllowCtrlDeploy.DeployKey 就覆盖它。
static int GetDefaultDeployKey()
{
    static bool s_bLoaded = false;
    static int  s_nKey = VK_MENU;
    if (!s_bLoaded)
    {
        s_bLoaded = true;
        const char* pValue = FindRuleValue("AllowCtrlDeploy", "DeployKey");
        if (pValue)
            s_nKey = ParseDeployKeyValue(pValue, VK_MENU);
    }
    return s_nKey;
}

static void ReadUnitSwitchFromINI(const char* pszSection, UnitSwitchEntry& entry)
{
    if (!g_GameDir[0]) return;

    const char* pValue = nullptr;

    if (!entry.bAllow)
    {
        if ((pValue = FindRuleValue(pszSection, "AllowCtrlDeploy")) != nullptr)
            entry.bAllow = ParseYesNo(pValue);
    }
    if (!entry.bShow)
    {
        if ((pValue = FindRuleValue(pszSection, "AllowCtrlDeploy.ShowBuilding")) != nullptr)
            entry.bShow = ParseYesNo(pValue);
    }
    if (!entry.bAutoDeploy)
    {
        if ((pValue = FindRuleValue(pszSection, "AllowCtrlDeploy.AutoDeploy")) != nullptr)
            entry.bAutoDeploy = ParseYesNo(pValue);
    }
    if (!entry.bAutoOnce)
    {
        if ((pValue = FindRuleValue(pszSection, "AllowCtrlDeploy.AutoDeployOnce")) != nullptr)
            entry.bAutoOnce = ParseYesNo(pValue);
    }
    if (!entry.bDeployOnArrive)
    {
        if ((pValue = FindRuleValue(pszSection, "AllowCtrlDeploy.DeployOnArrive")) != nullptr)
            entry.bDeployOnArrive = ParseYesNo(pValue);
    }
    if (!entry.bShowPlace)
    {
        if ((pValue = FindRuleValue(pszSection, "AllowCtrlDeploy.ShowBuildingPlace")) != nullptr)
            entry.bShowPlace = ParseYesNo(pValue);
    }
    if (!entry.bRadial)
    {
        if ((pValue = FindRuleValue(pszSection, "AllowCtrlDeploy.RadialIndicator")) != nullptr)
            entry.bRadial = ParseYesNo(pValue);
    }
    if ((pValue = FindRuleValue(pszSection, "AllowCtrlDeploy.RadialIndicatorRadius")) != nullptr)
    {
        const int nValue = atoi(pValue);
        if (nValue >= 0 && nValue <= 200)
            entry.nRadialRadius = nValue;
    }
    if ((pValue = FindRuleValue(pszSection, "AllowCtrlDeploy.AutoDeployDelay")) != nullptr)
    {
        const int nValue = atoi(pValue);
        if (nValue > 0 && nValue <= 3600)
            entry.nAutoDeployDelay = nValue;
    }
    if ((pValue = FindRuleValue(pszSection, "AllowCtrlDeploy.Translucency")) != nullptr)
    {
        const int nValue = atoi(pValue);
        if (nValue == 0 || nValue == 25 || nValue == 50 || nValue == 75)
            entry.nTranslucency = nValue;
    }
    if ((pValue = FindRuleValue(pszSection, "AllowCtrlDeploy.DeployKey")) != nullptr)
        entry.nDeployKey = ParseDeployKeyValue(pValue, entry.nDeployKey);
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
    pEntry->bShowPlace    = false;
    pEntry->bAutoDeploy    = false;
    pEntry->bAutoOnce      = false;
    pEntry->bDeployOnArrive = false;
    pEntry->bRadial        = false;
    pEntry->nRadialRadius  = 0;
    pEntry->nAutoDeployDelay = 60;
    pEntry->nTranslucency = 75;   // 与 Phobos PlacementPreview.Translucency 默认一致
    pEntry->nDeployKey    = GetDefaultDeployKey();  // 全局默认,单位段可覆盖

    ReadUnitSwitchFromINI(pszUnitID, *pEntry);
    ++g_UnitSwitchCount;

    Log("[switch] %s AllowCtrlDeploy=%s ShowBuilding=%s ShowBuildingPlace=%s AutoDeploy=%s Once=%s Arrive=%s Delay=%d Radial=%s Radius=%d Translucency=%d Key=%d",
        pszUnitID, pEntry->bAllow ? "yes" : "no",
        pEntry->bShow ? "yes" : "no",
        pEntry->bShowPlace ? "yes" : "no",
        pEntry->bAutoDeploy ? "yes" : "no",
        pEntry->bAutoOnce ? "yes" : "no",
        pEntry->bDeployOnArrive ? "yes" : "no",
        pEntry->nAutoDeployDelay,
        pEntry->bRadial ? "yes" : "no", pEntry->nRadialRadius,
        pEntry->nTranslucency, pEntry->nDeployKey);
    return pEntry;
}

// ---------------------------------------------------------------------------
// 「可以按触发键指定位置」的条件(只决定能不能点,不决定到点是否展开)
//   AllowCtrlDeploy=yes      总开关:允许按触发键指定位置并开过去(不自动展开)
//   DeployOnArrive=yes       独立开关:不需要 AllowCtrlDeploy=yes 也能指定位置,
//                            并且到达目标格后展开
// 到点展开只认 DeployOnArrive,见 PollIntents。
// AutoDeployOnce 与此无关,它只负责“闲置自动部署只做一次”。
// ---------------------------------------------------------------------------
static bool IsDeploySwitchEnabled(const UnitSwitchEntry* pEntry)
{
    return pEntry && (pEntry->bAllow || pEntry->bDeployOnArrive);
}

static bool IsCtrlDeployAllowed(UnitClass* pUnit)
{
    UnitSwitchEntry* pEntry = (pUnit && pUnit->Type)
        ? FindOrLoadUnitSwitch(pUnit->Type->ID) : nullptr;

    return IsDeploySwitchEnabled(pEntry);
}

// ---------------------------------------------------------------------------
// 常量
// ---------------------------------------------------------------------------
static const int MAX_INTENTS          = 32;    // 同时记录的部署意图上限
static const int INTENT_TIMEOUT       = 1800;  // 意图超时(逻辑帧),约 2 分钟
static const int MIN_SETTLE_FRAMES    = 8;     // 设置意图后至少等待的帧数
static const int STAGNANT_FRAMES      = 30;    // 位置多久不变视为“已停住”(约 2 秒)
static const int MAX_DEPLOY_DISTANCE  = 0;     // 必须在目标格原地展开(1 格都不凑合)
static const int RESEND_INTERVAL      = 20;    // 重新下发移动命令的最小帧间隔

// UnitClass::TryToDeploy() —— YRpp 中的 JMP_THIS(0x7393C0)
typedef bool (__thiscall* TryToDeployFn)(void*);

static TryToDeployFn GetTryToDeployFn()
{
    return reinterpret_cast<TryToDeployFn>(0x7393C0);
}

// ---------------------------------------------------------------------------
// 部署意图表
// ---------------------------------------------------------------------------
struct DeployIntent
{
    UnitClass* pUnit;          // 记录时的单位指针(仅用于一致性校验)
    DWORD      uniqueID;       // 单位唯一 ID(主索引)
    int        cellX;          // 目标格 X
    int        cellY;          // 目标格 Y
    int        startFrame;     // 意图建立的帧号
    int        lastCellX;      // 上一次观测到的所在格 X
    int        lastCellY;      // 上一次观测到的所在格 Y
    int        lastMoveFrame;  // 上一次位置变化的帧号
    int        lastCommandFrame; // 上一次重新下发移动命令的帧号
    int        cooldownFrame;  // 下一次允许尝试部署的帧号(失败/停车后延后)
    int        failedTries;    // 部署尝试失败次数
    bool       bDeployOnArrive; // 到点是否展开(载具段或来源建筑段任一写了 DeployOnArrive)
};

static DeployIntent g_Intents[MAX_INTENTS];
static int          g_IntentCount = 0;
static int          g_Frame       = 0;

// ---------------------------------------------------------------------------
// 意图表操作
// ---------------------------------------------------------------------------
static void RemoveIntentAt(int index)
{
    if (index < 0 || index >= g_IntentCount)
        return;

    g_Intents[index] = g_Intents[--g_IntentCount];
}

// 玩家在地图上重新指挥(不带修饰键的左键/右键按下)时,放弃所有挂着的意图。
// 否则展开失败后的重试期间单位一直被我们按在原地,玩家点不动它。
static void AbandonAllIntents(const char* pszReason)
{
    if (g_IntentCount <= 0)
        return;

    Log("[intent] abandoning %d pending deploy(s) (%s)", g_IntentCount, pszReason);
    g_IntentCount = 0;
}

static UnitClass* FindUnitByUniqueID(DWORD uniqueID)
{
    if (uniqueID == 0)
        return nullptr;

    const int count = TechnoClass::Array.Count;

    for (int i = 0; i < count; ++i)
    {
        TechnoClass* pTechno = TechnoClass::Array.GetItem(i);
        if (!pTechno)
            continue;

        if (pTechno->UniqueID != uniqueID)
            continue;

        if (pTechno->WhatAmI() != AbstractType::Unit)
            return nullptr;

        return static_cast<UnitClass*>(pTechno);
    }

    return nullptr;
}

static void AddIntent(UnitClass* pUnit, int cellX, int cellY, bool bDeployOnArrive)
{
    const DWORD uniqueID = pUnit->UniqueID;

    // 已经为该单位记录过意图:更新目标格与计时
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

        // 只有目标格真的变了才重置计时;重复统一下发同一条移动命令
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

    // 表满:丢掉最老的一条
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
    intent.pUnit         = pUnit;
    intent.uniqueID      = uniqueID;
    intent.cellX         = cellX;
    intent.cellY         = cellY;
    intent.startFrame    = g_Frame;
    intent.lastCellX     = -1;
    intent.lastCellY     = -1;
    intent.lastMoveFrame = g_Frame;
    intent.lastCommandFrame = g_Frame;
    intent.cooldownFrame = g_Frame;
    intent.failedTries   = 0;
    intent.bDeployOnArrive = bDeployOnArrive;

    Log("[intent] added unit=%u -> (%d, %d) frame=%d",
        uniqueID, cellX, cellY, g_Frame);
}

// ---------------------------------------------------------------------------
// 判断单位是否满足“可以自动部署”的条件
// ---------------------------------------------------------------------------
static bool IsDeployableUnit(UnitClass* pUnit)
{
    if (!pUnit)
        return false;

    if (!pUnit->Type || !pUnit->Type->DeploysInto)
        return false;

    if (pUnit->Deployed || pUnit->Deploying || pUnit->Undeploying)
        return false;

    return true;
}

// ---------------------------------------------------------------------------
// 直接调用 UnitClass::SetDestination(AbstractClass*, bool)
//   函数入口 0x741970,签名 __thiscall(ECX=this, arg1=pDest, arg2=bool)。
//   直接调用不经过 vtable,行为确定。
// ---------------------------------------------------------------------------
typedef void (__thiscall* SetDestinationFn)(void*, AbstractClass*, bool);

static void SetUnitDestination(UnitClass* pUnit, AbstractClass* pDest)
{
    reinterpret_cast<SetDestinationFn>(0x741970)(pUnit, pDest, true);
}

// ---------------------------------------------------------------------------
// 每逻辑帧轮询所有部署意图
// ---------------------------------------------------------------------------
static void PollIntents()
{
    for (int i = 0; i < g_IntentCount; )
    {
        DeployIntent& intent = g_Intents[i];

        UnitClass* pUnit = FindUnitByUniqueID(intent.uniqueID);

        // 单位已经不存在(被摧毁 / 已经变成建筑 / 单位 ID 失效)
        if (!pUnit || pUnit != intent.pUnit)
        {
            Log("[intent] drop unit=%u (gone)", intent.uniqueID);
            RemoveIntentAt(i);
            continue;
        }

        // 单位已经处于部署流程中,或已经不是可部署单位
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

        // 游戏原生把 Ctrl+左键解释为“强制攻击”,会给单位下攻击命令,
        // 覆盖掉我们的 SetDestination。这里持续检查单位的目标格:
        // 只要它不再指向我们指定的格子,就重新下发移动命令。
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

            // 单位还在按“移动”任务走,才算真的在前往目标格。
            // 如果目的地被游戏改成了“攻击地面”(Ctrl+左键的原生语义),
            // 单位会停在射程边缘开火而不是走过去,所以这里也要重新下发。
            const bool bMoving = (pUnit->CurrentMission == Mission::Move);

            if ((!bFollowing || !bMoving) &&
                (g_Frame - intent.lastCommandFrame) >= RESEND_INTERVAL)
            {
                // 攻击任务会一直让车停在射程边缘。先把任务切回 Move,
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

        // 到点是否展开只由 DeployOnArrive 决定(载具段或来源建筑段任一写了都算):
        //   AllowCtrlDeploy=yes 只负责“走到指定位置”;
        //   DeployOnArrive=yes  才让单位在到达后展开。
        const bool bDeployOnArrive = intent.bDeployOnArrive;

        // 到点了但没开 DeployOnArrive:停在这儿,任务结束
        // (仍要求单位真正停下,否则单位被挡在容差边缘时会被误判成“已到”)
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
            // 原版 TryToDeploy 只在单位真正静止(没有寻路目的地)时成功。
            // 单位被挡住停在容差内时 Destination 仍非空,直接调用会返回 false,
            // 所以先把目的地清掉、任务切到原地守备,等它停稳(下一帧起)再展开。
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

            const bool ok = GetTryToDeployFn()(pUnit);

            Log("[deploy] unit=%u result=%s", intent.uniqueID, ok ? "true" : "false");

            // 展开失败(常见:旁边还有单位/障碍,建筑地基放不下)时保留意图,
            // 隔一段时间再试,而不是一次失败就放弃。
            if (!ok)
            {
                // TryToDeploy 内部可能已经把车转交成建筑(这时函数返回值不可靠),
                // 车没了就当它已经展开,别再重试。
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

// ---------------------------------------------------------------------------
// Ctrl + 左键指定位置部署
//
// 玩法:选中一辆拥有 DeploysInto 的载具,按住 Ctrl 左键点击地面,
// 载具会开往该格,到位后自动展开成建筑(类型由 DeploysInto 决定)。
//
// 实现:子类化游戏窗口,只观察 WM_LBUTTONUP。
//   - 触发键默认 Ctrl,可由单位段 AllowCtrlDeploy.DeployKey 改成 alt/shift
//     或任意 VK 数字;状态用 GetKeyState 读取(消息 wParam 没有修饰键标志位),
//     不会消耗 Windows 留给游戏的按键状态;
//   - 消息先交给游戏原过程,让游戏内部的按下/抬起状态完整配对;
//   - 随后再把这次点击解释成“移动到该格”。
// DisplayClass::ProcessClickCoords(0x692300)是只读函数,用函数指针直调,
// 不依赖 YRpp 的 JMP_THIS(那个宏假设编译器生成 EBP 帧)。
// ---------------------------------------------------------------------------
typedef bool (__thiscall* ProcessClickCoordsFn)(void*, Point2D*, CellStruct*,
                                                CoordStruct*, ObjectClass**,
                                                BYTE*, BYTE*);

static bool CallProcessClickCoords(Point2D* pPoint, CellStruct* pCell,
                                   CoordStruct* pCoord, ObjectClass** ppTarget,
                                   BYTE* pA5, BYTE* pA6)
{
    return reinterpret_cast<ProcessClickCoordsFn>(0x692300)(
        &DisplayClass::Instance, pPoint, pCell, pCoord, ppTarget, pA5, pA6);
}

static HWND    g_hGameWnd    = nullptr;
static WNDPROC g_pOldWndProc = nullptr;

// ---------------------------------------------------------------------------
// 建筑反部署:把建筑正常“卖”成载具,并让载具开往玩家指定的格子
// ---------------------------------------------------------------------------
typedef void (__thiscall* SetArchiveTargetFn)(void*, AbstractClass*);

// TechnoClass::SetArchiveTarget —— YRpp 中的 JMP_THIS(0x70C610)
static void SetBuildingArchiveTarget(BuildingClass* pBld, AbstractClass* pDest)
{
    reinterpret_cast<SetArchiveTargetFn>(0x70C610)(pBld, pDest);
}

static const int MAX_UNDEPLOY_WATCH     = 16;
static const int UNDEPLOY_WATCH_TIMEOUT = 1800;   // 约 2 分钟

struct UndeployWatch
{
    UnitTypeClass* pUnitType;   // 反部署后得到的载具类型
    int            bldCellX;    // 建筑所在地基中心格
    int            bldCellY;
    int            dstCellX;    // 玩家指定的目标格
    int            dstCellY;
    bool           bAutoOnce;   // 到点是否展开(建筑段或载具段写 DeployOnArrive)
    int            expireFrame;
};

static UndeployWatch g_UndeployWatch[MAX_UNDEPLOY_WATCH];
static int           g_UndeployWatchCount = 0;

static void AddUndeployWatch(UnitTypeClass* pUnitType, int bldCellX, int bldCellY,
                             int dstCellX, int dstCellY, bool bAutoOnce)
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
    watch.pUnitType   = pUnitType;
    watch.bldCellX    = bldCellX;
    watch.bldCellY    = bldCellY;
    watch.dstCellX    = dstCellX;
    watch.dstCellY    = dstCellY;
    watch.bAutoOnce   = bAutoOnce;
    watch.expireFrame = g_Frame + UNDEPLOY_WATCH_TIMEOUT;
}

// 当前选中里“可以用来指定位置部署”的目标:
//   载具 -> 它自己的开关与部署后的建筑
//   建筑 -> 收回后那个载具的开关,以及再次部署后的建筑
struct DeployTarget
{
    UnitClass*         pUnit    = nullptr;
    BuildingClass*     pBld     = nullptr;
    UnitSwitchEntry*   pEntry   = nullptr;
    BuildingTypeClass* pBldType = nullptr;
};

static DeployTarget FindSelectedDeployTarget(bool bLog = false)
{
    DeployTarget target;

    const int selCount = ObjectClass::CurrentObjects.Count;
    for (int i = 0; i < selCount; ++i)
    {
        ObjectClass* pObj = ObjectClass::CurrentObjects.GetItem(i);
        if (!pObj)
            continue;

        // 载具优先:选中里只要有符合条件的载具,就按“开过去再部署”处理
        if (!target.pUnit && pObj->WhatAmI() == AbstractType::Unit)
        {
            UnitClass* pCandidate = static_cast<UnitClass*>(pObj);
            if (IsDeployableUnit(pCandidate)
                && pCandidate->Owner == HouseClass::CurrentPlayer)
            {
                UnitSwitchEntry* pEntry = FindOrLoadUnitSwitch(pCandidate->Type->ID);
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

        // 建筑:必须能收回成载具,且收回后的载具类型写了 AllowCtrlDeploy=yes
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
        // 没写则退回“收回后那个载具”的配置(兼容旧写法)。
        UnitSwitchEntry* pEntry = FindOrLoadUnitSwitch(pCandidate->Type->ID);
        if (!IsDeploySwitchEnabled(pEntry))
            pEntry = FindOrLoadUnitSwitch(pCandidate->Type->UndeploysInto->ID);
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

        // 不检查 CanBeSold:Unsellable=yes 的建筑(例如 NAFIST 机动战车工厂)
        // 照样能靠 UndeploysInto 收回成载具,游戏内部就是用这条路径卖出去的。
        if (!pCandidate->CanBeSold())
            Log("[bld] %s Unsellable, selling anyway (-> %s)",
                pCandidate->Type->ID, pCandidate->Type->UndeploysInto->ID);

        target.pBld   = pCandidate;
        target.pEntry = pEntry;

        // 预览用“收回后的载具再部署会变成什么建筑”,正常就是它自己
        target.pBldType = pCandidate->Type->UndeploysInto->DeploysInto
            ? pCandidate->Type->UndeploysInto->DeploysInto
            : pCandidate->Type;
    }

    return target;
}

// 把一次 Ctrl+左键抬起解释成“前往该处部署”。
static bool HandleDeployClick(LPARAM lParam)
{
    DeployTarget target = FindSelectedDeployTarget(true);

    UnitClass*     pUnit = target.pUnit;
    BuildingClass* pBld  = target.pBld;

    if (!pUnit && !pBld)
        return false;   // 没有可部署单位/建筑,这次点击与原版一致

    // WM_LBUTTONUP 的 lParam 是客户区坐标,和游戏内部点击处理用的坐标一致
    Point2D pt;
    pt.X = static_cast<int>(static_cast<short>(LOWORD(lParam)));
    pt.Y = static_cast<int>(static_cast<short>(HIWORD(lParam)));

    CellStruct clickedCell = { 0, 0 };
    CoordStruct unusedCoord = {};
    ObjectClass* pTarget = nullptr;
    BYTE a5 = 0;
    BYTE a6 = 0;

    // 点在 UI 上(侧边栏等)直接忽略
    if (!CallProcessClickCoords(&pt, &clickedCell, &unusedCoord, &pTarget, &a5, &a6))
        return false;

    // 点在单位/建筑上不是“指定位置部署”,交给游戏的攻击逻辑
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

        AddIntent(pUnit, static_cast<int>(clickedCell.X),
                         static_cast<int>(clickedCell.Y),
                         target.pEntry && target.pEntry->bDeployOnArrive);

        // 紧跟着游戏这次的点击处理,确保单位处于 Move 任务后立刻出发。
        // 需要这个功能的单位(MCV、基地车之类)一般没有武器,Ctrl+左键不会
        // 让游戏下出真正的攻击命令,所以这里通常只是幂等地把任务确认成 Move;
        // 真出现攻击任务时,PollIntents 也会在下一轮把它纠正回来。
        pUnit->QueueMission(Mission::Move, true);
        SetUnitDestination(pUnit, pTargetCell);

        return true;
    }

    // 建筑:先正常反部署成载具(本质是“卖”出去),再让载具开往目标格。
    // ArchiveTarget 是原版“反部署后去哪”的落点,载具生成后会自己往那边走。
    const CellStruct bldCell = pBld->GetMapCoords();

    Log("[click] building=%u undeploy -> cell=(%d, %d)",
        pBld->UniqueID,
        static_cast<int>(clickedCell.X), static_cast<int>(clickedCell.Y));

    UnitSwitchEntry* pBldEntry = FindOrLoadUnitSwitch(pBld->Type->ID);
    UnitSwitchEntry* pCarEntry =
        FindOrLoadUnitSwitch(pBld->Type->UndeploysInto->ID);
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

// 正在按住 Ctrl 拖拽“指定位置”时,左键按下被我们吞掉,
// 游戏不知道鼠标已经按下,所以不会画那个从选中单位到光标的框选框。
static bool g_bDeployDrag = false;

static LRESULT CALLBACK CtrlDeployWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    // Ctrl+左键在我们这里有两种含义:指定载具/建筑前往某格部署。
    // 原版把 Ctrl+左键当成“强制攻击”,点自己的建筑还会直接“出售”,
    // 所以必须先自己判断能不能接管:能接管就不再把这条消息交给游戏,
    // 否则建筑已经进了 Selling(mission 19),我们再改 ArchiveTarget 也没用。
    //
    // 按下也要吞:只要放行 WM_LBUTTONDOWN,游戏就会进入“框选拖拽”状态,
    // 在选中单位与光标之间画选择框;而且抬起被我们吞掉后它还停在拖拽状态。
    // 玩家不带修饰键的左键/右键按下 = 想自己指挥,先放弃所有挂着的自动部署意图
    if ((msg == WM_LBUTTONDOWN || msg == WM_RBUTTONDOWN) && !IsAnyDeployModifierDown())
        AbandonAllIntents(msg == WM_RBUTTONDOWN ? "right click" : "left click");

    if (msg == WM_LBUTTONDOWN && IsAnyDeployModifierDown())
    {
        DeployTarget target = FindSelectedDeployTarget();

        if (target.pUnit || target.pBld)
        {
            g_bDeployDrag = true;
            return 0;
        }
    }

    if (msg == WM_LBUTTONUP && g_bDeployDrag)
    {
        g_bDeployDrag = false;
        HandleDeployClick(lParam);
        return 0;
    }

    if (msg == WM_LBUTTONUP && IsAnyDeployModifierDown())
    {
        if (HandleDeployClick(lParam))
            return 0;
    }

    // 其余情况原样交给游戏,保证它内部的按下/抬起状态完整配对
    return CallWindowProcA(g_pOldWndProc, hWnd, msg, wParam, lParam);
}

static BOOL CALLBACK FindGameWindowProc(HWND hWnd, LPARAM lParam)
{
    DWORD pid = 0;
    GetWindowThreadProcessId(hWnd, &pid);

    if (pid != GetCurrentProcessId())
        return TRUE;

    if (!IsWindowVisible(hWnd))
        return TRUE;

    *(HWND*)lParam = hWnd;
    return FALSE;
}

// 每帧调用一次,幂等。窗口在 DLL 加载时可能还没创建,所以放在 MainLoop 里补挂。
static void EnsureWndProc()
{
    if (g_hGameWnd)
        return;

    HWND hWnd = nullptr;
    EnumWindows(FindGameWindowProc, reinterpret_cast<LPARAM>(&hWnd));

    if (!hWnd)
        return;

    WNDPROC pOld = reinterpret_cast<WNDPROC>(
        SetWindowLongPtrA(hWnd, GWLP_WNDPROC,
                          reinterpret_cast<LONG_PTR>(CtrlDeployWndProc)));

    if (!pOld)
        return;

    g_hGameWnd    = hWnd;
    g_pOldWndProc = pOld;

    Log("[boot] wndproc hooked hwnd=%p", hWnd);
}

// ---------------------------------------------------------------------------
// 建造格预览(AllowCtrlDeploy.ShowBuildingPlace)
//
// 用原版放置建筑时的格子图 PLACE.SHP(运行时指针在 0x8A03FC)绘制,
// 与原版摆放建筑完全一致:
//   frame 0            绿色,可建造
//   frame SlopeIndex+2 红色,不可建造(PLACE.SHP 的坡度变体)
// 原版负责绘图的 0x47EC90 只在“地基已被 MarkFoundation 标记”时才会
// 进入绘制,普通 Ctrl+左键场景用不了,所以这里直接调 CC_Draw_Shape。
//
// 能否建造直接用游戏自己的判定 BuildingTypeClass::CanPlaceHere(0x464AC0),
// 与玩家手动放建筑时的规则一致,不要自己猜地形/占用。
// ---------------------------------------------------------------------------
static bool IsCellPlaceable(CellClass* pCell)
{
    if (!pCell)
        return false;

    // 建筑不挂在 FirstObject 链上,而是记录在 OccupationFlags 里(0x80 = Buildings)
    if (pCell->OccupationFlags & 0x80)
        return false;

    // 只看该格自身有没有东西占着;不考虑部署后建筑自己的占地。
    for (ObjectClass* pObj = pCell->FirstObject; pObj; pObj = pObj->NextObject)
    {
        const AbstractType what = pObj->WhatAmI();
        if (what == AbstractType::Building || what == AbstractType::Unit ||
            what == AbstractType::Infantry || what == AbstractType::Aircraft)
            return false;
    }

    // 树、石头、残骸等地形对象
    if (pCell->GetTerrain(false) || pCell->GetTerrain(true))
        return false;

    // 矿石、道路等 Overlay(OverlayTypeIndex >= 0 表示该格有 Overlay)
    if (pCell->OverlayTypeIndex >= 0)
        return false;

    // 地形:水面、岩石、围墙不可建造
    switch (pCell->LandType)
    {
    case LandType::Water:
    case LandType::Rock:
    case LandType::Wall:
        return false;
    default:
        break;
    }

    // 斜坡格(PLACE.SHP 的 SlopeIndex+2 变体)不可建造
    if (pCell->SlopeIndex != 0)
        return false;

    return true;
}

static void DrawPlaceCell(DSurface* pSurface, const CellStruct& cell)
{
    if (!pSurface)
        return;

    SHPStruct* pPlaceSHP = *reinterpret_cast<SHPStruct**>(0x8A03FCu);
    if (!pPlaceSHP || pPlaceSHP->Frames <= 0)
        return;

    const CellClass* pCell = MapClass::Instance.TryGetCellAt(cell);
    if (!pCell)
        return;

    const bool bPlaceable = IsCellPlaceable(const_cast<CellClass*>(pCell));

    // frame 0 = 绿色可建造;frame SlopeIndex+2 = 红色不可建造
    int frame = bPlaceable ? 0 : (pCell->SlopeIndex + 2);
    if (frame < 0 || frame >= pPlaceSHP->Frames)
        frame = 0;

    const int leptonZ = pCell->GetFloorHeight(Point2D { 0, 0 });
    const CoordStruct coords = CellClass::Cell2Coord(cell, leptonZ);
    Point2D point = TacticalClass::Instance->CoordsToClient(coords).first;

    RectangleStruct rect = pSurface->GetRect();
    rect.Height -= 32; // 底部 UI 栏

    CC_Draw_Shape(pSurface, FileSystem::PALETTE_PAL, pPlaceSHP, frame, &point, &rect,
                  BlitterFlags::Centered | BlitterFlags::Nonzero | BlitterFlags::bf_400,
                  0, 0, ZGradient::Ground, 1000, 0, nullptr, 0, 0, 0);
}

// ---------------------------------------------------------------------------
// AllowCtrlDeploy.RadialIndicator:部署预览的视觉指示器
//
// 以鼠标所在格的中心为圆心,半径按格折算成 lepton(1 格 = 256),
// 在等距投影下逐点转屏幕坐标后连成椭圆环。
// ---------------------------------------------------------------------------
static void DrawRadialCircle(DSurface* pSurface, const CoordStruct& center, int radiusCells)
{
    if (!pSurface || radiusCells <= 0)
        return;

    static const int SEGMENTS = 48;
    const int radius = radiusCells * 256;

    Point2D points[SEGMENTS];
    for (int i = 0; i < SEGMENTS; ++i)
    {
        const double angle = 6.283185307179586 * i / SEGMENTS;
        const CoordStruct c = {
            center.X + static_cast<int>(radius * cos(angle)),
            center.Y + static_cast<int>(radius * sin(angle)),
            center.Z
        };
        points[i] = TacticalClass::Instance->CoordsToClient(c).first;
    }

    const COLORREF color = RGB(255, 220, 0);
    for (int i = 0; i < SEGMENTS; ++i)
        pSurface->DrawLine(&points[i], &points[(i + 1) % SEGMENTS], color);
}

// ---------------------------------------------------------------------------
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
    // 选中的可部署载具,或可收回的已部署建筑(收回后那个载具开了 AllowCtrlDeploy)
    DeployTarget target = FindSelectedDeployTarget();

    if (!target.pEntry || !target.pBldType)
        return;

    UnitSwitchEntry* pEntry = target.pEntry;
    if (!pEntry->bShow)
        return;

    // 触发键(默认 Ctrl)必须按住,FindSelectedDeployTarget 已按该键过滤过,
    // 这里不用再查一次;GetKeyState 只读当前状态,不像 GetAsyncKeyState
    // 那样清掉游戏要读的按键边沿。

    BuildingTypeClass* pBldType = target.pBldType;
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

    // ---- 视觉指示器(AllowCtrlDeploy.RadialIndicator) ----
    if (pEntry->bRadial)
    {
        const int nRadius = (pEntry->nRadialRadius > 0)
            ? pEntry->nRadialRadius
            : ((width > height) ? width : height);

        DrawRadialCircle(pSurface, cellCoords, nRadius);
    }

    // ---- 建造格预览:可部署格绿色、不可部署格红色 ----
    if (pEntry->bShowPlace)
    {
        for (int dy = 0; dy < height; ++dy)
        {
            for (int dx = 0; dx < width; ++dx)
            {
                const CellStruct cur = {
                    static_cast<short>(topLeft.X + dx),
                    static_cast<short>(topLeft.Y + dy)
                };

                DrawPlaceCell(pSurface, cur);
            }
        }
    }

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

// ---------------------------------------------------------------------------
// AllowCtrlDeploy.AutoDeploy:闲置自动部署
//
// 单位满足以下全部条件时,连续闲置 AUTO_DEPLOY_IDLE_FRAMES 个逻辑帧后
// 自动调用 UnitClass::TryToDeploy():
//   - 属于当前玩家
//   - 有 DeploysInto,且单位段开启 AllowCtrlDeploy.AutoDeploy(不要求 AllowCtrlDeploy=yes)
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

// ---------------------------------------------------------------------------
// AllowCtrlDeploy.AutoDeployOnce
//   单位被自动部署后，记录「部署位置 + 单位类型」。之后同类型的单位如果
//   出现在这个位置附近（建筑收起后生成的新单位就在原地），就不再自动部署。
//   这样即使收起产生的是一个全新的 UnitClass（UniqueID 全变），也能拦住。
// ---------------------------------------------------------------------------
static const int MAX_ONCE_SPOTS = 64;

struct AutoDeploySpot
{
    char  szID[0x18];
    int   cellX;
    int   cellY;
    DWORD bldID;      // 自动部署产生的建筑
    int   phase;      // 0=等建筑出现 1=等建筑消失 2=等收起后的新单位 3=已完成
    int   waitFrame;  // 进入 phase 2 的帧号
};

static AutoDeploySpot g_OnceSpots[MAX_ONCE_SPOTS];
static int            g_OnceSpotCount = 0;

// AutoDeployOnce:已经自动部署过的载具 UniqueID
// (收起产生的新载具出现在原地时,把它的 ID 记进来,之后它开到哪都不会再自动部署)
static DWORD g_OnceIDs[MAX_ONCE_SPOTS];
static int   g_OnceIDCount = 0;

static bool IsOnceIDBlocked(DWORD uniqueID)
{
    for (int i = 0; i < g_OnceIDCount; ++i)
    {
        if (g_OnceIDs[i] == uniqueID)
            return true;
    }
    return false;
}

static void AddOnceID(DWORD uniqueID)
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

static bool IsOnceSpotBlocked(const char* pszID, int cellX, int cellY)
{
    for (int i = 0; i < g_OnceSpotCount; ++i)
    {
        if (_stricmp(g_OnceSpots[i].szID, pszID) != 0)
            continue;

        const int dx = cellX - g_OnceSpots[i].cellX;
        const int dy = cellY - g_OnceSpots[i].cellY;

        // 允许 8 格误差：建筑收起时新单位可能落在建筑地基边缘外
        if (dx >= -8 && dx <= 8 && dy >= -8 && dy <= 8)
            return true;
    }

    return false;
}

static void AddOnceSpot(const char* pszID, int cellX, int cellY)
{
    if (g_OnceSpotCount >= MAX_ONCE_SPOTS)
        return;

    AutoDeploySpot* pSpot = &g_OnceSpots[g_OnceSpotCount++];
    strncpy_s(pSpot->szID, sizeof(pSpot->szID), pszID, _TRUNCATE);
    pSpot->cellX     = cellX;
    pSpot->cellY     = cellY;
    pSpot->bldID     = 0;
    pSpot->phase     = 0;
    pSpot->waitFrame = 0;
}

static BuildingClass* FindBuildingAtCell(int cellX, int cellY)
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

static bool IsBuildingAlive(DWORD uniqueID)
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

// 把「自动部署出来的那栋建筑」和它收起后生成的载具绑起来:
// 建筑消失的那一刻,在它原来的格子上找同型载具,把它的 UniqueID 记进已用名单。
static void PollOnceSites()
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

        // phase 2:建筑已收起,在它原来的位置找新载具
        for (int k = 0; k < TechnoClass::Array.Count; ++k)
        {
            TechnoClass* pTechno = TechnoClass::Array.GetItem(k);
            if (!pTechno || pTechno->WhatAmI() != AbstractType::Unit) continue;
            if (pTechno->Owner != HouseClass::CurrentPlayer) continue;
            UnitClass* pUnit = static_cast<UnitClass*>(pTechno);
            if (!pUnit->Type || _stricmp(pUnit->Type->ID, site.szID) != 0) continue;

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
            site.phase = 3;   // 90 帧内没等到,放弃
    }
}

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

        // AutoDeploy 自成一路:只认自己的开关,不要求 AllowCtrlDeploy=yes。
        if (!pEntry || !pEntry->bAutoDeploy)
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

        // AutoDeployOnlyOnce:自动部署过一次之后,同一个单位(含收起后生成的新单位)
        // 不再参与闲置自动部署。与 AutoDeployOnce(到点展开)完全独立。
        if (pEntry->bAutoOnce)
        {
            if (IsOnceIDBlocked(pUnit->UniqueID))
            {
                if ((g_Frame % 120) == 0)
                    Log("[once] skip unit=%u (already auto-deployed once)", pUnit->UniqueID);
                continue;
            }

            // 出现在曾经自动部署过的位置,且同类型:这是收起生成的新单位,认领它
            if (IsOnceSpotBlocked(pEntry->szID, pCell->MapCoords.X, pCell->MapCoords.Y))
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

        const int delay = (pEntry->nAutoDeployDelay > 0)
            ? pEntry->nAutoDeployDelay : AUTO_DEPLOY_IDLE_FRAMES;

        if (pTracker->stillFrames < delay)
            continue;

        pTracker->stillFrames = 0;

        if (GetTryToDeployFn()(pUnit))
        {
            if (pEntry->bAutoOnce)
            {
                AddOnceSpot(pEntry->szID, cellX, cellY);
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

// ---------------------------------------------------------------------------
// 建筑反部署后的跟踪:等反部署生成的载具出现,给它登记部署意图
// (载具会被原版 ArchiveTarget 导向目标格,这里再兜底下发一次移动命令)
// ---------------------------------------------------------------------------
static void PollUndeployWatch()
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

            // 只认出现在原建筑附近的那一辆,避免抓到别的同型车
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

        AddIntent(pFound, watch.dstCellX, watch.dstCellY, watch.bAutoOnce);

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

// ---------------------------------------------------------------------------
// Hook B: MainLoop 每逻辑帧执行一次
//   0x55D360  mov al,[0xa8e9a0]     <-- Phobos 已 hook(5 字节)
//   0x55D365  sub esp,0x1b4         <-- 本 DLL 的帧 hook(6 字节)
// ---------------------------------------------------------------------------
DEFINE_HOOK(0x55D365, CtrlDeploy_MainLoop_Poll, 0x6)
{
    ++g_Frame;

    // 首次运行时找到游戏窗口并挂上 WM_LBUTTONUP(幂等)
    EnsureWndProc();

    // 闲置自动部署(AllowCtrlDeploy.AutoDeploy=yes)
    PollAutoDeploy();
    PollOnceSites();

    // 建筑反部署后生成的载具
    if (g_UndeployWatchCount > 0)
        PollUndeployWatch();

    // 维护已记录的部署意图(到达目标格后触发 TryToDeploy)
    if (g_IntentCount > 0)
        PollIntents();

    return 0;
}

// ---------------------------------------------------------------------------
// DLL 入口
// ---------------------------------------------------------------------------
BOOL APIENTRY DllMain(HMODULE hModule, DWORD dwReason, LPVOID lpReserved)
{
    switch (dwReason)
    {
    case DLL_PROCESS_ATTACH:
        DisableThreadLibraryCalls(hModule);
        LogInit(hModule);
        Log("[CtrlDeploy] attached (%s %s)", __DATE__, __TIME__);
        Log("[CtrlDeploy] hook = 0x55D365 (MainLoop)");
        break;

    case DLL_PROCESS_DETACH:
        // 恢复游戏原本的窗口过程,避免留下指向已卸载 DLL 的回调
        if (g_hGameWnd && g_pOldWndProc)
        {
            SetWindowLongPtrA(g_hGameWnd, GWLP_WNDPROC,
                              reinterpret_cast<LONG_PTR>(g_pOldWndProc));
            g_pOldWndProc = nullptr;
            g_hGameWnd    = nullptr;
        }
        Log("[CtrlDeploy] detached");
        break;
    }

    return TRUE;
}
