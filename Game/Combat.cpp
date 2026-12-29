#include "Combat.h"
#include "Random.h"
#include "FrameClock.h"
#include <algorithm>
#include <cmath>
#include <numbers>

struct UpgradeTrack
{
	double Initial;
	std::vector<int> Costs;
	std::vector<double> Amounts;
};

struct TurretPlan
{
	const char* Title;
	const char* Prefix;
	int Price;
	UpgradeTrack Tracks[3];
};

// Unmodified turret constructors and the shop's prices, in GameManager order.
static const TurretPlan Plans[] = {
	{"Cannon",
		"TurretBlue.",
		10,
		{{15, {20, 50, 100, 250, 600, 1000, 1100, 1200, 1500}, {30, 60, 150, 400, 1200, 3100, 8500, 18400, 46000}},
			{130, {30, 100, 200, 500, 950}, {140, 150, 165, 180, 220}},
			{88, {50, 150, 300, 450, 950, 1000, 1450}, {110, 125, 140, 160, 180, 200, 240}}}},
	{"Laser",
		"TurretGreen.",
		15,
		{{25, {20, 50, 125, 300, 700, 850, 950, 1000}, {50, 120, 400, 1500, 3900, 9300, 19500, 35000}},
			{100, {15, 25, 40, 65, 105, 170, 275, 445, 720, 1100}, {110, 125, 140, 160, 180, 205, 230, 255, 285, 320}},
			{60, {30, 75, 180, 300, 450, 600, 800, 900, 1000}, {65, 70, 80, 90, 105, 120, 135, 160, 190}}}},
	{"Rocket",
		"TurretRed.",
		20,
		{{50,
			 {50, 100, 200, 350, 650, 1200, 1300, 1500, 1500},
			 {120, 350, 800, 1950, 6050, 11500, 27000, 48900, 65000}},
			{200, {35, 80, 160, 400, 900, 1100, 1300, 1500}, {210, 220, 230, 250, 275, 300, 325, 350}},
			{48, {30, 60, 115, 200, 340, 600, 900, 1050, 1150}, {60, 70, 85, 100, 115, 135, 155, 180, 210}}}},
	{"Tazer",
		"TurretYellow.",
		50,
		{{50, {40, 80, 190, 300, 600, 1000, 1100}, {75, 125, 200, 800, 3500, 11000, 30000}},
			{70, {50, 100, 300, 600, 1000}, {75, 85, 105, 130, 155}},
			{60, {50, 100, 225, 390, 650, 1100, 1450}, {70, 80, 90, 100, 120, 150, 180}}}},
	{"Ranger", "TurretRangeUp.", 2000, {{0, {}, {}}, {80, {1500}, {130}}, {0, {}, {}}}},
	{"Boom", "TurretDamageUp.", 5000, {{0, {}, {}}, {80, {1500}, {130}}, {0, {}, {}}}},
	{"SpeedEx", "TurretRateUpExchange.", 1200, {{0, {}, {}}, {80, {1500}, {130}}, {0, {}, {}}}},
	{"RangerEx", "TurretRangeUpExchange.", 1000, {{0, {}, {}}, {80, {1500}, {130}}, {0, {}, {}}}},
	{"Speed", "TurretRateUp.", 3000, {{0, {}, {}}, {80, {1500}, {130}}, {0, {}, {}}}},
	{"BigBang", "TurretDamageUpBig.", 8500, {{0, {}, {}}, {80, {1500}, {130}}, {0, {}, {}}}},
	{"BigBangEx", "TurretDamageUpBigExchange.", 3500, {{0, {}, {}}, {80, {1500}, {130}}, {0, {}, {}}}},
	{"Targeter",
		"TurretTargeter.",
		1400,
		{{0, {}, {}}, {120, {250, 350, 500, 700}, {140, 170, 200, 230}}, {240, {}, {}}}},
	{"Sniper",
		"TurretSniper.",
		12000,
		{{3000000, {5000, 7500, 10000}, {7000000, 15000000, 55000000}},
			{300, {4000, 4000}, {400, 500}},
			{30, {5000, 8000}, {45, 60}}}},
	{"Fusion",
		"TurretFusion.",
		12000,
		{{1000000, {5000, 7500, 10000}, {3000000, 10000000, 35000000}},
			{300, {4000, 4000}, {400, 500}},
			{30, {5000, 8000}, {60, 90}}}},
	{"Railgun",
		"TurretRailgun.",
		12000,
		{{4000000, {5000, 7500, 10000}, {9000000, 15000000, 25000000}},
			{300, {4000, 4000}, {400, 500}},
			{30, {5000, 6000}, {60, 90}}}},
	{"Combonly", "TurretCombonly.", 5000, {{0, {}, {}}, {300, {}, {}}, {250, {}, {}}}}};

