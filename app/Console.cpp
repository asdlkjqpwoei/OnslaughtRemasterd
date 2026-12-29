#include "Stage.h"

#include <algorithm>
#include <cmath>

static ImU32 Metal(ImU32 Color, int Delta)
{
	const int R = std::clamp(static_cast<int>((Color >> IM_COL32_R_SHIFT) & 255) + Delta, 0, 255);
	const int G = std::clamp(static_cast<int>((Color >> IM_COL32_G_SHIFT) & 255) + Delta, 0, 255);
	const int B = std::clamp(static_cast<int>((Color >> IM_COL32_B_SHIFT) & 255) + Delta, 0, 255);
	return IM_COL32(R, G, B, 255);
}

void Stage::Plate(double A, double B, double Width, double Height, ImU32 Color, double Corner, bool Raised)
{
	const double Cut = std::clamp(Corner, 0.0, std::min(Width, Height) * 0.36);
	const ImVec2 P[] = {Pixel(A + Cut, B),
		Pixel(A + Width - Cut, B),
		Pixel(A + Width, B + Cut),
		Pixel(A + Width, B + Height - Cut),
		Pixel(A + Width - Cut, B + Height),
		Pixel(A + Cut, B + Height),
		Pixel(A, B + Height - Cut),
		Pixel(A, B + Cut)};
	const bool Warm = (Color & 255) > 230;
	const bool Dark = Color == Ink;
	const int First = Canvas->VtxBuffer.Size;
	Canvas->AddConvexPolyFilled(P, 8, Color);
	const double TopY = Pixel(A, B).y;
	const ImU32 Light = Metal(Color, Dark ? 3 : Warm ? 25 : Raised ? 17 : 10);
	const ImU32 Bottom = Warm ? IM_COL32(229, 142, 52, 255) : Metal(Color, Dark ? -4 : Raised ? -13 : -6);

	for (int I = First; I < Canvas->VtxBuffer.Size; ++I)
	{
		ImDrawVert& V = Canvas->VtxBuffer[I];
		const double Weight = std::clamp((V.pos.y - TopY) / (Ratio * Height), 0.0, 1.0);
		const int R = static_cast<int>(std::lerp(Light & 255, Bottom & 255, Weight));
		const int G = static_cast<int>(std::lerp((Light >> 8) & 255, (Bottom >> 8) & 255, Weight));
		const int Blue = static_cast<int>(std::lerp((Light >> 16) & 255, (Bottom >> 16) & 255, Weight));
		V.col = (V.col & IM_COL32_A_MASK) | IM_COL32(R, G, Blue, 0);
	}

	const ImU32 Rim = Warm ? IM_COL32(255, 225, 157, 255)
		: Dark             ? IM_COL32(55, 75, 88, 255)
		: Raised           ? IM_COL32(104, 135, 152, 230)
						   : IM_COL32(75, 108, 126, 186);
	const ImU32 Toe = Warm ? IM_COL32(112, 67, 23, 255) : IM_COL32(4, 12, 21, 233);
	Canvas->AddPolyline(P, 8, Rim, static_cast<float>(Ratio * 0.82), ImDrawFlags_Closed);
	Canvas->AddPolyline(P + 3, 4, Toe, static_cast<float>(Ratio * (Raised ? 1.7 : 1.0)));

	if (Raised && Width > 20)
	{
		Line(A + Cut + 0.5,
			B + 1.35,
			A + Width - Cut - 0.5,
			B + 1.35,
			Warm ? IM_COL32(255, 251, 209, 192) : IM_COL32(220, 242, 255, 54),
			0.78);
		Line(A + Cut + 0.5, B + Height - 1.45, A + Width - Cut - 0.5, B + Height - 1.45, IM_COL32(14, 18, 27, 72), 0.8);
	}
}

void Stage::Rivet(double A, double B, double Size)
{
	Disc(A, B + 0.42, Size + 0.62, IM_COL32(2, 10, 17, 240));
	Disc(A, B, Size, IM_COL32(71, 96, 110, 255));
	Line(A - Size * 0.65, B - 0.46 * Size, A + Size * 0.24, B - 0.75 * Size, IM_COL32(178, 207, 216, 202), 0.74);
	Line(A - Size * 0.48, B + 0.27 * Size, A + Size * 0.45, B - 0.27 * Size, IM_COL32(15, 30, 40, 255), 0.66);
}

void Stage::DrawConsole(int Height)
{
	const ImU32 High = IM_COL32(27, 44, 58, 255);
	const ImU32 Low = IM_COL32(5, 13, 23, 255);
	Canvas->AddRectFilledMultiColor(Pixel(0, 0), Pixel(940, Height), High, High, Low, Low);

	if (Screen == Page::Home || Screen == Page::Battle)
	{
		return;
	}

	Canvas->PushClipRect(Pixel(0, 0), Pixel(940, Height), true);

	for (int I = -17; I < 31; ++I)
	{
		Line(I * 36, 0, I * 36 + Height, Height, IM_COL32(139, 204, 219, 10), 0.8);
		Line(I * 36 + 1.4, 0, I * 36 + Height + 1.4, Height, IM_COL32(4, 15, 24, 31), 0.8);
	}

	// Engraved markings stay in the margins, away from body text and controls.
	for (int Side : {0, 1})
	{
		const double Edge = Side ? 932 : 8;
		const double Sign = Side ? -1 : 1;
		Line(Edge, 22, Edge, Height - 22, IM_COL32(81, 120, 139, 114));
		Line(Edge, 22, Edge + Sign * 14, 8, IM_COL32(81, 120, 139, 114));
		Line(Edge, Height - 22, Edge + Sign * 14, Height - 8, IM_COL32(81, 120, 139, 114));

		for (int Mark = 0; Mark < 5; ++Mark)
		{
			const double Y = Height / 2 - 20 + Mark * 10;
			Line(Edge + Sign * 3, Y, Edge + Sign * 3, Y + 5, IM_COL32(140, 200, 213, 120), 1.6);
		}
	}

	Canvas->PopClipRect();
}
