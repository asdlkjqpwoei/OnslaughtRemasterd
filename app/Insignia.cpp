#include "Stage.h"

void Stage::Insignia(int Code, double A, double B, double Size, ImU32 Hue)
{
	// The same 20-unit grid aligns the button and counter silhouettes at every DPI.
	const double U = Size / 20;
	const ImU32 Alpha = Hue & IM_COL32_A_MASK;
	const ImU32 Cut = ((Hue == Ink ? Amber : Ink) & ~IM_COL32_A_MASK) | Alpha;
	const ImU32 Shade = (Hue & ~IM_COL32_A_MASK) | (((Alpha >> IM_COL32_A_SHIFT) * 2 / 3) << IM_COL32_A_SHIFT);

	switch (Code)
	{
		case 1:
		{
			Line(A - 8 * U, B, A + 9 * U, B, Hue, 2.8 * U);
			Line(A - 8 * U, B, A - U, B - 7 * U, Hue, 2.8 * U);
			Line(A - 8 * U, B, A - U, B + 7 * U, Hue, 2.8 * U);
			Disc(A - 8 * U, B, 1.4 * U, Hue);
			break;
		}
		case 2:
		{
			constexpr Vec Teeth[] = {
				{1, 0}, {0.707, 0.707}, {0, 1}, {-0.707, 0.707}, {-1, 0}, {-0.707, -0.707}, {0, -1}, {0.707, -0.707}};

			for (Vec Axis : Teeth)
			{
				Line(A + Axis.X * 6 * U, B + Axis.Y * 6 * U, A + Axis.X * 9.4 * U, B + Axis.Y * 9.4 * U, Hue, 3.6 * U);
			}

			Disc(A, B, 5.7 * U, Hue, 4.45 * U);
			break;
		}
		case 3:
		{
			Box(A - 9.5 * U, B - 7 * U, 19 * U, 14 * U, Hue, 2.2 * U);

			for (int I = 0; I < 5; ++I)
			{
				Box(A + (I * 3.4 - 7.8) * U, B - 4.6 * U, 2.1 * U, 2 * U, Cut);
			}

			for (int I = 0; I < 4; ++I)
			{
				Box(A + (I * 3.4 - 6.1) * U, B - 1 * U, 2.1 * U, 2 * U, Cut);
			}

			Box(A - 5 * U, B + 2.5 * U, 10 * U, 2 * U, Cut, U);
			break;
		}
		case 4:
		{
			Line(A, B - 6 * U, A - 6 * U, B + 5 * U, Hue, 2 * U);
			Line(A, B - 6 * U, A + 6 * U, B + 5 * U, Hue, 2 * U);
			Line(A - 6 * U, B + 5 * U, A + 6 * U, B + 5 * U, Hue, 2 * U);
			Disc(A - 6 * U, B + 5 * U, 3.35 * U, Hue);
			Disc(A + 6 * U, B + 5 * U, 3.35 * U, Hue);
			Disc(A, B - 6 * U, 3.75 * U, Hue);
			Disc(A, B - 6 * U, 1.55 * U, Cut);
			break;
		}
		case 14:
		{
			Canvas->AddQuadFilled(Pixel(A - 9 * U, B - 7.5 * U),
				Pixel(A - U, B - 5 * U),
				Pixel(A - U, B + 8 * U),
				Pixel(A - 9 * U, B + 5.5 * U),
				Shade);
			Canvas->AddQuadFilled(Pixel(A + U, B - 5 * U),
				Pixel(A + 9 * U, B - 7.5 * U),
				Pixel(A + 9 * U, B + 5.5 * U),
				Pixel(A + U, B + 8 * U),
				Hue);
			Line(A - 7.5 * U, B - 3.4 * U, A - 3 * U, B - 2 * U, Cut, 1.6 * U);
			Line(A + 2.5 * U, B - 2 * U, A + 7 * U, B - 3.4 * U, Cut, 1.6 * U);
			break;
		}
		case 15:
		{
			for (double Side : {-6.0, 6.0})
			{
				Disc(A + Side * U, B - 3.5 * U, 3.6 * U, Hue, 1.8 * U);
			}

			const ImVec2 Cup[] = {Pixel(A - 6 * U, B - 9 * U),
				Pixel(A + 6 * U, B - 9 * U),
				Pixel(A + 5 * U, B - U),
				Pixel(A + 2 * U, B + 2 * U),
				Pixel(A - 2 * U, B + 2 * U),
				Pixel(A - 5 * U, B - U)};
			Canvas->AddConvexPolyFilled(Cup, 6, Hue);
			Box(A - 1.5 * U, B + U, 3 * U, 6 * U, Hue);
			Box(A - 5.5 * U, B + 6 * U, 11 * U, 3 * U, Hue, U);
			Line(A - 3.5 * U, B - 7 * U, A - 3 * U, B - 3.5 * U, Cut, 1.5 * U);
			break;
		}
		case 16:
		{
			Canvas->AddQuadFilled(Pixel(A - 9.5 * U, B - 3 * U),
				Pixel(A - 3.5 * U, B - 6 * U),
				Pixel(A - 3.5 * U, B + 6 * U),
				Pixel(A - 9.5 * U, B + 9 * U),
				Hue);
			Canvas->AddQuadFilled(Pixel(A - 3.5 * U, B - 6 * U),
				Pixel(A + 3 * U, B - 3 * U),
				Pixel(A + 3 * U, B + 9 * U),
				Pixel(A - 3.5 * U, B + 6 * U),
				Shade);
			Canvas->AddQuadFilled(Pixel(A + 3 * U, B - 3 * U),
				Pixel(A + 9.5 * U, B - 6 * U),
				Pixel(A + 9.5 * U, B + 6 * U),
				Pixel(A + 3 * U, B + 9 * U),
				Hue);
			const double Pin = A + 3 * U;
			Disc(Pin, B - 3.9 * U, 6.1 * U, Cut);
			Canvas->AddTriangleFilled(
				Pixel(Pin - 6 * U, B - 2 * U), Pixel(Pin + 6 * U, B - 2 * U), Pixel(Pin, B + 6 * U), Cut);
			Disc(Pin, B - 3.9 * U, 4.8 * U, Hue);
			Canvas->AddTriangleFilled(
				Pixel(Pin - 4 * U, B - 2 * U), Pixel(Pin + 4 * U, B - 2 * U), Pixel(Pin, B + 3 * U), Hue);
			Disc(Pin, B - 3.9 * U, 1.8 * U, Cut);
			break;
		}
		case 17:
		{
			Canvas->AddQuadFilled(
				Pixel(A, B - 9.5 * U), Pixel(A + 8 * U, B - 5 * U), Pixel(A, B - U), Pixel(A - 8 * U, B - 5 * U), Hue);
			Canvas->AddQuadFilled(Pixel(A - 8.5 * U, B - 3 * U),
				Pixel(A - U, B + U),
				Pixel(A - U, B + 9.5 * U),
				Pixel(A - 8.5 * U, B + 5.5 * U),
				Hue);
			Canvas->AddQuadFilled(Pixel(A + U, B + U),
				Pixel(A + 8.5 * U, B - 3 * U),
				Pixel(A + 8.5 * U, B + 5.5 * U),
				Pixel(A + U, B + 9.5 * U),
				Shade);
			break;
		}
		case 18:
		{
			constexpr Vec Sliders[] = {{-3, -6}, {4, 0}, {-1, 6}};

			for (Vec Knob : Sliders)
			{
				const double Track = B + Knob.Y * U;
				Line(A - 9 * U, Track, A + 9 * U, Track, Hue, 1.8 * U);
				Disc(A + Knob.X * U, Track, 2.9 * U, Hue);
			}

			break;
		}
		case 19:
		{
			Box(A - 8 * U, B, 4 * U, 5 * U, Shade, U);
			Box(A - 2 * U, B - 4 * U, 4 * U, 9 * U, Hue, U);
			Box(A + 4 * U, B - 9 * U, 4 * U, 14 * U, Hue, U);
			Box(A - 9 * U, B + 7 * U, 18 * U, 2 * U, Hue, U);
			break;
		}
		case 52:
		{
			for (double Offset : {-9.0, 1.0})
			{
				const double Start = A + Offset * U;
				Canvas->AddTriangleFilled(
					Pixel(Start, B - 7.5 * U), Pixel(Start + 9 * U, B), Pixel(Start, B + 7.5 * U), Hue);
			}

			break;
		}
		case 1001:
		{
			Box(A - 8 * U, B - 9.5 * U, 2.5 * U, 19 * U, Hue, U);
			Canvas->AddQuadFilled(Pixel(A - 6 * U, B - 8.5 * U),
				Pixel(A + 9 * U, B - 6 * U),
				Pixel(A + 5 * U, B - U),
				Pixel(A - 6 * U, B - 2.5 * U),
				Hue);
			Canvas->AddQuadFilled(Pixel(A - 6 * U, B - 3.5 * U),
				Pixel(A + 5 * U, B - U),
				Pixel(A + 9 * U, B + 4 * U),
				Pixel(A - 6 * U, B + 2 * U),
				Hue);
			break;
		}
		case 1002:
		{
			Disc(A, B, 7.5 * U, Hue, 2 * U);
			Disc(A, B, 1.8 * U, Hue);

			for (double Side : {-1.0, 1.0})
			{
				Line(A + Side * 4 * U, B, A + Side * 9.5 * U, B, Hue, 2 * U);
				Line(A, B + Side * 4 * U, A, B + Side * 9.5 * U, Hue, 2 * U);
			}

			break;
		}
		case 1003:
		{
			Disc(A - 4.2 * U, B - 2.75 * U, 5.2 * U, Hue);
			Disc(A + 4.2 * U, B - 2.75 * U, 5.2 * U, Hue);
			const ImVec2 Heart[] = {Pixel(A - 8.75 * U, B - 2.75 * U),
				Pixel(A + 8.75 * U, B - 2.75 * U),
				Pixel(A + 8 * U, B + 0.8 * U),
				Pixel(A, B + 9 * U),
				Pixel(A - 8 * U, B + 0.8 * U)};
			Canvas->AddConvexPolyFilled(Heart, 5, Hue);
			break;
		}
		case 1004:
		{
			const ImVec2 Face(static_cast<float>(8.75 * U * Ratio), static_cast<float>(7.25 * U * Ratio));
			Canvas->AddEllipseFilled(Pixel(A, B + 2 * U), Face, Shade);
			Canvas->AddEllipseFilled(Pixel(A, B - 1.5 * U), Face, Hue);
			Canvas->AddQuadFilled(Pixel(A, B - 6 * U),
				Pixel(A + 4 * U, B - 1.5 * U),
				Pixel(A, B + 3 * U),
				Pixel(A - 4 * U, B - 1.5 * U),
				Cut);
			break;
		}
		case 1005:
		{
			Disc(A, B - 4 * U, 4.8 * U, Hue, 2.4 * U);
			Box(A - 5.5 * U, B - 4 * U, 2.4 * U, 5 * U, Hue);
			Box(A + 3.1 * U, B - 4 * U, 2.4 * U, 5 * U, Hue);
			Box(A - 7.5 * U, B - 1.5 * U, 15 * U, 10.5 * U, Hue, 2 * U);
			Disc(A, B + 2.75 * U, 1.8 * U, Cut);
			Box(A - U, B + 3 * U, 2 * U, 3.5 * U, Cut);
			break;
		}
		default:
		{
			break;
		}
	}
}
