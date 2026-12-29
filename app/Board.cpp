#include "Stage.h"
#include "Lighting.h"

#include <algorithm>
#include <cmath>
#include <numbers>

static ImU32 Opacity(ImU32 Color, int Alpha)
{
	return (Color & ~IM_COL32_A_MASK) | (static_cast<ImU32>(Alpha) << IM_COL32_A_SHIFT);
}

void Stage::Beacon(double A, double B, double Size, double Time)
{
	const double R = Size;
	const double YTop = B - R * 1.1 + std::sin(Time * 1.9 + A) * R * 0.08;
	Disc(A + 1.2, B + 3.0, R * 1.04, IM_COL32(1, 10, 18, 192));
	Disc(A, B, R, IM_COL32(3, 14, 27, 255));
	const int First = Canvas->VtxBuffer.Size;
	Disc(A, B - 1, R * 0.91, Paper);
	ShadeFace(Canvas, Ratio, First, Pixel(A, B), R, 0xb2c9cf, 0x364856);
	Disc(A, B - 1, R * 0.76, Ink);
	Disc(A, B - 1, R * 0.59, IM_COL32(20, 52, 67, 255));
	Disc(A, B - 1, R * 0.62, IM_COL32(58, 138, 154, 230), 0.86);

	for (int I = 0; I < 6; ++I)
	{
		const double Phase = I * std::numbers::pi / 3;
		Canvas->PathArcTo(Pixel(A, B - 1),
			static_cast<float>(R * 0.83 * Ratio),
			static_cast<float>(Phase + 0.17),
			static_cast<float>(Phase + 0.89),
			12);
		Canvas->PathStroke(I % 3 == 1 ? Amber : IM_COL32(36, 57, 69, 230), static_cast<float>(Ratio * 1.7));
	}

	Disc(A, B - 1, R * 0.21, Mint);
	Glow(A, YTop, R * 2.2, IM_COL32(43, 227, 240, 105));
	const ImVec2 Tip = Pixel(A, YTop - R * 0.92);
	const ImVec2 Foot = Pixel(A, YTop + R * 0.88);
	const ImVec2 West = Pixel(A - R * 0.54, YTop);
	const ImVec2 East = Pixel(A + R * 0.54, YTop);
	const ImVec2 Peak = Pixel(A - R * 0.13, YTop);
	Canvas->AddQuadFilled(Tip, East, Foot, West, IM_COL32(10, 78, 102, 255));
	Canvas->AddTriangleFilled(Tip, Peak, West, IM_COL32(176, 254, 254, 255));
	Canvas->AddTriangleFilled(Tip, East, Peak, IM_COL32(53, 227, 240, 255));
	Canvas->AddTriangleFilled(Peak, Foot, West, IM_COL32(26, 182, 207, 255));
	Canvas->AddTriangleFilled(Peak, East, Foot, IM_COL32(10, 117, 148, 255));
}

void Stage::DrawFlank(double A, bool RightSide)
{
	const World& State = Game.GetWorld();
	const double Center = A + 46;
	const double Edge = RightSide ? A : A + 92;
	Plate(A, 45, 92, 470, IM_COL32(17, 34, 48, 255), 9);
	Line(Edge, 60, Edge, 500, IM_COL32(68, 94, 107, 255));
	const ImU32 Accent = RightSide ? Amber : Mint;
	const double Pulse = 0.5 + 0.5 * std::cos(Game.DisplayTime() * 2 + (RightSide ? 0 : 3.14));

	for (int Index = 0; Index < 3; ++Index)
	{
		const double B = 64 + Index * 7;
		const double Span = 17 - Index * 4;
		const ImU32 Stroke = Opacity(Accent, static_cast<int>(65 + 50 * Pulse + 25 * Index));
		Line(Center - Span, B, Center + Span, B, Stroke, 2);
		Line(Center - Span, 560 - B, Center + Span, 560 - B, Stroke, 2);
	}

	for (int Row = 0; Row < 3; ++Row)
	{
		const double Track = 203 + Row * 73;
		Plate(A + 4, Track, 84, 64, Ink, 4);
		Line(Center - 8, Track + 0.6, Center + 8, Track + 0.6, Opacity(Accent, 161), 1.4);
	}

	for (double YEdge : {56.0, 504.0})
	{
		Rivet(A + 10, YEdge);
		Rivet(A + 82, YEdge);
	}

	Disc(Center, 139, 39.5, IM_COL32(8, 22, 35, 196));
	Disc(Center, 139, 39.5, IM_COL32(60, 100, 114, 133), 1.35);
	Beacon(Center, 161, 22, Game.DisplayTime());
	const bool ChallengeMode = Rules.Mode == GameMode::Challenge;
	const Challenge& Goal = Rules.Goal;

	if (RightSide)
	{
		Text(Center, 211, 13, "Weapon.Shots", Muted, true, 85, true);
		Text(Center, 234, 22, Amount(State.Shots), Paper, true, 82, true);
		Text(Center, 284, 13, "Battle.Combos", Muted, true, 85, true);
		Text(Center, 307, 22, Amount(State.Combos), Paper, true, 82, true);
		Text(Center, 357, 13, "Options.Score", Muted, true, 85, true);
		Text(Center, 380, 19, std::to_string(Game.GetScore()), Amber, true, 82, true);
	}
	else
	{
		Text(Center, 211, 13, ChallengeMode && Goal.Seconds ? "Battle.TimeLeft" : "Weapon.Time", Muted, true, 85, true);
		Text(Center,
			234,
			21,
			ChallengeMode && Goal.Seconds ? Clock(Game.GetTimeLeft()) : Clock(State.Time),
			Paper,
			true,
			85,
			true);
		Text(Center, 284, 13, "Options.GameSpeed", Muted, true, 85, true);
		Text(Center, 307, 21, std::to_string(Prefs.TimeScale) + "%", Paper, true, 82, true);
		Text(Center,
			357,
			13,
			ChallengeMode && Goal.TowerLimit ? "Battle.TowerLimit" : "Battle.Towers",
			Muted,
			true,
			86,
			true);
		const std::string Limit = ChallengeMode && Goal.TowerLimit ? "/" + std::to_string(Goal.TowerLimit) : "";
		Text(Center, 380, 20, std::to_string(State.Towers.size()) + Limit, Mint, true, 82, true);
	}
}

