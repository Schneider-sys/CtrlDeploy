// ---------------------------------------------------------------------------
// 配置读取 hook：4 个 TechnoType 的 LoadFromINI 末尾。
//
// 这些地址上已经有 Ares/Phobos 的 handler 在链式调用：
//   0x52473F InfantryTypeClass::LoadFromINI  size 5  —— Phobos
//   0x747E90 UnitTypeClass::LoadFromINI      size 5  —— Phobos
//   0x41CD82 AircraftTypeClass::LoadFromINI  size 7  —— Phobos
//   0x464A49 BuildingTypeClass::LoadFromINI  size 10 —— Ares + Phobos
// Syringe 会把同一地址上的所有 handler 串起来依次调用；我们的 handler 只读
// 参数、写自己的缓存，然后 return 0 让链继续（同时也是“原指令由 Syringe
// 重新执行一遍”的约定），因此与 Ares/Phobos 共存。
//
// 参数（已用 capstone 对 gamemd.exe 反汇编核对，与 Phobos 源码一致）：
//   0x52473F  InfantryTypeClass* = ESI, CCINIClass* pINI = [esp+0xD0]
//   0x747E90  UnitTypeClass*     = ESI, CCINIClass* pINI = [esp+0x154]
//   0x41CD82  AircraftTypeClass* = ESI, CCINIClass* pINI = [esp+0x98]
//   0x464A49  BuildingTypeClass* = EBP, CCINIClass* pINI = [esp+0x364]
//
// 读到的 CCINIClass* 就是引擎当前已加载完的 rules：Ares [#include] /
// Phobos $Include 合并进来的自定义段也在同一个对象里，因此“单位段写
// AllowCtrlDeploy*、全局段 [AllowCtrlDeploy] 写 DeployKey”的原写法照旧可用，
// 且只认真正被引擎加载的配置，不再自己扫盘。
// ---------------------------------------------------------------------------

#include <Syringe.h>
#include <Helpers/Macro.h>

#include "Config/SwitchConfig.h"

DEFINE_HOOK(0x52473F, CtrlDeploy_InfantryType_LoadFromINI, 0x5)
{
    GET(InfantryTypeClass*, pItem, ESI);
    GET_STACK(CCINIClass*, pINI, 0xD0);

    if (pItem)
        LoadUnitSwitchFromINI(pINI, pItem->ID, "InfantryType");

    return 0;
}

DEFINE_HOOK(0x747E90, CtrlDeploy_UnitType_LoadFromINI, 0x5)
{
    GET(UnitTypeClass*, pItem, ESI);
    GET_STACK(CCINIClass*, pINI, 0x154);

    if (pItem)
        LoadUnitSwitchFromINI(pINI, pItem->ID, "UnitType");

    return 0;
}

DEFINE_HOOK(0x41CD82, CtrlDeploy_AircraftType_LoadFromINI, 0x7)
{
    GET(AircraftTypeClass*, pItem, ESI);
    GET_STACK(CCINIClass*, pINI, 0x98);

    if (pItem)
        LoadUnitSwitchFromINI(pINI, pItem->ID, "AircraftType");

    return 0;
}

DEFINE_HOOK(0x464A49, CtrlDeploy_BuildingType_LoadFromINI, 0xA)
{
    GET(BuildingTypeClass*, pItem, EBP);
    GET_STACK(CCINIClass*, pINI, 0x364);

    if (pItem)
        LoadUnitSwitchFromINI(pINI, pItem->ID, "BuildingType");

    return 0;
}
