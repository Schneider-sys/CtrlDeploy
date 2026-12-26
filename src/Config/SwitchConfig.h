#pragma once

#include <string>

#include "YRpp.h"

// ---------------------------------------------------------------------------
// 类型段开关（AllowCtrlDeploy 系列）
//
// 数据来源：引擎 TypeClass::LoadFromINI 传入的 CCINIClass*（即当前已经加载
// 完的 rules CCINIClass，Ares [#include] / Phobos $Include 合并进来的段同样
// 在其中）。本 DLL 不再自己扫描、解析任何磁盘 ini。
//
// 配置在 4 个 TechnoType 的 LoadFromINI hook 里读入内存缓存；运行期所有
// 查询（FindUnitSwitch）只查缓存，查不到就是“未启用”，不会读盘。
//
//   AllowCtrlDeploy=yes                总开关：允许触发键+左键指定位置并预览（只走过去）
//   AllowCtrlDeploy.DeployOnArrive=yes 到点展开；它单独写也能启用“指定位置”
//   AllowCtrlDeploy.ShowBuilding=yes   指针处显示部署后建筑预览
//   AllowCtrlDeploy.ShowBuildingPlace=no 预览时画出建造格子
//   AllowCtrlDeploy.Translucency=75    预览透明度 0/25/50/75
//   AllowCtrlDeploy.AutoDeploy=yes     单位闲置后自动部署
//   AllowCtrlDeploy.AutoDeployDelay=60 闲置多少逻辑帧后部署（1..3600）
//   AllowCtrlDeploy.AutoDeployOnce=no  闲置自动部署只做一次
//   AllowCtrlDeploy.RadialIndicator=no 预览时绘制视觉指示器
//   AllowCtrlDeploy.RadialIndicatorRadius=0 指示器半径（格，0..200，0=自动）
//   AllowCtrlDeploy.DeployKey=alt      触发键：alt/ctrl/shift 或 VK 数字
// 全局默认触发键：[AllowCtrlDeploy] 段的 DeployKey（默认 alt）。
// ---------------------------------------------------------------------------
struct UnitSwitchEntry
{
    std::string id;            // 类型 ID（原始大小写，用于日志/去重）
    bool bAllow = false;       // AllowCtrlDeploy
    bool bShow = false;        // AllowCtrlDeploy.ShowBuilding
    bool bShowPlace = false;   // AllowCtrlDeploy.ShowBuildingPlace
    bool bAutoDeploy = false;  // AllowCtrlDeploy.AutoDeploy
    bool bAutoOnce = false;    // AllowCtrlDeploy.AutoDeployOnce（闲置自动部署只做一次）
    bool bDeployOnArrive = false; // AllowCtrlDeploy.DeployOnArrive（到达指定位置后展开）
    bool bRadial = false;      // AllowCtrlDeploy.RadialIndicator
    int  nRadialRadius = 0;    // AllowCtrlDeploy.RadialIndicatorRadius（格）
    int  nAutoDeployDelay = 60; // AllowCtrlDeploy.AutoDeployDelay（逻辑帧，默认 60）
    int  nTranslucency = 75;   // AllowCtrlDeploy.Translucency（0/25/50/75，与 Phobos PlacementPreview 默认一致）
    int  nDeployKey = 18;      // AllowCtrlDeploy.DeployKey（VK_MENU；见 VK_MENU 定义）
};

// 在 <TechnoType>Class::LoadFromINI hook 里调用：按类型 ID 把该类型段里的
// AllowCtrlDeploy* 键读入内存缓存（覆盖此前缓存）。不触盘。
// 同时从同一个 pINI 读取/刷新全局 [AllowCtrlDeploy] DeployKey 默认值。
void LoadUnitSwitchFromINI(CCINIClass* pINI, const char* pszUnitID, const char* pszKind);

// 只查缓存，永不读盘。从未经过 LoadFromINI 的类型返回 nullptr（= 不启用）。
const UnitSwitchEntry* FindUnitSwitch(const char* pszUnitID);

// “可以按触发键指定位置”的条件：AllowCtrlDeploy=yes 或 DeployOnArrive=yes。
bool IsDeploySwitchEnabled(const UnitSwitchEntry* pEntry);
