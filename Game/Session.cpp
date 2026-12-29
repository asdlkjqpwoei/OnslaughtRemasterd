#include "Session.h"

#include "Combat.h"
#include "Catalog.h"
#include "Settings.h"
#include "FrameClock.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

// Intersect a horizontal scan line with a monotone quadratic edge from the PlayerBase sprite.
// The rationalized root also works when the edge is nearly linear in Y.
static double EdgeX(double Y, Vec A, Vec Control, Vec B)
{
	if (Y <= A.Y)
	{
		return A.X;
	}

	const double Dy = Y - A.Y;
	const double First = Control.Y - A.Y;
	const double Second = B.Y - 2 * Control.Y + A.Y;
	const double T = Dy / (First + std::sqrt(std::max(0.0, First * First + Dy * Second)));
	const double U = 1 - T;
	return A.X * U * U + 2 * Control.X * T * U + B.X * T * T;
}

static bool OnBase(Vec Point, Vec Origin)
{
	// The paths of SWF shape 245 are in twips. The origin is above the main building.
	const double X = (Point.X - Origin.X) * 20;
	const double Y = (Point.Y - Origin.Y) * 20;

	if (X < 0 || X > 2520 || Y < 0 || Y > 1643)
	{
		return false;
	}

	if (X <= 2000 && Y >= 243)
	{
		if (Y < 379)
		{
			return X >= EdgeX(Y, {176, 243}, {0, 243}, {0, 379}) &&
				X <= EdgeX(Y, {1824, 243}, {1999, 243}, {2000, 379});
		}

		if (Y <= 1507)
		{
			return true;
		}

		const double Right = Y <= 1642 ? EdgeX(Y, {2000, 1507}, {1999, 1635}, {1844, 1642}) : 1824 + 20 * (1643 - Y);
		return X >= EdgeX(Y, {0, 1507}, {0, 1643}, {176, 1643}) && X <= Right;
	}

	if ((X >= 353 && X <= 553 && Y <= 200) || (X >= 2312 && X <= 2432 && Y >= 1250 && Y <= 1370) ||
		(X >= 2071 && X <= 2271 && Y >= 1382 && Y <= 1582))
	{
		return true;
	}

	// The six round details share eight quadratic edges with a one-twip asymmetry.
	static constexpr Vec Centers[] = {{2376, 1012}, {2142, 1202}, {2440, 1522}, {900, 88}, {669, 124}, {200, 118}};

	for (const Vec Center : Centers)
	{
		const double Dx = std::abs(X - Center.X);
		const double Dy = std::abs(Y - Center.Y);

		if (Dx > 80 || Dy > 80)
		{
			continue;
		}

		const Vec Joint{X < Center.X ? 57.0 : 56.0, Y < Center.Y ? 57.0 : 56.0};
		const double Boundary =
			Dy < Joint.Y ? EdgeX(Dy, {80, 0}, {80, 33}, Joint) : EdgeX(Dy, Joint, {33, 80}, {0, 80});

		if (Dx <= Boundary)
		{
			return true;
		}
	}

	return false;
}

static bool OnRoad(Vec Point, const Level& Map)
{
	for (std::size_t Index = 1; Index < Map.Path.size(); ++Index)
	{
		const Vec A = Map.Path[Index - 1];
		const Vec B = Map.Path[Index];
		const double X = B.X - A.X;
		const double Y = B.Y - A.Y;
		const double LengthSquared = X * X + Y * Y;
		const double Dot = (Point.X - A.X) * X + (Point.Y - A.Y) * Y;
		const double Fraction = LengthSquared == 0 ? 0 : std::clamp(Dot / LengthSquared, 0.0, 1.0);
		const double Dx = Point.X - (A.X + Fraction * X);
		const double Dy = Point.Y - (A.Y + Fraction * Y);

		if (Dx * Dx + Dy * Dy <= 15.5 * 15.5)
		{
			return true;
		}
	}

	return false;
}

