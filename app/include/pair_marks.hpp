#pragma once
#include <cmath>
#include <windows.h>
#include "core.hpp"

namespace mrzh {
// Both callers already select a hollow brush. Coordinates remain capture-local.
inline void draw_pair(HDC dc, const Detection& point, float sx=1.f, float sy=1.f) {
  const auto& icons=*point.badges;
  auto previous=SelectObject(dc,GetStockObject(DC_PEN));
  const auto old_color=GetDCPenColor(dc);
  auto mark=[&](float x,float y,COLORREF color,int r){
    const auto u=std::lround(x*sx),v=std::lround(y*sy);
    SetDCPenColor(dc,color);
    Ellipse(dc,u-r,v-r,u+r+1,v+r+1);
    MoveToEx(dc,u-r-2,v,nullptr);LineTo(dc,u+r+3,v);
    MoveToEx(dc,u,v-r-2,nullptr);LineTo(dc,u,v+r+3);
  };
  mark(float(icons.red_x),float(icons.red_y),RGB(255,65,60),6);
  mark(float(icons.blue_x),float(icons.blue_y),RGB(50,180,255),6);
  mark(point.center_x(),point.center_y(),RGB(65,255,80),7);
  SetDCPenColor(dc,old_color);
  SelectObject(dc,previous);
}
}
