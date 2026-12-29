#include "Stage.h"
#include <algorithm>
#include <cmath>
#include <format>

void Stage::Battle()
{
	const World& State = Game.GetWorld();
	const bool TutorialMode = Rules.Mode == GameMode::Tutorial;
	Plate(0, 0, 940, 37, IM_COL32(25, 43, 57, 255), 5);
	Disc(23, 19, 6.3, Ink);
	Disc(23, 19, 3.8, Mint);
	Disc(21.9, 17.9, 1.35, Paper);
	// Counter text always gets the original width. Drop its ornament first on
	// very long waves, kill totals or balances, in either language.
	const std::string Values[] = {"Wave   " + Amount(State.Wave),
		"Kills   " + Amount(State.Kills),
		"Lives   " + Amount(State.Lives),
		"$" + Amount(State.Cash)};
	constexpr double Centers[] = {371, 499, 642, 821};
	constexpr double Markers[] = {325, 450, 588, 735};
	const ImU32 Colors[] = {Amber, Coral, State.Lives <= 3 ? Coral : Mint, Amber};

	for (int I = 0; I < 4; ++I)
	{
		const float Size = static_cast<float>((I == 3 ? 22 : 16) * Ratio);
		const std::string Label = Localize(Values[I]);
		const double Span = Heavy->CalcTextSizeA(Size, FLT_MAX, 0, Label.c_str()).x / Ratio;

		if (Span * 0.5 + 12 < Centers[I] - Markers[I])
		{
			Insignia(1001 + I, Markers[I], 18.6, I == 3 ? 17.5 : 15.5, Colors[I]);
		}
	}

	Text(36, 9, 17, FitName(LocalLevel ? State.Map.Name : Localize(State.Map.Name), 139), Paper, true, 0, false, true);
	Text(246,
		11,
		14,
		Rules.Mode == GameMode::Challenge ? Rules.Goal.Name : RankName(Game.GetRules().Rank),
		Muted,
		true,
		118,
		true);
	Text(371, 10, 16, Values[0], Paper, true, 117, true);
	Text(499, 10, 16, Values[1], Paper, true, 127, true);
	Text(642, 10, 16, Values[2], State.Lives <= 3 ? Coral : Mint, true, 120, true);
	Text(821, 6, 22, Values[3], Amber, true, 194, true);

	for (int U : {185, 307, 431, 567, 710})
	{
		Line(U, 10, U, 27, Slate);
	}

	DrawFlank(8, false);
	DrawFlank(840, true);
	Outline(BoardX - 1, BoardY - 1, 722, 482, IM_COL32(94, 120, 128, 255), 2);

	for (double Edge : {BoardX - 4, BoardX + 724})
	{
		Line(Edge, 53, Edge, 507, IM_COL32(4, 12, 19, 192), 2.0);
		Line(Edge, 60, Edge, 86, Mint, 1.55);
		Line(Edge, 474, Edge, 500, Mint, 1.55);
	}

	Canvas->PushClipRect(Pixel(BoardX, BoardY), Pixel(BoardX + 720, BoardY + 480), true);
	DrawField();

	if (Game.IsPaused() && !ShowTutorial)
	{
		Box(BoardX, BoardY, 720, 480, IM_COL32(8, 19, 27, 116));
		Plate(362, 240, 216, 81, Ink, 10);
		Text(470, 252, 24, "Paused", Paper, true, 190, true);
		Text(470, 287, 14, "Press P to resume", Amber, false, 185, true);
	}
	else if (Hover(BoardX, BoardY, 720, 480) && (Tool >= 0 || Tool == -2) && Hit() < 0)
	{
		const Tower* Active = Game.FindTower(Selected);
		const int Type = Tool >= 0 ? Tool : (Active ? Active->Type : -1);
		const bool Clear = Tool >= 0 ? Game.CanBuild(Type, WorldPoint()) : Game.CanMove(Selected, WorldPoint());
		const double Radius =
			std::min(1000.0, Combat::PreviewRange(State, Type, WorldPoint(), Tool == -2 ? Active : nullptr));
		Disc(X, Y, Radius, Clear ? IM_COL32(70, 168, 112, 38) : IM_COL32(215, 75, 60, 34));
		Disc(X, Y, Radius, Clear ? Mint : Coral, 1.5);
		Disc(X, Y, 20, Clear ? Mint : Coral, 3);
		Turret(Type, X, Y, 1, -90, Clear ? 0xffffffff : 0xb0ffffff);
	}

	Canvas->PopClipRect();
	DrawTowerPanel();
	Button(12, 626, 72, 30, "Settings", 2);
	Button(90, 626, 70, 30, "Combos", 4);
	Button(166, 626, 64, 30, "Keys", 3);
	Button(236, 626, 64, 30, Prefs.Sound ? "Mute" : "Sound", 54);
	Button(306, 626, 66, 30, "Range", 55, Range);
	Button(378,
		626,
		91,
		30,
		TutorialMode ? "Tutorial" : "Tower links",
		TutorialMode ? 57 : 56,
		TutorialMode ? ShowTutorial : ComboView);
	Button(475, 626, 79, 30, "Menu", 53);
	Button(560, 626, 98, 30, Game.IsPaused() ? "Resume" : "Pause", 51, Game.IsPaused());
	Button(664,
		626,
		264,
		30,
		std::format("Next wave    {:0.1f}s    [Space]", Game.GetWaveLeft()),
		52,
		true,
		!Game.IsPaused());

	if (ShowTutorial)
	{
		Tutorial();
	}
}

