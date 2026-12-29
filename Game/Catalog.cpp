#include "Catalog.h"
#include "DataFiles.h"
#include "Strings.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string_view>

static double Number(const YAML::Node& Node, double Min = 0, double Max = 1e9)
{
	const double Value = Node.as<double>();

	if (!std::isfinite(Value) || Value < Min || Value > Max)
	{
		throw std::runtime_error("Invalid catalog number on line " + std::to_string(Node.Mark().line + 1));
	}

	return Value;
}

static void ReadDescriptors(CatalogData& Data)
{
	const YAML::Node Rows = DataFiles::Load("Fields.yaml");

	for (YAML::const_iterator It = Rows.begin(); It != Rows.end(); ++It)
	{
		const YAML::Node Row = It->second;

		if (!Row.IsSequence() || Row.size() != 6)
		{
			throw std::runtime_error("Invalid Fields.yaml descriptor " + It->first.Scalar());
		}

		const double Min = Number(Row[2], -1e9);
		const std::string Key = It->first.Scalar();
		const bool Track = Key.starts_with("upgrade_") || Key.starts_with("attacker_hp_rate_");
		const double Max = Number(Row[3], Min, Track ? 128 : 1e9);

		if (Track && (Min < 1 || Min != std::floor(Min) || Max != std::floor(Max)))
		{
			throw std::runtime_error("Invalid track bounds for " + Key);
		}

		Data.Descriptors.emplace(Key,
			ModDescriptor{Strings::Source(Row[0].as<std::string>()),
				Strings::Source(Row[1].as<std::string>()),
				Min,
				Max,
				Number(Row[4], 1e-9),
				Row[5].as<bool>()});
	}
}

static ModAsset ReadField(const std::string& Key, const YAML::Node& Value)
{
	ModAsset Asset{Key, 0};
	const bool Curve = Key.starts_with("attacker_hp_rate_");

	if (!Curve && !Key.starts_with("upgrade_"))
	{
		const double Min = Key.starts_with("modify_up_") ? -1e9 : 0;
		Asset.Value = Number(Value, Min);
		return Asset;
	}

	if (!Value.IsSequence() || !Value.size() || Value.size() > 128)
	{
		throw std::runtime_error("Invalid catalog track " + Key);
	}

	for (const YAML::Node& Pair : Value)
	{
		if (!Pair.IsSequence() || Pair.size() != 2)
		{
			throw std::runtime_error("Invalid catalog pair " + Key);
		}

		const double First = Number(Pair[0], Curve ? 1 : 0);

		if (First != std::floor(First) || (Curve && !Asset.Keys.empty() && First <= Asset.Keys.back()))
		{
			throw std::runtime_error("Invalid wave or cost in " + Key);
		}

		Asset.Keys.push_back(First);
		Asset.Values.push_back(Number(Pair[1], Curve ? 0.001 : 0));
	}

	return Asset;
}

static void ReadTower(CatalogData& Data, const YAML::Node& Row, const std::string& Key, const ModValues& Values)
{
	TurretPlan& Plan = Data.Towers.at(Row["Id"].as<std::size_t>());

	if (!Plan.Prefix.empty() || !Values.contains("turret_cost"))
	{
		throw std::runtime_error("Duplicate or incomplete tower " + Key);
	}

	Plan.Title = Strings::Source(Row["Title"].as<std::string>());
	Plan.Prefix = Key + ".";
	Plan.Muzzle = Number(Row["Muzzle"], 0, 100);
	Plan.Defaults = Values;
	constexpr const char* Axes[] = {"damage", "range", "rate"};

	for (std::size_t Axis = 0; Axis < Plan.Tracks.size(); ++Axis)
	{
		const std::string Name = Axes[Axis];
		UpgradeTrack& Track = Plan.Tracks[Axis];
		const std::string Weapon = "weapon_" + Name;
		const std::string Prefix = "upgrade_" + Name + ".";

		if (Values.contains(Weapon))
		{
			Track.Initial = Values.at(Weapon);
		}

		if (!Values.contains(Prefix + "count"))
		{
			continue;
		}

		const int Count = static_cast<int>(Values.at(Prefix + "count"));

		for (int Index = 0; Index < Count; ++Index)
		{
			Track.Costs.push_back(static_cast<int>(Values.at(Prefix + "cost." + std::to_string(Index))));
			Track.Amounts.push_back(Values.at(Prefix + "amount." + std::to_string(Index)));
		}
	}

	Plan.NativeDamage = Plan.Tracks[0];

	if (Row["NativeDamage"])
	{
		Plan.NativeDamage.Initial = Number(Row["NativeDamage"]);
	}

	if (Row["NativeDamageLevels"])
	{
		const YAML::Node Levels = Row["NativeDamageLevels"];

		for (YAML::const_iterator Level = Levels.begin(); Level != Levels.end(); ++Level)
		{
			Plan.NativeDamage.Amounts.at(Level->first.as<std::size_t>() - 1) = Number(Level->second);
		}
	}
}

