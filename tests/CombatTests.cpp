#include "TestSuites.h"
#include "Combat.h"
#include "Random.h"
#include <cmath>
#include <iostream>
#include <numbers>
#include <stdexcept>

class CombatTests final
{
	public:
		CombatTests() = delete;

		static void Aiming();
		static void BlackHole();
		static void CannonEdge();
		static void Catalog();
		static void Chain();
		static void Combinations();
		static void Edges();
		static void Impacts();
		static void LaserPriority();
		static void Launchers();
		static void Napalm();
		static void NapalmMoving();
		static void Payloads();
		static void Rail();
		static void RocketSplash();
		static void SpecialWeapons();
		static void StableExpiry();
		static void Tazer();
		static void TurnCadence();

	protected:
		static Tower& Add(World& State, int Type, Vec Pos, bool Max = false);
		static Enemy& Attacker(World& State, Vec Pos);
		static void Check(bool Condition, const std::string& Message);
		static void Run(World& State, int Ticks);
};

void CombatTests::Aiming()
{
	World State;
	Add(State, 0, {100, 100});
	Attacker(State, {135, 100});
	Attacker(State, {175, 100});
	State.Enemies[1].Hp = 1e11;
	State.Enemies[1].SpawnTime = 1;
	State.Enemies[1].Speed = 120;
	Combat::Refresh(State);
	Tower& Gun = State.Towers.front();

	for (int Mode = 0; Mode < 8; ++Mode)
	{
		Gun.TargetId = -1;
		Gun.TargetMode = Mode;
		Run(State, 6);
		Check(Gun.TargetId == 1 + Mode % 2, "targeting mode " + std::to_string(Mode));
	}

	Gun.Direction = 180;
	Gun.Arc = 30;
	Run(State, 6);
	Check(Gun.TargetId < 0, "directional sector");
	Gun.Arc = 360;
	Gun.Angle = 180;
	const int Before = Gun.Shots;
	Run(State, 6);
	Check(Gun.Shots == Before && Gun.Angle < 180, "rotation before firing");
	Run(State, 60);
	Check(Gun.Shots > Before, "cannon reload");

	World Sector;
	Tower& Locked = Add(Sector, 0, {100, 100});
	Attacker(Sector, {120, 100}).Id = 17;
	Attacker(Sector, {120, 100}).Id = 4;
	Attacker(Sector, {100, 230}).Id = 83;
	Combat::Refresh(Sector);
	Locked.Arc = 180;
	Locked.TargetId = 83;
	Run(Sector, 5);
	Check(Locked.TargetId == 83, "lock includes both range and sector boundaries");
	Sector.Enemies.back().Pos = {99.99, 220};
	Run(Sector, 5);
	Check(Locked.TargetId == 17, "broken lock preserves first equal candidate");
	Locked.TargetId = 83;
	Sector.Enemies.back().Pos = {105, 100};
	Sector.Enemies.back().Captured = true;
	Run(Sector, 5);
	Check(Locked.TargetId == 17, "captured lock is not selectable");
	Locked.TargetId = 777;
	Sector.Enemies.front().Hp = 0;
	Run(Sector, 5);
	Check(Locked.TargetId == 4, "missing lock skips dead candidate");
}

void CombatTests::BlackHole()
{
	World State;
	World::Round Hole;
	Hole.Type = World::Round::Kind::Hole;
	Hole.Radius = 120;
	Hole.Pos = {200, 200};
	Hole.Next = 0.2;
	Hole.NextRocket = 3;
	State.Rounds.push_back(Hole);
	Attacker(State, {300, 200});
	Attacker(State, {300, 300});
	World::Round Mine;
	Mine.Type = World::Round::Kind::Mine;
	Mine.Pos = {300, 300};
	Mine.Combo = 4;
	Mine.Goal = Mine.Pos;
	State.Rounds.push_back(Mine);
	Mine.Pos = {340, 300};
	Mine.Goal = Mine.Pos;
	State.Rounds.push_back(Mine);
	Run(State, 11);
	Check(!State.Enemies[0].Captured && State.Rounds.size() == 3, "black hole opening delay");
	Run(State, 1);
	Check(State.Enemies[0].Captured && !State.Enemies[1].Captured, "circular black hole capture");
	Check(State.Rounds.size() == 2 && State.Rounds[1].Pos.X == 340, "square projectile capture");
	bool EnemySprite = false;
	bool BulletSprite = false;

	for (const Effect& Item : State.Effects)
	{
		EnemySprite = EnemySprite || (Item.Type == 18 && Item.SubjectType == 0);
		BulletSprite = BulletSprite ||
			(Item.Type == 18 && Item.SubjectType < 0 && Item.Payload == RoundKind::Mine && Item.Combo == 4 &&
				std::abs(Item.Age - 0.2) < 1e-8);
	}

	Check(EnemySprite && BulletSprite, "black hole preserves enemy and mine identity");
	Run(State, 6);
	Check(std::abs(State.Enemies[0].Pos.X - 250) < 0.001 && State.Enemies[0].Scale < 1, "black hole gravity");
	Run(State, 7);
	Check(State.Enemies[0].Hp == 0 && State.Enemies[0].Bounty == 0, "black hole removal");
}

void CombatTests::CannonEdge()
{
	// Move2350, enemy 8 just before the 7585 ms scan. One twip changes acquisition.
	World State;
	Add(State, 0, {160, 310});
	Attacker(State, {61.35, 394.70});
	Combat::Refresh(State);
	Run(State, 6);
	Check(State.Towers[0].TargetId < 0, "outside the 130 px scan by 0.023 px");
	State.Enemies[0].Pos.X = 61.40;
	Run(State, 6);
	Check(State.Towers[0].TargetId == 1, "inside the 130 px scan by 0.015 px");

	// Replay the three update intervals, independent of the free-running timer.
	State = {};
	Attacker(State, {69.4, 388.9}).Hp = 10;
	World::Round Shot;
	Shot.Pos = {140.4, 327};
	Shot.Target = 1;
	Shot.Damage = 15;
	State.Rounds.push_back(Shot);
	constexpr double Times[] = {0.030, 0.031, 0.039};
	constexpr Vec Targets[] = {{69.4, 388.9}, {71, 387.7}, {73.05, 386.2}};
	Vec Previous = Shot.Pos;

	for (int Index = 0; Index < 3; ++Index)
	{
		Check(State.Rounds.size() == 1, "shell in flight");
		World::Round& Current = State.Rounds.front();

		if (Index > 0)
		{
			Check(std::abs(std::hypot(Current.Pos.X - Previous.X, Current.Pos.Y - Previous.Y) -
					  900 * Times[Index - 1]) < 1e-8,
				"shell moves at full precision");
		}

		Previous = Current.Pos;
		State.Enemies.front().Pos = Targets[Index];
		Current.Birth = State.Time;
		State.Time += Times[Index];
		Combat::Step(State, Times[Index]);
	}

	Check(State.Rounds.empty() && State.Enemies.front().Hp <= 0, "hit on third callback");
}