void Stage::DrawFront()
{
	static const Level Path{"",
		{{46, 467},
			{146, 467},
			{146, 280},
			{62, 280},
			{62, 126},
			{204, 126},
			{204, 54},
			{733, 54},
			{733, 145},
			{866, 145},
			{866, 288},
			{772, 288},
			{772, 463},
			{890, 463}},
		{848, 415}};
	Route(Path, 0, 0, 1, false);
	const Vec Towers[] = {{86, 401}, {202, 354}, {158, 202}, {806, 219}, {841, 377}, {723, 407}};

	for (int I = 0; I < 6; ++I)
	{
		const Vec P = Towers[I];
		const double Angle = (I < 3 ? 0 : 180) + 96 * std::sin(Elapsed * 0.5 + I * 3.7);
		Turret((I + 2) % 4, P.X, P.Y, 1.6, Angle);
	}

	Beacon(135, 78, 21, Elapsed);
	Beacon(801, 96, 21, Elapsed);
	Beacon(212, 501, 21, Elapsed);
	Beacon(703, 505, 22, Elapsed);
	double Length = 0;

	for (std::size_t I = 1; I < Path.Path.size(); ++I)
	{
		Length += Distance(Path.Path[I], Path.Path[I - 1]);
	}

	for (int I = 0; I < 15; ++I)
	{
		double Remaining = std::fmod(Elapsed * 35 + I * Length / 15 + 80, Length);

		for (std::size_t J = 1; J < Path.Path.size(); ++J)
		{
			const Vec P = Path.Path[J - 1];
			const Vec Q = Path.Path[J];
			const double Span = Distance(P, Q);

			if (Remaining <= Span)
			{
				const double T = Remaining / Span;
				Invader(I % 9,
					std::lerp(P.X, Q.X, T),
					std::lerp(P.Y, Q.Y, T),
					1.28,
					std::atan2(Q.Y - P.Y, Q.X - P.X) * 180 / std::numbers::pi,
					0xffffffff,
					Elapsed);
				break;
			}

			Remaining -= Span;
		}
	}

	Box(0, 0, 940, 580, IM_COL32(3, 16, 27, 58));

	for (int I = 10; I > 0; --I)
	{
		Box(257 - I * 3, 12 - I * 2, 426 + I * 6, 556 + I * 4, IM_COL32(2, 13, 21, 22), 17 + I);
	}

	Plate(257, 12, 426, 556, IM_COL32(49, 71, 87, 255), 16, true);
	Plate(261, 16, 418, 548, IM_COL32(10, 25, 39, 255), 13);
	Plate(266, 21, 408, 538, IM_COL32(14, 31, 45, 255), 10);
	Line(402, 15, 538, 15, Mint, 2.5);

	for (int Side : {-1, 1})
	{
		const double Outer = 470 + Side * 199;
		Rivet(Outer, 26, 2.1);
		Rivet(Outer, 554, 2.1);

		for (int J = 0; J < 5; ++J)
		{
			const double U = 470 + Side * (171 - J * 6);
			Line(U, 42, U + Side * 4.5, 33, IM_COL32(101, 149, 161, 156), 2);
			Line(U, 539, U + Side * 4.5, 530, IM_COL32(94, 131, 144, 114), 1.75);
		}

		Line(Outer, 155, Outer, 290, IM_COL32(51, 78, 93, 255), 1.4);
		Line(Outer, 189, Outer, 255, IM_COL32(72, 218, 201, 214), 1.5);
	}
}

void Stage::Glow(double A, double B, double Radius, ImU32 Color)
{
	const double Alpha = static_cast<double>(Color >> IM_COL32_A_SHIFT);

	for (int I = 7; I > 0; --I)
	{
		const double T = I / 7.0;
		Disc(A, B, Radius * T, Opacity(Color, static_cast<int>(Alpha * (0.24 - T * 0.21))));
	}
}