double Session::DisplayAngle(const Tower& Gun) const
{
	return IsFiringFrame(Gun) ? Gun.FireAngle : Combat::FacingAt(Gun, DisplayTime());
}

Vec Session::DisplayPosition(const Enemy& Unit) const
{
	const double T = Paused || Result != Outcome::Playing || Unit.SpawnTime >= State.Time ? 1.0 : Clock.Fraction();
	return {std::lerp(Unit.PreviousPos.X, Unit.Pos.X, T), std::lerp(Unit.PreviousPos.Y, Unit.Pos.Y, T)};
}

Vec Session::DisplayPosition(const World::Round& Shot) const
{
	const double T = Paused || Result != Outcome::Playing || Shot.Birth >= State.Time ? 1.0 : Clock.Fraction();
	return {std::lerp(Shot.PreviousPos.X, Shot.Pos.X, T), std::lerp(Shot.PreviousPos.Y, Shot.Pos.Y, T)};
}

double Session::DisplayTime() const
{
	// Sub-step presentation time never participates in gameplay decisions.
	return State.Time + Clock.Fraction() * FrameClock::Seconds(FrameClock::StepSize());
}

std::int64_t Session::GetScore() const
{
	return static_cast<std::int64_t>(State.Spent) * State.Kills;
}

double Session::GetTimeLeft() const
{
	return Rules.Goal.Seconds > 0 ? std::max(0.0, std::ceil(Rules.Goal.Seconds - State.Time)) : 0.0;
}

double Session::GetWaveLeft() const
{
	const double Remaining = LastWave + Rules.WaveInterval - State.Time;
	return FinishedSending ? 0.0 : std::max(0.0, std::ceil(Remaining * 10 - 1e-8) / 10);
}

bool Session::IsFiringFrame(const Tower& Gun) const
{
	// Multiple simulation events can run before the next present, including a new scan after firing.
	return Gun.FireTime > FrameStart && DisplayTime() - Gun.FireTime < Settings::Get().MuzzleDuration;
}

bool Session::SetCash(int Value)
{
	if (Result != Outcome::Playing || Value < 0)
	{
		return false;
	}

	State.Cash = Value;
	return true;
}

void Session::Pause(bool Value)
{
	Paused = Result == Outcome::Playing && Value;
}

void Session::SetWaves(double Interval, bool Follow)
{
	Rules.WaveInterval = std::isfinite(Interval) ? std::max(1.0 / 60, Interval) : Settings::WaveInterval();
	Rules.Follow = Follow;
}

bool Session::ShowTutorial(int Page)
{
	if (Rules.Mode != GameMode::Tutorial || Page < 0 || Page >= static_cast<int>(Tutorial().size()))
	{
		return false;
	}

	if (Tutorial()[Page].CashGrant > 0 && !BonusGiven && Result == Outcome::Playing)
	{
		State.Cash = Tutorial()[Page].CashGrant;
		BonusGiven = true;
	}

	return !Tutorial()[Page].Target.empty();
}

