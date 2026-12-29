#include "Stage.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <format>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string_view>

void Stage::Compare(bool Rocket)
{
	if (!Demo || !std::filesystem::create_directory("NativeFrames"))
	{
		throw std::runtime_error("Comparison needs a new output directory");
	}

	Graphics.Resize(940, BattleHeight, 1, 1);
	Resize(940, BattleHeight);
	Begin(Session::Maps().at(0));
	const World& State = Game.GetWorld();
	// Red tower timings come from the smoke trace. Blue tower timings use the unmodified capture.
	Game.Step(Rocket ? 1.043 : 346.0 / 60);

	if (Game.Build(Rocket ? 2 : 0, {160, 310}) < 0)
	{
		throw std::runtime_error("Comparison placement failed");
	}

	Game.Step(Rocket ? 1.233 : 251.0 / 60);
	const double Origin = State.Time;

	if (!Game.SendWave())
	{
		throw std::runtime_error("Comparison first wave failed");
	}

	std::ofstream Events("NativeFrames/Times.csv");
	Events.exceptions(std::ios::failbit | std::ios::badbit);
	Events << "Frame,Time,Simulation,Wave,Cash,Kills,Shots,Enemies,Angle,Effects,Rewards,Smoke,OldestSmokeFrame,Seed,"
			  "DisplayAngle,FireAngle,FiringFrame,MuzzleX,MuzzleY\n";

	constexpr int Rate = static_cast<int>(FrameClock::Frequency() / FrameClock::StepSize());
	constexpr double Interval = FrameClock::Seconds(FrameClock::StepSize());

	for (int I = 0; I <= 12 * Rate; ++I)
	{
		Frame(I == 0 ? 0 : Interval);

		if (std::abs(State.Time - Origin - I * Interval) > FrameClock::Precision())
		{
			throw std::runtime_error("Capture diverged from the simulation clock");
		}

		Graphics.Capture(std::format(L"NativeFrames/{:04}.png", I).c_str());
		int Smoke = 0;
		int Oldest = 0;

		for (const Effect& Item : State.Effects)
		{
			if (Item.Type == 2 && State.Time >= Item.Start && State.Time < Item.End)
			{
				++Smoke;
				Oldest =
					std::max(Oldest, 1 + static_cast<int>((State.Time - Item.Start + FrameClock::Precision()) * Rate));
			}
		}

		const Tower& Gun = State.Towers.front();
		const double Facing = Game.DisplayAngle(Gun);

		if (Game.IsFiringFrame(Gun) && std::abs(std::remainder(Facing - Gun.FireAngle, 360.0)) > 1e-8)
		{
			throw std::runtime_error("Visible barrel and launch direction diverged");
		}

		Events << std::format("{},{:.6f},{:.6f},{},{},{},{},{},{:.4f},{},{},{},{},{},{:.6f},{:.6f},{},{:.6f},{:.6f}\n",
			I,
			I * Interval,
			State.Time - Origin,
			State.Wave,
			State.Cash,
			State.Kills,
			State.Shots,
			State.Enemies.size(),
			State.Towers.front().Angle,
			State.Effects.size(),
			State.Rewards.size(),
			Smoke,
			Oldest,
			State.Seed,
			Facing,
			Gun.FireAngle,
			Game.IsFiringFrame(Gun) ? 1 : 0,
			Gun.LastMuzzle.X,
			Gun.LastMuzzle.Y);
	}

	Events.close();
	Graphics.WaitForIdle();
}

// Batch boundaries and 16-bit index rollovers need not occur at the same
// primitive. Compare the resolved triangles in their original draw order.
static bool MatchingMeshes(const ImDrawList& Direct, const ImDrawList& Batched)
{
	if (Direct.VtxBuffer.Size != Batched.VtxBuffer.Size || Direct.IdxBuffer.Size != Batched.IdxBuffer.Size ||
		std::memcmp(Direct.VtxBuffer.Data, Batched.VtxBuffer.Data, Direct.VtxBuffer.size_in_bytes()) != 0)
	{
		return false;
	}

	int A = 0;
	int B = 0;

	for (int I = 0; I < Direct.IdxBuffer.Size; ++I)
	{
		while (A + 1 < Direct.CmdBuffer.Size && Direct.CmdBuffer[A + 1].IdxOffset <= static_cast<unsigned>(I))
		{
			++A;
		}

		while (B + 1 < Batched.CmdBuffer.Size && Batched.CmdBuffer[B + 1].IdxOffset <= static_cast<unsigned>(I))
		{
			++B;
		}

		if (Direct.CmdBuffer[A].VtxOffset + Direct.IdxBuffer[I] !=
			Batched.CmdBuffer[B].VtxOffset + Batched.IdxBuffer[I])
		{
			return false;
		}
	}

	return true;
}

