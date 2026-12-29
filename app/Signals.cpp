#include "Stage.h"

#include <algorithm>
#include <cmath>
#include <numbers>

static ImU32 WithOpacity(ImU32 Hue, double Amount)
{
	const int Alpha = static_cast<int>(std::clamp(Amount, 0.0, 1.0) * (Hue >> IM_COL32_A_SHIFT));
	return (Hue & ~IM_COL32_A_MASK) | (static_cast<ImU32>(Alpha) << IM_COL32_A_SHIFT);
}

void Stage::DrawBeam(const Effect& Item, Vec From, Vec To, double Time)
{
	const double Life = (Item.End - Time) / std::max(0.000001, Item.End - Item.Start);
	const double Age = Time - Item.Start;
	const double Length = Distance(From, To);
	const double Dx = (To.X - From.X) / std::max(Length, 0.001);
	const double Dy = (To.Y - From.Y) / std::max(Length, 0.001);
	const double Alpha = std::sqrt(Life);

	if (Item.Type == 0)
	{
		Line(From.X, From.Y, To.X, To.Y, WithOpacity(Amber, 0.56 * Life), 1.5);
		return;
	}

	if (Item.Type == 3 || Item.Type == 13)
	{
		const bool Fusion = Item.Type == 13;
		const ImU32 Edge = Fusion ? IM_COL32(255, 126, 37, 255) : IM_COL32(78, 182, 255, 255);

		if (Length < 0.01)
		{
			// A travelling shock leaves a fading footprint at each damage sample.
			Disc(To.X, To.Y, Item.Radius * (1.15 - 0.32 * Life), WithOpacity(Edge, 0.36 * Life), 1.1);
			return;
		}

		const int Segments = std::clamp(static_cast<int>(Length / 9.0), 3, 75);
		const double Clock = Time * 29.0 + Item.Start * 41.7;
		Vec Last = From;

		for (int K = 1; K <= Segments; ++K)
		{
			const double T = static_cast<double>(K) / Segments;
			const double Noise = std::sin(K * 7.61 + Clock) + 0.5 * std::sin(K * 29.4 - Clock * 1.73);
			const double Deviation =
				K == Segments ? 0 : Noise * std::sin(T * std::numbers::pi) * std::min(6.5, Length * 0.08);
			const Vec Next{std::lerp(From.X, To.X, T) - Dy * Deviation, std::lerp(From.Y, To.Y, T) + Dx * Deviation};
			Line(Last.X, Last.Y, Next.X, Next.Y, WithOpacity(Edge, 0.24 * Life), 6.5);
			Line(Last.X, Last.Y, Next.X, Next.Y, WithOpacity(Edge, 0.67 * Alpha), 2.8);
			Line(Last.X, Last.Y, Next.X, Next.Y, WithOpacity(Paper, Alpha), 1.25);

			if (K % 4 == 2 && K < Segments && Length > 58)
			{
				const double Fork = Deviation * 2.1;
				Line(Next.X,
					Next.Y,
					Next.X + Dx * 9 - Dy * Fork,
					Next.Y + Dy * 9 + Dx * Fork,
					WithOpacity(Edge, 0.8 * Life),
					1);
			}

			Last = Next;
		}

		Glow(To.X, To.Y, 11, WithOpacity(Edge, Life));
		Disc(To.X, To.Y, 2.0 + Life * 1.8, WithOpacity(Paper, Life));
		return;
	}

	if (Item.Type == 11)
	{
		// A dashed sight line keeps the designator distinct from a damaging laser.
		for (double D = std::fmod(Age * 80, 10.0); D < Length; D += 10)
		{
			const double Tip = std::min(D + 6.0, Length);
			Line(From.X + Dx * D,
				From.Y + Dy * D,
				From.X + Dx * Tip,
				From.Y + Dy * Tip,
				WithOpacity(Coral, 0.88 * Alpha),
				1.15);
		}

		Disc(To.X, To.Y, 5, WithOpacity(Coral, Alpha), 1.2);
		return;
	}

	const bool Rail = Item.Type == 14;
	const bool Link = Item.Type == 19;
	const bool Sniper = Item.Type == 12;
	const ImU32 Hue = Rail ? IM_COL32(116, 192, 255, 255)
		: Link             ? Amber
		: Sniper           ? IM_COL32(255, 216, 160, 255)
						   : IM_COL32(76, 255, 148, 255);
	const double Width = Rail ? 5.2 : Link ? 1.5 : Sniper ? 1.3 : 2.5;
	Line(From.X, From.Y, To.X, To.Y, WithOpacity(Hue, 0.18 * Life), Width * 3.4);
	Line(From.X, From.Y, To.X, To.Y, WithOpacity(Hue, 0.82 * Alpha), Width);
	Line(From.X, From.Y, To.X, To.Y, WithOpacity(Paper, 0.98 * Alpha), Rail ? 2 : 0.95);

	if (Rail)
	{
		for (int Sign : {-1, 1})
		{
			const double Gap = Sign * (3.1 + 6 * (1 - Life));
			Line(From.X - Dy * Gap,
				From.Y + Dx * Gap,
				To.X - Dy * Gap,
				To.Y + Dx * Gap,
				WithOpacity(Hue, 0.66 * Life),
				1.1);
		}
	}

	if (!Sniper)
	{
		const double Head = 1 - Life * Life;
		const Vec P{std::lerp(From.X, To.X, Head), std::lerp(From.Y, To.Y, Head)};
		Glow(P.X, P.Y, Link ? 9 : 6, WithOpacity(Hue, Life));
		Disc(P.X, P.Y, Link ? 2.4 : 1.5, WithOpacity(Paper, Alpha));
	}
}