bool Session::Start(const Level& Map, const SessionRules& Options)
{
	if (Map.Path.size() < 2 || !std::isfinite(Map.Base.X) || !std::isfinite(Map.Base.Y))
	{
		return false;
	}

	for (const Vec Point : Map.Path)
	{
		if (!std::isfinite(Point.X) || !std::isfinite(Point.Y))
		{
			return false;
		}
	}

	const bool IsChallenge = Options.Mode == GameMode::Challenge;
	const bool IsTutorial = Options.Mode == GameMode::Tutorial;
	const bool IsSandbox = Options.Mode == GameMode::Sandbox || Options.Mode == GameMode::SuperSandbox;
	const Difficulty Rank = IsChallenge ? Options.Goal.Rank : Options.Rank;

	if (Rank < Difficulty::Easy || Rank > Difficulty::Extreme || Options.Mode < GameMode::Normal ||
		Options.Mode > GameMode::SuperSandbox)
	{
		return false;
	}

	const Challenge& Goal = Options.Goal;

	if (IsChallenge &&
		(Goal.Cash < 0 || Goal.Seconds < 0 || Goal.KillGoal < 0 || Goal.WaveGoal < 0 || Goal.TowerLimit < 0 ||
			Goal.Sizes.empty() || Goal.Speeds.empty() || *std::ranges::min_element(Goal.Sizes) < 1 ||
			*std::ranges::min_element(Goal.Speeds) < 1))
	{
		return false;
	}

	// Copy before resetting so a restart may reuse GetWorld().Map and GetRules().
	World NewWorld;
	NewWorld.Map = Map;
	NewWorld.Seed = Options.Seed;
	NewWorld.Mods = Options.Mods;
	State = std::move(NewWorld);
	Clock = {};
	FrameStart = 0;
	Rules = Options;
	Rules.Rank = IsTutorial || IsSandbox ? Difficulty::Easy : Rank;

	if (!IsChallenge)
	{
		Rules.Goal = {};
	}

	Result = Outcome::Playing;
	Paused = IsTutorial;
	BonusGiven = false;
	FinishedSending = false;
	NextEnemy = 1;
	NextTower = 1;
	Moves.clear();

	if (IsTutorial)
	{
		Rules.Goal.WaveGoal = Settings::Get().TutorialWaves;
		Progress.ChallengeOpen = true;
	}

	ConfigureWaves();
	return true;
}

void Session::Step(double Delta)
{
	if (!CanAct() || !std::isfinite(Delta) || Delta <= 0.0)
	{
		return;
	}

	FrameStart = State.Time;
	Clock.Accumulate(Delta);

	while (CanAct() && Clock.BeginStep())
	{
		for (Enemy& Unit : State.Enemies)
		{
			Unit.PreviousPos = Unit.Pos;
		}

		for (World::Round& Shot : State.Rounds)
		{
			Shot.PreviousPos = Shot.Pos;
		}

		Dispatch(Clock.GetTime() - FrameClock::StepSize(), Clock.GetTime());
	}
}

int Session::Build(int Type, Vec Position)
{
	if (!CanBuild(Type, Position))
	{
		return -1;
	}

	Tower Gun;
	Gun.Type = Type;
	Gun.Angle = Type == 3 ? 0 : -90;
	Gun.Id = NextTower++;
	Gun.Pos = Position;
	Gun.Paid = Combat::Price(State, Type);
	Gun.Reacquire = Type == 3 || Type == 11;
	Gun.TargetMode = Gun.Reacquire ? 5 : 0;
	State.Towers.push_back(Gun);
	State.Cash -= Gun.Paid;
	State.Spent += Gun.Paid;
	Combat::Refresh(State);
	return Gun.Id;
}

bool Session::CanBuild(int Type, Vec Position) const
{
	if (!CanAct() || !IsUnlocked(Type))
	{
		return false;
	}

	const int Price = Combat::Price(State, Type);
	const int Limit = Rules.Goal.TowerLimit;
	return CanSpend(Price) && (!Limit || static_cast<int>(State.Towers.size()) < Limit) && IsClear(Position, -1);
}

bool Session::CanMove(int TowerId, Vec Position) const
{
	const Tower* Gun = FindTower(TowerId);
	return CanAct() && CanSpend(Settings::Get().MoveCost) && Gun && Gun->Enabled && IsClear(Position, TowerId);
}

bool Session::CanSpend(int Cost) const
{
	return Cost >= 0 && Cost <= State.Cash && State.Spent <= std::numeric_limits<int>::max() - Cost;
}

const Tower* Session::FindTower(int TowerId) const
{
	const std::vector<Tower>::const_iterator It = std::ranges::find(State.Towers, TowerId, &Tower::Id);
	return It == State.Towers.end() ? nullptr : &*It;
}

