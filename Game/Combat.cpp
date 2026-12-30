#include "Combat.h"
#include "Catalog.h"
#include "Settings.h"
#include "Random.h"
#include "FrameClock.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

static constexpr const char* Axes[] = {"damage", "range", "rate"};

double Combat::FacingAt(const Tower& Gun, double Time)
{
	if (Time < HoldUntil(Gun))
	{
		return Gun.FireAngle;
	}

	if (Gun.TurnStart < 0)
	{
		return Gun.Angle;
	}

	const double Elapsed = std::clamp(Time - Gun.TurnStart, 0.0, Gun.TurnDuration);
	return std::remainder(Gun.TurnOrigin + Gun.TurnVelocity * Elapsed, 360.0);
}

std::string Combat::Name(int Type)
{
	return Type >= 0 && Type < 16 ? Catalog::Get().Towers[Type].Title : "";
}

double Combat::PreviewRange(const World& State, int Type, Vec Position, const Tower* Existing)
{
	if (Type < 0 || Type >= 16)
	{
		return 0;
	}

	// Share upgraded and boosted ranges with Refresh without mutating the live selection.
	Tower Gun = Existing ? *Existing : Tower{};
	Gun.Type = Type;
	Gun.Pos = Position;
	Gun.Range = Attribute(State, Gun, 1);
	ApplyModifiers(State, Gun);
	return Gun.Range;
}

int Combat::Price(const World& State, int Type)
{
	if (Type < 0 || Type >= 16)
	{
		return -1;
	}

	return static_cast<int>(std::clamp(Stat(State, Type, "turret_cost"), 0.0, 1e9));
}

int Combat::UpgradeCost(const World& State, const Tower& Gun, int Axis)
{
	if (Gun.Type < 0 || Gun.Type >= 16 || Axis < 0 || Axis >= 3)
	{
		return -1;
	}

	const int Level = Gun.Upgrades[Axis];
	const UpgradeTrack& Track = Catalog::Get().Towers[Gun.Type].Tracks[Axis];

	if (State.Mods.empty())
	{
		if (Level < 0 || Level >= static_cast<int>(Track.Costs.size()))
		{
			return -1;
		}

		return std::clamp(Track.Costs[Level], -1, 1000000000);
	}

	const std::string Key = std::string("upgrade_") + Axes[Axis];
	const double Count = Stat(State, Gun.Type, Key + ".count", static_cast<double>(Track.Costs.size()));

	if (Level < 0 || Level >= Count)
	{
		return -1;
	}

	const int Default = Level < static_cast<int>(Track.Costs.size()) ? Track.Costs[Level] : -1;
	return static_cast<int>(
		std::clamp(Stat(State, Gun.Type, Key + ".cost." + std::to_string(Level), Default), -1.0, 1e9));
}

bool Combat::Freak(World& State, int TowerId)
{
	Tower* Gun = FindTower(State, TowerId);

	if (!Gun || !Gun->Enabled || Gun->FreakReady <= 0 || Gun->FreakUntil > State.Time)
	{
		return false;
	}

	const double Cost = Settings::Get().FreakCostPerSecond * std::max(0.0, std::floor(Gun->FreakReady - State.Time));

	if (Cost > State.Cash || State.Spent > std::numeric_limits<int>::max() - Cost)
	{
		return false;
	}

	State.Cash -= static_cast<int>(Cost);
	State.Spent += static_cast<int>(Cost);
	const int Type = Gun->Type;
	const double Period = Stat(State, Type, "freak_space") * 0.001;
	const double Reduction = Gun->Upgrades[2] * Stat(State, Type, "freak_rate_mult");
	Gun->FreakStart = State.Time + Settings::Get().FreakWarmup;
	Gun->FreakUntil = Gun->FreakStart + Stat(State, Type, "freak_length") * 0.001;
	const EventRandom Activation(State.Seed, Gun->Id, ++Gun->Freaks);
	Gun->FreakReady = std::max(
		Gun->FreakUntil, State.Time + Period * (0.5 + 0.5 * Activation.Draw(RandomUse::FreakDelay)) - Reduction);
	State.Effects.push_back({Gun->Pos, Gun->Pos, 20, State.Time, Gun->FreakStart, 23});
	return true;
}