void CombatTests::Catalog()
{
	World State;
	World Defaults;
	Defaults.Mods["TurretBlue.turret_cost"] = 10;

	for (int Type = 0; Type < 16; ++Type)
	{
		Tower Sample;
		Sample.Type = Type;

		for (int Axis = 0; Axis < 3; ++Axis)
		{
			for (int Level = -1; Level <= 11; ++Level)
			{
				Sample.Upgrades[Axis] = Level;
				Check(Combat::UpgradeCost(State, Sample, Axis) == Combat::UpgradeCost(Defaults, Sample, Axis),
					"native and unmodified upgrade prices agree");
			}
		}
	}

	const int Prices[] = {10, 15, 20, 50, 2000, 5000, 1200, 1000, 3000, 8500, 3500, 1400, 12000, 12000, 12000, 5000};
	const int MaxDamage[] = {46000, 35000, 65000, 30000, 0, 0, 0, 0, 0, 0, 0, 0, 55000000, 35000000, 25000000, 0};

	for (int Type = 0; Type < 16; ++Type)
	{
		Check(Combat::Price(State, Type) == Prices[Type] && !Combat::Name(Type).empty(), "shop entry");
		State.Towers.clear();
		Tower& Gun = Add(State, Type, {100, 100}, true);
		Combat::Refresh(State);
		Check(Gun.Damage == MaxDamage[Type], "damage progression");
	}

	State = {};
	Add(State, 0, {100, 100});
	Add(State, 4, {150, 100});
	Add(State, 5, {130, 100});
	Add(State, 6, {100, 150});
	Add(State, 12, {100, 130});
	Combat::Refresh(State);
	Combat::Refresh(State);
	Check(std::abs(State.Towers[0].Damage - 15) < 1e-6 && std::abs(State.Towers[0].Rate - 140.8) < 1e-6 &&
			State.Towers[0].Range == 207,
		"stacked modifiers");
	Check(State.Towers[4].Damage == 3000000 && State.Towers[4].Range == 300, "super immunity");
	State.Towers.resize(1);
	State.Mods = {{"TurretBlue.upgrade_damage.count", 1},
		{"TurretBlue.upgrade_damage.cost.0", 3},
		{"TurretBlue.upgrade_damage.amount.0", 120},
		{"TurretBlue.weapon_rate", 360}};
	Tower& Gun = State.Towers.front();
	Check(Combat::UpgradeCost(State, Gun, 0) == 3, "mod price");
	Gun.Upgrades[0] = 1;
	Combat::Refresh(State);
	Check(Gun.Damage == 120 && Gun.Rate == 360 && Gun.ComboReady, "mod upgrade");
	State.Mods.clear();
	Gun.Upgrades = {4, 0, 4};
	Combat::Refresh(State);
	Check(!Combat::Freak(State, Gun.Id), "unaffordable freakout");
	State.Cash = 15000;
	Check(Combat::Freak(State, Gun.Id) && State.Cash == 0 && State.Spent == 15000, "early freakout");
	Run(State, 181);
	Check(Gun.Damage == 1600 && Gun.Rate == 800, "freakout bonuses");
	Run(State, 301);
	Check(Gun.Damage == 400 && Gun.Rate == 160, "freakout expires");
}

void CombatTests::Chain()
{
	World State;
	Add(State, 1, {100, 100});
	Add(State, 1, {100, 180});
	Add(State, 1, {40, 140});
	Attacker(State, {160, 100});
	Combat::Refresh(State);

	for (int Volley = 1; Volley <= 5; ++Volley)
	{
		State.Time = Volley;
		Combat::Step(State, 1.0 / 60);
		Check(State.Shots == 3 * Volley && State.Enemies[0].Hp == 1e10 - Volley * 25 * 3.5,
			"laser cycle reserves direct neighbors once per exact cooldown");
		Check(State.Towers[1].Assists == Volley && State.Towers[2].Assists == Volley && State.Effects.size() == 3,
			"one visible beam per tower on every volley");
	}

	State.Time = 6;
	State.Towers[1].NextShot += FrameClock::Precision() * 0.5;
	State.Towers[2].NextShot += FrameClock::Precision() * 2;
	Combat::Step(State, 1.0 / 60);
	Check(State.Towers[1].Assists == 6 && State.Towers[2].Assists == 5 && State.Shots == 17,
		"laser links tolerate clock rounding without spending an unready neighbor");

	State = {};
	Add(State, 1, {100, 100}).Upgrades[1] = 1;
	Add(State, 1, {205, 100});
	Attacker(State, {70, 100});
	Combat::Refresh(State);
	Run(State, 70);
	Check(State.Shots == 2 && State.Enemies[0].Hp == 1e10 - 25, "isolated return path adds zero");

	State = {};
	Add(State, 2, {100, 100}, true);
	Add(State, 1, {110, 130}, true);
	Attacker(State, {310, 100});
	Combat::Refresh(State);
	State.Time = 2;
	Combat::Step(State, 1.0 / 60);
	Check(State.Rounds.size() == 1 && State.Rounds.front().Laser == 2035000, "single green laser rocket bonus");
	Check(State.Towers[1].Assists == 1 && State.Towers[1].NextCombo > 4.99, "combo assist cooldown");
	Run(State, 35);
	Check(State.Combos == 1 && State.Enemies[0].Hp < 1e10, "laser rocket in-flight hit");
}

void CombatTests::Combinations()
{
	int Id = 0;

	for (const Recipe& Item : Combat::Recipes())
	{
		World State;
		State.Map.Path = {{142, 100}, {160, 100}};
		Add(State, Item.Color, {100, 100}, true);

		for (int Color = 0; Color < 4; ++Color)
		{
			const int Needed = Item.Counts[Color] - (Item.Color == Color ? 1 : 0);

			for (int N = 0; N < Needed; ++N)
			{
				Add(State, Color, {100.0 + 4 * Color, 120.0 + N * 5}, true);
			}
		}

		Attacker(State, Item.Key == "tazer_bfg" ? Vec{100, 150} : Vec{150, 100});
		Combat::Refresh(State);
		World Standalone = State;
		const int UnitId = Add(Standalone, 15, {120, 110}).Id;
		Check(Combat::Fuse(Standalone, UnitId, Item.Color), Item.Name + " assembly");
		Check(Standalone.Towers.size() == 1 && Standalone.Towers[0].ComboId == Id, Item.Name + " recipe");
		Run(Standalone, 110);
		Check(Standalone.Combos == 1, Item.Name + " standalone");
		State.Time = 2;
		Combat::Step(State, 1.0 / 60);
		Check(State.Combos == 1 && State.Towers[0].Combos == 1, Item.Name + " lead");

		if (Item.Key == "rocket_bfg")
		{
			Check(State.Towers[2].Assists + State.Towers[3].Assists == 1, "one red helper spent in Rocket BFG");
		}
		else if (Item.Key == "tazer_bfg")
		{
			Check(State.Towers[0].Angle == 0 && !State.Rounds.empty() && std::abs(State.Rounds[0].Angle - 90) < 1e-8,
				"tazer BFG launches toward the target without turning the tower");
		}
		else if (Item.Key == "tazer_rocket")
		{
			Check(State.Towers.back().Angle == 0, "tazer combo helper keeps its orientation");
		}

		Check(std::abs(State.Towers[0].NextCombo - State.Time - Item.Recharge) < 1e-6, Item.Name + " cooldown");

		for (Tower& Gun : State.Towers)
		{
			Gun.Enabled = false;
		}

		Run(State, 180);
		Check(State.Combos == 1 && State.Enemies[0].Hp < 1e10, Item.Name + " damage");

		if (Item.Key == "blackhole")
		{
			Check(State.Enemies[0].Captured && State.Enemies[0].Bounty == 0, "black hole no bounty");
		}

		++Id;
	}
}

void CombatTests::Edges()
{
	using Round = World::Round;

	for (const double Offset : {34.95, 35.0, 35.05, 49.95, 50.0, 50.05})
	{
		World State;
		Attacker(State, {100 + Offset, 100});
		Round Blast;
		Blast.Type = Round::Kind::Blast;
		Blast.Pos = {100, 100};
		Blast.Radius = 35;
		Blast.Damage = 12345;
		State.Rounds.push_back(Blast);
		Add(State, 0, Blast.Pos);
		State.Mods["TurretBlue.weapon_range"] = 35;
		Combat::Refresh(State);
		World Locked = State;
		Locked.Towers[0].TargetId = 1;
		Run(State, 4);
		Run(Locked, 4);
		Check(State.Towers[0].TargetId < 0 && Locked.Towers[0].TargetId == 1, "before the first scan");
		Run(State, 1);
		Run(Locked, 1);
		Check((State.Enemies[0].Hp < 1e10) == (Offset <= 35), "tiny blast boundary");
		Check((Locked.Towers[0].TargetId == 1) == (Offset <= 35), "lock boundary");
		Check((State.Towers[0].TargetId == 1) == (Offset < 35), "acquire boundary");
	}

	for (const Round::Kind Type : {Round::Kind::Shell, Round::Kind::Rocket, Round::Kind::Cluster})
	{
		for (const double Offset : {2.95, 3.0, 3.05, 7.95, 8.0, 8.05})
		{
			World State;
			Attacker(State, {100 + Offset, 100});
			Round Shot;
			Shot.Type = Type;
			Shot.Target = 1;
			Shot.Pos = {100, 100};
			Shot.Speed = 250;
			Shot.Damage = 12345;
			State.Rounds.push_back(Shot);
			State.Time = 0.032;
			Combat::Step(State, 0.032);
			const bool Hit = Offset < 8;
			const bool Spent = Hit;
			Check(State.Enemies[0].Hp == 1e10 - (Hit ? 12345 : 0), "projectile step distance");
			Check(State.Rounds.empty() == Spent, "projectile spent");

			if (!Spent)
			{
				Check(State.Rounds[0].Pos.X == (Hit ? 100 : 108), "projectile movement boundary");
			}

			if (Type == Round::Kind::Rocket)
			{
				Check(!State.Effects.empty() && State.Effects[0].Type == 2 && State.Effects[0].From.X == 100 &&
						State.Effects[0].To.X == 100,
					"rocket smoke before movement or impact");

				if (Hit)
				{
					Check(State.Effects.size() == 1, "rocket without a blast payload leaves only exhaust");

					World Ignition;
					Attacker(Ignition, {100 + Offset, 100});
					Shot.Combo = 13;
					Shot.Radius = 35;
					Ignition.Mods = {{"Combo_napalm.napalm_quantity", 1}, {"Combo_napalm.napalm_jit", 0}};
					Ignition.Rounds.push_back(Shot);
					Ignition.Time = 0.032;
					Combat::Step(Ignition, 0.032);
					Check(Ignition.Effects.size() == 2 && Ignition.Effects[1].From.X == 100 + Offset,
						"rocket snaps to target before ignition");
				}
			}
		}
	}
}

