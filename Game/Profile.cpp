#include "Profile.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <limits>
#include <nlohmann/json.hpp>

using nlohmann::json;

static constexpr std::size_t MaxBytes = 16 * 1024 * 1024;
static constexpr std::array<const char*, 4> Difficulties{"easy", "medium", "hard", "extreme"};

class ProfileFormat
{
	public:
		ProfileFormat() = delete;

		static int DifficultyIndex(const std::string& Name);
		static std::string Encode(const std::vector<int>& Numbers);
		static std::string Optional(int Number);
		static bool Text(const std::string& Name);

		static int Integer(const json& Value);
		static PlayerProgress ReadProgress(const json& Value);
		static PlayerSettings ReadSettings(const json& Value);
		static bool Replace(const std::filesystem::path& Path, const std::string& Text);
		static json WriteProgress(const PlayerProgress& Data);
		static json WriteSettings(const PlayerSettings& Data);
};

int PlayerSettings::SmokeCapacity() const
{
	return Smoke ? std::max(0, SmokeMax) : 0;
}

int ProfileFormat::DifficultyIndex(const std::string& Name)
{
	return static_cast<int>(std::find(Difficulties.begin(), Difficulties.end(), Name) - Difficulties.begin());
}

std::string ProfileFormat::Encode(const std::vector<int>& Numbers)
{
	std::string Text;

	for (int Number : Numbers)
	{
		if (!Text.empty())
		{
			Text += ',';
		}

		Text += std::to_string(Number);
	}

	return Text;
}

std::string ProfileFormat::Optional(int Number)
{
	return Number > 0 ? std::to_string(Number) : "undefined";
}

bool ProfileFormat::Text(const std::string& Name)
{
	if (Name.size() > 256 || Name.find_first_not_of(' ') == std::string::npos)
	{
		return false;
	}

	for (unsigned char Letter : Name)
	{
		if (Letter < 32)
		{
			return false;
		}
	}

	return true;
}

int ProfileFormat::Integer(const json& Value)
{
	if (!Value.is_number_integer() || Value < 0 || Value > std::numeric_limits<int>::max())
	{
		throw std::invalid_argument("Invalid profile counter");
	}

	return Value.get<int>();
}

PlayerProgress ProfileFormat::ReadProgress(const json& Value)
{
	PlayerProgress Data;
	Value.at("ChallengeOpen").get_to(Data.ChallengeOpen);
	Value.at("TutorialDone").get_to(Data.TutorialDone);
	Value.at("ExtremeOpen").get_to(Data.ExtremeOpen);
	Value.at("SandboxOpen").get_to(Data.SandboxOpen);
	Value.at("SuperSandboxOpen").get_to(Data.SuperSandboxOpen);
	Value.at("ModsOpen").get_to(Data.ModsOpen);
	Value.at("Completed").get_to(Data.Completed);
	Value.at("ChallengesWon").get_to(Data.ChallengesWon);
	Value.at("Best").get_to(Data.Best);

	for (std::int64_t Score : Data.Best)
	{
		if (Score < 0)
		{
			throw std::invalid_argument("Invalid challenge score");
		}
	}

	return Data;
}

PlayerSettings ProfileFormat::ReadSettings(const json& Value)
{
	PlayerSettings Data;
	Value.at("PrefQuality").get_to(Data.Quality);
	Data.TimeScale = Integer(Value.at("PrefTimeScale"));
	Value.at("PrefWaveSpace").get_to(Data.WaveSpace);
	Value.at("PrefWaveFollow").get_to(Data.WaveFollow);
	Value.at("PrefWaveRemember").get_to(Data.WaveRemember);
	Value.at("PrefSound").get_to(Data.Sound);
	Data.SoundVolume = Integer(Value.at("PrefSoundVolume"));
	Value.at("PrefSoundPan").get_to(Data.SoundPan);
	Value.at("PrefSoundNextWave").get_to(Data.SoundNextWave);
	Value.at("PrefSmoke").get_to(Data.Smoke);
	Data.SmokeMax = Integer(Value.at("PrefSmokeMax"));
	Value.at("ModActive").get_to(Data.ModActive);
	Data.UseChinese = Value.value("UseChinese", true);
	return Data;
}