bool Combat::Join(World& State, int TargeterId, int TowerId)
{
	Tower* Source = FindTower(State, TargeterId);
	Tower* Target = FindTower(State, TowerId);

	if (!Source || Source->Type != 11 || !Target || (Target->Type >= 4 && Target->Type <= 11))
	{
		return false;
	}

	std::array<int, 3>& Links = Source->Links;
	std::array<int, 3>::iterator End = std::remove(Links.begin(), Links.end(), TowerId);

	if (End != Links.end())
	{
		std::fill(End, Links.end(), -1);
		return true;
	}

	std::array<int, 3>::iterator Free = std::find(Links.begin(), Links.end(), -1);

	if (Free == Links.end())
	{
		std::rotate(Links.begin(), Links.begin() + 1, Links.end());
		Free = Links.end() - 1;
	}

	*Free = TowerId;
	return true;
}

void Combat::Refresh(World& State)
{
	for (Tower& Gun : State.Towers)
	{
		const int Type = Gun.Type;

		if (Type < 0 || Type >= 16)
		{
			Gun.Enabled = false;
			continue;
		}

		double* Fields[] = {&Gun.Damage, &Gun.Range, &Gun.Rate};

		for (int Axis = 0; Axis < 3; ++Axis)
		{
			*Fields[Axis] = Attribute(State, Gun, Axis);
		}

		Gun.TurnSpeed = Stat(State, Type, "weapon_rotate");
		Gun.MustFace = Stat(State, Type, "weapon_must_face") != 0;
		Gun.Poison = Stat(State, Type, "weapon_poison");

		if (Type == 3 && Gun.Upgrades[0] > 0 && Gun.Poison > 0)
		{
			const double MaxLevel = std::max(1.0, Stat(State, Type, "upgrade_damage.count"));
			const double Fraction = std::floor(100.0 * Gun.Upgrades[0] / MaxLevel) / 100;
			Gun.Poison = std::max(Gun.Poison, Settings::Get().TazerMaxPoison * Fraction);
		}

		Gun.ComboReady = Type < 4 && Stat(State, Type, "combo_never") == 0 &&
			(Stat(State, Type, "combo_capable") != 0 || UpgradeCost(State, Gun, 0) < 0);

		if (Gun.LastUpdate < 0)
		{
			Gun.LastUpdate = State.Time;
			Gun.PreviousUpdate = State.Time;
			Gun.LastShot = Type == 13 || Type == 15 ? State.Time : 0;
		}

		const bool Eligible = Stat(State, Type, "freak_capable") != 0 &&
			Gun.Upgrades[0] >= Stat(State, Type, "freak_level_damage") &&
			Gun.Upgrades[1] >= Stat(State, Type, "freak_level_range") &&
			Gun.Upgrades[2] >= Stat(State, Type, "freak_level_rate");

		if ((Eligible || Stat(State, Type, "freak_available") != 0) && Gun.FreakReady <= 0)
		{
			Gun.FreakReady = State.Time + Settings::Get().FreakFirstDelay;
		}

		Gun.FreakActive = Gun.FreakStart <= State.Time + FrameClock::Precision() &&
			State.Time + FrameClock::Precision() < Gun.FreakUntil;

		for (int& LinkId : Gun.Links)
		{
			if (LinkId >= 0 && !FindTower(State, LinkId))
			{
				LinkId = -1;
			}
		}
	}

	// Resolve every emitter's upgraded radius before applying additive bonuses and multipliers.
	for (Tower& Gun : State.Towers)
	{
		ApplyModifiers(State, Gun);
	}
}