void CombatTests::Impacts()
{
	World State;
	Add(State, 0, {100, 100});
	Attacker(State, {200, 100}).Hp = 10;
	Combat::Refresh(State);
	Run(State, 42);
	Check(State.Shots == 1 && State.Rounds.size() == 1 && State.Enemies[0].Hp == 10, "shell flight time");
	Run(State, 8);
	Check(State.Enemies[0].Hp <= 0 && State.Towers.front().Kills == 1 && State.Rounds.empty(), "shell impact");
	Check(State.Effects.empty(), "ordinary shell hit has no blast");

	State = {};
	Add(State, 2, {100, 100}, true);
	Add(State, 0, {120, 140}, true);
	Add(State, 1, {90, 140}, true);
	Attacker(State, {150, 100});
	Attacker(State, {170, 130});
	Combat::Refresh(State);
	State.Time = 2;
	// Keep helpers available for the combo, without a separate normal attack in this step.
	State.Towers[1].LastUpdate = State.Time;
	State.Towers[2].LastUpdate = State.Time;
	Combat::Step(State, 1.0 / 60);
	Check(State.Rounds.size() == 1 && State.Rounds[0].Damage == 1000 && State.Rounds[0].Blast == 100,
		"poison rocket carries the configured direct and blast damage");

	for (Tower& Gun : State.Towers)
	{
		Gun.Enabled = false;
	}

	for (int Tick = 0; Tick < 60 && !State.Rounds.empty() && State.Rounds[0].Type != World::Round::Kind::Blast; ++Tick)
	{
		Run(State, 1);
	}

	Check(State.Rounds.size() == 1 && State.Rounds[0].Type == World::Round::Kind::Blast,
		"poison rocket ignites at impact");
	Check(std::abs(State.Rounds[0].Next - State.Time - 0.08) < 1e-9, "80 ms poison expansion");
	World::Round Gas = State.Rounds[0];
	Run(State, 4);
	Check(State.Enemies[0].Hp == 1e10 - 1000 && State.Enemies[1].Hp == 1e10 && State.Enemies[1].Slow == 1,
		"poison rocket deals direct damage before the blast");
	Run(State, 1);
	Check(State.Enemies[0].Hp == 1e10 - 1100 && State.Enemies[1].Hp == 1e10 - 100 && State.Enemies[0].Slow == 0.5 &&
			State.Enemies[1].Slow == 0.5,
		"poison gas damages and slows both the original and nearby targets");
	Run(State, 30);
	Gas.Birth = State.Time;
	Gas.Next = State.Time + 0.25;
	State.Rounds.push_back(Gas);
	Run(State, 15);
	Check(State.Enemies[1].Hp == 1e10 - 200 && State.Enemies[1].Slow == 0.5,
		"repeated gas deals damage but cannot further reduce speed");
	Check(std::abs(State.Enemies[1].GasUntil - State.Time - 1) < 1e-8, "gas refresh starts at the last impact");
	Run(State, 59);
	Check(State.Enemies[1].Slow == 0.5 && State.Enemies[1].Hp == 1e10 - 200, "gas holds without a damage tick");
	Run(State, 1);
	Check(State.Enemies[1].Slow == 1 && State.Enemies[1].GasUntil == 0, "gas expires without banking time");

	State = {};
	Add(State, 3, {100, 100});
	Attacker(State, {100, 150});
	Gas.Pos = State.Enemies[0].Pos;
	Gas.Birth = 0;
	Gas.Next = 0.5;
	State.Rounds.push_back(Gas);
	Combat::Refresh(State);
	Run(State, 60);
	State.Towers.clear();
	Check(State.Enemies[0].TazerPenalty > 0 && State.Enemies[0].Slow == 0.5, "gas and shock do not stack");
	Run(State, 30);
	Check(State.Enemies[0].GasUntil == 0 && State.Enemies[0].Slow > 0.5 && State.Enemies[0].Slow < 0.9,
		"gas expiry exposes the remaining electric slow");
	Run(State, 30);
	Check(State.Enemies[0].Slow == 1, "electric expiry restores normal speed");
}

void CombatTests::LaserPriority()
{
	World State;
	Add(State, 1, {100, 100});
	Add(State, 1, {100, 180});
	Attacker(State, {185, 100});
	Combat::Refresh(State);
	State.Time = 0.98;
	Combat::Step(State, 0.98);
	Tower& Neighbor = State.Towers[1];
	Check(State.Towers[0].TargetId == 1 && Neighbor.TargetId < 0, "only the lead laser has a lock");

	// The second enemy enters after the last scan but before the first laser finishes reloading.
	Attacker(State, {185, 180});
	State.Time = 1;
	Combat::Step(State, 0.02);
	Check(State.Shots == 1 && Neighbor.Assists == 0 && Neighbor.TargetId < 0 && Neighbor.NextShot == 1 &&
			State.Enemies[0].Hp == 1e10 - 25,
		"new local target preserves the neighbor's ready shot without forcing an early scan");
	State.Time = 1.05;
	Combat::Step(State, 0.05);
	Check(Neighbor.TargetId == 2 && Neighbor.Shots == 1 && State.Enemies[1].Hp == 1e10 - 25,
		"neighbor fires at its own target on the next scan");

	// An existing lock includes both edges. A new target on either edge cannot be acquired.
	World Edge;
	Add(Edge, 1, {100, 100});
	Add(Edge, 1, {100, 180});
	Attacker(Edge, {185, 100});
	Attacker(Edge, {200, 180});
	Combat::Refresh(Edge);
	Tower& Laser = Edge.Towers[1];
	Laser.Arc = 90;
	Laser.Direction = 45;
	Laser.TargetId = 2;
	Edge.Time = 1;
	Combat::Step(Edge, 1);
	Check(Laser.Assists == 0 && Edge.Enemies[1].Hp == 1e10 - 25, "locked laser keeps its target on both edges");
	Laser.TargetId = -1;
	Edge.Enemies[1].Pos.X = 185;
	Edge.Time = 2;
	Combat::Step(Edge, 1);
	Check(Laser.Assists == 1, "an unlocked target on the firing arc edge allows a relay");
	Laser.Arc = 360;
	Edge.Enemies[1].Pos.X = 200;
	Edge.Time = 3;
	Combat::Step(Edge, 1);
	Check(Laser.Assists == 2, "an unlocked target on the range edge allows a relay");
	Laser.TargetId = 777;
	Edge.Enemies[1].Pos.X = 185;
	Edge.Time = 4;
	Combat::Step(Edge, 1);
	Check(Laser.Assists == 2 && Laser.TargetId == 2, "stale laser lock can be replaced by another local target");
	Edge.Enemies[1].Hp = 0;
	Edge.Time = 5;
	Combat::Step(Edge, 1);
	Check(Laser.Assists == 3, "a dead target does not prevent a relay");

	World Network;
	Add(Network, 1, {100, 100});
	Add(Network, 1, {100, 180});
	Add(Network, 1, {100, 260});
	Attacker(Network, {185, 100});
	Attacker(Network, {185, 260});
	Combat::Refresh(Network);
	Network.Time = 1;
	Combat::Step(Network, 1);
	Check(Network.Towers[1].Assists == 1 && Network.Towers[2].Assists == 0 &&
			Network.Enemies[0].Hp == 1e10 - 25 * 2.25 && Network.Enemies[1].Hp == 1e10 - 25,
		"recursive laser chain stops at a tower with its own target");
}

