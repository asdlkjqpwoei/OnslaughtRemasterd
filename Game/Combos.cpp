#include "Combat.h"
#include "Catalog.h"
#include "Settings.h"
#include "Random.h"
#include "FrameClock.h"
#include <algorithm>
#include <cmath>

const std::array<Recipe, 20>& Combat::Recipes()
{
	return Catalog::Get().Recipes;
}

bool Combat::Fuse(World& State, int TowerId, int Color)
{
	Tower* Gun = FindTower(State, TowerId);

	if (!Gun || Gun->Type != 15 || Gun->ComboId >= 0 || !Gun->Enabled || Color < -1 || Color > 3)
	{
		return false;
	}

	Group Parts;
	const int Id = Gather(State, *Gun, Color, Parts);

	if (Id < 0)
	{
		return false;
	}

	Gun->ComboId = Id;
	Gun->NextCombo = State.Time + Settings::Get().MergeDelay;
	std::vector<int> Spent;

	for (Tower* Part : Parts)
	{
		Spent.push_back(Part->Id);
		Gun->Paid += Part->Paid;
		State.Effects.push_back({Part->Pos, Gun->Pos, 19, State.Time, Gun->NextCombo, 0, -1, 0, Part->Type});
	}

	std::size_t Index = 0;

	for (const Tower& Item : State.Towers)
	{
		if (std::find(Spent.begin(), Spent.end(), Item.Id) == Spent.end())
		{
			State.Towers[Index++] = Item;
		}
	}

	State.Towers.resize(Index);
	Refresh(State);
	return true;
}

bool Combat::Combo(World& State, Tower& Gun, Enemy& Target)
{
	if (Gun.NextCombo > State.Time + FrameClock::Precision() || (!Gun.ComboReady && Gun.Type != 15))
	{
		return false;
	}

	Group Parts;
	const int Id = Gun.Type == 15 ? Gun.ComboId : Gather(State, Gun, Gun.Type, Parts);

	if (Id < 0 || Id >= static_cast<int>(Recipes().size()))
	{
		return false;
	}

	const Recipe& Data = Recipes()[Id];
	const double Cooldown = Mod(State, "Combo_" + Data.Key + ".recharge", Data.Recharge * 1000) * 0.001;
	Gun.NextCombo = State.Time + Cooldown;
	++Gun.Combos;
	++State.Combos;
	double Bonus = 0;
	Tower* Emitter = (Id == Bfg || Id == RocketBfg) && Gun.Type == 1 ? &Gun : nullptr;

	for (Tower* Part : Parts)
	{
		Part->NextCombo = Gun.NextCombo;
		++Part->Assists;

		if (Part->Type != 3)
		{
			SetFacing(*Part, Bearing(Part->Pos, Gun.Pos), State.Time);
		}

		State.Effects.push_back({Part->Pos, Gun.Pos, 19, State.Time, State.Time + 0.32});

		if (Part->Type == 1 && (Id == BigLaserBomb || Id == LaserBomb || Id == LaserRocket || Id == Shockwave))
		{
			Emitter = Part;
		}

		if (Part->Type == 3 && Id == TazerRocket)
		{
			Bonus = Part->Poison;
		}
	}

	if (Emitter)
	{
		Bonus = Link(State, *Emitter, Gun.Pos) + (Emitter == &Gun ? 0 : Emitter->Damage);
	}

	if (Emitter != &Gun)
	{
		Fired(State, Gun, true);
	}

	Launch(State, Gun, Target, Id, Bonus);
	return true;
}

