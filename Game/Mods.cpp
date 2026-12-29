#include "Profile.h"
#include "Catalog.h"

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>

using nlohmann::json;

class ModCatalog
{
	public:
		ModCatalog() = delete;

		static bool Allowed(const ModField& Field, double Number);
		static void AppendPath(std::vector<ModField>& Result, const ModAsset& Asset, const ModValues& Mods);
		static void ChangeCount(ModValues& Mods, const ModField& Field, int Count);
		static bool Matches(const ModValues& Mods);
};

bool ModCatalog::Allowed(const ModField& Field, double Number)
{
	if (Number == Field.Default)
	{
		return true;
	}

	if (!std::isfinite(Number) || Number < Field.Min || Number > Field.Max)
	{
		return false;
	}

	if (Field.Boolean || Field.Key.ends_with(".count") || Field.Key.find(".cost.") != std::string::npos ||
		Field.Key.find(".wave.") != std::string::npos)
	{
		return Number == std::floor(Number);
	}

	return true;
}

void ModCatalog::AppendPath(std::vector<ModField>& Result, const ModAsset& Asset, const ModValues& Mods)
{
	ModField Size = Result.back();
	double Requested = ModLibrary::Value(Mods, Size);
	int Count = static_cast<int>(Allowed(Size, Requested) ? Requested : Size.Default);
	std::string Prefix = Size.Key.substr(0, Size.Key.size() - 5);
	bool Wave = Asset.Name.starts_with("attacker_hp_rate_");

	for (int Index = 0; Index < Count; ++Index)
	{
		std::string Slot = std::to_string(Index);
		std::string Title = Size.Title + " " + std::to_string(Index + 1);
		double Key = Asset.Keys.back();
		double Value = Asset.Values.back();

		if (Index < static_cast<int>(Asset.Keys.size()))
		{
			Key = Asset.Keys[Index];
			Value = Asset.Values[Index];
		}
		else if (Wave)
		{
			Key += Index + 1 - static_cast<int>(Asset.Keys.size());
		}

		Result.push_back({Prefix + (Wave ? "wave." : "cost.") + Slot,
			Size.Group,
			Title + (Wave ? " wave" : " cost"),
			Size.Description,
			Key,
			1,
			10000000,
			1,
			false});
		Result.push_back({Prefix + (Wave ? "rate." : "amount.") + Slot,
			Size.Group,
			Title + (Wave ? " multiplier" : " amount"),
			Size.Description,
			Value,
			1,
			Wave ? 10.0 : 100000000.0,
			Wave ? 0.01 : 1.0,
			false});
	}
}

void ModCatalog::ChangeCount(ModValues& Mods, const ModField& Field, int Count)
{
	std::string Prefix = Field.Key.substr(0, Field.Key.size() - 5);
	ModValues Old;

	for (ModValues::iterator Item = Mods.lower_bound(Prefix); Item != Mods.end() && Item->first.starts_with(Prefix);)
	{
		Old.insert(*Item);
		Item = Mods.erase(Item);
	}

	Mods[Prefix + "count"] = Count;
	std::vector<ModField> Current = ModLibrary::Fields(Mods);

	for (const ModField& Row : Current)
	{
		if (Row.Key.starts_with(Prefix) && !Row.Key.ends_with(".count"))
		{
			Mods[Row.Key] = ModLibrary::Value(Old, Row);
		}
	}
}