void CombatTests::Launchers()
{
	World State;
	Add(State, 0, {100, 100});
	Attacker(State, {180, 100});
	Combat::Refresh(State);
	Run(State, 40);
	Check(State.Rounds.empty(), "cannon waits for cooldown");
	Run(State, 1);
	Check(State.Rounds.size() == 1 && State.Rounds.front().Pos.X == 126, "26 px cannon muzzle");
	Run(State, 1);
	Check(std::abs(State.Rounds.front().Pos.X - 141) < 1e-6, "shell advances at 900 pixels per second");
	Check(State.Effects.empty(), "ordinary shell has no trail");

	State = {};
	Add(State, 2, {100, 100}, true);
	Combat::Refresh(State);
	constexpr double Ports[] = {90.95, 96.95, 102.95, 109.05};

	for (int Index = 0; Index < 4; ++Index)
	{
		while (State.Shots <= Index && State.Time < 4)
		{
			Run(State, 1);
		}

		Check(State.Shots == Index + 1, "reserve rocket fired");
		const World::Round& Shot = State.Rounds.back();

		if (Index == 0)
		{
			Check(Shot.LastMotion == 0 && Shot.Birth == State.Time, "rocket starts with a fresh simulation clock");
		}

		Check(State.Towers[0].LastMuzzle.X == Shot.Pos.X && State.Towers[0].LastMuzzle.Y == Shot.Pos.Y,
			"rocket flash starts at the active port");
		Check(Shot.Waiting && Shot.Radius == 80 && Shot.Blast == State.Towers[0].Damage * 0.5,
			"reserve rocket carries upgraded splash damage");
		Check(std::abs(Shot.Pos.X - 113.3) < 1e-6 && std::abs(Shot.Pos.Y - Ports[Index]) < 1e-6, "alternating ports");
	}

	State = {};
	Attacker(State, {0, 150});
	World::Round Missile;
	Missile.Type = World::Round::Kind::Rocket;
	Missile.Speed = 250;
	Missile.Target = 1;
	State.Rounds.push_back(Missile);
	Run(State, 1);
	const World::Round& Turned = State.Rounds.front();
	Check(std::abs(Turned.Pos.X - 250.0 / 60) < 0.06 && Turned.Pos.Y == 0 && std::abs(Turned.Angle - 4.5) < 1e-6,
		"rocket fixed step and turn limit");
	Check(State.Effects.size() == 1 && State.Effects[0].Type == 2 && State.Effects[0].To.X == 0 &&
			std::abs(State.Effects[0].End - State.Effects[0].Start - 1) < 1e-9,
		"distance based exhaust starts at launch");
	Run(State, 2);
	Check(
		State.Effects.size() == 2 && std::abs(State.Rounds.front().Angle - 13.5) < 1e-6, "exhaust every eight pixels");

	State = {};
	State.Rewards.push_back({{100, 100}, 0, 12});
	Run(State, 34);
	Check(State.Rewards.size() == 1, "cash text visible");
	Run(State, 1);
	Check(State.Rewards.empty(), "cash text expires at frame nineteen");
}

void CombatTests::Napalm()
{
	World State;
	Add(State, 2, {100, 100}, true);
	Add(State, 2, {140, 130}, true);
	Add(State, 0, {100, 140}, true);
	Add(State, 3, {60, 130}, true);
	Attacker(State, {246, 220});
	Combat::Refresh(State);
	State.Time = 2;
	Combat::Step(State, 1.0 / 60);
	Check(!State.Rounds.empty() && State.Rounds[0].Combo == 13, "napalm launch");
	World::Round Shot = State.Rounds[0];
	Check(Shot.Damage == 65000 && Shot.Blast == 2500000, "napalm incoming parameters");
	Shot.Pos = {220, 220};
	Shot.Angle = 0;
	State.Towers.clear();
	State.Effects.clear();
	State.Rounds = {Shot};
	State.Mods["Combo_napalm.napalm_jit"] = 0;
	// The rocket enters its eight pixel impact radius on step six.
	for (int Tick = 1; Tick <= 5; ++Tick)
	{
		Run(State, 1);
		Check(State.Enemies[0].Hp == 1e10 && State.Rounds.size() == 1, "napalm in flight");
		Check(std::abs(State.Rounds[0].Pos.X - (220 + 250.0 * Tick / 60)) < 1e-8, "napalm flight path");
	}

	Run(State, 1);
	const double Impact = State.Time;
	int Spent = 0;
	double Loss = 0;

	for (int Frame = 0; Frame <= 1200; ++Frame)
	{
		if (Frame > 0)
		{
			State.Time = Impact + Frame * 0.001;
			Combat::Step(State, 0.001);
		}

		const int Lit = std::min(16, 1 + Frame / 75);
		Spent = Frame < 60 ? 0 : std::min(16, 1 + (Frame - 60) / 75);
		Loss = 65000 + std::min(3, Spent) * 1000000;
		int Visible = 0;

		for (const Effect& Item : State.Effects)
		{
			if (Item.Type == 16 && Item.Start <= State.Time + 1e-9)
			{
				Check(Item.From.X == 246 + Visible * 15 && Item.From.Y == 220 && Item.Radius == 35 && Item.Grow == 0.06,
					"napalm blast geometry");
				++Visible;
			}
		}

		Check(Visible == Lit && static_cast<int>(State.Rounds.size()) == 16 - Spent, "napalm ignition and burn frame");
		Check(State.Enemies[0].Hp == 1e10 - Loss, "napalm cumulative damage at frame " + std::to_string(Frame));
	}

	Check(Loss == 3065000 && Spent == 16, "napalm trace total");
}

void CombatTests::NapalmMoving()
{
	// The moving enemy is sampled against every delayed pulse. Each landing
	// point belongs to the original launcher, even after its tower is sold.
	for (unsigned Seed : {0u, 2350u, 3197u, 4561u, 0xffffffffu})
	{
		World State;
		Tower& Gun = Add(State, 15, {200, 220});
		Gun.ComboId = 13;
		Attacker(State, {246, 220});
		Combat::Refresh(State);
		Gun.Damage = 65000;
		State.Seed = Seed;
		State.Time = 2;
		Combat::Step(State, 1.0 / 60);
		Check(State.Rounds.size() == 1 && State.Rounds.front().Combo == 13 && State.Rounds.front().LaunchIndex == 1,
			"moving napalm launch");
		const EventRandom Impact(Seed, Gun.Id, Gun.Combos);
		State.Rounds.front().Pos = {245, 220};
		State.Rounds.front().Angle = 0;
		State.Towers.clear();
		State.Effects.clear();
		State.Time += 1.0 / 60;
		Combat::Step(State, 1.0 / 60);
		Check(State.Rounds.size() == 16 && State.Enemies.front().Hp == 1e10 - 65000, "moving napalm detonation");
		const double Epoch = State.Time;
		int Hits = 0;
		int Lit = 0;
		Vec Flame;

		for (int Millisecond = 0; Millisecond <= 1200; ++Millisecond)
		{
			const Vec Target{246.0 + 0.124 * Millisecond, 220.0 + 0.008 * Millisecond};
			State.Enemies.front().Pos = Target;

			if (Millisecond > 0)
			{
				State.Time = Epoch + Millisecond * 0.001;
				Combat::Step(State, 0.001);
			}

			if (Millisecond % 75 == 0 && Lit < 16)
			{
				const double X = std::floor(30 * Impact.Draw(RandomUse::NapalmX, Lit + 1) - 14.5);
				const double Y = std::floor(30 * Impact.Draw(RandomUse::NapalmY, Lit + 1) - 14.5);
				Flame = {246.0 + 15 * Lit + X, 220.0 + Y};
				const Effect& Fire = State.Effects.back();
				Check(Fire.Type == 16 && Fire.Start == State.Time && Fire.From.X == Flame.X && Fire.From.Y == Flame.Y,
					"moving napalm ignition");
				++Lit;
			}

			if (Millisecond % 75 == 60 && std::hypot(Target.X - Flame.X, Target.Y - Flame.Y) <= 35)
			{
				++Hits;
			}

			Check(State.Seed == Seed && State.Enemies.front().Hp == 1e10 - 65000 - Hits * 1000000,
				"moving napalm damage at millisecond " + std::to_string(Millisecond));
		}

		Check(Hits > 0 && Hits < Lit && Lit == 16 && State.Rounds.empty(), "moving napalm final trace");
	}
}

