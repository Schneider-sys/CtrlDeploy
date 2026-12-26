#include "GameWindow.h"

#include "Config/DeployKey.h"
#include "Core/Log.h"
#include "Features/Deploy/DeployIntent.h"
#include "Features/Deploy/DeployTarget.h"

namespace
{
    HWND    g_hGameWnd    = nullptr;
    WNDPROC g_pOldWndProc = nullptr;

    // 正在按住触发键拖拽“指定位置”时，左键按下被我们吞掉，
    // 游戏不知道鼠标已经按下，所以不会画那个从选中单位到光标的框选框。
    bool g_bDeployDrag = false;

    BOOL CALLBACK FindGameWindowProc(HWND hWnd, LPARAM lParam)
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

    LRESULT CALLBACK CtrlDeployWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        // 触发键+左键在我们这里有两种含义：指定载具/建筑前往某格部署。
        // 原版把 Ctrl+左键当成“强制攻击”，点自己的建筑还会直接“出售”，
        // 所以必须先自己判断能不能接管：能接管就不再把这条消息交给游戏，
        // 否则建筑已经进了 Selling(mission 19)，我们再改 ArchiveTarget 也没用。
        //
        // 按下也要吞：只要放行 WM_LBUTTONDOWN，游戏就会进入“框选拖拽”状态，
        // 在选中单位与光标之间画选择框；而且抬起被我们吞掉后它还停在拖拽状态。
        // 玩家不带修饰键的左键/右键按下 = 想自己指挥，先放弃所有挂着的自动部署意图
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

        // 其余情况原样交给游戏，保证它内部的按下/抬起状态完整配对
        return CallWindowProcA(g_pOldWndProc, hWnd, msg, wParam, lParam);
    }
}

void EnsureWndProc()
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

void RestoreWndProc()
{
    if (g_hGameWnd && g_pOldWndProc)
    {
        SetWindowLongPtrA(g_hGameWnd, GWLP_WNDPROC,
                          reinterpret_cast<LONG_PTR>(g_pOldWndProc));
        g_pOldWndProc = nullptr;
        g_hGameWnd    = nullptr;
    }
    g_bDeployDrag = false;
}