bool ModCatalog::Matches(const ModValues& Mods)
{
	if (Mods.empty())
	{
		return true;
	}

	std::size_t Found = 0;

	for (const ModField& Field : ModLibrary::Fields(Mods))
	{
		ModValues::const_iterator Value = Mods.find(Field.Key);

		if (Value == Mods.end())
		{
			continue;
		}

		if (!Allowed(Field, Value->second))
		{
			return false;
		}

		std::size_t Dot = Field.Key.find('.', Field.Key.find('.') + 1);

		if (Dot != std::string::npos)
		{
			std::string Prefix = Field.Key.substr(0, Dot + 1);

			if (!Mods.contains(Prefix + "count"))
			{
				return false;
			}

			if (Field.Key.ends_with(".count"))
			{
				bool Wave = Prefix.starts_with("GameSettings.");
				std::set<double> Seen;

				for (int Index = 0; Index < static_cast<int>(Value->second); ++Index)
				{
					std::string Slot = std::to_string(Index);
					ModValues::const_iterator First = Mods.find(Prefix + (Wave ? "wave." : "cost.") + Slot);

					if (First == Mods.end() || !Mods.contains(Prefix + (Wave ? "rate." : "amount.") + Slot))
					{
						return false;
					}

					if (Wave && !Seen.insert(First->second).second)
					{
						return false;
					}
				}
			}
		}

		++Found;
	}

	return Found == Mods.size();
}

const std::vector<ModField>& ModLibrary::Fields()
{
	static const std::vector<ModField> Defaults = Fields({});
	return Defaults;
}

std::vector<ModField> ModLibrary::Fields(const ModValues& Mods)
{
	std::vector<ModField> FieldsOut;
	FieldsOut.reserve(768);

	for (const ModGroup& Group : Catalog::Get().Groups)
	{
		for (const ModAsset& Asset : Group.Assets)
		{
			const ModDescriptor& Description = Catalog::Get().Descriptors.at(Asset.Name);
			ModField Field{Group.Key + "." + Asset.Name,
				Group.Name,
				Description.Title,
				Description.Description,
				Asset.Value,
				Description.Min,
				Description.Max,
				Description.Step,
				Description.Boolean};

			if (Asset.Keys.empty())
			{
				FieldsOut.push_back(std::move(Field));
				continue;
			}

			Field.Key += ".count";
			Field.Default = static_cast<double>(Asset.Keys.size());
			FieldsOut.push_back(std::move(Field));
			ModCatalog::AppendPath(FieldsOut, Asset, Mods);
		}
	}

	return FieldsOut;
}

double ModLibrary::Value(const ModValues& Mods, const ModField& Field)
{
	ModValues::const_iterator Item = Mods.find(Field.Key);
	return Item == Mods.end() ? Field.Default : Item->second;
}

bool ModLibrary::Adjust(ModValues& Mods, const ModField& Field, int Steps)
{
	double Current = Value(Mods, Field);
	double Next = Field.Boolean ? 1 - Current : Current + Field.Step * Steps;

	if (Steps == 0)
	{
		return false;
	}

	Next = std::round(Next * 1e8) / 1e8;
	return Set(Mods, Field, std::clamp(Next, std::min(Field.Min, Field.Default), std::max(Field.Max, Field.Default)));
}

void ModLibrary::Reset(ModValues& Mods, const ModField& Field)
{
	std::size_t Dot = Field.Key.find('.', Field.Key.find('.') + 1);

	if (Dot == std::string::npos)
	{
		Mods.erase(Field.Key);
		return;
	}

	// The original editor resets an entire indexed asset, including its length.
	std::string Prefix = Field.Key.substr(0, Dot + 1);

	for (ModValues::iterator Item = Mods.lower_bound(Prefix); Item != Mods.end() && Item->first.starts_with(Prefix);)
	{
		Item = Mods.erase(Item);
	}
}

bool ModLibrary::Set(ModValues& Mods, const ModField& Field, double Number)
{
	if (!ModCatalog::Allowed(Field, Number))
	{
		return false;
	}

	std::size_t Dot = Field.Key.find('.', Field.Key.find('.') + 1);

	if (Dot == std::string::npos)
	{
		if (Number == Field.Default)
		{
			Mods.erase(Field.Key);
		}
		else
		{
			Mods[Field.Key] = Number;
		}

		return true;
	}

	ModValues Pending = Mods;
	std::string Count = Field.Key.substr(0, Dot + 1) + "count";

	if (Field.Key == Count)
	{
		ModCatalog::ChangeCount(Pending, Field, static_cast<int>(Number));
	}
	else
	{
		if (!Pending.contains(Count))
		{
			for (const ModField& Size : Fields())
			{
				if (Size.Key == Count)
				{
					ModCatalog::ChangeCount(Pending, Size, static_cast<int>(Size.Default));
					break;
				}
			}
		}

		Pending[Field.Key] = Number;
	}

	if (!ModCatalog::Matches(Pending))
	{
		return false;
	}

	Mods.swap(Pending);
	return true;
}

