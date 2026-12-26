#include "GameApi.h"

namespace
{
    typedef bool (__thiscall* TryToDeployFn)(void*);
    typedef void (__thiscall* SetDestinationFn)(void*, AbstractClass*, bool);
    typedef void (__thiscall* SetArchiveTargetFn)(void*, AbstractClass*);
    typedef bool (__thiscall* ProcessClickCoordsFn)(void*, Point2D*, CellStruct*,
                                                    CoordStruct*, ObjectClass**,
                                                    BYTE*, BYTE*);
}

bool TryToDeployUnit(UnitClass* pUnit)
{
    return reinterpret_cast<TryToDeployFn>(0x7393C0)(pUnit);
}

void SetUnitDestination(UnitClass* pUnit, AbstractClass* pDest)
{
    // arg2 = true：与游戏自己给单位下移动命令时一致
    reinterpret_cast<SetDestinationFn>(0x741970)(pUnit, pDest, true);
}

void SetBuildingArchiveTarget(BuildingClass* pBld, AbstractClass* pDest)
{
    reinterpret_cast<SetArchiveTargetFn>(0x70C610)(pBld, pDest);
}

bool CallProcessClickCoords(Point2D* pPoint, CellStruct* pCell,
                            CoordStruct* pCoord, ObjectClass** ppTarget,
                            BYTE* pA5, BYTE* pA6)
{
    return reinterpret_cast<ProcessClickCoordsFn>(0x692300)(
        &DisplayClass::Instance, pPoint, pCell, pCoord, ppTarget, pA5, pA6);
}

UnitClass* FindUnitByUniqueID(DWORD uniqueID)
{
    if (uniqueID == 0)
        return nullptr;

    const int count = TechnoClass::Array.Count;

    for (int i = 0; i < count; ++i)
    {
        TechnoClass* pTechno = TechnoClass::Array.GetItem(i);
        if (!pTechno)
            continue;

        if (pTechno->UniqueID != uniqueID)
            continue;

        if (pTechno->WhatAmI() != AbstractType::Unit)
            return nullptr;

        return static_cast<UnitClass*>(pTechno);
    }

    return nullptr;
}

bool IsDeployableUnit(UnitClass* pUnit)
{
    if (!pUnit)
        return false;

    if (!pUnit->Type || !pUnit->Type->DeploysInto)
        return false;

    if (pUnit->Deployed || pUnit->Deploying || pUnit->Undeploying)
        return false;

    return true;
}