void Stage::DrawCapture(const Effect& Item, Vec From, Vec To, double Time)
{
	const double Fraction = (Time - Item.Start) / std::max(0.000001, Item.End - Item.Start);
	const double Life = 1 - Fraction;
	const double Spin = Fraction * std::numbers::pi * 0.41;
	const double X = (From.X - To.X) * Life;
	const double Y = (From.Y - To.Y) * Life;
	const Vec Center{To.X + X * std::cos(Spin) - Y * std::sin(Spin), To.Y + Y * std::cos(Spin) + X * std::sin(Spin)};
	const double Angle = Item.Angle + Fraction * 235;

	if (Item.SubjectType >= 0)
	{
		Invader(Item.SubjectType, Center.X, Center.Y, Life, Angle, WithOpacity(0xffffffff, Life), Time);
	}
	else if (Item.Payload == RoundKind::Blast)
	{
		Disc(Center.X, Center.Y, 4.6 * Life, WithOpacity(Amber, Life));
	}
	else
	{
		World::Round Shot;
		Shot.Type = Item.Payload;
		Shot.Combo = Item.Combo;
		Shot.Angle = Angle;
		Shot.Fragment = Item.Fragment ? 1 : 0;
		Shot.Laser = Item.Laser ? 1.0 : 0.0;
		Shot.Birth = Item.Start - Item.Age;
		DrawRound(Shot, Center, Item.Upgrade, Time, Life, Life);
	}
}

void Stage::DrawPulse(Vec Center, double Radius, double Phase, ImU32 Color, int Count)
{
	const double Segment = 2 * std::numbers::pi / Count;

	for (int Index = 0; Index < Count; ++Index)
	{
		const double Start = Phase * 2 * std::numbers::pi + Index * Segment;
		Canvas->PathArcTo(Pixel(Center.X, Center.Y),
			static_cast<float>(Radius * Ratio),
			static_cast<float>(Start),
			static_cast<float>(Start + Segment * 0.72),
			14);
		Canvas->PathStroke(Color, static_cast<float>(Ratio * 1.4));
	}
}