bool Session::IsUnlocked(int Type) const
{
	const int Needed = UnlockKills(Type);
	return Needed >= 0 && State.Kills >= Needed;
}

bool Session::Move(int TowerId, Vec Position)
{
	if (!CanMove(TowerId, Position))
	{
		return false;
	}

	Tower* Gun = EditTower(TowerId);
	Moves.push_back({TowerId, Position, State.Time});
	Gun->Enabled = false;
	Gun->TargetId = -1;
	State.Cash -= Settings::Get().MoveCost;
	State.Spent += Settings::Get().MoveCost;
	Combat::Refresh(State);

	return true;
}

bool Session::Sell(int TowerId)
{
	const std::vector<Tower>::iterator It = std::ranges::find(State.Towers, TowerId, &Tower::Id);

	if (!CanAct() || It == State.Towers.end())
	{
		return false;
	}

	const int Refund = Settings::Refund(It->Paid);
	const int Received = std::min(Refund, std::numeric_limits<int>::max() - State.Cash);
	State.Cash += Received;

	if (Received > 0)
	{
		State.Rewards.push_back({It->Pos, State.Time, Received});
	}

	const std::vector<Relocation>::iterator Moving = std::ranges::find(Moves, TowerId, &Relocation::Id);

	if (Moving != Moves.end())
	{
		Moves.erase(Moving);
	}

	State.Spent -= Refund;
	State.Towers.erase(It);

	for (Tower& Gun : State.Towers)
	{
		std::ranges::replace(Gun.Links, TowerId, -1);
	}

	Combat::Refresh(State);
	return true;
}

int Session::UnlockKills(int Type) const
{
	const std::array<TurretPlan, 16>& Plans = Catalog::Get().Towers;

	if (Type < 0 || Type >= static_cast<int>(Plans.size()))
	{
		return -1;
	}

	if (Type < 4 || Rules.Mode == GameMode::SuperSandbox || (Rules.Mode == GameMode::Sandbox && Type < 12))
	{
		return 0;
	}

	const std::string& Prefix = Plans[Type].Prefix;
	const double Needed = Mod(Prefix + "turret_unlock", 0);
	return Mod(Prefix + "turret_available", 0) != 0
		? 0
		: static_cast<int>(std::clamp(std::ceil(Needed), 0.0, static_cast<double>(std::numeric_limits<int>::max())));
}

bool Session::Upgrade(int TowerId, int Axis, bool Maximum)
{
	Tower* Gun = EditTower(TowerId);

	if (!CanAct() || !Gun || Axis < 0 || Axis >= 3)
	{
		return false;
	}

	bool Changed = false;

	do
	{
		const int Cost = Combat::UpgradeCost(State, *Gun, Axis);

		if (!CanSpend(Cost) || Gun->Paid > std::numeric_limits<int>::max() - Cost)
		{
			break;
		}

		State.Cash -= Cost;
		State.Spent += Cost;
		Gun->Paid += Cost;
		++Gun->Upgrades[Axis];
		Changed = true;
	} while (Maximum);

	if (Changed)
	{
		Combat::Refresh(State);
	}

	return Changed;
}

bool Session::CycleTarget(int TowerId)
{
	Tower* Gun = EditTower(TowerId);

	if (!Gun || !CanAct())
	{
		return false;
	}

	Gun->TargetMode = (Gun->TargetMode + 1) % 8;
	Gun->TargetId = -1;
	return true;
}

bool Session::Direct(int TowerId, double Direction, double Arc)
{
	Tower* Gun = EditTower(TowerId);

	if (!Gun || !CanAct() || (Gun->Type >= 4 && Gun->Type <= 10) || !std::isfinite(Direction) || !std::isfinite(Arc) ||
		Arc <= 0 || Arc > 360)
	{
		return false;
	}

	Gun->Direction = std::fmod(std::fmod(Direction, 360.0) + 360.0, 360.0);
	Gun->Arc = Arc;
	Gun->TargetId = -1;
	return true;
}

