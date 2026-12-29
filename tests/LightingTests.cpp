#include "TestSuites.h"
#include "Lighting.h"

#include <algorithm>
#include <cmath>
#include <iostream>

// Keep the original per-channel calculation independent of the optimized renderer.
static ImU32 Reference(ImVec2 Point, ImVec2 Center, double Scale, double Radius, int Light, int Dark, ImU32 Color)
{
	if (Light == Dark)
	{
		return Color;
	}

	const double Amount = std::clamp(
		0.5 + (0.55 * (Point.x - Center.x) + 0.84 * (Point.y - Center.y)) / (1.86 * Radius * Scale), 0.0, 1.0);
	const int Red = static_cast<int>(std::lerp((Light >> 16) & 255, (Dark >> 16) & 255, Amount));
	const int Green = static_cast<int>(std::lerp((Light >> 8) & 255, (Dark >> 8) & 255, Amount));
	const int Blue = static_cast<int>(std::lerp(Light & 255, Dark & 255, Amount));
	return (Color & IM_COL32_A_MASK) | IM_COL32(Red, Green, Blue, 0);
}

static bool CheckFace(ImDrawList& Canvas, int Count, int Light, int Dark)
{
	const ImVec2 Center(201.75f, 76.125f);
	const double Scale = 0.5 + (Light & 7) * 0.25;
	const double Radius = 0.31 + (Dark & 31) * 0.19;
	constexpr ImU32 Sentinel = IM_COL32(51, 73, 91, 83);
	Canvas.VtxBuffer.resize(Count + 1);
	Canvas.VtxBuffer[0].col = Sentinel;
	ImU32 Expected[16]{};

	for (int I = 0; I < Count; ++I)
	{
		ImDrawVert& V = Canvas.VtxBuffer[I + 1];
		const int Offset = I % 8 - 3;
		V.pos = ImVec2(Center.x + Offset * 1.25f, Center.y + Offset * (I < 8 ? 2.25f : -0.51f));
		V.col = IM_COL32(21, 14, 79, (I % 4) * 85);
		Expected[I] = Reference(V.pos, Center, Scale, Radius, Light, Dark, V.col);
	}

	ShadeFace(&Canvas, Scale, 1, Center, Radius, Light, Dark);

	for (int I = 0; I < Count; ++I)
	{
		if (Canvas.VtxBuffer[I + 1].col != Expected[I])
		{
			std::cerr << "Color mismatch at vertex " << I << " of " << Count << " for " << Light << " to " << Dark
					  << '\n';
			return false;
		}
	}

	return Canvas.VtxBuffer.Size == Count + 1 && Canvas.VtxBuffer[0].col == Sentinel;
}

int TestSuites::RunLighting()
{
	ImDrawList Canvas(nullptr);

	for (int Count = 0; Count <= 16; ++Count)
	{
		if (!CheckFace(Canvas, Count, 0xff00e9, 0x00fb00) || !CheckFace(Canvas, Count, 0x091017, 0x091017))
		{
			return 1;
		}
	}

	// Exercise all byte pairs in both complete blocks and the scalar remainder.
	for (int A = 0; A <= 255; ++A)
	{
		for (int B = 0; B <= 255; ++B)
		{
			const int Light = (A << 16) | ((255 - A) << 8) | ((A * 37) & 255);
			const int Dark = (B << 16) | ((255 - B) << 8) | ((B * 53) & 255);

			if (!CheckFace(Canvas, 15, Light, Dark))
			{
				return 1;
			}
		}
	}

	return 0;
}