bool ProfileFormat::Replace(const std::filesystem::path& Path, const std::string& Text)
{
	if (Text.size() > MaxBytes || Path.filename().empty())
	{
		return false;
	}

	std::error_code Error;

	if (!Path.parent_path().empty())
	{
		std::filesystem::create_directories(Path.parent_path(), Error);

		if (Error)
		{
			return false;
		}
	}

	std::filesystem::path Draft = Path;
	Draft += "." + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".tmp";
	std::ofstream Output(Draft, std::ios::binary | std::ios::trunc);

	if (!Output)
	{
		return false;
	}

	Output.write(Text.data(), static_cast<std::streamsize>(Text.size()));
	Output.close();

	if (Output)
	{
		std::filesystem::rename(Draft, Path, Error);

		if (!Error)
		{
			return true;
		}
	}

	std::filesystem::remove(Draft, Error);
	return false;
}

json ProfileFormat::WriteProgress(const PlayerProgress& Data)
{
	return {{"ChallengeOpen", Data.ChallengeOpen},
		{"TutorialDone", Data.TutorialDone},
		{"ExtremeOpen", Data.ExtremeOpen},
		{"SandboxOpen", Data.SandboxOpen},
		{"SuperSandboxOpen", Data.SuperSandboxOpen},
		{"ModsOpen", Data.ModsOpen},
		{"Completed", Data.Completed},
		{"ChallengesWon", Data.ChallengesWon},
		{"Best", Data.Best}};
}

json ProfileFormat::WriteSettings(const PlayerSettings& Data)
{
	return {{"PrefQuality", Data.Quality},
		{"PrefTimeScale", Data.TimeScale},
		{"PrefWaveSpace", Data.WaveSpace},
		{"PrefWaveFollow", Data.WaveFollow},
		{"PrefWaveRemember", Data.WaveRemember},
		{"PrefSound", Data.Sound},
		{"PrefSoundVolume", Data.SoundVolume},
		{"PrefSoundPan", Data.SoundPan},
		{"PrefSoundNextWave", Data.SoundNextWave},
		{"PrefSmoke", Data.Smoke},
		{"PrefSmokeMax", Data.SmokeMax},
		{"ModActive", Data.ModActive},
		{"UseChinese", Data.UseChinese}};
}

bool Profile::SetMods(const ModValues& Values)
{
	if (ModLibrary::Export(Values).empty())
	{
		return false;
	}

	ModEdits = Values;
	MergeMods();
	return true;
}

void Profile::SetProgress(const PlayerProgress& Data)
{
	ProgressData = Data;
	ProgressData.ChallengeOpen = ProgressData.ChallengeOpen || Data.TutorialDone;
	ProgressData.ModsOpen = Data.ModsOpen || (Data.Completed[0] && Data.Completed[1] && Data.Completed[2]);
}

bool Profile::SetSettings(const PlayerSettings& Values)
{
	if (Values.Quality != "low" && Values.Quality != "medium" && Values.Quality != "high")
	{
		return false;
	}

	if (!std::isfinite(Values.SoundPan) || Values.SoundPan < 0 || Values.SoundPan > 10 || Values.SoundVolume < 0 ||
		Values.SoundVolume > 100 || Values.SmokeMax < 0 || Values.SmokeMax > 10000 || Values.TimeScale < 50 ||
		Values.TimeScale > 200 || !std::isfinite(Values.WaveSpace) || Values.WaveSpace < 1 || Values.WaveSpace > 120)
	{
		return false;
	}

	Settings = Values;
	// Older profiles allowed lowering visual quality and suppressing exhaust.
	Settings.Quality = "high";
	Settings.Smoke = true;
	Settings.SmokeMax = PlayerSettings{}.SmokeMax;
	return true;
}

