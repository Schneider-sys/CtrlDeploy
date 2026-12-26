#include "DeployPreview.h"

#include <math.h>

#include "YRpp.h"

#include <WWMouseClass.h>
#include <FileFormats/SHP.h>

#include "Features/Deploy/DeployTarget.h"
#include "Game/GameApi.h"

namespace
{
    // -----------------------------------------------------------------------
    // 建造格预览（AllowCtrlDeploy.ShowBuildingPlace）
    //
    // 用原版放置建筑时的格子图 PLACE.SHP（运行时指针在 0x8A03FC）绘制，
    // 与原版摆放建筑完全一致：
    //   frame 0            绿色，可建造
    //   frame SlopeIndex+2 红色，不可建造（PLACE.SHP 的坡度变体）
    // 原版负责绘图的 0x47EC90 只在“地基已被 MarkFoundation 标记”时才会
    // 进入绘制，普通触发键+左键场景用不了，所以这里直接调 CC_Draw_Shape。
    //
    // 能否建造直接用游戏自己的判定 BuildingTypeClass::CanPlaceHere(0x464AC0)，
    // 与玩家手动放建筑时的规则一致，不要自己猜地形/占用。
    // -----------------------------------------------------------------------
    bool IsCellPlaceable(CellClass* pCell)
    {
        if (!pCell)
            return false;

        // 建筑不挂在 FirstObject 链上，而是记录在 OccupationFlags 里（0x80 = Buildings）
        if (pCell->OccupationFlags & 0x80)
            return false;

        // 只看该格自身有没有东西占着；不考虑部署后建筑自己的占地。
        for (ObjectClass* pObj = pCell->FirstObject; pObj; pObj = pObj->NextObject)
        {
            const AbstractType what = pObj->WhatAmI();
            if (what == AbstractType::Building || what == AbstractType::Unit ||
                what == AbstractType::Infantry || what == AbstractType::Aircraft)
                return false;
        }

        // 树、石头、残骸等地形对象
        if (pCell->GetTerrain(false) || pCell->GetTerrain(true))
            return false;

        // 矿石、道路等 Overlay（OverlayTypeIndex >= 0 表示该格有 Overlay）
        if (pCell->OverlayTypeIndex >= 0)
            return false;

        // 地形：水面、岩石、围墙不可建造
        switch (pCell->LandType)
        {
        case LandType::Water:
        case LandType::Rock:
        case LandType::Wall:
            return false;
        default:
            break;
        }

        // 斜坡格（PLACE.SHP 的 SlopeIndex+2 变体）不可建造
        if (pCell->SlopeIndex != 0)
            return false;

        return true;
    }

    void DrawPlaceCell(DSurface* pSurface, const CellStruct& cell)
    {
        if (!pSurface)
            return;

        SHPStruct* pPlaceSHP = *reinterpret_cast<SHPStruct**>(0x8A03FCu);
        if (!pPlaceSHP || pPlaceSHP->Frames <= 0)
            return;

        const CellClass* pCell = MapClass::Instance.TryGetCellAt(cell);
        if (!pCell)
            return;

        const bool bPlaceable = IsCellPlaceable(const_cast<CellClass*>(pCell));

        // frame 0 = 绿色可建造；frame SlopeIndex+2 = 红色不可建造
        int frame = bPlaceable ? 0 : (pCell->SlopeIndex + 2);
        if (frame < 0 || frame >= pPlaceSHP->Frames)
            frame = 0;

        const int leptonZ = pCell->GetFloorHeight(Point2D { 0, 0 });
        const CoordStruct coords = CellClass::Cell2Coord(cell, leptonZ);
        Point2D point = TacticalClass::Instance->CoordsToClient(coords).first;

        RectangleStruct rect = pSurface->GetRect();
        rect.Height -= 32; // 底部 UI 栏

        CC_Draw_Shape(pSurface, FileSystem::PALETTE_PAL, pPlaceSHP, frame, &point, &rect,
                      BlitterFlags::Centered | BlitterFlags::Nonzero | BlitterFlags::bf_400,
                      0, 0, ZGradient::Ground, 1000, 0, nullptr, 0, 0, 0);
    }

    // -----------------------------------------------------------------------
    // AllowCtrlDeploy.RadialIndicator：部署预览的视觉指示器
    //
    // 以鼠标所在格的中心为圆心，半径按格折算成 lepton（1 格 = 256），
    // 在等距投影下逐点转屏幕坐标后连成椭圆环。
    // -----------------------------------------------------------------------
    void DrawRadialCircle(DSurface* pSurface, const CoordStruct& center, int radiusCells)
    {
        if (!pSurface || radiusCells <= 0)
            return;

        static const int SEGMENTS = 48;
        const int radius = radiusCells * 256;

        Point2D points[SEGMENTS];
        for (int i = 0; i < SEGMENTS; ++i)
        {
            const double angle = 6.283185307179586 * i / SEGMENTS;
            const CoordStruct c = {
                center.X + static_cast<int>(radius * cos(angle)),
                center.Y + static_cast<int>(radius * sin(angle)),
                center.Z
            };
            points[i] = TacticalClass::Instance->CoordsToClient(c).first;
        }

        const COLORREF color = RGB(255, 220, 0);
        for (int i = 0; i < SEGMENTS; ++i)
            pSurface->DrawLine(&points[i], &points[(i + 1) % SEGMENTS], color);
    }
}