void Stage::Controls()
{
	const bool Book = Screen == Page::Recipes;
	Header(Book ? "Combo recipes" : "Field manual");
	Button(654, 18, 160, 32, Book ? "Controls" : "Combo recipes", Book ? 3 : 4);

	if (Book)
	{
		Text(28,
			80,
			16,
			"Maximize damage. Group the listed weapons close together. The first weapon leads the attack.",
			Muted);
		int I = 0;

		for (const Recipe& Item : Combat::Recipes())
		{
			const double A = 28 + (I / 10) * 447;
			const double B = 112 + (I % 10) * 44;
			Plate(A, B, 438, 40, Panel, 5);
			Text(A + 10, B + 10, 15, Item.Name, Paper, true, 208);
			int N = 0;
			Turret(Item.Color, A + 237, B + 21, 0.72);
			N++;

			for (int T = 0; T < 4; ++T)
			{
				for (int J = 0; J < Item.Counts[T] - (T == Item.Color ? 1 : 0); ++J)
				{
					Turret(T, A + 237 + N * 30, B + 21, 0.64);
					++N;
				}
			}

			Text(A + 404, B + 11, 14, std::format("{:g}s", Item.Recharge), Amber, true, 53, true);
			++I;
		}

		return;
	}

	static constexpr const char* Keys[][2] = {{"1 - 8", "Select a defense. Drag or click on the field."},
		{"Shift + 1 - 8", "Select advanced weapons and modifiers."},
		{"Left / Right", "Cycle unlocked towers. B or Enter builds."},
		{"Shift + click", "Keep placing the same tower."},
		{"Q / W / E", "Upgrade damage, range or rate."},
		{"Shift + Q W E", "Buy all affordable levels of that upgrade."},
		{"S  /  M", "Sell the selection or move it for $500."},
		{"T  /  L", "Change targeting priority or lock mode."},
		{"D  /  Shift + D", "Change firing arc or aim at the cursor."},
		{"F  /  J", "Focus an attacker or link a targeter."},
		{"P", "Pause or resume the current game."},
		{"Space", "Call another wave immediately."},
		{"R  /  C", "Show attack ranges or combo connections."},
		{"I  /  G", "Toggle tower information or edit settings."},
		{"H", "Show this field manual."},
		{"Esc / right click", "Cancel placement or clear selection."},
		{"Editor 1 / 2 / 3", "Move start, insert a waypoint or place base."},
		{"Shift + 2", "Add a point near the start of the path."},
		{"Editor arrows", "Move a point. Shift moves ten pixels."},
		{"Backspace", "Delete a selected waypoint."}};

	for (int I = 0; I < 20; ++I)
	{
		const double A = 28 + (I / 10) * 447;
		const double B = 88 + (I % 10) * 46;
		Plate(A, B, 438, 40, Panel, 6);
		Text(A + 12, B + 10, 15, Keys[I][0], Amber, true);
		Text(A + 135, B + 10, 14, Keys[I][1], Paper, false, 298);
	}
}