void CombatTests::Payloads()
{
	World State;
	Add(State, 2, {100, 100}, true);
	Add(State, 2, {140, 130}, true);
	Add(State, 0, {100, 140}, true);
	Add(State, 3, {60, 130}, true);
	Attacker(State, {300, 100});
	Combat::Refresh(State);
	State.Time = 2;
	Combat::Step(State, 1.0 / 60);
	Check(!State.Rounds.empty() && State.Rounds[0].Combo == 13 && State.Towers[0].Shots == 0, "napalm count");
	Check(State.Rounds[0].Damage == 65000 && State.Rounds[0].Radius == 35, "napalm direct damage and tiny radius");

	State.Towers.clear();
	State.Rounds.resize(1);
	State.Rounds[0].Pos = State.Enemies.front().Pos;
	State.Mods = {{"Combo_napalm.napalm_quantity", 2}, {"Combo_napalm.napalm_jit", 0}};
	Run(State, 4);
	Check(State.Rounds.size() == 2 && State.Rounds[0].Damage == 1000000 &&
			State.Rounds[1].Type == World::Round::Kind::Ignition &&
			std::abs(State.Rounds[1].Birth - State.Rounds[0].Birth - 0.075) < 1e-6,
		"napalm child damage and ignition spacing");
	Check(State.Effects.back().Grow == 0.06 && State.Effects.back().Start == State.Rounds.front().Birth,
		"napalm expansion time excludes ignition delay");

	State = {};
	Attacker(State, {120, 100});
	World::Round Mine;
	Mine.Type = World::Round::Kind::Mine;
	Mine.Goal = {100, 100};
	Mine.Next = 1.05;
	Mine.Radius = 50;
	Mine.Blast = 800;
	State.Rounds.push_back(Mine);
	Run(State, 62);
	Check(State.Rounds.size() == 1 && State.Rounds[0].Type == World::Round::Kind::Mine, "mine waits for poll");
	Run(State, 1);
	Check(State.Rounds.size() == 1 && State.Rounds[0].Type == World::Round::Kind::Blast, "mine poll at 1050 ms");
	Run(State, 5);
	Check(State.Enemies[0].Hp == 1e10 - 800, "mine blast only");

	State = {};
	Attacker(State, {112, 100});
	Attacker(State, {51, 100});
	World::Round Cluster;
	Cluster.Type = World::Round::Kind::Cluster;
	Cluster.Pos = {100, 100};
	Cluster.Target = 1;
	Cluster.Speed = 750;
	Cluster.Radius = 50;
	Cluster.Blast = 800;
	Cluster.Damage = 500;
	State.Rounds.push_back(Cluster);
	Run(State, 7);
	Check(State.Enemies[0].Hp == 1e10 - 1300 && State.Enemies[1].Hp == 1e10 - 800, "cluster overshoot position");

	State = {};
	Attacker(State, {102, 100});
	State.Rounds.push_back(Cluster);
	Run(State, 7);
	Check(State.Enemies[0].Hp == 1e10 - 1300, "cluster close hit and blast each apply once");
	State = {};
	State.Rounds.push_back(Cluster);
	Run(State, 2);
	Check(State.Rounds[0].Type == World::Round::Kind::Blast, "cluster explodes on target loss");

	State = {};
	Add(State, 14, {100, 100});
	Attacker(State, {200, 100});
	Attacker(State, {112, 110});
	Attacker(State, {112, 115});
	State.Towers[0].TargetId = 1;
	Combat::Refresh(State);
	Run(State, 135);
	Check(State.Enemies[1].Hp == 1e10 - 4000000 && State.Enemies[2].Hp == 1e10, "rounded rail beam caps");
}