bool Session::Focus(int EnemyId)
{
	if (!CanAct() || std::ranges::find(State.Enemies, EnemyId, &Enemy::Id) == State.Enemies.end())
	{
		return false;
	}

	for (Tower& Gun : State.Towers)
	{
		if (Gun.Type < 4 || Gun.Type >= 11)
		{
			Gun.TargetId = EnemyId;
		}
	}

	return true;
}

bool Session::Freak(int TowerId)
{
	return CanAct() && Combat::Freak(State, TowerId);
}

bool Session::Fuse(int TowerId, int Color)
{
	return CanAct() && Combat::Fuse(State, TowerId, Color);
}

bool Session::Join(int TargeterId, int TowerId)
{
	return CanAct() && Combat::Join(State, TargeterId, TowerId);
}

bool Session::ToggleLock(int TowerId)
{
	Tower* Gun = EditTower(TowerId);

	if (!Gun || !CanAct())
	{
		return false;
	}

	Gun->Reacquire = !Gun->Reacquire;
	return true;
}

void Session::AdvanceMoves()
{
	bool Changed = false;
	std::size_t Count = 0;

	for (Relocation& Move : Moves)
	{
		Tower* Gun = EditTower(Move.Id);

		if (!Gun)
		{
			continue;
		}

		const double Fade = Settings::Get().MoveFade;
		const double Age = State.Time - Move.Start;

		if (!Move.Arrived && Age + 1e-8 >= Fade)
		{
			Gun->Pos = Move.Destination;
			Move.Arrived = true;
			Changed = true;
		}

		if (Age + 1e-8 >= 2 * Fade)
		{
			Gun->Enabled = true;
			Changed = true;
		}
		else
		{
			Moves[Count++] = Move;
		}
	}

	Moves.resize(Count);

	if (Changed)
	{
		Combat::Refresh(State);
	}
}

bool Session::CanAct() const
{
	return Result == Outcome::Playing && !Paused;
}

void Session::Complete(Outcome Value)
{
	Result = Value;

	if (Rules.Mode == GameMode::Tutorial && Value == Outcome::Won)
	{
		Progress.TutorialDone = true;
	}

	if (Rules.Mode != GameMode::Challenge)
	{
		return;
	}

	const Challenge& Goal = Rules.Goal;

	for (std::size_t Index = 0; Index < Challenges().size(); ++Index)
	{
		const Challenge& Preset = Challenges()[Index];

		if (Preset.Rank == Goal.Rank && Preset.KillGoal == Goal.KillGoal && Preset.WaveGoal == Goal.WaveGoal &&
			Preset.Seconds == Goal.Seconds && Preset.TowerLimit == Goal.TowerLimit && Preset.Cash == Goal.Cash &&
			Preset.Sizes == Goal.Sizes && Preset.Speeds == Goal.Speeds)
		{
			Progress.ChallengesWon[Index] = Progress.ChallengesWon[Index] || Value == Outcome::Won;
			Progress.Best[Index] = std::max(Progress.Best[Index], Goal.KillGoal > 0 ? State.Kills : GetScore());
			break;
		}
	}
}

Tower* Session::EditTower(int TowerId)
{
	const std::vector<Tower>::iterator It = std::ranges::find(State.Towers, TowerId, &Tower::Id);
	return It == State.Towers.end() ? nullptr : &*It;
}