static void ReadRecipe(CatalogData& Data, const YAML::Node& Row, const std::string& Key, const ModValues& Values)
{
	const int Id = Row["Id"].as<int>();
	Recipe& Item = Data.Recipes.at(Id);
	int& Slot = Data.MergeOrder.at(Row["MergePriority"].as<std::size_t>() - 1);
	const int Color = Row["Color"].as<int>();
	const std::array<int, 4> Counts = Row["Counts"].as<std::array<int, 4>>();

	if (Slot != -1 || !Item.Key.empty() || Color < 0 || Color >= 4 || Counts[Color] < 1 ||
		std::ranges::min(Counts) < 0 || std::ranges::max(Counts) > 16 || Values.at("recharge") <= 0 ||
		(Values.contains("cluster_qty") && !Values.contains("cluster_damage")))
	{
		throw std::runtime_error("Invalid combo recipe " + Key);
	}

	Slot = Id;
	Item = {
		Strings::Source(Row["Title"].as<std::string>()), Color, Counts, Values.at("recharge") * 0.001, Key.substr(6)};
}

const CatalogData& Catalog::Get()
{
	static const CatalogData Data = Load();
	return Data;
}

CatalogData Catalog::Load()
{
	CatalogData Data{};
	Data.MergeOrder.fill(-1);
	ReadDescriptors(Data);
	const YAML::Node Groups = DataFiles::Load("Catalog.yaml");

	for (YAML::const_iterator It = Groups.begin(); It != Groups.end(); ++It)
	{
		const YAML::Node Row = It->second;
		const std::string Key = It->first.Scalar();
		ModGroup Group{Key, Strings::Source(Row["Label"].as<std::string>())};
		ModValues Values;

		if (!Row["Fields"].IsMap() || !Row["Fields"].size() || (Row["Extra"] && !Row["Extra"].IsMap()))
		{
			throw std::runtime_error("Missing or invalid catalog fields for " + Key);
		}

		for (const char* Section : {"Fields", "Extra"})
		{
			const YAML::Node Fields = Row[Section];

			if (!Fields)
			{
				continue;
			}

			const bool Editable = std::string_view(Section) == "Fields";

			for (YAML::const_iterator Field = Fields.begin(); Field != Fields.end(); ++Field)
			{
				const std::string Name = Field->first.Scalar();
				ModAsset Asset = ReadField(Name, Field->second);
				const bool Curve = Name.starts_with("attacker_hp_rate_");
				const std::string Label = Asset.Keys.empty() ? Name : Name + ".count";
				const double Initial = Asset.Keys.empty() ? Asset.Value : static_cast<double>(Asset.Keys.size());

				if (!Values.emplace(Label, Initial).second || (Editable && !Data.Descriptors.contains(Name)))
				{
					throw std::runtime_error("Duplicate or unknown field " + Key + "." + Name);
				}

				for (std::size_t Index = 0; Index < Asset.Keys.size(); ++Index)
				{
					const std::string Slot = std::to_string(Index);
					Values[Name + (Curve ? ".wave." : ".cost.") + Slot] = Asset.Keys[Index];
					Values[Name + (Curve ? ".rate." : ".amount.") + Slot] = Asset.Values[Index];
				}

				if (Editable)
				{
					Group.Assets.push_back(std::move(Asset));
				}
			}
		}

		if (Key.starts_with("Turret"))
		{
			ReadTower(Data, Row, Key, Values);
		}
		else if (Key.starts_with("Combo_") && Row["Id"])
		{
			ReadRecipe(Data, Row, Key, Values);
		}

		for (const ModValues::value_type& Entry : Values)
		{
			Data.Defaults.emplace(Key + "." + Entry.first, Entry.second);
		}

		Data.Groups.push_back(std::move(Group));
	}

	for (const char* Field :
		{"wave_spacing", "wave_size", "attacker_spacing", "attacker_energy", "attacker_upgrade_rate"})
	{
		if (Data.Defaults.at(std::string("GameSettings.") + Field) <= 0)
		{
			throw std::runtime_error(std::string("Invalid GameSettings field ") + Field);
		}
	}

	for (const char* Difficulty : {"easy", "medium", "hard", "extreme"})
	{
		const std::string Rank = Difficulty;

		if (Data.Defaults.at("GameSettings.attacker_speed_" + Rank) <= 0 ||
			!Data.Defaults.contains("GameSettings.attacker_hp_rate_" + Rank + ".count") ||
			!Data.Defaults.contains("GameSettings.starting_cash_" + Rank))
		{
			throw std::runtime_error("Invalid difficulty settings for " + Rank);
		}
	}

	for (const TurretPlan& Plan : Data.Towers)
	{
		if (Plan.Prefix.empty())
		{
			throw std::runtime_error("Missing tower in Catalog.yaml");
		}
	}

	for (const Recipe& Item : Data.Recipes)
	{
		if (Item.Key.empty())
		{
			throw std::runtime_error("Missing combo in Catalog.yaml");
		}

		const std::string Prefix = "Combo_" + Item.Key + ".";

		if ((Data.Defaults.contains(Prefix + "laser_damage") || Item.Color == 2) &&
			(!Data.Defaults.contains(Prefix + "move_speed") || Data.Defaults.at(Prefix + "move_speed") <= 0))
		{
			throw std::runtime_error("Invalid move_speed for " + Item.Key);
		}
	}

	return Data;
}
