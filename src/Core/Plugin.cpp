// ============================================================================
//  CtrlDeploy.dll —— DLL 入口
//
//  为 Yuri's Revenge 1.001 + Syringe 提供：选中拥有 DeploysInto 的载具后，
//  按住触发键（默认 Alt，可由配置改成 ctrl/shift/VK 数字）左键点击地面，
//  载具开往该格，并按 DeployOnArrive 决定是否到达后自动展开成建筑。
//
//  模块结构（详见 README）：
//    Core/      日志（Win32 文件 API）、帧计数、DLL 入口
//    Config/    触发键解析、从 CCINIClass 读入的类型开关缓存
//    Game/      gamemd 内部函数直调封装、窗口过程子类化
//    Features/  部署意图/闲置自动部署/反部署跟踪/预览渲染
//    Hooks/     LoadFromINI 配置 hook 与运行期 hook
// ============================================================================

#include <windows.h>

#include "Core/Log.h"
#include "Game/GameWindow.h"

BOOL APIENTRY DllMain(HMODULE hModule, DWORD dwReason, LPVOID lpReserved)
{
    UNREFERENCED_PARAMETER(lpReserved);

    switch (dwReason)
    {
    case DLL_PROCESS_ATTACH:
        DisableThreadLibraryCalls(hModule);
        LogInit(hModule);
        Log("[CtrlDeploy] attached (%s %s)", __DATE__, __TIME__);
        Log("[CtrlDeploy] hooks: 0x4F451B(render) 0x55D365(mainloop) 0x52473F/0x747E90/0x41CD82/0x464A49(LoadFromINI)");
        break;

    case DLL_PROCESS_DETACH:
        // 恢复游戏原本的窗口过程，避免留下指向已卸载 DLL 的回调
        RestoreWndProc();
        Log("[CtrlDeploy] detached");
        break;
    }

    return TRUE;
}