int Combat::Gather(World& State, Tower& Gun, int Color, Group& Partners)
{
	const bool Merge = Gun.Type == 15;
	std::array<Group, 4> Available;

	for (Tower& Other : State.Towers)
	{
		if (&Other == &Gun || !Other.Enabled || !Other.ComboReady || Other.Type < 0 || Other.Type > 3)
		{
			continue;
		}

		if (!Merge &&
			(Other.NextShot > State.Time + FrameClock::Precision() ||
				Other.NextCombo > State.Time + FrameClock::Precision()))
		{
			continue;
		}

		if (Distance(Gun.Pos, Other.Pos) <= Settings::Get().ComboRange)
		{
			Available[Other.Type].push_back(&Other);
		}
	}

	const std::array<int, 20>& MergeOrder = Catalog::Get().MergeOrder;

	for (int Index = 0; Index < static_cast<int>(Recipes().size()); ++Index)
	{
		const int Id = Merge ? MergeOrder[Index] : Index;
		const Recipe& Data = Recipes()[Id];

		if (Color >= 0 && Data.Color != Color)
		{
			continue;
		}

		std::array<int, 4> Required = Data.Counts;

		if (!Merge)
		{
			--Required[Gun.Type];

			if (((Id == BlackHole || Id == Shockwave) && Available[1].size() != 1) ||
				((Id == TazerBfg || Id == Shockwave) && Available[0].size() != 1))
			{
				continue;
			}
		}

		bool Match = true;

		for (int Kind = 0; Kind < 4; ++Kind)
		{
			if (Required[Kind] > static_cast<int>(Available[Kind].size()))
			{
				Match = false;
				break;
			}
		}

		if (!Match)
		{
			continue;
		}

		// The regular Rocket BFG requires two red turrets, but only one goes on combo cooldown.
		if (!Merge && Id == RocketBfg && Required[2] > 1)
		{
			Required[2] = 1;
		}

		if (!Merge && Id == SparkMine && !Available[2].empty())
		{
			Required[2] = 1;
		}

		const EventRandom RecipeRoll(State.Seed, Gun.Id, Gun.Combos + 1u);

		for (int Kind = 0; Kind < 4; ++Kind)
		{
			Group& Pool = Available[Kind];

			for (int Count = 0; Count < Required[Kind]; ++Count)
			{
				const std::uint64_t Slot = (static_cast<std::uint64_t>(Kind) << 32) | Count;
				const double Selection = RecipeRoll.Draw(RandomUse::ComboPartner, Slot);
				const std::size_t Picked = static_cast<std::size_t>(Selection * static_cast<double>(Pool.size()));
				Partners.push_back(Pool[Picked]);
				Pool[Picked] = Pool.back();
				Pool.pop_back();
			}
		}

		return Id;
	}

	return -1;
}

