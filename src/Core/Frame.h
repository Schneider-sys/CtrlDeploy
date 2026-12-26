#pragma once

// 逻辑帧计数：每次 MainLoop hook 触发加一。所有计时（闲置延迟、超时、
// 重发间隔、冷却）都以逻辑帧为单位。
extern int g_Frame;