void Combat::Schedule(const World& State, EventWindow& Events)
{
	for (const Tower& Gun : State.Towers)
	{
		if (Gun.Enabled && Gun.Rate > 0)
		{
			Events.Consider(Gun.LastUpdate + ScanPeriod(Gun));

			if (TracksReload(Gun))
			{
				Events.Consider(Gun.NextShot);
				Events.Consider(Gun.NextCombo);
			}

			Events.Consider(Gun.FreakReady);
			Events.Consider(Gun.FreakStart);
			Events.Consider(Gun.FreakUntil);
		}
	}

	for (const Enemy& Unit : State.Enemies)
	{
		if (Unit.TazerPenalty > 0)
		{
			Events.Consider(Unit.TazerUntil);
		}

		if (Unit.GasUntil > 0)
		{
			Events.Consider(Unit.GasUntil);
		}

		if (Unit.ImpactSlow < 1)
		{
			Events.Consider(Unit.RecoveryAt);
		}

		if (!Unit.Captured && Unit.Waypoint + 1 >= static_cast<int>(State.Map.Path.size()))
		{
			Events.Consider(std::max(Unit.StunUntil, State.Time) + Unit.LegDuration - (State.Time - Unit.LegStart));
		}
	}

	for (const Round& Shot : State.Rounds)
	{
		Events.Consider(Shot.Birth);
		Events.Consider(Shot.Next);
		Events.Consider(Shot.NextRocket);

		if (Shot.Type == Round::Kind::Mine)
		{
			Events.Consider(Shot.Birth + 1);
		}
	}
}

void Combat::Step(World& State, double Delta, bool Motion)
{
	if (Delta <= 0)
	{
		return;
	}

	std::size_t EffectCount = 0;

	for (const Effect& Item : State.Effects)
	{
		if (Item.End > State.Time)
		{
			if (&State.Effects[EffectCount] != &Item)
			{
				State.Effects[EffectCount] = Item;
			}

			++EffectCount;
		}
	}

	State.Effects.resize(EffectCount);
	std::size_t RewardCount = 0;

	for (const FloatingReward& Reward : State.Rewards)
	{
		if (State.Time < Reward.Start + FloatingReward::Lifetime)
		{
			if (&State.Rewards[RewardCount] != &Reward)
			{
				State.Rewards[RewardCount] = Reward;
			}

			++RewardCount;
		}
	}

	State.Rewards.resize(RewardCount);
	bool ExpiringSlow = false;

	for (Enemy& Unit : State.Enemies)
	{
		if (Unit.Captured)
		{
			// A captured attacker no longer follows the road, blocks shots or earns a bounty.
			const double Remaining = Distance(Unit.Pos, Unit.Goal);
			const double Travel = Delta * 500;

			if (Travel >= Remaining)
			{
				Unit.Pos = Unit.Goal;
				Unit.Hp = 0;
			}
			else
			{
				const double Fraction = Travel / Remaining;
				Unit.Scale += (0.25 - Unit.Scale) * Fraction;
				Unit.Pos.X += (Unit.Goal.X - Unit.Pos.X) * Fraction;
				Unit.Pos.Y += (Unit.Goal.Y - Unit.Pos.Y) * Fraction;
			}

			continue;
		}

		const double Now = State.Time + FrameClock::Precision();

		if ((Unit.TazerUntil > 0 && Now >= Unit.TazerUntil) || (Unit.GasUntil > 0 && Now >= Unit.GasUntil))
		{
			ExpiringSlow = true;
		}

		if (Unit.ImpactSlow < 1 && State.Time + FrameClock::Precision() >= Unit.RecoveryAt && Unit.Speed > 0)
		{
			Unit.ImpactSlow = std::min(1.0, Unit.ImpactSlow + Settings::Get().SlowRecoveryAmount / Unit.Speed);
			Unit.RecoveryAt += Settings::Get().SlowRecoveryPeriod;
			RefreshSlow(Unit);
		}
	}

	bool Changed = false;

	for (Tower& Gun : State.Towers)
	{
		if (Gun.Enabled && Gun.FreakReady > 0 && State.Time + FrameClock::Precision() >= Gun.FreakReady)
		{
			Freak(State, Gun.Id);
		}

		const bool Active = State.Time + FrameClock::Precision() >= Gun.FreakStart &&
			State.Time + FrameClock::Precision() < Gun.FreakUntil;

		if (Active && !Gun.FreakActive)
		{
			State.Effects.push_back({Gun.Pos, Gun.Pos, 21, State.Time, Gun.FreakUntil, 27});
		}

		Changed = Changed || Gun.LastUpdate < 0 || Active != Gun.FreakActive;
	}

	if (Changed)
	{
		Refresh(State);
	}

	Projectiles(State, Delta, Motion);

	for (Tower& Gun : State.Towers)
	{
		if (!Gun.Enabled || Gun.Rate <= 0)
		{
			continue;
		}

		// Reloading a locked weapon must not slip to the next search tick.
		const double Now = State.Time + FrameClock::Precision();
		const double Interval = ScanPeriod(Gun);
		const bool Scan = Now >= Gun.LastUpdate + Interval;
		const bool Ready = TracksReload(Gun) &&
			((Gun.NextShot > Gun.PreviousUpdate + FrameClock::Precision() && Gun.NextShot <= Now) ||
				(Gun.NextCombo > Gun.PreviousUpdate + FrameClock::Precision() && Gun.NextCombo <= Now));

		if (Scan || Ready)
		{
			if (Scan)
			{
				Gun.LastUpdate += std::floor((Now - Gun.LastUpdate) / Interval) * Interval;
			}

			const double SinceUpdate = State.Time - Gun.PreviousUpdate;
			Gun.PreviousUpdate = State.Time;
			Update(State, Gun, SinceUpdate);
		}
	}

	// A shot exactly on the deadline renews the original effect before it can expire.
	if (ExpiringSlow)
	{
		for (Enemy& Unit : State.Enemies)
		{
			const double Now = State.Time + FrameClock::Precision();
			const bool EndShock = Unit.TazerUntil > 0 && Now >= Unit.TazerUntil;
			const bool EndGas = Unit.GasUntil > 0 && Now >= Unit.GasUntil;

			if (EndShock)
			{
				Unit.TazerPenalty = 0;
				Unit.TazerUntil = 0;
			}

			if (EndGas)
			{
				Unit.GasUntil = 0;
			}

			if (EndShock || EndGas)
			{
				RefreshSlow(Unit);
			}
		}
	}
}