void Session::Dispatch(FrameClock::Stamp Start, FrameClock::Stamp End)
{
	while (Start < End && CanAct())
	{
		EventWindow Events(Start, End);

		if (!FinishedSending)
		{
			Events.Consider(LastWave + Rules.WaveInterval);
			Events.Consider(Rules.Goal.Seconds);
		}
		else
		{
			Events.Consider(NextCheck);
		}

		for (const Relocation& Move : Moves)
		{
			Events.Consider(Move.Start + Settings::Get().MoveFade * (Move.Arrived ? 2 : 1));
		}

		for (const Wave& Group : Waves)
		{
			Events.Consider(Group.NextSpawn);
		}

		Combat::Schedule(State, Events);
		const FrameClock::Stamp Due = Events.GetEnd();
		const double Elapsed = FrameClock::Seconds(Due - Start);
		State.Time = FrameClock::Seconds(Due);
		Start = Due;

		// Equal deadlines are resolved in stable creation order within each phase.
		AdvanceMoves();
		AdvanceWaves();

		if (!CanAct())
		{
			return;
		}

		SpawnDue(State.Time);
		AdvanceEnemies(Elapsed);

		if (State.Lives <= 0)
		{
			Complete(Outcome::Lost);
			return;
		}

		Combat::Step(State, Elapsed, Due == End);
		Reap();
		CheckGoals();
	}
}

bool Session::IsClear(Vec Position, int IgnoreId) const
{
	// The transformed PlayArea spans 684 x 444 stage pixels, rounded to Flash twips.
	if (!(std::abs(Position.X - 360.0) <= 342.0 && std::abs(Position.Y - 240.0) <= 222.0))
	{
		return false;
	}

	for (const Tower& Gun : State.Towers)
	{
		if (Gun.Id != IgnoreId && std::hypot(Gun.Pos.X - Position.X, Gun.Pos.Y - Position.Y) < 36.0)
		{
			return false;
		}
	}

	// Reserve a pending destination while the tower fades out at the old position.
	for (const Relocation& Move : Moves)
	{
		if (!Move.Arrived && Move.Id != IgnoreId &&
			std::hypot(Move.Destination.X - Position.X, Move.Destination.Y - Position.Y) < 36.0)
		{
			return false;
		}
	}

	// BuildShape checks eight points one pixel outside the 36-pixel footprint.
	static const double Dx = 19 * std::sin(45 * 0.017453117987018096);
	static const double Dy = 19 * std::cos(45 * 0.017453117987018096);
	static const Vec Offsets[] = {{19, 0}, {-19, 0}, {0, 19}, {0, -19}, {Dx, Dy}, {-Dx, Dy}, {Dx, -Dy}, {-Dx, -Dy}};

	for (const Vec Offset : Offsets)
	{
		const Vec Point{Position.X + Offset.X, Position.Y + Offset.Y};

		if (OnBase(Point, State.Map.Base) || OnRoad(Point, State.Map))
		{
			return false;
		}
	}

	return true;
}

double Session::Mod(const std::string& Key, double Fallback) const
{
	const ModValues::const_iterator It = State.Mods.find(Key);

	if (It != State.Mods.end() && std::isfinite(It->second))
	{
		return It->second;
	}

	const ModValues& Defaults = Catalog::Get().Defaults;
	const ModValues::const_iterator Entry = Defaults.find(Key);
	return Entry == Defaults.end() ? Fallback : Entry->second;
}

void Session::UpdateProgress()
{
	if (Rules.Mode != GameMode::Normal)
	{
		return;
	}

	if (State.Kills == Settings::Get().ExtremeKills)
	{
		Progress.ExtremeOpen = true;
	}

	if (State.Kills == Settings::Get().CompletionKills)
	{
		Progress.Completed[static_cast<int>(Rules.Rank)] = true;
		Progress.SandboxOpen = Progress.SandboxOpen || Rules.Rank == Difficulty::Medium;
		Progress.SuperSandboxOpen = Progress.SuperSandboxOpen || Rules.Rank == Difficulty::Hard;
		Progress.ModsOpen =
			Progress.ModsOpen || (Progress.Completed[0] && Progress.Completed[1] && Progress.Completed[2]);
	}
}
