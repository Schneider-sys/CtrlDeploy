// ---------------------------------------------------------------------------
// 运行期 hook
//
//   Hook A：0x4F451B  mov al, byte ptr [0xb0b519]   <-- 本 DLL 占 5 字节
//     位于主渲染循环第三次 TacticalClass::Render 之后、上屏之前，每帧必经；
//     只负责画“部署后建筑”的幽灵预览（AllowCtrlDeploy.ShowBuilding）。
//
//   Hook B：0x55D365  sub esp, 0x1b4                <-- 本 DLL 占 6 字节
//     位于 MainLoop 内部，每逻辑帧执行一次；负责帧计数、补挂窗口过程、
//     闲置自动部署、反部署跟踪、部署意图轮询。
//     （0x55D360 的 5 字节已被 Phobos 占用，所以取紧邻的 0x55D365。）
// ---------------------------------------------------------------------------

#include <Syringe.h>
#include <Helpers/Macro.h>

#include "Core/Frame.h"
#include "Features/Deploy/AutoDeploy.h"
#include "Features/Deploy/DeployIntent.h"
#include "Features/Deploy/UndeployWatch.h"
#include "Features/Preview/DeployPreview.h"
#include "Game/GameWindow.h"

DEFINE_HOOK(0x4F451B, CtrlDeploy_DrawPreview, 0x5)
{
    DrawDeployPreview();
    return 0;
}

DEFINE_HOOK(0x55D365, CtrlDeploy_MainLoop_Poll, 0x6)
{
    ++g_Frame;

    // 首次运行时找到游戏窗口并挂上窗口过程（幂等）
    EnsureWndProc();

    // 闲置自动部署（AllowCtrlDeploy.AutoDeploy=yes）及其 AutoDeployOnce 现场跟踪
    PollAutoDeploy();
    PollOnceSites();

    // 建筑反部署后生成的载具（表为空时直接返回）
    PollUndeployWatch();

    // 维护已记录的部署意图（到达目标格后按 DeployOnArrive 触发 TryToDeploy）
    PollIntents();

    return 0;
}