bool Profile::Load(const std::filesystem::path& Path)
{
	std::ifstream Input(Path, std::ios::binary | std::ios::ate);
	std::streamoff Size = Input.tellg();

	if (Size <= 0 || Size > static_cast<std::streamoff>(MaxBytes))
	{
		return false;
	}

	std::string Text(static_cast<std::size_t>(Size), '\0');
	Input.seekg(0);

	if (!Input.read(Text.data(), Size))
	{
		return false;
	}

	try
	{
		json Data = json::parse(Text, GameDataGuard{});
		Profile Pending;
		const json& Levels = Data.at("MapsSaved");
		const json& BestGames = Data.at("BestGames");

		const int Version = ProfileFormat::Integer(Data.at("Version"));

		if (!Levels.is_array() || !BestGames.is_object() ||
			!Pending.SetSettings(ProfileFormat::ReadSettings(Data.at("Settings"))))
		{
			return false;
		}

		if (Version == 1)
		{
			ModValues Legacy;

			if (!ModLibrary::Import(Data.at("Mods").dump(), Legacy))
			{
				return false;
			}

			if (!Legacy.empty())
			{
				Pending.ModLayers.push_back({"Legacy", std::move(Legacy)});
			}
		}
		else if (Version == 2)
		{
			const json& Layers = Data.at("ModLayers");

			if (!Layers.is_array() || !ModLibrary::Import(Data.at("ModEdits").dump(), Pending.ModEdits))
			{
				return false;
			}

			std::set<std::string> Names;

			for (const json& Layer : Layers)
			{
				ModLayer Entry;
				Layer.at("Name").get_to(Entry.Name);
				Layer.at("Enabled").get_to(Entry.Enabled);

				if (!ProfileFormat::Text(Entry.Name) || !Names.insert(Entry.Name).second ||
					!ModLibrary::Import(Layer.at("Values").dump(), Entry.Values) || Entry.Values.empty())
				{
					return false;
				}

				Pending.ModLayers.push_back(std::move(Entry));
			}
		}
		else
		{
			return false;
		}

		Pending.MergeMods();
		Pending.SetProgress(ProfileFormat::ReadProgress(Data.at("Progress")));
		Data.at("ModesComplete").get_to(Pending.Completed);

		for (const json& Item : Levels)
		{
			Level Map;

			if (!MapEditor::Import(Item.dump(), Map) || !Pending.SaveMap(Map))
			{
				return false;
			}
		}

		for (json::const_iterator Item = BestGames.cbegin(); Item != BestGames.cend(); ++Item)
		{
			GameRecord Record;
			Record.Kills = ProfileFormat::Integer(Item->at("Kills"));
			Record.Spent = ProfileFormat::Integer(Item->at("Spent"));
			Record.Score = static_cast<std::int64_t>(Record.Kills) * Record.Spent;
			Record.Wave = ProfileFormat::Integer(Item->at("Wave"));
			Item->at("Date").get_to(Record.Date);
			Item->at("Map").get_to(Record.Map);
			Item->at("Won").get_to(Record.Won);

			if (!ProfileFormat::Text(Item.key()) || Record.Map.size() > 256)
			{
				return false;
			}

			Pending.Records.emplace(Item.key(), std::move(Record));
		}

		*this = std::move(Pending);
		return true;
	}
	catch (const json::exception&)
	{
		return false;
	}
	catch (const std::invalid_argument&)
	{
		return false;
	}
}

bool Profile::Save(const std::filesystem::path& Path) const
{
	try
	{
		json Data = {{"Version", 2},
			{"Settings", ProfileFormat::WriteSettings(Settings)},
			{"Progress", ProfileFormat::WriteProgress(ProgressData)},
			{"ModesComplete", Completed},
			{"ModEdits", json::parse(ModLibrary::Export(ModEdits))},
			{"ModLayers", json::array()},
			{"MapsSaved", json::array()},
			{"BestGames", json::object()}};

		for (const ModLayer& Layer : ModLayers)
		{
			Data["ModLayers"].push_back({{"Name", Layer.Name},
				{"Enabled", Layer.Enabled},
				{"Values", json::parse(ModLibrary::Export(Layer.Values))}});
		}

		for (const Level& Map : Maps)
		{
			Data["MapsSaved"].push_back(json::parse(MapEditor::Export(Map)));
		}

		for (const std::pair<const std::string, GameRecord>& Item : Records)
		{
			const GameRecord& Record = Item.second;
			Data["BestGames"][Item.first] = {{"Kills", Record.Kills},
				{"Spent", Record.Spent},
				{"Wave", Record.Wave},
				{"Date", Record.Date},
				{"Map", Record.Map},
				{"Won", Record.Won}};
		}

		// JSON is the flow-style subset of YAML 1.2. Reuse the import codec for game data.
		std::string Text = Data.dump(2);
		std::string Output;
		Output.reserve(Text.size() + Text.size() / 16);

		for (char Letter : Text)
		{
			if (Letter == '\n')
			{
				Output += '\r';
			}

			Output += Letter;
		}

		return ProfileFormat::Replace(Path, Output + "\r\n");
	}
	catch (const json::exception&)
	{
		return false;
	}
}

bool Profile::DeleteMap(const std::string& Name)
{
	std::vector<Level>::iterator Item = std::ranges::find(Maps, Name, &Level::Name);

	if (Item == Maps.end())
	{
		return false;
	}

	Maps.erase(Item);
	return true;
}