void Combat::ApplyModifiers(const World& State, Tower& Gun)
{
	const int Type = Gun.Type;

	if (!Gun.Enabled || (Type >= 4 && Type <= 10))
	{
		return;
	}

	double Damage = 0;
	double Range = 0;
	double Rate = 0;
	double DamageMult = 1;
	double RangeMult = 1;
	double RateMult = 1;

	if (Stat(State, Type, "modify_possible") != 0)
	{
		for (const Tower& Aura : State.Towers)
		{
			const int Kind = Aura.Type;

			if (!Aura.Enabled || Kind < 4 || Kind > 10 || Distance(Gun.Pos, Aura.Pos) > Aura.Range)
			{
				continue;
			}

			Damage += Stat(State, Kind, "modify_up_damage");
			Range += Stat(State, Kind, "modify_up_range");
			Rate += Stat(State, Kind, "modify_up_rate");
			DamageMult += Stat(State, Kind, "modify_up_damage_mult");
			RangeMult += Stat(State, Kind, "modify_up_range_mult");
			RateMult += Stat(State, Kind, "modify_up_rate_mult");
		}

		if (Gun.FreakActive)
		{
			DamageMult += Stat(State, Type, "freak_damage_mult");
			RangeMult += Stat(State, Type, "freak_range_mult");
			RateMult += Stat(State, Type, "freak_rate_mult");
		}
	}

	Gun.Multiplier = std::max(Settings::Get().MinimumMultiplier, DamageMult);
	Gun.Damage = std::max(0.0, Gun.Damage + Damage) * Gun.Multiplier;
	Gun.Range = std::max(0.0, Gun.Range + Range) * std::max(Settings::Get().MinimumMultiplier, RangeMult);
	Gun.Rate = std::max(0.0, Gun.Rate + Rate) * std::max(Settings::Get().MinimumMultiplier, RateMult);
	Gun.NextShot = Gun.LastShot + ReloadDuration(Gun);
}

