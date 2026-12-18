#pragma once

#include <imgui.h>
#include <algorithm>
#include <cmath>

inline bool masterVolumeWheel(float& value, int& wheelY, float unity) {
  if (!ImGui::IsItemHovered() || !ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY) || !wheelY) return false;
  const float percent=std::round(value*100.0f/unity)+2.0f*wheelY;
  wheelY=0;
  const float next=std::max(0.0f,std::min(500.0f,percent))*unity/100.0f;
  if (value==next) return false;
  value=next;
  return true;
}
