#include "Stage.h"

#include <algorithm>
#include <cmath>
#include <numbers>

void Stage::DrawField()
{
	const World& State = Game.GetWorld();
	const double Time = Game.DisplayTime();
	const Tower* Active = Game.FindTower(Selected);
	const Vec Cursor = WorldPoint();
	constexpr double Rad = std::numbers::pi / 180;
	constexpr double Ox = BoardX;
	constexpr double Oy = BoardY;
	constexpr ImU32 Colors[] = {IM_COL32(92, 162, 255, 255),
		IM_COL32(82, 231, 127, 255),
		IM_COL32(255, 98, 76, 255),
		IM_COL32(255, 214, 72, 255)};
	Route(State.Map, Ox, Oy, 1, false);

	// The base light strip represents each remaining life.
	for (int I = 0; I < 10; ++I)
	{
		const ImU32 Fill = I < State.Lives ? (State.Lives <= 3 ? Coral : Mint) : Slate;
		Box(Ox + State.Map.Base.X + 12 + I * 8, Oy + State.Map.Base.Y + 65, 6, 3, Fill, 1);
	}

	if (Active)
	{
		const double Cx = Ox + Active->Pos.X;
		const double Cy = Oy + Active->Pos.Y;
		const double Radius = std::clamp(Active->Range, 0.0, 1000.0);

		if (Range || Tool == -3)
		{
			const double Direction =
				Tool == -3 ? std::atan2(Cursor.Y - Active->Pos.Y, Cursor.X - Active->Pos.X) / Rad : Active->Direction;
			const double Arc = Tool == -3 ? (Active->Arc == 360 ? 100 : Active->Arc) : Active->Arc;

			if (Arc >= 360)
			{
				Disc(Cx, Cy, Radius, IM_COL32(99, 211, 182, 21));
				Disc(Cx, Cy, Radius, IM_COL32(141, 243, 194, 170), 1);
			}
			else
			{
				const float Start = static_cast<float>((Direction - Arc * 0.5) * Rad);
				const float End = static_cast<float>((Direction + Arc * 0.5) * Rad);
				const ImVec2 Center = Pixel(Cx, Cy);
				const float Extent = static_cast<float>(Radius * Ratio);

				if (Arc <= 180)
				{
					Canvas->PathLineTo(Center);
					Canvas->PathArcTo(Center, Extent, Start, End, 48);
					Canvas->PathFillConvex(IM_COL32(100, 230, 170, 32));
				}

				Canvas->PathLineTo(Center);
				Canvas->PathArcTo(Center, Extent, Start, End, 48);
				Canvas->PathLineTo(Center);
				Canvas->PathStroke(Mint, static_cast<float>(1.2 * Ratio));
			}
		}

		if (ComboView && (Active->Type < 4 || Active->Type == 15))
		{
			Disc(Cx, Cy, Settings::Get().ComboRange, IM_COL32(255, 177, 58, 18));
			Disc(Cx, Cy, Settings::Get().ComboRange, Amber, 1.25);

			for (const Tower& Neighbor : State.Towers)
			{
				if (Neighbor.Id != Selected && Neighbor.ComboReady && Neighbor.Type < 4 &&
					Distance(Active->Pos, Neighbor.Pos) <= Settings::Get().ComboRange)
				{
					Line(Cx, Cy, Ox + Neighbor.Pos.X, Oy + Neighbor.Pos.Y, Colors[Neighbor.Type], 2);
				}
			}
		}

		for (const int Id : Active->Links)
		{
			const Tower* Linked = Id < 0 ? nullptr : Game.FindTower(Id);

			if (Linked)
			{
				Line(Cx, Cy, Ox + Linked->Pos.X, Oy + Linked->Pos.Y, IM_COL32(255, 169, 42, 95), 5);
			}
		}

		if (Tool == -2 || Tool == -3 || Tool == -4)
		{
			const bool Valid = Tool != -2 || Game.CanMove(Selected, Cursor);
			Line(Cx, Cy, Ox + Cursor.X, Oy + Cursor.Y, Valid ? Amber : Coral, 1.5);

			if (Tool == -2)
			{
				Turret(Active->Type,
					Ox + Cursor.X,
					Oy + Cursor.Y,
					1,
					Game.DisplayAngle(*Active),
					Valid ? IM_COL32(180, 255, 184, 180) : IM_COL32(255, 95, 75, 200));
			}
		}
	}

	for (const Tower& Gun : State.Towers)
	{
		const double Cx = Ox + Gun.Pos.X;
		const double Cy = Oy + Gun.Pos.Y;
		const bool Chosen = Selected == Gun.Id;
		const bool Highlight = Gun.Enabled && Distance(Gun.Pos, Cursor) <= 17 && (Tool == -1 || Tool == -4);

		Disc(Cx + 2, Cy + 4, 17, IM_COL32(1, 14, 24, 100));

		if (Gun.StoredDamage > 0)
		{
			const double Size = std::min(34.0, 19 + Gun.StoredDamage / 1000000) + std::sin(Time * 12);
			Disc(Cx, Cy, Size, IM_COL32(144, 222, 255, 70));
			Disc(Cx, Cy, Size, IM_COL32(199, 236, 255, 200), 1.25);
		}

		if (Gun.ComboReady && Gun.Type < 4 && ComboView)
		{
			Disc(Cx, Cy, 21, Gun.NextCombo <= State.Time ? Colors[Gun.Type] : Muted, 2);
		}

		if (Chosen || Highlight)
		{
			Disc(Cx, Cy, 19.5, IM_COL32(23, 26, 29, 150), 3);
			Disc(Cx, Cy, 19.5, Chosen ? Amber : Paper, 1.5);
		}

		const double Offset = Gun.FreakActive && !Game.IsFiringFrame(Gun) ? 1.65 * std::sin(Time * 103) : 0;
		AnimateTower(Gun, Cx + Offset, Cy - Offset, Time);

		if (Gun.Type == 15 && Gun.ComboId >= 0 && Gun.ComboId < static_cast<int>(Combat::Recipes().size()))
		{
			const int Color = Combat::Recipes()[Gun.ComboId].Color;
			DrawPulse({Cx, Cy}, 17.7, Time * 0.15, Colors[Color], 4);
		}

		for (int Axis = 0; Axis < 3; ++Axis)
		{
			if (Gun.Upgrades[Axis] > 0)
			{
				const float From = static_cast<float>((-150 + 120 * Axis) * Rad);
				const double Portion =
					Combat::UpgradeCost(State, Gun, Axis) < 0 ? 1 : std::min(0.95, Gun.Upgrades[Axis] * 0.1);
				const float To = From + static_cast<float>(110 * Rad * Portion);
				constexpr ImU32 Indicators[] = {
					IM_COL32(253, 74, 61, 255), IM_COL32(81, 210, 248, 255), IM_COL32(108, 236, 112, 255)};
				Canvas->PathArcTo(Pixel(Cx, Cy), static_cast<float>(16.5 * Ratio), From, To, 16);
				Canvas->PathStroke(Indicators[Axis], static_cast<float>(2.0 * Ratio));
			}
		}
	}

	// Keep explosions and smoke below the enemy silhouettes and their health bars.
	Graphics.DrawParticles(Canvas, State, Time, Pixel(Ox, Oy), static_cast<float>(Ratio));

	// Reserve the top layer for health and targeting, even during a dense volley.
	Canvas->ChannelsSplit(2);
	std::size_t Remaining = Crowd.Begin(State.Enemies.size());

	if (Remaining)
	{
		for (const Enemy& Unit : State.Enemies)
		{
			if (Unit.Captured)
			{
				continue;
			}

			const Vec Position = Game.DisplayPosition(Unit);
			const int Alpha = static_cast<int>(255 * std::clamp((Time - Unit.SpawnTime) / 0.225, 0.0, 1.0));
			Crowd.Queue(Canvas,
				{Pixel(Ox + Position.X, Oy + Position.Y),
					std::clamp(Unit.Scale, 0.5, 2.5) * Ratio,
					Unit.Angle,
					Time,
					Unit.Type,
					Alpha,
					Unit.Slow < 1});

			if (--Remaining == 0)
			{
				break;
			}
		}

		Crowd.Build();
		Crowd.Reserve(Canvas);
	}

	for (const Enemy& Unit : State.Enemies)
	{
		if (Unit.Captured)
		{
			continue;
		}

		const Vec Position = Game.DisplayPosition(Unit);
		const double Cx = Ox + Position.X;
		const double Cy = Oy + Position.Y;
		const bool Marked = Active && Unit.Id == Active->TargetId;
		const bool UnderMouse = Distance(Position, Cursor) <= 12 * std::clamp(Unit.Scale, 0.5, 2.5);

		if (FocusedId == Unit.Id && Time - FocusStart < 0.35)
		{
			const double Phase = (Time - FocusStart) / 0.35;
			DrawReticle({Cx, Cy}, Phase, false);
		}

		const int Alpha = static_cast<int>(255 * std::clamp((Time - Unit.SpawnTime) / 0.225, 0.0, 1.0));
		const double Size = std::clamp(Unit.Scale, 0.5, 2.5);

		if (Unit.Slow < 1)
		{
			Disc(Cx, Cy, Size * 10, IM_COL32(104, 214, 255, 90));
			Disc(Cx, Cy, Size * 10, IM_COL32(91, 232, 255, 220), 1.25);
		}

		if (!Crowd.Append(Canvas))
		{
			const EnemySprite Sprite{Pixel(Cx, Cy), Size * Ratio, Unit.Angle, Time, Unit.Type, Alpha, Unit.Slow < 1};
			Sprite.Paint(Canvas);
		}

		Canvas->ChannelsSetCurrent(1);

		if (Marked || UnderMouse)
		{
			const double Radius = 13 * Size;
			Disc(Cx, Cy, Radius, UnderMouse ? Paper : Amber, 1.1);

			for (int Segment = 0; Segment < 4; ++Segment)
			{
				const double Dx = std::cos(Segment * 90 * Rad);
				const double Dy = std::sin(Segment * 90 * Rad);
				Line(Cx + Dx * (Radius - 3),
					Cy + Dy * (Radius - 3),
					Cx + Dx * (Radius + 3),
					Cy + Dy * (Radius + 3),
					Amber,
					1.3);
			}
		}

		const double Health = std::clamp(Unit.Hp / std::max(0.001, Unit.MaxHp), 0.0, 1.0);

		const double BarY = Cy - 12 * Size - 4;
		const double Width = std::clamp(20 * Size, 16.0, 38.0);
		Box(Cx - Width / 2 - 1, BarY - 1, Width + 2, 4.5, IM_COL32(4, 20, 29, Alpha), 1.5);
		Box(Cx - Width / 2, BarY, Width * Health, 2.5, Health > 0.5 ? Mint : Health > 0.2 ? Amber : Coral, 1);

		if (UnderMouse || Marked)
		{
			Box(Cx - 14, BarY - 17, 28, 15, Ink, 3);
			Text(Cx, BarY - 16, 11, Amount(std::ceil(Health * 100)) + "%", Paper, true, 26, true, true);
		}

		Canvas->ChannelsSetCurrent(0);
	}

	DrawSignals(State, {Ox, Oy}, Time);

	for (const World::Round& Shot : State.Rounds)
	{
		if (Time < Shot.Birth || Shot.Type == RoundKind::Blast || Shot.Type == RoundKind::Ignition ||
			Shot.Type == RoundKind::Rail || Shot.Type == RoundKind::Hole)
		{
			continue;
		}

		const Vec Position = Game.DisplayPosition(Shot);
		const Vec Center{Ox + Position.X, Oy + Position.Y};

		if (Shot.Type == RoundKind::Wave)
		{
			DrawWave(Shot, Center, Time);
			continue;
		}

		const Tower* Source = Game.FindTower(Shot.Owner);
		DrawRound(Shot, Center, Source ? std::clamp(Source->Upgrades[0], 0, 9) : 0, Time);
	}

	Canvas->ChannelsMerge();
	DrawRewards(State);

	if (Tool == -5 && Hover(Ox, Oy, 720, 480))
	{
		DrawReticle({Ox + Cursor.X, Oy + Cursor.Y}, Time, true);
	}
}