double Combat::Attribute(const World& State, const Tower& Gun, int Axis)
{
	const int Type = Gun.Type;
	const TurretPlan& Plan = Catalog::Get().Towers[Type];
	const UpgradeTrack& Track = State.Mods.empty() && Axis == 0 ? Plan.NativeDamage : Plan.Tracks[Axis];
	const int Index = Gun.Upgrades[Axis] - 1;

	if (State.Mods.empty())
	{
		const bool Upgraded = Index >= 0 && Index < static_cast<int>(Track.Amounts.size());
		return std::max(0.0, Upgraded ? Track.Amounts[Index] : Track.Initial);
	}

	const std::string Label = Axes[Axis];
	double Amount = Stat(State, Type, "weapon_" + Label, Track.Initial);

	if (Index >= 0)
	{
		Amount = Stat(State, Type, "upgrade_" + Label + ".amount." + std::to_string(Index), Amount);
	}

	return std::max(0.0, Amount);
}

double Combat::Mod(const World& State, const std::string& Key, double Fallback)
{
	const ModValues::const_iterator Found = State.Mods.find(Key);

	if (Found != State.Mods.end() && std::isfinite(Found->second))
	{
		return Found->second;
	}

	const ModValues& Defaults = Catalog::Get().Defaults;
	const ModValues::const_iterator Entry = Defaults.find(Key);
	return Entry == Defaults.end() ? Fallback : Entry->second;
}

void Combat::RefreshSlow(Enemy& Unit)
{
	// Keep both deadlines. Only the stronger of gas and electric slow affects movement.
	Unit.Slow = Unit.ImpactSlow;

	if (Unit.Speed > 0 && (Unit.TazerPenalty > 0 || Unit.GasUntil > 0))
	{
		const BattleSettings& Options = Settings::Get();
		const double GasSpeed = Unit.GasUntil > 0 ? Unit.Speed / Options.PoisonSpeedDivisor : Unit.Speed;
		const double Speed = std::min(Unit.Speed - Unit.TazerPenalty, GasSpeed) * Unit.ImpactSlow;
		Unit.Slow = std::min(1.0, std::max(Options.MinimumSpeed, Speed) / Unit.Speed);
	}
}

double Combat::Stat(const World& State, int Type, const std::string& Field, double Fallback)
{
	const TurretPlan& Plan = Catalog::Get().Towers[Type];

	if (!State.Mods.empty())
	{
		return Mod(State, Plan.Prefix + Field, Fallback);
	}

	const ModValues::const_iterator Entry = Plan.Defaults.find(Field);
	return Entry == Plan.Defaults.end() ? Fallback : Entry->second;
}

double Combat::Bearing(Vec From, Vec To)
{
	return std::atan2(To.Y - From.Y, To.X - From.X) * 180.0 / std::numbers::pi;
}

double Combat::Distance(Vec From, Vec To)
{
	const double X = To.X - From.X;
	const double Y = To.Y - From.Y;
	return std::sqrt(X * X + Y * Y);
}

Vec Combat::FirePoint(const Tower& Gun)
{
	const int Type = Gun.Type == 15 && Gun.ComboId >= 0 ? Recipes()[Gun.ComboId].Color : Gun.Type;
	const Vec Center = Forward(Gun.Pos, Gun.Angle, Catalog::Get().Towers[Type].Muzzle);

	if (Type != 2)
	{
		return Center;
	}

	const std::array<double, 4>& Ports = Settings::Get().RocketPorts;
	const int Index = (Gun.Shots + Gun.Combos + 3) % 4;
	return Forward(Center, Gun.Angle + 90, Ports[Index]);
}

Vec Combat::Forward(Vec From, double Angle, double Amount)
{
	const double Rad = Angle * std::numbers::pi / 180;
	return {From.X + Amount * std::cos(Rad), From.Y + Amount * std::sin(Rad)};
}

double Combat::HoldUntil(const Tower& Gun)
{
	if (Gun.FireTime < 0)
	{
		return Gun.FireTime;
	}

	// Leave a scan interval to traverse the next arc, even under a high fire-rate bonus.
	return std::min(Gun.FireTime + Settings::Get().MuzzleHold, Gun.NextShot - ScanPeriod(Gun));
}

void Combat::MarkFire(Tower& Gun, double Time)
{
	Gun.TurnStart = -1;
	Gun.FireTime = Time;
	Gun.FireAngle = Gun.Angle;
}