void Stage::DrawReticle(Vec Center, double Phase, bool Cursor)
{
	const double Radius = Cursor ? 13.6 + std::sin(Phase * 5) * 0.8 : 12 + Phase * 23;
	const ImU32 Hue = WithOpacity(Coral, Cursor ? 1.0 : 1 - Phase);
	DrawPulse(Center, Radius, Cursor ? 0.037 : Phase * 0.24, Hue, 4);

	for (int I : {-1, 1})
	{
		const double Inner = I * (Radius - 4.5);
		const double Outer = I * (Radius + 3.0);
		Line(Center.X + Inner, Center.Y, Center.X + Outer, Center.Y, Hue, 1.7);
		Line(Center.X, Center.Y + Inner, Center.X, Center.Y + Outer, Hue, 1.7);
	}

	Disc(Center.X, Center.Y, Cursor ? 2.5 : Radius * 0.62, Hue, 1.25);
}

void Stage::DrawSignals(const World& State, Vec Origin, double Time)
{
	for (const Effect& Item : State.Effects)
	{
		if (Item.Start > Time || Item.End <= Time || Item.Type == 2 || Item.Type == 16 ||
			(Item.Type == 18 && Item.Radius > 0))
		{
			continue;
		}

		const Vec From{Origin.X + Item.From.X, Origin.Y + Item.From.Y};
		const Vec To{Origin.X + Item.To.X, Origin.Y + Item.To.Y};
		const double Life = (Item.End - Time) / (Item.End - Item.Start);

		if (Item.Type == 18)
		{
			DrawCapture(Item, From, To, Time);
		}
		else if (Item.Type == 19 && Item.SubjectType >= 0)
		{
			const double Amount = Life * Life * (3 - 2 * Life);
			const Vec P{std::lerp(To.X, From.X, Amount), std::lerp(To.Y, From.Y, Amount)};
			Line(P.X, P.Y, To.X, To.Y, WithOpacity(Amber, 0.55 * Life), 1.35);
			DrawTurret(Item.SubjectType, P.X, P.Y, Life, 360 * (1 - Life), WithOpacity(0xffffffff, Life), Time, -1, 0);
			DrawPulse(To, 18.5 + Life * 8, Time * 0.36, WithOpacity(Amber, 0.45 * Life), 5);
		}
		else if (Item.Type == 17)
		{
			Disc(To.X, To.Y, Item.Radius + 4 * (1 - Life), WithOpacity(Amber, 0.45 * Life), 0.85);
		}
		else if (Item.Type == 20 || Item.Type == 21)
		{
			const bool Warning = Item.Type == 20;
			const ImU32 Hue = Warning ? Coral : Amber;
			DrawPulse(From, Item.Radius + 1.4 * std::sin(Time * 12), Time * 0.38, Hue, 6);
			Text(From.X, From.Y - 41, 10, Warning ? "!" : "Notice.FREAK", Hue, true, 72, true);
		}
		else
		{
			DrawBeam(Item, From, To, Time);
		}
	}
}

void Stage::DrawWave(const World::Round& Shot, Vec Position, double Time)
{
	const double Age = std::max(0.0, Time - Shot.Birth);
	const double Life = std::clamp(1 - Age / 3, 0.0, 1.0);
	const double Angle = std::atan2(Shot.Pos.Y - Shot.PreviousPos.Y, Shot.Pos.X - Shot.PreviousPos.X);
	const double X = std::cos(Angle);
	const double Y = std::sin(Angle);

	for (int I = 0; I < 3; ++I)
	{
		const double Trail = I * 5;
		const double Span = 10 - I * 1.6 + std::sin(Age * 24 + I);
		const ImU32 Color = WithOpacity(I == 0 ? IM_COL32(223, 255, 165, 255) : Mint, Life * (1 - I * 0.29));
		Canvas->PathArcTo(Pixel(Position.X - Trail * X, Position.Y - Trail * Y),
			static_cast<float>(Span * Ratio),
			static_cast<float>(Angle - 1.33),
			static_cast<float>(Angle + 1.33),
			16);
		Canvas->PathStroke(Color, static_cast<float>(2.05 * Ratio));
	}
}