void Stage::DrawTowerPanel()
{
	const World& State = Game.GetWorld();
	const Tower* Gun = Game.FindTower(Selected);
	const int Type = Tool >= 0 ? Tool : (Gun ? Gun->Type : Choice);
	Plate(12, 528, 916, 91, Panel, 8);
	Rivet(919, 536);
	Rivet(919, 611);
	int Over = -1;

	for (int I = 0; I < 16; ++I)
	{
		const double A = 17 + (I % 8) * 42;
		const double B = 533 + (I / 8) * 42;
		const bool Available = Game.IsUnlocked(I);
		const bool Pointed = Hover(A, B, 39, 39);

		if (Pointed)
		{
			Over = I;
		}

		const bool Picked = Tool == I || (Tool == -1 && !Gun && Choice == I);
		Plate(A, B, 39, 39, Picked || Pointed ? Slate : Ink, 4);

		if (Picked || Pointed)
		{
			Disc(A + 19.5, B + 19.5, 17.6, Pointed ? IM_COL32(71, 220, 180, 35) : IM_COL32(255, 185, 64, 39));
		}

		Turret(I, A + 19.5, B + 20, I >= 12 && I < 15 ? 0.70 : 0.81, -48, Available ? 0xffffffff : 0x69ffffff);

		if (Picked || Pointed)
		{
			Outline(A, B, 39, 39, Pointed ? Mint : Amber, 4);
			Line(A + 9, B + 37.5, A + 30, B + 37.5, Pointed ? Mint : Amber, 1.6);
		}

		if (Available)
		{
			Area(A, B, 39, 39, 200 + I);
		}
	}

	const int Preview = Over >= 0 ? Over : Type;
	const int Cost = Combat::Price(State, Preview);
	Line(358, 535, 358, 612, Slate);

	if (!Gun || Over >= 0 || !Info || Tool >= 0)
	{
		static constexpr const char* Descriptions[] = {
			"Fast direct cannon fire. Improve its attack rate for a steady defense.",
			"Lasers chain between green towers. Place them close together.",
			"Long-range guided rockets with splash damage.",
			"Slows attackers. Useful at turns and near the base.",
			"Increases the range of nearby weapons.",
			"Boosts nearby weapon damage.",
			"Trades damage for a faster attack rate.",
			"Trades firing rate for greater range.",
			"Raises the fire rate of nearby towers.",
			"A powerful boost to nearby damage.",
			"Trades range for high damage.",
			"Link up to three weapons and coordinate their targets.",
			"Long-range precision fire against single attackers.",
			"Charges energy before releasing a powerful attack.",
			"Pierces attackers along a line.",
			"Consumes nearby eligible weapons to fire a combo."};
		Text(375, 536, 17, Combat::Name(Preview), Paper, true);
		Text(668, 536, 16, "$" + Amount(Cost), Cost > State.Cash ? Coral : Amber, true, 79, true);
		Text(375, 562, 15, Descriptions[Preview], Muted, false, 324);
		Line(710, 535, 710, 612, Slate);

		if (!Game.IsUnlocked(Preview))
		{
			Text(817, 544, 15, "Unlock at " + Amount(Game.UnlockKills(Preview)) + " kills", Amber, true, 192, true);
		}
		else if (Tool >= 0)
		{
			Button(723, 536, 192, 32, "Cancel placement", 58);
		}
		else
		{
			Text(817, 544, 15, "Select or drag to build", Mint, true, 190, true);
		}

		if (Rules.Mode == GameMode::Challenge)
		{
			const Challenge& Goal = Rules.Goal;
			Text(817,
				581,
				14,
				"Target   " +
					(Goal.KillGoal          ? Amount(Goal.KillGoal) + " kills"
							: Goal.WaveGoal ? Amount(Goal.WaveGoal) + " waves"
											: "Survive"),
				Paper,
				true,
				190,
				true);
		}
		else
		{
			Text(817, 581, 14, "Shift + click", Muted, true, 190, true);
		}

		return;
	}

	const char* Axis[] = {"Damage", "Range", IsChinese() ? "攻击次数/分" : "Shots/min"};
	const double Stats[] = {Gun->Damage, Gun->Range, Gun->Rate};

	for (int I = 0; I < 3; ++I)
	{
		const int Fee = Combat::UpgradeCost(State, *Gun, I);
		const double B = 533 + I * 28;
		Text(370, B + 4, 13, Axis[I], Muted, false, 87);
		Text(484, B + 4, 14, Amount(Stats[I]), Paper, true, 57, true);
		Button(522,
			B,
			68,
			25,
			Fee < 0 ? "Max" : "$" + Amount(Fee),
			60 + I,
			Fee >= 0 && State.Cash >= Fee,
			Fee >= 0 && State.Cash >= Fee);
	}

	Line(602, 535, 602, 612, Slate);
	Text(612, 532, 15, Combat::Name(Preview), Paper, true, 125);
	Text(829,
		533,
		13,
		std::format("Kills {}   Shots {}   Combos {}", Gun->Kills, Gun->Shots, Gun->Combos),
		Muted,
		false,
		184,
		true);
	static constexpr const char* Targets[] = {
		"Nearest", "Farthest", "Weakest", "Strongest", "Slowest", "Fastest", "Oldest", "Newest"};
	Button(612, 555, 94, 27, Targets[Gun->TargetMode % 8], 63);
	Button(711, 555, 62, 27, Gun->Reacquire ? "Auto" : "Lock", 64);
	Button(778, 555, 80, 27, std::format("Arc   {:.0f}", Gun->Arc), 65);
	Button(863, 555, 56, 27, "Aim", 69);
	Button(612, 587, 62, 27, "Move", 67);
	Button(679, 587, 100, 27, "Sell $" + Amount(std::ceil(Gun->Paid * 0.7)), 66);

	if (Type == 11)
	{
		Button(784, 587, 135, 27, "Link weapon", 70);
	}
	else if (Type == 15)
	{
		for (int I = 0; I < 4; ++I)
		{
			Button(784 + 34 * I, 587, 32, 27, std::string(1, "BGRY"[I]), 71 + I);
		}
	}
	else if (Type == 0 || Type == 3)
	{
		Button(784, 587, 135, 27, "Freak out", 68);
	}
	else
	{
		Button(784, 587, 135, 27, "Deselect", 58);
	}
}