void Combat::PlanTurn(Tower& Gun, double Destination, double Time, double Duration)
{
	const double Start = FacingAt(Gun, Time);
	const double Travel = std::remainder(Destination - Start, 360.0);
	const double Begin = std::max(Time, HoldUntil(Gun));
	const double Available = Duration - (Begin - Time);

	if (Available <= FrameClock::Precision())
	{
		Gun.TurnStart = -1;
		return;
	}

	Gun.TurnOrigin = Start;
	Gun.TurnStart = Begin;
	Gun.TurnDuration = Available;
	Gun.TurnVelocity = Travel / Available;
}

double Combat::ReloadDuration(const Tower& Gun)
{
	const double Duration = 60 / std::max(0.001, Gun.Rate);
	return Gun.Type == 13 ? std::max(Duration, Settings::Get().FusionChargeTime) : Duration;
}

double Combat::ScanPeriod(const Tower& Gun)
{
	const BattleSettings& Options = Settings::Get();
	return Gun.Type == 13 ? Options.FusionScanPeriod : Options.ScanPeriod;
}

void Combat::SetFacing(Tower& Gun, double Angle, double Time)
{
	PlanTurn(Gun, Angle, Time, ScanPeriod(Gun));
	Gun.Angle = Angle;
}

bool Combat::TracksReload(const Tower& Gun)
{
	// Reacquiring clears the lock on fire. A second shot can be due before the next scan.
	return Gun.TargetId >= 0 || (Gun.Reacquire && Gun.FireTime >= 0 && Gun.FireTime >= Gun.PreviousUpdate);
}

bool Combat::Turn(double& Angle, double Destination, double Limit, double Tolerance)
{
	const double Offset = std::remainder(Destination - Angle, 360.0);

	if (std::abs(Offset) <= std::max(Tolerance, std::abs(Limit)))
	{
		Angle = std::remainder(Destination, 360.0);
		return true;
	}

	Angle = std::remainder(Angle + std::copysign(Limit, Offset), 360.0);
	return false;
}

double Combat::WeaponSine(double Angle)
{
	// The projector interpolates consecutive quarter-degree samples using
	// the remainder in degrees, then stores the matrix coefficient in 16.16.
	const double Signed = std::remainder(Angle, 360.0);
	const double Degrees = std::min(std::abs(Signed), 180 - std::abs(Signed));
	const double Lower = std::floor(Degrees * 4) / 4;
	constexpr double Radians = std::numbers::pi / 180;
	const double A = std::sin(Lower * Radians);
	const double B = std::sin((Lower + 0.25) * Radians);
	const double Value = A + (B - A) * (Degrees - Lower);
	return std::copysign(std::round(Value * 65536) / 65536, Signed);
}

void Combat::ConsiderApproach(Approach& Incoming, const Tower& Gun, const Enemy& Unit, double Dist, double Time)
{
	const double Remaining = Unit.LegStart + Unit.LegDuration - Time;

	if (Remaining <= 0 || Unit.StunUntil > Time || Dist - Gun.Range > Unit.LegSpeed * Unit.LegSlow * Incoming.Horizon)
	{
		return;
	}

	// Intersect only the current path segment with the range circle. A tangent never enters it.
	const Vec Leg{Unit.Goal.X - Unit.Pos.X, Unit.Goal.Y - Unit.Pos.Y};
	const Vec Offset{Gun.Pos.X - Unit.Pos.X, Gun.Pos.Y - Unit.Pos.Y};
	const double Along = Offset.X * Leg.X + Offset.Y * Leg.Y;
	const double Across = Offset.X * Leg.Y - Offset.Y * Leg.X;
	const double Discriminant = Gun.Range * Gun.Range * (Leg.X * Leg.X + Leg.Y * Leg.Y) - Across * Across;

	if (Along <= 0 || Discriminant <= 0)
	{
		return;
	}

	const double Outside = (Dist - Gun.Range) * (Dist + Gun.Range);
	const double Entry = Remaining * Outside / (Along + std::sqrt(Discriminant));

	if (Entry >= Remaining || Entry >= Incoming.Horizon)
	{
		return;
	}

	// New locks are possible only on the first scan strictly inside the circle.
	const double Period = ScanPeriod(Gun);
	const double SinceScan = Time - Gun.LastUpdate;
	const double Delay = (std::floor((SinceScan + Entry) / Period) + 1) * Period - SinceScan;
	const Vec AimPoint = Project(Unit, Time, Delay);

	if (Distance(Gun.Pos, AimPoint) >= Gun.Range)
	{
		return;
	}

	const double Angle = Bearing(Gun.Pos, AimPoint);

	if (Gun.Arc < 360 && std::abs(std::remainder(Angle - Gun.Direction, 360.0)) >= Gun.Arc * 0.5)
	{
		return;
	}

	// Keep the earliest crossing even when multiple enemies arrive within the same scan.
	Incoming.Horizon = Entry;
	Incoming.Delay = Delay;
	Incoming.Angle = Angle;
}

