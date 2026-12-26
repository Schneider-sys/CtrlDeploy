#pragma once

// 在鼠标指针处显示“部署后建筑”的幽灵 SHP（AllowCtrlDeploy.ShowBuilding=yes）。
// 由渲染 hook（0x4F451B）每帧调用：该点位于主渲染循环第三次
// TacticalClass::Render 调用之后、上屏之前，每帧必经；Phobos 的放置预览走
// 0x6D528A，那条路径只在玩家正放建筑时才执行，普通触发键+左键场景不会经过。
//
// 同时负责两个可选的视觉附加物：
//   AllowCtrlDeploy.ShowBuildingPlace=yes 用 PLACE.SHP 画建造格（绿/红）
//   AllowCtrlDeploy.RadialIndicator=yes   以鼠标格中心为圆心画椭圆环
void DrawDeployPreview();