void CombatTests::Rail()
{
	// Compact representation of the recorded AS2 masks. Every sweep starts with a run of hits.
	// A few cap traces also have a second run when crossing a pixel corner.
	struct Sweep
	{
		double Angle;
		Vec Origin;
		int Prefix[9];
		int RightBegin = 0;
		int RightEnd = 0;
		int LeftBegin = 0;
		int LeftEnd = 0;
	};

	static constexpr Sweep Traces[] = {{0, {100, 100}, {30, 51, 26, 26, 30, 51, 30, 51, 30}},
		{90, {100, 100}, {51, 30, 45, 26, 30, 51, 30, 51, 30}},
		{180, {100, 100}, {51, 30, 45, 45, 51, 30, 51, 30, 51}},
		{-90, {100, 100}, {30, 51, 45, 45, 51, 30, 51, 30, 51}},
		{45, {100, 100}, {51, 41, 26, 16, 41, 41, 46, 46, 32}, 44, 46},
		{-45, {100, 100}, {22, 41, 27, 46, 32, 57, 46, 46, 41}},
		{30, {100, 100}, {43, 36, 34, 31, 43, 43, 46, 45, 37}, 52, 53},
		{37, {100, 100}, {27, 35, 39, 23, 50, 32, 35, 48, 38}},
		{120, {100, 100}, {62, 36, 53, 31, 43, 23, 46, 32, 45}, 52, 53},
		{0, {100.25, 100.65}, {35, 46, 13, 32, 38, 43, 38, 43, 38}},
		{0, {256, 240}, {30, 51, 26, 26, 30, 51, 30, 51, 30}},
		{45, {100.25, 100.65}, {39, 34, 33, 27, 40, 52, 34, 45, 39}},
		{15, {310, 200}, {43, 38, 11, 18, 27, 41, 35, 33, 25}, 28, 38},
		{60, {310.35, 200.15}, {33, 33, 60, 15, 32, 49, 28, 38, 30}},
		{137, {310.7, 200.3}, {45, 34, 36, 40, 53, 25, 41, 47, 40}},
		{-63, {311.05, 200.45}, {23, 46, 26, 47, 23, 42, 27, 41, 33}},
		{-135, {311.4, 200.6}, {35, 28, 44, 33, 47, 40, 63, 29, 58}},
		// Independent probes collected after freezing the stroke geometry.
		{7, {225, 190}, {33, 49, 32, 17, 30, 57, 16, 49, 40}, 51, 57},
		{24, {230.35, 193.15}, {30, 35, 29, 42, 27, 62, 31, 49, 33}},
		{58, {235.7, 196.3}, {37, 42, 40, 13, 33, 39, 33, 49, 20}},
		{96, {241.05, 199.45}, {42, 22, 39, 34, 44, 42, 32, 54, 32}},
		{149, {246.4, 202.6}, {39, 45, 63, 33, 50, 24, 56, 40, 46}},
		{-16, {251.75, 205.75}, {40, 50, 17, 45, 23, 49, 32, 39, 32}},
		{-71, {257.1, 208.9}, {34, 52, 36, 40, 21, 61, 41, 44, 44}},
		{-156, {262.45, 212.05}, {37, 29, 38, 48, 53, 37, 45, 29, 46}},
		// Fresh fractional angles recorded after freezing the revised curve sampler.
		{12.375, {143.85, 164.65}, {36, 42, 23, 37, 38, 40, 17, 42, 30}},
		{33.625, {152.5, 169.5}, {36, 40, 45, 24, 40, 58, 25, 53, 17}},
		{69.75, {161.15, 174.35}, {42, 41, 41, 16, 50, 41, 32, 47, 26}},
		{101.125, {169.8, 179.2}, {42, 32, 44, 35, 47, 28, 37, 35, 41}},
		{137.375, {178.45, 184.05}, {50, 42, 58, 32, 54, 42, 51, 40, 46}},
		{163.25, {187.1, 188.9}, {47, 33, 49, 27, 46, 34, 39, 35, 53}},
		{-18.125, {195.75, 193.75}, {45, 50, 31, 42, 37, 43, 36, 45, 35}},
		{-47.625, {204.4, 198.6}, {23, 53, 8, 32, 20, 53, 35, 46, 48}, 37, 57, 25, 39},
		{-78.5, {213.05, 203.45}, {30, 50, 16, 62, 18, 58, 43, 40, 35}},
		{-102.875, {221.7, 208.3}, {34, 40, 31, 37, 33, 49, 33, 49, 38}},
		{-133.25, {230.35, 213.15}, {55, 29, 19, 45, 42, 34, 47, 41, 47}},
		{-165.875, {239, 218}, {44, 47, 46, 27, 55, 31, 45, 39, 50}},
		// RotationBlind0, sampled after freezing the quarter-degree control interpolation.
		{16.3125, {185.95, 202.05}, {45, 47, 19, 57, 24, 49, 18, 55, 29}},
		{153.8125, {191.6, 205.6}, {39, 36, 53, 48, 63, 15, 57, 26, 47}, 0, 0, 71, 76},
		{-68.6875, {197.25, 209.15}, {34, 54, 49, 26, 25, 50, 42, 49, 51}, 36, 49},
		{68.8125, {202.9, 212.7}, {50, 41, 32, 36, 37, 36, 40, 48, 41}, 0, 0, 40, 53},
		{-153.6875, {208.55, 216.25}, {42, 50, 24, 47, 52, 33, 48, 37, 39}},
		{-16.125, {214.2, 219.8}, {30, 52, 16, 43, 26, 68, 29, 43, 29}},
		{121.375, {219.85, 223.35}, {52, 34, 46, 32, 44, 33, 40, 38, 34}},
		{-101.125, {225.5, 226.9}, {41, 34, 43, 44, 34, 41, 46, 31, 41}},
		{36.375, {231.15, 230.45}, {42, 31, 31, 34, 32, 44, 42, 46, 20}},
		{173.875, {236.8, 234}, {38, 31, 54, 60, 45, 40, 53, 32, 53}},
		{-48.625, {242.45, 237.55}, {32, 40, 10, 23, 34, 42, 31, 45, 42}, 0, 0, 14, 39},
		{88.875, {248.1, 241.1}, {52, 33, 41, 27, 52, 29, 48, 33, 46}},
		{-133.625, {253.75, 244.65}, {51, 28, 35, 32, 38, 33, 58, 35, 45}},
		{3.9375, {259.4, 248.2}, {39, 46, 44, 47, 31, 52, 30, 52, 31}},
		{141.4375, {265.05, 251.75}, {37, 46, 54, 37, 38, 35, 42, 34, 52}},
		{-81.0625, {270.7, 255.3}, {30, 40, 41, 32, 31, 60, 44, 47, 46}, 38, 53},
		// ArcSingle0 through ArcSingle15, recorded after freezing the tangent split.
		{-177.41015625, {171.35, 149.05}, {44, 36, 60, 60, 62, 20, 44, 38, 38}},
		{-39.90234375, {176, 155.5}, {43, 37, 21, 44, 10, 54, 24, 42, 39}},
		{97.60546875, {180.65, 161.95}, {53, 33, 41, 38, 42, 27, 36, 52, 24}},
		{-124.88671875, {185.3, 168.4}, {34, 28, 36, 32, 54, 30, 45, 42, 48}},
		{12.62109375, {189.95, 174.85}, {38, 36, 28, 36, 26, 53, 38, 45, 31}},
		{150.12890625, {194.6, 181.3}, {34, 40, 60, 43, 58, 27, 54, 36, 32}},
		{-72.36328125, {199.25, 187.75}, {35, 51, 24, 49, 39, 39, 38, 40, 51}},
		{65.14453125, {203.9, 194.2}, {40, 38, 42, 16, 47, 40, 48, 47, 29}},
		{-157.34765625, {208.55, 200.65}, {51, 42, 41, 30, 65, 40, 48, 34, 43}, 52, 53},
		{-19.83984375, {213.2, 207.1}, {37, 40, 16, 50, 10, 59, 27, 42, 41}, 0, 0, 35, 38},
		{117.66796875, {217.85, 213.55}, {56, 45, 52, 36, 45, 45, 34, 39, 34}, 52, 57},
		{-104.82421875, {222.5, 220}, {44, 43, 6, 47, 25, 42, 37, 30, 39}, 0, 0, 10, 28},
		{32.68359375, {227.15, 226.45}, {35, 50, 36, 36, 23, 57, 26, 42, 23}},
		{170.19140625, {231.8, 232.9}, {40, 36, 55, 45, 55, 38, 48, 45, 40}},
		{-52.30078125, {236.45, 239.35}, {30, 55, 46, 42, 18, 57, 38, 48, 40}},
		{85.20703125, {241.1, 245.8}, {48, 40, 42, 3, 60, 24, 45, 39, 37}},
		// NormalBlind0 through NormalBlind3, recorded after freezing the half-pixel axis.
		{-137.775390625, {211.65, 164.5}, {43, 37, 36, 49, 39, 29, 36, 30, 50}},
		{11.3408203125, {214.3, 171.65}, {43, 45, 37, 40, 33, 45, 35, 40, 47}},
		{160.4580078125, {216.95, 178.8}, {34, 41, 56, 37, 59, 29, 39, 26, 50}},
		{-50.4248046875, {219.6, 185.95}, {44, 49, 26, 35, 36, 51, 35, 36, 44}},
		{98.6923828125, {222.25, 193.1}, {56, 20, 39, 28, 38, 33, 39, 51, 39}},
		{-112.19140625, {224.9, 200.25}, {36, 39, 34, 61, 37, 42, 42, 38, 40}},
		{36.92578125, {227.55, 207.4}, {37, 53, 44, 35, 41, 40, 35, 47, 26}},
		{-173.95703125, {230.2, 214.55}, {50, 38, 48, 51, 53, 32, 55, 30, 49}},
		{-24.8408203125, {232.85, 221.7}, {44, 35, 29, 31, 17, 62, 35, 40, 34}},
		{124.2763671875, {235.5, 228.85}, {35, 28, 56, 35, 43, 34, 43, 38, 33}},
		{-86.6064453125, {238.15, 236}, {31, 44, 21, 40, 30, 53, 36, 46, 43}},
		{62.509765625, {240.8, 243.15}, {43, 46, 31, 23, 34, 44, 37, 47, 39}},
		{-148.373046875, {243.45, 250.3}, {42, 31, 53, 35, 47, 32, 37, 44, 38}, 46, 57},
		{0.744140625, {246.1, 257.45}, {53, 51, 41, 40, 37, 45, 45, 55, 48}},
		{149.8603515625, {248.75, 264.6}, {52, 33, 65, 52, 63, 26, 57, 33, 36}},
		{-61.0224609375, {251.4, 271.75}, {46, 50, 14, 47, 22, 42, 54, 36, 54}},
		{88.0947265625, {254.05, 278.9}, {48, 44, 36, 35, 38, 43, 31, 51, 29}},
		{-122.7890625, {256.7, 286.05}, {33, 44, 30, 48, 63, 21, 56, 33, 45}},
		{26.328125, {259.35, 293.2}, {39, 31, 43, 33, 21, 43, 37, 47, 23}, 43, 54},
		{175.4453125, {262, 300.35}, {53, 49, 50, 66, 58, 26, 53, 30, 48}},
		// Additional sweeps of the four normals that disagreed in the development grid.
		{115, {300.25, 250.25}, {54, 28, 41, 43, 48, 27, 47, 41, 39}},
		{335, {300.25, 250.75}, {31, 51, 28, 50, 39, 36, 37, 38, 40}},
		{9, {300.25, 250.5}, {39, 52, 27, 37, 32, 59, 38, 52, 30}},
		{81, {300.25, 250.5}, {44, 47, 46, 35, 53, 38, 47, 44, 36}}};
	static constexpr Vec Centers[] = {
		{-20, 0}, {920, 0}, {-15, 13.25}, {915, 13.25}, {100, 20}, {100, -20}, {450, 20}, {450, -20}, {900, 20}};
	static constexpr int Left[] = {-22,
		-3,
		-7,
		-9,
		-11,
		-12,
		-13,
		-14,
		-15,
		-16,
		-16,
		-17,
		-17,
		-18,
		-19,
		-19,
		-19,
		-19,
		-19,
		-19,
		-19,
		-19,
		-19,
		-19,
		-19,
		-19,
		-19,
		-19,
		-18,
		-17,
		-17,
		-16,
		-16,
		-15,
		-14,
		-13,
		-12,
		-11,
		-9,
		-7,
		-4,
		-22,
		-22};
	static constexpr int Right[] = {-22,
		3,
		7,
		9,
		11,
		12,
		13,
		14,
		15,
		16,
		17,
		17,
		18,
		18,
		19,
		19,
		19,
		19,
		19,
		19,
		19,
		20,
		19,
		19,
		19,
		19,
		19,
		19,
		18,
		18,
		17,
		17,
		16,
		15,
		14,
		14,
		13,
		11,
		9,
		8,
		4,
		-22,
		-22};
	// The grid is set 2 and has no sweep entries of its own.
	static constexpr int FirstTrace[] = {0, 12, 17, 17, 25, 37, 53, 69, 89};
	static constexpr int ExpectedCounts[] = {8748, 3645, 1849, 5832, 8748, 11664, 11664, 14580, 2916};
	static_assert(std::size(FirstTrace) == std::size(ExpectedCounts));
	constexpr int SetCount = static_cast<int>(std::size(FirstTrace));
	constexpr int TraceCount = static_cast<int>(std::size(Traces));
	int Original[SetCount]{};
	int Previous[SetCount]{};
	int Updated[SetCount]{};
	int Counts[SetCount]{};

	for (int Case = 0; Case <= TraceCount; ++Case)
	{
		// The horizontal cap grid is replayed separately after the last sweep.
		int Set = Case == TraceCount ? 2 : 0;

		while (Case < TraceCount && Set + 1 < SetCount && Case >= FirstTrace[Set + 1])
		{
			++Set;
		}

		const Sweep& Trace = Traces[Set == 2 ? 0 : Case];
		const double Rad = Trace.Angle * std::numbers::pi / 180;
		const double C = std::cos(Rad);
		const double S = std::sin(Rad);
		World State;
		World::Round Beam;
		Beam.Type = World::Round::Kind::Rail;
		Beam.Angle = Trace.Angle;
		Beam.Pos = Trace.Origin;
		Beam.Next = 0.032;
		Beam.Damage = 4000000;
		State.Rounds.push_back(Beam);
		std::vector<bool> Expected;

		if (Set == 2)
		{
			for (int Y = -21; Y <= 21; ++Y)
			{
				for (int X = -21; X <= 21; ++X)
				{
					Attacker(State, {100.0 + X + (X > 0 ? 900 : 0), 100.0 + Y});
					Expected.push_back(X >= Left[Y + 21] && X <= Right[Y + 21]);
				}
			}
		}
		else
		{
			for (int Axis = 0; Axis < 9; ++Axis)
			{
				const Vec Center = Centers[Axis];

				for (int Bit = 0; Bit < 81; ++Bit)
				{
					const double Step = (Bit - 40) / 20.0;
					const double Along = Center.X + (Axis == 0 ? -Step : Axis == 1 ? Step : 0);
					const double Across = Center.Y + (Axis < 2 ? 0 : Center.Y < 0 ? -Step : Step);
					const Vec Point{Trace.Origin.X + Along * C - Across * S, Trace.Origin.Y + Along * S + Across * C};
					Attacker(State, Point);
					Expected.push_back(Bit < Trace.Prefix[Axis] ||
						(Axis == 3 && Bit >= Trace.RightBegin && Bit < Trace.RightEnd) ||
						(Axis == 2 && Bit >= Trace.LeftBegin && Bit < Trace.LeftEnd));
				}
			}
		}

		State.Time = 0.032;
		Combat::Step(State, State.Time);

		if (Case == 0)
		{
			Check(State.Enemies[4 * 81 + 39].Hp == 1e10, "rail at (100,19.95) misses");
			Check(State.Enemies[81 + 41].Hp == 1e10 - Beam.Damage, "rail at (920.05,0) hits");
		}

		for (std::size_t Index = 0; Index < State.Enemies.size(); ++Index)
		{
			const Enemy& Unit = State.Enemies[Index];
			const double X = Unit.Pos.X - Trace.Origin.X;
			const double Y = Unit.Pos.Y - Trace.Origin.Y;
			const double Along = X * C + Y * S;
			const double Across = X * S - Y * C;
			const double Beyond = Along < 0 ? Along : Along > 900 ? Along - 900 : 0;
			const bool Before = Beyond * Beyond + Across * Across <= 400;
			Original[Set] += Before == Expected[Index];
			const double PixelX = std::nearbyint(std::trunc(Unit.Pos.X * 20) / 20) - Trace.Origin.X - 0.025;
			const double PixelY = std::nearbyint(std::trunc(Unit.Pos.Y * 20) / 20) - Trace.Origin.Y + 0.5;
			const double PixelAlong = PixelX * C + PixelY * S;
			const double PixelAcross = PixelX * S - PixelY * C;
			const double PixelBeyond = PixelAlong < 0 ? PixelAlong : PixelAlong > 900 ? PixelAlong - 900 : 0;
			const bool Prior = PixelBeyond * PixelBeyond + PixelAcross * PixelAcross <= 400;
			Previous[Set] += Prior == Expected[Index];
			Updated[Set] += (Unit.Hp < 1e10) == Expected[Index];
			++Counts[Set];
		}
	}

	for (int Set = 0; Set < SetCount; ++Set)
	{
		std::cout << "Rail set " << Set << " " << Original[Set] << " -> " << Previous[Set] << " -> " << Updated[Set]
				  << " / " << Counts[Set] << '\n';
		Check(Updated[Set] > Original[Set] && Updated[Set] > Previous[Set] && Counts[Set] == ExpectedCounts[Set] &&
				Updated[Set] == Counts[Set],
			"rail agreement regression");
	}
}

