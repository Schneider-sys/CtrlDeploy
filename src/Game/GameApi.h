#pragma once

#include "YRpp.h"

// 对 gamemd.exe 内部函数的直接调用（不经 vtable / JMP_THIS，行为确定）。
// 这些地址来自 YRpp 的 JMP_THIS 标注与本工程的反汇编核对。

// UnitClass::TryToDeploy() —— 0x7393C0
bool TryToDeployUnit(UnitClass* pUnit);

// UnitClass::SetDestination(AbstractClass*, bool) —— 0x741970
void SetUnitDestination(UnitClass* pUnit, AbstractClass* pDest);

// TechnoClass::SetArchiveTarget(AbstractClass*) —— 0x70C610
void SetBuildingArchiveTarget(BuildingClass* pBld, AbstractClass* pDest);

// DisplayClass::ProcessClickCoords(...) —— 0x692300，只读。
bool CallProcessClickCoords(Point2D* pPoint, CellStruct* pCell,
                            CoordStruct* pCoord, ObjectClass** ppTarget,
                            BYTE* pA5, BYTE* pA6);

// 在 TechnoClass::Array 中按 UniqueID 找载具；找不到或不是载具返回 nullptr。
UnitClass* FindUnitByUniqueID(DWORD uniqueID);

// 载具当前是否满足“可以部署”的条件：有 DeploysInto，且不在部署/收起的过渡中。
bool IsDeployableUnit(UnitClass* pUnit);