void Stage::Result()
{
	const World& State = Game.GetWorld();
	const bool Leaving = Screen == Page::Quit;
	Header(Leaving ? "Leave this game?" : Game.GetOutcome() == Outcome::Won ? "Mission complete" : "Game over");
	Plate(191, 116, 558, 320, Panel, 14);
	Text(470, 143, 23, State.Map.Name, Paper, true, 480, true, LocalLevel);
	Text(470, 183, 46, std::to_string(Game.GetScore()), Amber, true, 500, true);
	Text(470, 237, 14, "SCORE    /    TOTAL SPENT  x  KILLS", Muted, true, 500, true);
	Text(470,
		285,
		18,
		std::format(
			"{} waves     {} kills     {} shots     {} combos", State.Wave, State.Kills, State.Shots, State.Combos),
		Paper,
		true,
		505,
		true);
	Text(470,
		322,
		16,
		"Time   " + Clock(State.Time) + "       Spent   $" + Amount(State.Spent),
		Muted,
		false,
		490,
		true);
	Button(221, 375, 235, 39, TestingMap ? "Return to editor" : "Main menu", 90);
	Button(469, 375, 250, 39, Leaving ? "Resume" : "Play again", Leaving ? 92 : 91, true);

	if (Leaving)
	{
		Text(470, 461, 16, "Leaving ends the current round.", Muted, false, 600, true);
	}
}