static void ProbeEnemyBatch(ImDrawList* Canvas)
{
	EnemyBatch Batch;
	ImDrawList Direct(Canvas->_Data);
	ImDrawList Batched(Canvas->_Data);

	for (int Count : {408, 63, 64, 147})
	{
		Direct._ResetForNewFrame();
		Batched._ResetForNewFrame();
		Direct._SetPixelDensity(1.0f);
		Batched._SetPixelDensity(1.0f);
		const std::size_t Limit = Batch.Begin(Count);
		std::vector<EnemySprite> Sprites;

		for (int I = 0; I < Count; ++I)
		{
			const EnemySprite Sprite{ImVec2(0.75f + I * 3, 29.25f + (I % 27) * 17),
				0.5 + I % 11 * 0.31,
				I * 37.13,
				Count * 0.013,
				I % 9,
				I % 13 ? 255 : 0,
				I % 2 == 0};
			Sprite.Paint(&Direct);
			Sprites.push_back(Sprite);

			if (Sprites.size() <= Limit)
			{
				Batch.Queue(Canvas, Sprite);
			}
		}

		Batch.Build();
		Batch.Reserve(&Batched);

		for (const EnemySprite& Sprite : Sprites)
		{
			if (!Batch.Append(&Batched))
			{
				Sprite.Paint(&Batched);
			}
		}

		if (!MatchingMeshes(Direct, Batched))
		{
			throw std::runtime_error("Enemy geometry or triangle order changed");
		}
	}
}

void Stage::ProbeBattle(bool Capture)
{
	ProbeEnemyBatch(Canvas);
	ProbeTowers();
	const World& State = Game.GetWorld();

	// Exercise the same scaled and letterboxed input transform as the WinUI panel.
	const ButtonArea Hits[] = {{37, 552, 0, 0, 200}, {556, 545, 0, 0, 60}, {609, 641, 0, 0, 51}, {796, 641, 0, 0, 52}};

	for (const ButtonArea& Point : Hits)
	{
		Move(Left + Point.X * Ratio, Top + Point.Y * Ratio);

		if (Hit() != Point.Action)
		{
			throw std::runtime_error("Battle toolbar hit test failed");
		}
	}

	ClearPointer();

	if (State.Enemies.empty())
	{
		throw std::runtime_error("Missing first wave");
	}

	const Enemy& Target = State.Enemies.back();
	const Vec Point = Target.Pos;
	Key('F', false);
	Place(Point);

	if (FocusedId != Target.Id || Tool != -1 || State.Towers.front().TargetId != Target.Id)
	{
		throw std::runtime_error("Nearest target selection failed");
	}

	FocusedId = -1;
	Key('F', false);
	Place({Point.X - 25, Point.Y});

	if (FocusedId != -1 || Tool != -1)
	{
		throw std::runtime_error("Focus limit failed");
	}

	Key('F', false);
	Place(Point);
	Frame(0.04);

	if (Capture)
	{
		Graphics.Capture(L"Focus.png");
	}

	const int Count = State.Shots;

	for (int I = 0; I < 120 && State.Shots == Count; ++I)
	{
		Tick(1.0 / 60);
	}

	if (State.Shots == Count)
	{
		throw std::runtime_error("Missing cannon shot");
	}

	Frame(0.001);

	if (Capture)
	{
		Graphics.Capture(L"Fire.png");
	}

	Move(Left + (BoardX + 160) * Ratio, Top + (BoardY + 310) * Ratio);
	Press(false);
	Release();

	if (Selected != -1)
	{
		throw std::runtime_error("Repeated selection failed");
	}

	Press(false);
	Move(Left + (BoardX + 234) * Ratio, Top + (BoardY + 310) * Ratio);
	Release();
	Key('D', true);

	if (Selected != State.Towers.front().Id || State.Towers.front().Arc != 60 ||
		std::abs(State.Towers.front().Direction) > 0.01)
	{
		throw std::runtime_error("Tower selection or direction failed");
	}

	ProbeCash(Capture);
	ClearPointer();
	Rules.Mode = GameMode::SuperSandbox;
	const Level Runway{"Runway", {{0, 240}, {630, 240}}, {584, 193}};
	Begin(Runway);

	for (int Type = 0; Type < 16; ++Type)
	{
		const double A = 64 + 130 * (Type % 4);
		const double B = Type < 4 ? 175 : Type < 8 ? 80 : Type < 12 ? 396 : 306;

		const double Preview = Combat::PreviewRange(State, Type, {A, B});

		if (Game.Build(Type, {A, B}) < 0 || State.Towers.back().Range != Preview)
		{
			throw std::runtime_error("Defense preview placement failed");
		}
	}

	// Check an upgraded cannon at the exact edge of a modded Ranger's aura.
	World Trial;
	Trial.Mods["TurretRangeUp.weapon_range"] = 95;
	Trial.Mods["TurretBlue.upgrade_range.amount.0"] = 165;
	Trial.Towers.resize(2);
	Trial.Towers.back().Type = 4;
	Trial.Towers.back().Pos = {120, 100};
	Tower& Cannon = Trial.Towers.front();
	Cannon.Pos = {120, 195};
	Cannon.Upgrades[1] = 1;
	Combat::Refresh(Trial);
	const Vec Beyond{Cannon.Pos.X, Cannon.Pos.Y + 1};

	if (Cannon.Range != 265 || Combat::PreviewRange(Trial, Cannon.Type, Cannon.Pos, &Cannon) != Cannon.Range ||
		Combat::PreviewRange(Trial, Cannon.Type, Beyond, &Cannon) != 165)
	{
		throw std::runtime_error("Modified range or move preview failed");
	}

	Game.SendWave();

	for (int I = 0; I < 25; ++I)
	{
		Tick(0.1);
	}

	Frame(0.01);

	if (Capture)
	{
		Graphics.Capture(L"Defenses.png");
	}

	Rules = {};
}