Enemy* Combat::FindEnemy(World& State, int Id)
{
	for (Enemy& Unit : State.Enemies)
	{
		if (Unit.Id == Id && Unit.Hp > 0 && !Unit.Captured)
		{
			return &Unit;
		}
	}

	return nullptr;
}

Tower* Combat::FindTower(World& State, int Id)
{
	for (Tower& Gun : State.Towers)
	{
		if (Gun.Id == Id)
		{
			return &Gun;
		}
	}

	return nullptr;
}

Enemy* Combat::Pick(World& State, Vec Origin, double Range, const Tower* Gun, Approach* Incoming)
{
	// A valid lock wins regardless of targeting mode. Check only IDs before doing range and arc math.
	if (Gun && Gun->TargetId >= 0)
	{
		const std::vector<Enemy>::iterator Target = std::ranges::find(State.Enemies, Gun->TargetId, &Enemy::Id);

		if (Target != State.Enemies.end() && !Target->Captured && Target->Hp > 0 &&
			Distance(Origin, Target->Pos) <= Range)
		{
			if (Gun->Arc >= 360 ||
				std::abs(std::remainder(Bearing(Origin, Target->Pos) - Gun->Direction, 360.0)) <= Gun->Arc * 0.5)
			{
				return &*Target;
			}
		}
	}

	Enemy* Best = nullptr;
	double Score = 0;
	const int Mode = Gun ? Gun->TargetMode : 0;

	for (Enemy& Unit : State.Enemies)
	{
		const double Dist = Distance(Origin, Unit.Pos);

		const bool Locked = Gun && Unit.Id == Gun->TargetId;

		if (Unit.Captured || Unit.Hp <= 0)
		{
			continue;
		}

		if (Dist > Range || (!Locked && Dist == Range))
		{
			if (Incoming && !Best && Gun)
			{
				ConsiderApproach(*Incoming, *Gun, Unit, Dist, State.Time);
			}

			continue;
		}

		if (Gun && Gun->Arc < 360)
		{
			const double Angle = std::abs(std::remainder(Bearing(Origin, Unit.Pos) - Gun->Direction, 360.0));

			if (Angle > Gun->Arc * 0.5 || (!Locked && Angle == Gun->Arc * 0.5))
			{
				continue;
			}
		}

		if (Locked)
		{
			return &Unit;
		}

		const double Measures[] = {Dist,
			-Dist,
			Unit.Hp,
			-Unit.Hp,
			Unit.Speed * Unit.Slow,
			-Unit.Speed * Unit.Slow,
			Unit.SpawnTime,
			-Unit.SpawnTime};
		const double Value = Measures[std::clamp(Mode, 0, 7)];

		if (!Best || Value < Score)
		{
			Best = &Unit;
			Score = Value;
		}
	}

	return Best;
}

Vec Combat::Project(const Enemy& Unit, double Time, double Delay)
{
	const double Remaining = Unit.LegStart + Unit.LegDuration - Time;
	const double Travel = Delay - std::max(0.0, Unit.StunUntil - Time);

	if (Remaining <= 0 || Travel <= 0 || Unit.Captured)
	{
		return Unit.Pos;
	}

	const double T = std::min(1.0, Travel / Remaining);
	return {std::lerp(Unit.Pos.X, Unit.Goal.X, T), std::lerp(Unit.Pos.Y, Unit.Goal.Y, T)};
}
