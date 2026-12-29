#pragma once

#include <imgui.h>

// Shared upper-left key light. Keep the antialiased rim and the animation opacity.
void ShadeFace(ImDrawList* Canvas, double Scale, int First, ImVec2 Center, double Radius, int Light, int Dark);