void CombatTests::RocketSplash()
{
	World State;
	Add(State, 2, {100, 100});
	Attacker(State, {180, 100});
	Attacker(State, {231, 100}).Hp = 20;
	Attacker(State, {180, 180});
	Attacker(State, {239, 159});
	Combat::Refresh(State);
	Run(State, 75);
	Check(State.Rounds.size() == 1 && State.Rounds[0].Type == RoundKind::Rocket, "ordinary rocket launched");

	for (int Tick = 0; Tick < 40 && !State.Rounds.empty() && State.Rounds[0].Type == RoundKind::Rocket; ++Tick)
	{
		Run(State, 1);
	}

	Check(State.Rounds.size() == 1 && State.Rounds[0].Type == RoundKind::Blast && State.Enemies[0].Hp == 1e10 - 50,
		"ordinary rocket applies direct damage on contact");
	Check(!State.Effects.empty() && State.Effects.back().Type == 16 && State.Effects.back().Radius == 80 &&
			State.Effects.back().From.X == 180 && State.Effects.back().From.Y == 100,
		"visible blast expands from the target");
	Run(State, 4);
	Check(State.Enemies[1].Hp == 20, "splash waits for blast expansion");
	Run(State, 1);
	Check(State.Rounds.empty() && State.Enemies[0].Hp == 1e10 - 50, "main target takes direct damage only");
	Check(State.Enemies[1].Hp == -5 && State.Towers[0].Kills == 1, "splash reaches a normally spaced neighbor");
	Check(State.Enemies[2].Hp == 1e10 - 25 && State.Enemies[3].Hp == 1e10, "splash has an inclusive circular edge");
}

void CombatTests::SpecialWeapons()
{
	World State;
	Add(State, 1, {250, 70});
	Add(State, 1, {160, 70});
	Add(State, 1, {70, 70});
	Attacker(State, {300, 70});
	Combat::Refresh(State);
	Run(State, 70);
	Check(State.Shots == 3 && State.Enemies[0].Hp == 1e10 - 25 * (1 + 1.25 + 1.25 * 1.25), "laser chain");

	State = {};
	Add(State, 2, {100, 100}, true);
	Combat::Refresh(State);
	Run(State, 180);
	Check(State.Rounds.size() == 4, "rocket reserve limit");
	Attacker(State, {200, 100});
	Run(State, 90);
	Check(State.Enemies[0].Hp < 1e10, "homing rockets");

	State = {};
	Add(State, 3, {100, 100}, true);
	Attacker(State, {120, 100});
	Combat::Refresh(State);
	Run(State, 32);
	const double Slow = State.Enemies[0].Slow;
	State.Towers.front().Enabled = false;
	Run(State, 65);
	Check(Slow < 1 && State.Enemies[0].Slow > Slow, "tazer and recovery");

	State = {};
	Add(State, 14, {100, 100});
	Attacker(State, {160, 100});
	Attacker(State, {220, 100});
	Attacker(State, {240, 130});
	Combat::Refresh(State);
	Run(State, 135);
	Check(State.Enemies[0].Hp == 1e10 - 4000000 && State.Enemies[1].Hp == State.Enemies[0].Hp &&
			State.Enemies[2].Hp == 1e10,
		"railgun penetration");

	State = {};
	Add(State, 13, {100, 100});
	Add(State, 1, {0, 100});
	Attacker(State, {200, 100});
	Combat::Refresh(State);
	Run(State, 359);
	Check(State.Towers.front().Shots == 0 && State.Towers.front().NextShot == 6, "fusion waits for its charge");
	Run(State, 1);
	Check(State.Towers.front().Shots == 1 && std::abs(State.Towers.front().NextShot - 12) < 1e-8,
		"fusion fires on the charge deadline");
	Check(State.Enemies[0].Hp < 1e10 - 1000000, "fusion storage");

	State = {};
	Add(State, 11, {200, 100});
	Add(State, 0, {0, 100});
	Attacker(State, {260, 100});
	Combat::Refresh(State);
	Check(Combat::Join(State, 1, 2), "targeter link");
	Run(State, 80);
	Check(State.Enemies[0].Hp < 1e10, "targeter delegation");
}