bool Profile::SaveMap(const Level& Map, bool Overwrite)
{
	if (!MapEditor::Valid(Map) || !ProfileFormat::Text(Map.Name))
	{
		return false;
	}

	std::vector<Level>::iterator Item = std::ranges::find(Maps, Map.Name, &Level::Name);

	if (Item == Maps.end())
	{
		Maps.push_back(Map);
		return true;
	}

	if (!Overwrite)
	{
		return false;
	}

	*Item = Map;
	return true;
}

bool Profile::AddMod(const std::string& Name, const ModValues& Values)
{
	if (!ProfileFormat::Text(Name) || Values.empty() ||
		std::ranges::find(ModLayers, Name, &ModLayer::Name) != ModLayers.end() || ModLibrary::Export(Values).empty())
	{
		return false;
	}

	ModLayers.push_back({Name, Values});
	MergeMods();
	return true;
}

bool Profile::AdjustMod(const ModField& Field, int Steps)
{
	// Copy the entire winning curve before editing one entry. Other imported
	// assets remain independent and follow later changes in layer order.
	const std::size_t Dot = Field.Key.find('.', Field.Key.find('.') + 1);
	ModValues Updated;

	if (Dot == std::string::npos)
	{
		Updated[Field.Key] = ModLibrary::Value(Mods, Field);
	}
	else
	{
		const std::string Prefix = Field.Key.substr(0, Dot + 1);

		for (ModValues::const_iterator It = Mods.lower_bound(Prefix); It != Mods.end() && It->first.starts_with(Prefix);
			++It)
		{
			Updated.insert(*It);
		}
	}

	if (!ModLibrary::Adjust(Updated, Field, Steps) || ModLibrary::Export(Updated).empty())
	{
		return false;
	}

	// Returning an inherited value to its factory default must override the import.
	if (Dot == std::string::npos && Updated.empty())
	{
		const ModSource* Source = FindModSource(Field.Key);

		if (Source && (Source->Layer < ModLayers.size() || Source->Contributors > 1))
		{
			Updated[Field.Key] = Field.Default;
		}
	}

	ModLibrary::Reset(ModEdits, Field);
	ModEdits.insert(Updated.begin(), Updated.end());
	MergeMods();
	return true;
}

bool Profile::DeleteMod(std::size_t Index)
{
	if (Index >= ModLayers.size())
	{
		return false;
	}

	ModLayers.erase(ModLayers.begin() + Index);
	MergeMods();
	return true;
}

const ModSource* Profile::FindModSource(const std::string& Key) const
{
	const std::string Asset = Key.substr(0, Key.find('.', Key.find('.') + 1));
	const std::map<std::string, ModSource>::const_iterator Source = ModSources.find(Asset);
	return Source == ModSources.end() ? nullptr : &Source->second;
}

bool Profile::MoveMod(std::size_t Index, std::size_t Destination)
{
	if (Index >= ModLayers.size() || Destination >= ModLayers.size() || Destination == Index)
	{
		return false;
	}

	ModLayer Entry = std::move(ModLayers[Index]);
	ModLayers.erase(ModLayers.begin() + Index);
	ModLayers.insert(ModLayers.begin() + Destination, std::move(Entry));
	MergeMods();
	return true;
}

void Profile::ResetMod(const ModField& Field)
{
	ModLibrary::Reset(ModEdits, Field);
	MergeMods();
}

bool Profile::ToggleMod(std::size_t Index)
{
	if (Index >= ModLayers.size())
	{
		return false;
	}

	ModLayers[Index].Enabled = !ModLayers[Index].Enabled;
	MergeMods();
	return true;
}

bool Profile::Available(const std::string& Mode) const
{
	if (Mode == "challenge")
	{
		return ProgressData.ChallengeOpen;
	}

	if (Mode == "extreme")
	{
		return ProgressData.ExtremeOpen;
	}

	if (Mode == "sandbox")
	{
		return ProgressData.SandboxOpen;
	}

	if (Mode == "sandbox2")
	{
		return ProgressData.SuperSandboxOpen;
	}

	if (Mode == "modding")
	{
		return ProgressData.ModsOpen;
	}

	return Mode == "tutorial" || Mode == "easy" || Mode == "medium" || Mode == "hard" || Mode == "mapping";
}

const GameRecord* Profile::Best(const std::string& Key) const
{
	std::map<std::string, GameRecord>::const_iterator Item = Records.find(Key);
	return Item == Records.end() ? nullptr : &Item->second;
}

