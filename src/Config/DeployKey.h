#pragma once

// 触发键解析：ctrl/alt/shift 三个名字，或直接写 VK 数字（如 17=Ctrl、18=Alt）。
// 无法识别时记录日志并返回 nDefault。
int ParseDeployKeyValue(const char* pszValue, int nDefault);

// 该键当前是否按住（GetKeyState 不清按键边沿，游戏还能正常读到）。
bool IsDeployKeyDown(int nVk);

// 窗口过程判断“玩家是否正按着某个候选触发键”的集合：Ctrl/Alt/Shift。
// 具体某单位用哪个键由它自己的 DeployKey 配置决定。
bool IsAnyDeployModifierDown();
