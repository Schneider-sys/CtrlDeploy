#include "DeployKey.h"

#include <windows.h>
#include <cstdlib>
#include <cstring>

#include "Core/Log.h"

int ParseDeployKeyValue(const char* pszValue, int nDefault)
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

bool IsDeployKeyDown(int nVk)
{
    return nVk > 0 && nVk < 256 && (GetKeyState(nVk) & 0x8000) != 0;
}

bool IsAnyDeployModifierDown()
{
    return IsDeployKeyDown(VK_CONTROL)
        || IsDeployKeyDown(VK_MENU)
        || IsDeployKeyDown(VK_SHIFT);
}