std::string Profile::ChallengeKey(const Challenge& Goal)
{
	std::string Objective = "undefined";

	if (Goal.KillGoal > 0)
	{
		Objective = "k," + std::to_string(Goal.KillGoal);
	}
	else if (Goal.WaveGoal > 0)
	{
		Objective = "w," + std::to_string(Goal.WaveGoal);
	}

	std::string Rank = Difficulties.at(static_cast<std::size_t>(Goal.Rank));
	return "challenge;" + Rank + ";" + Objective + ";" + std::to_string(Goal.Cash) + ";" +
		ProfileFormat::Optional(Goal.Seconds) + ";" + ProfileFormat::Optional(Goal.TowerLimit) + ";" +
		ProfileFormat::Encode(Goal.Sizes) + ";" + ProfileFormat::Encode(Goal.Speeds);
}

bool Profile::Complete(const std::string& Mode) const
{
	if (Mode == "tutorial")
	{
		return ProgressData.TutorialDone;
	}

	int Index = ProfileFormat::DifficultyIndex(Mode);
	return Index < 4 ? ProgressData.Completed[Index] : Completed.contains(Mode);
}

bool Profile::Progress(const std::string& Rank, int Kills)
{
	int Index = ProfileFormat::DifficultyIndex(Rank);

	if (Index >= 4 || Kills < Settings::Get().ExtremeKills)
	{
		return false;
	}

	bool Changed = !ProgressData.ExtremeOpen;
	ProgressData.ExtremeOpen = true;

	if (Kills >= Settings::Get().CompletionKills && !ProgressData.Completed[Index])
	{
		ProgressData.Completed[Index] = true;
		ProgressData.SandboxOpen = ProgressData.SandboxOpen || Index == 1;
		ProgressData.SuperSandboxOpen = ProgressData.SuperSandboxOpen || Index == 2;
		ProgressData.ModsOpen = ProgressData.Completed[0] && ProgressData.Completed[1] && ProgressData.Completed[2];
		Changed = true;
	}

	return Changed;
}

bool Profile::Record(const std::string& Key, const World& State, bool Won)
{
	if (!ProfileFormat::Text(Key) || State.Spent < 0 || State.Kills < 0 || State.Wave < 0 ||
		State.Map.Name.size() > 256)
	{
		return false;
	}

	bool Changed = Progress(Key, State.Kills);

	if (Won && Key == "tutorial")
	{
		Changed = Changed || !ProgressData.TutorialDone;
		ProgressData.TutorialDone = true;
		ProgressData.ChallengeOpen = true;
	}
	else if (Won && Key.starts_with("challenge;"))
	{
		Changed = Completed.insert(Key).second || Changed;
	}

	std::int64_t Score = static_cast<std::int64_t>(State.Spent) * State.Kills;
	const GameRecord* Previous = Best(Key);
	bool ByKills = Key.starts_with("challenge;") && Key.find(";k,") != std::string::npos;

	if (Previous && (ByKills ? State.Kills <= Previous->Kills : Score <= Previous->Score))
	{
		return Changed;
	}

	std::int64_t Date =
		std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
	Records[Key] = {Score, State.Kills, State.Spent, State.Wave, Date, State.Map.Name, Won};
	return true;
}

void Profile::ApplyLayer(const ModValues& Values, std::size_t Index)
{
	for (const std::pair<const std::string, double>& Entry : Values)
	{
		const std::string& Key = Entry.first;
		const std::size_t Dot = Key.find('.', Key.find('.') + 1);
		const std::string Asset = Key.substr(0, Dot);
		ModSource& Source = ModSources[Asset];

		if (Source.Contributors == 0 || Source.Layer != Index)
		{
			if (Source.Contributors > 0)
			{
				++ModLayers[Source.Layer].Overridden;

				if (Dot != std::string::npos)
				{
					// An upgrade table or difficulty curve is a single asset. Never
					// retain rows from a longer table in a lower-priority layer.
					const std::string Prefix = Asset + ".";

					for (ModValues::iterator It = Mods.lower_bound(Prefix);
						It != Mods.end() && It->first.starts_with(Prefix);)
					{
						It = Mods.erase(It);
					}
				}
			}

			++Source.Contributors;
			Source.Layer = Index;
		}

		Mods[Key] = Entry.second;
	}
}

void Profile::MergeMods()
{
	Mods.clear();
	ModSources.clear();

	for (std::size_t Index = 0; Index < ModLayers.size(); ++Index)
	{
		ModLayer& Layer = ModLayers[Index];
		Layer.Overridden = 0;

		if (Layer.Enabled)
		{
			ApplyLayer(Layer.Values, Index);
		}
	}

	ApplyLayer(ModEdits, ModLayers.size());
}