void DrawDeployPreview()
{
    // 选中的可部署载具，或可收回的已部署建筑（收回后那个载具开了 AllowCtrlDeploy）
    DeployTarget target = FindSelectedDeployTarget();

    if (!target.pEntry || !target.pBldType)
        return;

    const UnitSwitchEntry* pEntry = target.pEntry;
    if (!pEntry->bShow)
        return;

    // 触发键（默认 Alt，可由 DeployKey 改成 ctrl/shift 或 VK 数字）必须按住，
    // FindSelectedDeployTarget 已按该键过滤过，这里不用再查一次；
    // GetKeyState 只读当前状态，不像 GetAsyncKeyState 那样清掉游戏要读的按键边沿。

    BuildingTypeClass* pBldType = target.pBldType;
    if (!pBldType)
        return;

    if (!WWMouseClass::Instance)
        return;

    Point2D mousePt = { 0, 0 };
    WWMouseClass::Instance->GetCoords(&mousePt);

    CellStruct cell = { 0, 0 };
    CoordStruct coords = {};
    ObjectClass* pTarget = nullptr;
    BYTE a5 = 0;
    BYTE a6 = 0;

    if (!CallProcessClickCoords(&mousePt, &cell, &coords, &pTarget, &a5, &a6))
        return; // 鼠标在 UI 上

    if (pTarget)
        return; // 指着单位/建筑，不是选址

    // 游戏自己正在放建筑时不重复画
    if (DisplayClass::Instance.CurrentBuilding)
        return;

    const int width  = pBldType->GetFoundationWidth();
    const int height = pBldType->GetFoundationHeight(false);
    if (width <= 0 || height <= 0)
        return;

    // 建筑以鼠标格为地基中心；预览以地基左上角为锚点，
    // 这样预览占地与部署后的实际占地一致。
    CellStruct topLeft = { 0, 0 };
    topLeft.X = static_cast<short>(cell.X - (width - 1) / 2);
    topLeft.Y = static_cast<short>(cell.Y - (height - 1) / 2);

    CellClass* pCell = MapClass::Instance.TryGetCellAt(topLeft);
    if (!pCell)
        return;

    SHPStruct* pImage = pBldType->GetImage();
    if (!pImage || pImage->Frames <= 0)
        return;

    DSurface* pSurface = DSurface::Temp;
    if (!pSurface)
        return;

    const int floorHeight = pCell->GetFloorHeight(Point2D { 0, 0 });
    const CoordStruct cellCoords = CellClass::Cell2Coord(pCell->MapCoords, floorHeight);
    Point2D point = TacticalClass::Instance->CoordsToClient(cellCoords).first;

    RectangleStruct rect = pSurface->GetRect();
    rect.Height -= 32; // 底部 UI 栏

    // ---- 视觉指示器（AllowCtrlDeploy.RadialIndicator） ----
    if (pEntry->bRadial)
    {
        const int nRadius = (pEntry->nRadialRadius > 0)
            ? pEntry->nRadialRadius
            : ((width > height) ? width : height);

        DrawRadialCircle(pSurface, cellCoords, nRadius);
    }

    // ---- 建造格预览：可部署格绿色、不可部署格红色 ----
    if (pEntry->bShowPlace)
    {
        for (int dy = 0; dy < height; ++dy)
        {
            for (int dx = 0; dx < width; ++dx)
            {
                const CellStruct cur = {
                    static_cast<short>(topLeft.X + dx),
                    static_cast<short>(topLeft.Y + dy)
                };

                DrawPlaceCell(pSurface, cur);
            }
        }
    }

    BlitterFlags flags = BlitterFlags::Centered | BlitterFlags::Nonzero | BlitterFlags::MultiPass;
    switch (pEntry->nTranslucency)
    {
    case 25: flags |= BlitterFlags::TransLucent25; break;
    case 50: flags |= BlitterFlags::TransLucent50; break;
    case 75: flags |= BlitterFlags::TransLucent75; break;
    default: break;
    }

    CC_Draw_Shape(pSurface, FileSystem::UNITx_PAL, pImage, 0, &point, &rect, flags,
                  0, 0, ZGradient::Ground, 1000, 0, nullptr, 0, 0, 0);
}