void Stage::Tutorial()
{
	const TutorialPage& PageData = Session::Tutorial().at(TutorialIndex);
	const double A = TutorialSide ? 117 : 471;
	const double B = TutorialSide ? 151 : 121;
	const double W = 352;
	const double H = 270;
	Box(A + 3, B + 5, W, H, IM_COL32(0, 0, 0, 45), 10);
	Plate(A, B, W, H, Ink, 10);
	Area(A, B, W, H, 85);
	Text(A + 16, B + 13, 14, std::format("TUTORIAL   {:02}  /  36", TutorialIndex + 1), Amber, true);
	Button(A + 228, B + 8, 65, 27, "Move", 84);
	Button(A + 302, B + 8, 37, 27, "X", 83);
	Text(A + 16, B + 46, 20, PageData.Title, Paper, true, 321);
	const float LineHeight = Body->CalcTextSizeA(static_cast<float>(Ratio * 15),
									 FLT_MAX,
									 static_cast<float>(320 * Ratio),
									 Localize(PageData.Text).c_str())
								 .y;
	const double Size = LineHeight > 131 * Ratio ? 13 : 15;
	Text(A + 16, B + 80, Size, PageData.Text, Paper, false, 320);
	Button(A + 16, B + 224, 87, 32, "Previous", 80, false, TutorialIndex > 0);
	Button(A + 112, B + 224, 103, 32, "Show me", 82, false, !PageData.Target.empty());
	Button(A + 224, B + 224, 112, 32, TutorialIndex == 35 ? "Finish" : "Next", 81, true);

	if ((Elapsed < HighlightUntil || PageData.ShowNow) && !PageData.Target.empty())
	{
		const std::string& Target = PageData.Target;
		Vec P{A + 164, B + 239};

		if (Target == "Waypoint1")
		{
			P = {BoardX + Game.GetWorld().Map.Path.front().X, BoardY + Game.GetWorld().Map.Path.front().Y};
		}
		else if (Target == "CloseButton")
		{
			P = {A + 320, B + 21};
		}
		else if (Target == "GamePause")
		{
			P = {609, 641};
		}
		else if (Target == "WeaponRack")
		{
			P = {37, 552};
		}
		else if (Target == "Cash")
		{
			P = {821, 20};
		}
		else if (Target == "WaveClock")
		{
			P = {796, 641};
		}
		else if (Target == "DamageCost")
		{
			P = {556, 545};
		}
		else if (Target == "RangeCost")
		{
			P = {556, 573};
		}
		else if (Target == "ButtonGame")
		{
			P = {515, 641};
		}
		else if (Target == "TurretInfoPoint")
		{
			P = TutorialIndex == 19 ? Vec{205, 552} : Vec{480, 568};
		}
		else if (Target == "turrets[0]" && !Game.GetWorld().Towers.empty())
		{
			const Vec V = Game.GetWorld().Towers.front().Pos;
			P = {BoardX + V.X, BoardY + V.Y};
		}

		Disc(P.X, P.Y, 24 + 5 * std::sin(5 * Elapsed), Amber, 3);
	}
}