static constexpr const char* Axes[] = {"damage", "range", "rate"};

std::string Combat::Name(int Type)
{
	return Type >= 0 && Type < 16 ? Plans[Type].Title : "";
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

	return static_cast<int>(std::clamp(Stat(State, Type, "turret_cost", Plans[Type].Price), 0.0, 1e9));
}

int Combat::UpgradeCost(const World& State, const Tower& Gun, int Axis)
{
	if (Gun.Type < 0 || Gun.Type >= 16 || Axis < 0 || Axis >= 3)
	{
		return -1;
	}

	const int Level = Gun.Upgrades[Axis];
	const UpgradeTrack& Track = Plans[Gun.Type].Tracks[Axis];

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

	const double Cost = 250 * std::max(0.0, std::floor(Gun->FreakReady - State.Time));

	if (Cost > State.Cash)
	{
		return false;
	}

	State.Cash -= static_cast<int>(Cost);
	State.Spent += static_cast<int>(Cost);
	const int Type = Gun->Type;
	const double Period = Stat(State, Type, "freak_space", Type >= 12 && Type <= 14 ? 180000 : 80000) * 0.001;
	const double Reduction = Gun->Upgrades[2] * Stat(State, Type, "freak_rate_mult", 4);
	Gun->FreakStart = State.Time + 3;
	Gun->FreakUntil = Gun->FreakStart + Stat(State, Type, "freak_length", 5000) * 0.001;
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

		const double TurnRate = Type == 3 ? 720 : Type == 11 ? 360 : Type >= 12 && Type <= 14 ? 90 : 270;
		Gun.TurnSpeed = Stat(State, Type, "weapon_rotate", TurnRate);
		Gun.MustFace = Stat(State, Type, "weapon_must_face", Type != 2 && Type != 3) != 0;
		Gun.Poison = Stat(State, Type, "weapon_poison", Type == 3 ? 1 : 0);

		if (Type == 3 && Gun.Upgrades[0] > 0)
		{
			const double MaxLevel = std::max(1.0, Stat(State, Type, "upgrade_damage.count", 7));
			Gun.Poison = std::max(1.0, std::floor(100 * Gun.Upgrades[0] / MaxLevel) * 0.1);
		}

		Gun.ComboReady = Type < 4 && Stat(State, Type, "combo_never", 0) == 0 &&
			(Stat(State, Type, "combo_capable", 0) != 0 || UpgradeCost(State, Gun, 0) < 0);

		if (Gun.LastUpdate < 0)
		{
			Gun.LastUpdate = State.Time;
			Gun.PreviousUpdate = State.Time;
			Gun.LastShot = Type == 13 || Type == 15 ? State.Time : 0;
		}

		const bool SuperWeapon = Type >= 12 && Type <= 14;
		const bool Eligible = Stat(State, Type, "freak_capable", Type == 0 || Type == 3) != 0 &&
			Gun.Upgrades[0] >= Stat(State, Type, "freak_level_damage", SuperWeapon ? 3 : 4) &&
			Gun.Upgrades[1] >= Stat(State, Type, "freak_level_range", SuperWeapon ? 2 : 0) &&
			Gun.Upgrades[2] >= Stat(State, Type, "freak_level_rate", SuperWeapon ? 2 : 4);

		if ((Eligible || Stat(State, Type, "freak_available", 0) != 0) && Gun.FreakReady <= 0)
		{
			Gun.FreakReady = State.Time + 60;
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

static double ScanPeriod(const Tower& Gun)
{
	return Gun.Type == 13 ? 0.064 : 0.070;
}

void Combat::Schedule(const World& State, EventWindow& Events)
{
	for (const Tower& Gun : State.Towers)
	{
		if (Gun.Enabled && Gun.Rate > 0)
		{
			Events.Consider(Gun.LastUpdate + ScanPeriod(Gun));

			if (Gun.TargetId >= 0)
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
		if (Unit.Slow < 1)
		{
			Events.Consider(Unit.SlowUntil);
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

		if (Unit.Slow < 1 && State.Time + FrameClock::Precision() >= Unit.SlowUntil && Unit.Speed > 0)
		{
			Unit.Slow = std::min(1.0, Unit.Slow + 2 / Unit.Speed);
			Unit.SlowUntil += 1;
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
		const bool Ready = Gun.TargetId >= 0 &&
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

	if (Stat(State, Type, "modify_possible", Type < 12 || Type == 15) != 0)
	{
		for (const Tower& Aura : State.Towers)
		{
			const int Kind = Aura.Type;

			if (!Aura.Enabled || Kind < 4 || Kind > 10 || Distance(Gun.Pos, Aura.Pos) > Aura.Range)
			{
				continue;
			}

			Damage += Stat(State, Kind, "modify_up_damage", 0);
			Range += Stat(State, Kind, "modify_up_range", Kind == 4 || Kind == 7 ? 100 : 0);
			Rate += Stat(State, Kind, "modify_up_rate", 0);
			DamageMult += Stat(State,
				Kind,
				"modify_up_damage_mult",
				Kind == 5       ? 0.4
					: Kind == 6 ? -0.4
					: Kind >= 9 ? 1
								: 0);
			RangeMult += Stat(State, Kind, "modify_up_range_mult", Kind == 6 ? -0.1 : Kind == 10 ? -0.3 : 0);
			RateMult += Stat(State,
				Kind,
				"modify_up_rate_mult",
				Kind == 6        ? 0.6
					: Kind == 7  ? -0.25
					: Kind == 8  ? 1.2
					: Kind == 10 ? -0.3
								 : 0);
		}

		if (Gun.FreakActive)
		{
			DamageMult += Stat(State, Type, "freak_damage_mult", 3);
			RangeMult += Stat(State, Type, "freak_range_mult", 0);
			RateMult += Stat(State, Type, "freak_rate_mult", 4);
		}
	}

	Gun.Multiplier = std::max(0.2, DamageMult);
	Gun.Damage = std::max(0.0, Gun.Damage + Damage) * Gun.Multiplier;
	Gun.Range = std::max(0.0, Gun.Range + Range) * std::max(0.2, RangeMult);
	Gun.Rate = std::max(0.0, Gun.Rate + Rate) * std::max(0.2, RateMult);
	Gun.NextShot = Gun.LastShot + 60 / std::max(0.001, Gun.Rate);
}

double Combat::Attribute(const World& State, const Tower& Gun, int Axis)
{
	const int Type = Gun.Type;
	const UpgradeTrack& Track = Plans[Type].Tracks[Axis];
	const int Index = Gun.Upgrades[Axis] - 1;

	if (State.Mods.empty())
	{
		const bool Upgraded = Index >= 0 && Index < static_cast<int>(Track.Amounts.size());
		return std::max(0.0, Upgraded ? Track.Amounts[Index] : Track.Initial);
	}

	// Two defaults differ between the unmodified constructors and the AS2 mod tables.
	const std::string Label = Axes[Axis];
	const double Initial = Type == 13 && Axis == 0 ? 4000000 : Track.Initial;
	double Amount = Stat(State, Type, "weapon_" + Label, Initial);

	if (Index >= 0)
	{
		const double Native = Index < static_cast<int>(Track.Amounts.size()) ? Track.Amounts[Index] : Amount;
		const double Base = Type == 0 && Axis == 0 && Index == 7 ? 19400 : Native;
		Amount = Stat(State, Type, "upgrade_" + Label + ".amount." + std::to_string(Index), Base);
	}

	return std::max(0.0, Amount);
}

double Combat::Mod(const World& State, const std::string& Key, double Fallback)
{
	const ModValues::const_iterator Found = State.Mods.find(Key);
	return Found != State.Mods.end() && std::isfinite(Found->second) ? Found->second : Fallback;
}

double Combat::Stat(const World& State, int Type, const std::string& Field, double Fallback)
{
	return State.Mods.empty() ? Fallback : Mod(State, Plans[Type].Prefix + Field, Fallback);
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
	// Weapon.FirePoint placements in the first frame of the original weapon sprites.
	static constexpr double Lengths[] = {26, 26.4, 13.3, 0, 0, 0, 0, 0, 0, 0, 0, 11.5, 34, 26, 27.5, 0};
	const int Type = Gun.Type == 15 && Gun.ComboId >= 0 ? Recipes()[Gun.ComboId].Color : Gun.Type;

	if (Type != 0 && Type != 2)
	{
		return Forward(Gun.Pos, Gun.Angle, Lengths[Type]);
	}

	static constexpr double Ports[] = {-9.05, -3.05, 2.95, 9.05};
	const int Index = (Gun.Shots + Gun.Combos + 3) % 4;
	const Vec Center = Forward(Gun.Pos, Gun.Angle, Lengths[Type]);
	return Type == 2 ? Forward(Center, Gun.Angle + 90, Ports[Index]) : Center;
}

Vec Combat::Forward(Vec From, double Angle, double Amount)
{
	const double Rad = Angle * std::numbers::pi / 180;
	return {From.X + Amount * std::cos(Rad), From.Y + Amount * std::sin(Rad)};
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

Enemy* Combat::Pick(World& State, Vec Origin, double Range, const Tower* Gun)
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

		if (Unit.Captured || Unit.Hp <= 0 || Dist > Range || (!Locked && Dist == Range))
		{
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
