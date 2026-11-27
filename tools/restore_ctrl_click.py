# -*- coding: utf-8 -*-
import io

path = r"src/CtrlDeploy.cpp"
with io.open(path, "r", encoding="utf-8-sig", newline="") as f:
    t = f.read()

# ---------- 1) 删除武器标志段(DeployWeapon / QueryDeployWeapon / HasDeployWeapon) ----------
start = t.index("// ---------------------------------------------------------------------------\n// 读取武器段的 DeployWeapon 标志")
end = t.index("// ---------------------------------------------------------------------------\n// 常量\n// ---------------------------------------------------------------------------")
t = t[:start] + t[end:]

# ---------- 2) 把 ScanAttackOrders 段替换成 WndProc 方案 ----------
start = t.index("// ---------------------------------------------------------------------------\n// ---------------------------------------------------------------------------\n// 武器触发:扫描“攻击地面”命令")
end = t.index("// ---------------------------------------------------------------------------\n// Hook B: MainLoop 每逻辑帧执行一次")

wnd_block = r'''// ---------------------------------------------------------------------------
// Ctrl + 左键指定位置部署
//
// 玩法:选中一辆拥有 DeploysInto 的载具,按住 Ctrl 左键点击地面,
// 载具会开往该格,到位后自动展开成建筑(类型由 DeploysInto 决定)。
//
// 实现:子类化游戏窗口,只观察 WM_LBUTTONUP。
//   - Ctrl 状态直接取消息 wParam 的 MK_CONTROL,不调用 GetAsyncKeyState,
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

// 把一次 Ctrl+左键抬起解释成“前往该处部署”。
static bool HandleDeployClick(LPARAM lParam)
{
    // 找一辆选中的、可部署的、属于玩家的载具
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

        pUnit = pCandidate;
        break;
    }

    if (!pUnit)
        return false;   // 没有可部署单位,这次点击与原版一致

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

    Log("[click] unit=%u deploy at cell=(%d, %d)",
        pUnit->UniqueID,
        static_cast<int>(clickedCell.X), static_cast<int>(clickedCell.Y));

    AddIntent(pUnit, static_cast<int>(clickedCell.X),
                     static_cast<int>(clickedCell.Y));

    // 立即把单位导向目标格(如果游戏刚下了攻击命令,会被这条覆盖)
    pUnit->QueueMission(Mission::Move, true);
    SetUnitDestination(pUnit, pTargetCell);

    return true;
}

static LRESULT CALLBACK CtrlDeployWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    // 先让游戏原样处理,保证它内部的按下/抬起状态完整配对
    const LRESULT result =
        CallWindowProcA(g_pOldWndProc, hWnd, msg, wParam, lParam);

    if (msg == WM_LBUTTONUP && (wParam & MK_CONTROL))
        HandleDeployClick(lParam);

    return result;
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

'''
t = t[:start] + wnd_block + t[end:]

# ---------- 3) Hook B ----------
t = t.replace(
"""    // 扫描“攻击地面”命令,把部署武器载具的落点记成部署意图
    ScanAttackOrders();""",
"""    // 首次运行时找到游戏窗口并挂上 WM_LBUTTONUP(幂等)
    EnsureWndProc();""")

# ---------- 4) DllMain ----------
t = t.replace(
"""    case DLL_PROCESS_DETACH:
        Log("[CtrlDeploy] detached");
        break;""",
"""    case DLL_PROCESS_DETACH:
        // 恢复游戏原本的窗口过程,避免留下指向已卸载 DLL 的回调
        if (g_hGameWnd && g_pOldWndProc)
        {
            SetWindowLongPtrA(g_hGameWnd, GWLP_WNDPROC,
                              reinterpret_cast<LONG_PTR>(g_pOldWndProc));
            g_pOldWndProc = nullptr;
            g_hGameWnd    = nullptr;
        }
        Log("[CtrlDeploy] detached");
        break;""")

# ---------- 5) 头注释 ----------
t = t.replace(
'Log("[CtrlDeploy] hook A = 0x741983, hook B = 0x55D365");',
'Log("[CtrlDeploy] hook = 0x55D365 (MainLoop)");')

with io.open(path, "w", encoding="utf-8-sig", newline="") as f:
    f.write(t)

print("patched")