void Stage::ProbeCash(bool Capture)
{
	const World& State = Game.GetWorld();
	const int Balance = State.Cash;
	const int Spent = State.Spent;
	const int Wave = State.Wave;
	const int OriginalTool = Tool;
	const double Time = State.Time;
	Move(Left + 805 * Ratio, Top + 18 * Ratio);
	Press(false);
	Release();
	Frame(0.1);
	Wheel(1);
	Key(VK_SPACE, false);
	Key('9', false);
	Key(VK_NUMPAD8, false);

	if (!CashEditor || CashEditor->Value != 98 || !Game.IsPaused() || State.Time != Time || State.Wave != Wave ||
		Tool != OriginalTool || State.Cash != Balance)
	{
		throw std::runtime_error("Cash editor failed to isolate input");
	}

	Key(VK_ESCAPE, false);

	if (CashEditor || State.Cash != Balance || Game.IsPaused())
	{
		throw std::runtime_error("Cash editor cancel failed");
	}

	Key('P', false);
	Key(VK_F2, false);
	Frame(0);

	if (Capture)
	{
		Graphics.Capture(L"CashEditor.png");
	}

	Move(Left + 600 * Ratio, Top + 301 * Ratio);
	Press(false);
	Release();
	Frame(0);
	Move(Left + 550 * Ratio, Top + 515 * Ratio);
	Press(false);
	Release();

	if (CashEditor || State.Cash != Balance + Settings::Get().CashAdditions.front() || !Game.IsPaused() ||
		State.Spent != Spent)
	{
		throw std::runtime_error("Cash editor apply or pause restoration failed");
	}

	Key('P', false);
	Key(VK_F2, false);

	for (char Digit : std::string_view("2147483648"))
	{
		Key(Digit, false);
	}

	Key(VK_RETURN, false);

	if (!CashEditor || State.Cash != Balance + Settings::Get().CashAdditions.front())
	{
		throw std::runtime_error("Cash editor accepted an out-of-range value");
	}

	Key(VK_BACK, false);
	Key('7', false);
	Key(VK_RETURN, false);

	if (CashEditor || State.Cash != std::numeric_limits<int>::max() || Game.IsPaused() || State.Spent != Spent)
	{
		throw std::runtime_error("Cash editor keyboard input failed");
	}
}