void Combat::Launch(World& State, Tower& Gun, Enemy& Target, int Id, double Bonus)
{
	const ModValues& Defaults = Catalog::Get().Defaults;
	const std::string Prefix = "Combo_" + Recipes()[Id].Key + ".";
	const double LinkPower = Id == TazerRocket || Id == BigLaserBomb || Id == LaserBomb ? 0 : Bonus;
	double Added = 0;

	if (Stat(State, Gun.Type, "modify_possible") != 0)
	{
		for (const Tower& Aura : State.Towers)
		{
			if (Aura.Enabled && Aura.Type >= 4 && Aura.Type <= 10 && Distance(Gun.Pos, Aura.Pos) <= Aura.Range)
			{
				Added += Stat(State, Aura.Type, "modify_up_damage", 0);
			}
		}
	}

	const EventRandom ComboRoll(State.Seed, Gun.Id, Gun.Combos);
	Round Shot;
	Shot.LaunchIndex = Gun.Combos;
	Shot.Combo = Id;
	Shot.Owner = Gun.Id;
	Shot.Target = Target.Id;
	Shot.Birth = State.Time;
	Shot.Angle = Gun.Type == 3 ? Bearing(Gun.Pos, Target.Pos) : Gun.Angle;
	Shot.Pos = FirePoint(Gun);
	Shot.Goal = Target.Pos;
	Shot.Damage = std::max(0.0, Mod(State, Prefix + "bullet_damage") + LinkPower + Added) * Gun.Multiplier;

	// Napalm assigns weapon_damage but leaves comboFireBullet's bullet_damage unchanged.
	if (Id == Napalm)
	{
		Shot.Damage = Gun.Damage;
	}

	const double BlastBase = Mod(State, Prefix + "blast_damage");
	Shot.Blast = Id == PoisonRocket ? BlastBase : std::max(0.0, BlastBase + LinkPower + Added) * Gun.Multiplier;
	Shot.Radius = Mod(State, Prefix + "radius");

	if (Defaults.contains(Prefix + "cluster_qty"))
	{
		Shot.Quantity = static_cast<int>(std::clamp(Mod(State, Prefix + "cluster_qty"), 0.0, 256.0));
		Shot.Cluster = Id == SparkMine ? Defaults.at(Prefix + "cluster_damage")
									   : std::max(0.0, Mod(State, Prefix + "cluster_damage") + Added) * Gun.Multiplier;
		Shot.Orbit = Mod(State, Prefix + "cluster_holding", 1) != 0;

		if (Defaults.contains(Prefix + "cluster_laser_damage"))
		{
			Shot.ClusterLaser =
				std::max(0.0, Mod(State, Prefix + "cluster_laser_damage") + Bonus + Added) * Gun.Multiplier;
		}
	}

	if (Id == Mine || Id == BigMine || Id == SparkMine || Id == ClusterMine || Id == LaserMine || Id == BlackHole)
	{
		Shot.Type = Id == BlackHole ? Round::Kind::Hole : Round::Kind::Mine;
		const int LastRange =
			static_cast<int>(std::clamp(Mod(State, "TurretBlue.upgrade_range.count"), 1.0, 1000.0)) - 1;
		const double Range = Id == BlackHole
			? Mod(State, Prefix + "placement_range")
			: Mod(State, "TurretBlue.upgrade_range.amount." + std::to_string(LastRange));
		int Candidates = 0;

		for (std::size_t Index = 1; Index < State.Map.Path.size(); ++Index)
		{
			const Vec Start = State.Map.Path[Index - 1];
			const Vec End = State.Map.Path[Index];
			const int Samples = static_cast<int>(std::floor(Distance(Start, End) / 4));

			for (int Offset = 1; Offset <= Samples; ++Offset)
			{
				const double Fraction = static_cast<double>(Offset) / Samples;
				const Vec Point{std::round(Start.X + Fraction * (End.X - Start.X)),
					std::round(Start.Y + Fraction * (End.Y - Start.Y))};

				const std::uint64_t Sample = (static_cast<std::uint64_t>(Index) << 32) | Offset;

				if (Distance(Point, Gun.Pos) <= Range && ComboRoll.Draw(RandomUse::MineSite, Sample) * ++Candidates < 1)
				{
					Shot.Goal = Point;
				}
			}
		}

		if (Id == BlackHole)
		{
			Shot.Pos = Shot.Goal;
			Shot.Next = State.Time + 0.2;
			Shot.Radius = Mod(State, Prefix + "blackhole_radius");
			Shot.NextRocket = State.Time + Mod(State, Prefix + "blackhole_duration") * 0.001;
			State.Effects.push_back({Shot.Pos, Shot.Pos, 18, State.Time, Shot.NextRocket + 0.2, Shot.Radius});
		}
		else
		{
			Shot.Pos = Gun.Pos;
			Shot.Goal.X += std::floor(ComboRoll.Draw(RandomUse::MineX) * 10 - 5);
			Shot.Goal.Y += std::floor(ComboRoll.Draw(RandomUse::MineY) * 10 - 5);
			// Planting takes 1000 ms. The first 150 ms poll afterwards is at 1050 ms.
			Shot.Next = State.Time + 1.05;
		}
	}
	else if (Id == Shockwave)
	{
		Shot.Pos = Target.Pos;
		Shot.Poison = Mod(State, Prefix + "blast_poison");
		State.Effects.push_back({Gun.Pos, Target.Pos, 3, State.Time, State.Time + 0.4});
		Hit(State, Gun.Id, Target, Shot.Damage, Mod(State, Prefix + "bullet_poison"));
		Blast(State, Shot, 0.105);
		double SparkAt = State.Time;

		for (int Index = 0; Index < 15; ++Index)
		{
			const double Angle = ComboRoll.Draw(RandomUse::SparkAngle, Index) * 360;
			const Vec Arc = Forward(Shot.Pos, Angle, ComboRoll.Draw(RandomUse::SparkLength, Index) * 50);
			State.Effects.push_back({Shot.Pos, Arc, 3, SparkAt, SparkAt + 0.4});
			SparkAt += 0.1 + ComboRoll.Draw(RandomUse::SparkDelay, Index) * 0.7;
		}

		Shot.Type = Round::Kind::Wave;
		Shot.Next = State.Time + 0.032;
		Shot.Damage = Shot.Blast;
		Shot.Direction = -1;
		Shot.Target = Target.Waypoint - 1;
		Shot.PreviousPos = Shot.Pos;
		State.Rounds.push_back(Shot);
		Shot.Direction = 1;
		Shot.Target = Target.Waypoint;
	}
	else if (Id <= Mine)
	{
		Shot.Type = Round::Kind::Cluster;
		Shot.Speed = 750;
	}
	else
	{
		Shot.Type = Round::Kind::Rocket;
		RollRocket(State, Shot);
		Shot.Orbit = Id != Napalm;
		Shot.Speed = Mod(State, Prefix + "move_speed");
		Shot.Poison = Id == TazerBfg ? (Gun.Poison >= 1 ? std::floor(Gun.Poison) : 20)
			: Id == TazerRocket      ? (Bonus > 0 ? Bonus : 20)
									 : 0;

		if (Defaults.contains(Prefix + "laser_damage"))
		{
			Shot.Laser = std::max(0.0, Mod(State, Prefix + "laser_damage") + LinkPower + Added) * Gun.Multiplier;
			Shot.LaserRange = Mod(State, Prefix + "laser_range");
			Shot.LaserPeriod = 60 / std::max(1.0, Mod(State, Prefix + "laser_rate"));
			Shot.Next = State.Time + Shot.LaserPeriod;
		}

		if (Id == RocketBfg)
		{
			Shot.Rocket = std::max(0.0, Mod(State, Prefix + "rocket_damage") + Bonus + Added) * Gun.Multiplier;
			Shot.NextRocket = State.Time + 0.5;
		}
	}

	Shot.PreviousPos = Shot.Pos;
	State.Rounds.push_back(Shot);
}