void CombatTests::StableExpiry()
{
	World State;
	State.Time = FloatingReward::Lifetime;

	for (int Id : {1, 2, 3, 4, 5})
	{
		const double Start = Id % 2 == 0 ? 0.0 : 0.25;
		State.Rewards.push_back({{}, Start, Id});
		State.Effects.push_back({{}, {}, Id, Start, Start + FloatingReward::Lifetime});
	}

	Combat::Step(State, 1.0 / 60);
	Check(State.Effects.size() == 3 && State.Rewards.size() == 3, "expiry at exact deadline");

	for (int I = 0; I < 3; ++I)
	{
		Check(State.Effects[I].Type == 2 * I + 1 && State.Rewards[I].Amount == 2 * I + 1, "stable expiry order");
	}

	State.Time += 0.25;
	Combat::Step(State, 1.0 / 60);
	Check(State.Effects.empty() && State.Rewards.empty(), "last effects and rewards expire together");
}

void CombatTests::Tazer()
{
	World State;
	Add(State, 3, {100, 100});
	Attacker(State, {100, 150}).Speed = 80;
	Combat::Refresh(State);
	Run(State, 60);
	Check(State.Towers[0].Angle == 0 && State.Towers[0].Shots == 1, "tazer fires sideways without turning");
	const double First = State.Enemies[0].Slow;
	Check(std::abs(First * 80 - 58.7) < 1e-6, "tazer combines percentage, poison and charge");
	State.Towers[0].Charge = 90;
	Run(State, 60);
	Check(State.Shots == 2 && State.Enemies[0].Slow == First && std::abs(State.Enemies[0].TazerUntil - 3) < 1e-8,
		"an exact-deadline hit with different charge refreshes only the timer");
	Run(State, 180);
	Check(State.Shots == 5 && State.Enemies[0].Slow == First, "sustained fire never stacks");
	State.Towers[0].Enabled = false;
	Run(State, 59);
	Check(State.Enemies[0].Slow == First, "the last shot holds its full duration");
	Run(State, 1);
	Check(State.Enemies[0].Slow == 1 && State.Enemies[0].TazerUntil == 0, "full speed at expiry");

	State = {};
	State.Mods["TurretYellow.weapon_rate"] = 120;
	Add(State, 3, {100, 100});
	Add(State, 3, {110, 100}).Charge = 90;
	Attacker(State, {100, 150}).Speed = 80;
	Combat::Refresh(State);
	Run(State, 30);
	const double Pair = State.Enemies.front().Slow;
	Check(State.Shots == 2 && std::abs(Pair * 80 - 58.85) < 1e-6, "simultaneous towers apply one slow");
	Run(State, 30);
	Check(State.Shots == 4 && State.Enemies[0].Slow == Pair && std::abs(State.Enemies[0].TazerUntil - 2) < 1e-8,
		"half-second refresh is measured from the last impact");
	State.Towers.clear();
	Run(State, 59);
	Check(State.Enemies[0].Slow == Pair, "the original deadline does not clear a refreshed effect");
	Run(State, 1);
	Check(State.Enemies[0].Slow == 1, "multiple hits do not bank extra time");

	State = {};
	State.Mods["TurretYellow.weapon_poison"] = 100;
	Add(State, 3, {100, 100});
	Attacker(State, {100, 150}).Speed = 80;
	Combat::Refresh(State);
	Run(State, 60);
	Check(State.Enemies[0].Slow * 80 == 5, "a strong single hit respects the speed floor");

	State = {};
	State.Mods["TurretYellow.weapon_poison"] = 0;
	Add(State, 3, {100, 100}).Upgrades[0] = 1;
	Attacker(State, {100, 150});
	Combat::Refresh(State);
	Run(State, 70);
	Check(State.Enemies[0].Hp < 1e10 && State.Enemies[0].Slow == 1, "disabled tazer slow stays off after upgrade");

	State = {};
	Add(State, 11, {150, 100});
	Add(State, 3, {100, 200});
	Attacker(State, {220, 100});
	Combat::Refresh(State);
	Check(Combat::Join(State, 1, 2), "targeter links tazer");
	Run(State, 65);
	Check(State.Towers[1].Shots == 1 && State.Towers[1].Angle == 0, "targeter fires tazer without turning it");

	State = {};
	Add(State, 13, {150, 100});
	Add(State, 3, {100, 200});
	Combat::Refresh(State);
	Run(State, 65);
	Check(State.Towers[0].Charges == 1 && State.Towers[1].Angle == 0, "fusion charges without turning tazer");
}

void CombatTests::TurnCadence()
{
	for (const bool Reacquire : {false, true})
	{
		World State;
		State.Mods["TurretBlue.weapon_rate"] = 240;
		State.Mods["TurretBlue.weapon_rotate"] = 1;
		Tower& Gun = Add(State, 0, {100, 100});
		Gun.Reacquire = Reacquire;
		Attacker(State, {100, 160});
		Attacker(State, {100, 40});
		Combat::Refresh(State);

		for (int Shot = 1; Shot <= 12; ++Shot)
		{
			const bool South = Shot % 2 == 1;
			State.Enemies[0].Pos.Y = South ? 160 : 260;
			State.Enemies[1].Pos.Y = South ? -60 : 40;
			Run(State, 14);
			Check(Gun.Shots == Shot - 1, "turning never fires before reload");
			const double Bearing = South ? 90 : -90;
			Check(std::abs(Combat::FacingAt(Gun, Gun.NextShot) - Bearing) < 1e-8, "turn ends at reload");
			Run(State, 1);
			Check(Gun.Shots == Shot && std::abs(Gun.LastShot - Shot * 0.25) < 1e-8, "turning never skips a shot");
			Check(Gun.FireAngle == Bearing && !State.Rounds.empty() && State.Rounds.back().Angle == Bearing,
				"muzzle matches alternating target");
		}
	}
}

Tower& CombatTests::Add(World& State, int Type, Vec Pos, bool Max)
{
	Tower Gun;
	Gun.Type = Type;
	Gun.Id = static_cast<int>(State.Towers.size()) + 1;
	Gun.Pos = Pos;
	Gun.Paid = Combat::Price(State, Type);

	if (Max)
	{
		for (int Axis = 0; Axis < 3; ++Axis)
		{
			while (Combat::UpgradeCost(State, Gun, Axis) >= 0)
			{
				++Gun.Upgrades[Axis];
			}
		}
	}

	State.Towers.push_back(Gun);
	return State.Towers.back();
}

Enemy& CombatTests::Attacker(World& State, Vec Pos)
{
	Enemy Unit;
	Unit.Id = static_cast<int>(State.Enemies.size()) + 1;
	Unit.Pos = Pos;
	Unit.Hp = 1e10;
	Unit.MaxHp = Unit.Hp;
	State.Enemies.push_back(Unit);
	return State.Enemies.back();
}

void CombatTests::Check(bool Condition, const std::string& Message)
{
	if (!Condition)
	{
		throw std::runtime_error(Message);
	}
}

void CombatTests::Run(World& State, int Ticks)
{
	for (int Index = 0; Index < Ticks; ++Index)
	{
		State.Time += 1.0 / 60;
		Combat::Step(State, 1.0 / 60);
	}
}

int TestSuites::RunCombat()
{
	try
	{
		CombatTests::CannonEdge();
		CombatTests::Catalog();
		CombatTests::Aiming();
		CombatTests::BlackHole();
		CombatTests::Chain();
		CombatTests::Combinations();
		CombatTests::Edges();
		CombatTests::Impacts();
		CombatTests::LaserPriority();
		CombatTests::Launchers();
		CombatTests::Napalm();
		CombatTests::NapalmMoving();
		CombatTests::Payloads();
		CombatTests::Rail();
		CombatTests::RocketSplash();
		CombatTests::SpecialWeapons();
		CombatTests::StableExpiry();
		CombatTests::Tazer();
		CombatTests::TurnCadence();
		std::cout
			<< "Verified turret costs, upgrades, eight targeting modes, twenty combinations and special weapons.\n";
		return 0;
	}
	catch (const std::exception& Error)
	{
		std::cerr << Error.what() << '\n';
		return 1;
	}
}
