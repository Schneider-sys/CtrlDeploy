#include "Log.h"

#include <cstdio>
#include <cstdarg>
#include <cstring>

namespace
{
    char g_LogPath[MAX_PATH] = { 0 };
}

void LogInit(HMODULE hModule)
{
    if (!hModule)
        return;

    if (!GetModuleFileNameA(hModule, g_LogPath, MAX_PATH))
    {
        g_LogPath[0] = '\0';
        return;
    }

    // CtrlDeploy.dll -> CtrlDeploy.log（与 DLL 同目录）
    char* pDot = strrchr(g_LogPath, '.');
    if (pDot)
        *pDot = '\0';

    if (strlen(g_LogPath) + 5 < MAX_PATH)
        strcat_s(g_LogPath, MAX_PATH, ".log");

    // 清空旧日志
    HANDLE h = CreateFileA(g_LogPath, GENERIC_WRITE,
                           FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h != INVALID_HANDLE_VALUE)
        CloseHandle(h);
}

void Log(const char* pszFormat, ...)
{
    if (!pszFormat)
        return;

    char szBuffer[1024];
    va_list args;

    va_start(args, pszFormat);
    vsnprintf_s(szBuffer, sizeof(szBuffer), _TRUNCATE, pszFormat, args);
    va_end(args);

    if (!g_LogPath[0])
        return;

    size_t nLength = strlen(szBuffer);
    if (nLength + 1 >= sizeof(szBuffer))
        nLength = sizeof(szBuffer) - 2;
    szBuffer[nLength++] = '\n';
    szBuffer[nLength] = '\0';

    // FILE_APPEND_DATA：每次写入都追加到文件末尾，不会覆盖别的进程/线程写入的内容
    HANDLE h = CreateFileA(g_LogPath, FILE_APPEND_DATA,
                           FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                           OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return;

    DWORD nWritten = 0;
    WriteFile(h, szBuffer, static_cast<DWORD>(nLength), &nWritten, nullptr);
    CloseHandle(h);
}