std::string ModLibrary::Export(const ModValues& Mods)
{
	if (!ModCatalog::Matches(Mods))
	{
		return {};
	}

	json Data = json::object();

	for (const ModGroup& Group : Catalog::Get().Groups)
	{
		for (const ModAsset& Asset : Group.Assets)
		{
			std::string Prefix = Group.Key + "." + Asset.Name;
			ModValues::const_iterator Value = Mods.find(Prefix + (Asset.Keys.empty() ? "" : ".count"));

			if (Value == Mods.end())
			{
				continue;
			}

			json& Field = Data[Group.Key][Asset.Name];

			if (Asset.Keys.empty())
			{
				Field =
					Catalog::Get().Descriptors.at(Asset.Name).Boolean ? json(Value->second != 0) : json(Value->second);
				continue;
			}

			bool Wave = Group.Key == "GameSettings";
			std::string Key = Wave ? "wave" : "cost";
			std::string Val = Wave ? "rate" : "amount";

			for (int Index = 0; Index < static_cast<int>(Value->second); ++Index)
			{
				std::string Slot = "." + std::to_string(Index);
				Field[Key].push_back(Mods.at(Prefix + "." + Key + Slot));
				Field[Val].push_back(Mods.at(Prefix + "." + Val + Slot));
			}
		}
	}

	return Data.dump();
}

bool ModLibrary::Import(const std::string& Text, ModValues& Mods)
{
	if (Text.size() > 524288)
	{
		return false;
	}

	try
	{
		json Data = json::parse(Text, GameDataGuard{});
		ModValues Pending;

		if (!Data.is_object())
		{
			return false;
		}

		for (json::const_iterator Group = Data.cbegin(); Group != Data.cend(); ++Group)
		{
			if (!Group->is_object() ||
				std::ranges::find(Catalog::Get().Groups, Group.key(), &ModGroup::Key) == Catalog::Get().Groups.end())
			{
				return false;
			}

			for (json::const_iterator Field = Group->cbegin(); Field != Group->cend(); ++Field)
			{
				std::string Prefix = Group.key() + "." + Field.key();
				const std::map<std::string, ModDescriptor>& Library = Catalog::Get().Descriptors;

				if (!Library.contains(Field.key()))
				{
					return false;
				}

				if (Field->is_object())
				{
					bool Wave = Group.key() == "GameSettings";
					std::string Key = Wave ? "wave" : "cost";
					std::string Val = Wave ? "rate" : "amount";
					const json& Keys = Field->at(Key);
					const json& Values = Field->at(Val);

					if (Field->size() != 2 || !Keys.is_array() || !Values.is_array() || Keys.size() != Values.size() ||
						Keys.empty() || Keys.size() > 128)
					{
						return false;
					}

					Pending[Prefix + ".count"] = static_cast<double>(Keys.size());

					for (std::size_t Index = 0; Index < Keys.size(); ++Index)
					{
						std::string Slot = "." + std::to_string(Index);
						Pending[Prefix + "." + Key + Slot] = Keys[Index].get<double>();
						Pending[Prefix + "." + Val + Slot] = Values[Index].get<double>();
					}
				}
				else if (Library.at(Field.key()).Boolean && Field->is_boolean())
				{
					Pending[Prefix] = Field->get<bool>() ? 1 : 0;
				}
				else if (!Library.at(Field.key()).Boolean && Field->is_number())
				{
					Pending[Prefix] = Field->get<double>();
				}
				else
				{
					return false;
				}
			}
		}

		if (!ModCatalog::Matches(Pending))
		{
			return false;
		}

		Mods.swap(Pending);
		return true;
	}
	catch (const std::invalid_argument&)
	{
		return false;
	}
	catch (const json::exception&)
	{
		return false;
	}
}
