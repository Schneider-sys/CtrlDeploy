#pragma once

#include <windows.h>

// 调试日志：写到与 DLL 同目录的 CtrlDeploy.log（Win32 文件 API，不经 stdio）。
// LogInit 在 DllMain(DLL_PROCESS_ATTACH) 里调用一次，会清空旧日志；
// 其余位置（包括 Hooks 初始化与运行期轮询）都可以直接 Log。
void LogInit(HMODULE hModule);
void Log(const char* pszFormat, ...);
