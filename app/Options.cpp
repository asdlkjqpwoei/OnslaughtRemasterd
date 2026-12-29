#include "Stage.h"
#include "DataFiles.h"
#include "Strings.h"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <format>
#include <set>
#include <stdexcept>

static constexpr int FirstPreset = 2000;
static constexpr int Customise = 2020;
static constexpr int ChooseMap = 2021;
static constexpr int FirstRule = 2040;
static constexpr int FirstSetting = 2100;
static constexpr int RestoreDefaults = 2140;
static constexpr int ApplyChanges = 2141;
static constexpr int PreviousRecords = 2200;
static constexpr int NextRecords = 2201;
static constexpr int PageSize = 7;

struct CustomChoices
{
	std::vector<std::array<int, 2>> Objectives;
	std::vector<int> Cash;
	int SandboxCash;
	int SuperSandboxCash;
	std::vector<int> Seconds;
	std::vector<int> TowerLimits;
	std::vector<std::vector<int>> Sizes;
	std::vector<std::vector<int>> Speeds;
	std::map<std::vector<int>, std::string> SizeLabels;
};

template <typename Type> static void CheckChoices(const std::vector<Type>& Values, const char* Field)
{
	if (Values.empty() || std::set<Type>(Values.begin(), Values.end()).size() != Values.size())
	{
		throw std::runtime_error(std::string("Levels.yaml empty or duplicate custom choices in ") + Field);
	}
}

static CustomChoices ReadCustomChoices()
{
	const YAML::Node Data = DataFiles::Levels()["Custom"];

	if (!Data.IsMap() || Data.size() != 8 || !Data["Sizes"].IsSequence())
	{
		throw std::runtime_error("Levels.yaml invalid custom challenge options");
	}

	CustomChoices Choices;
	Choices.Objectives = Data["Objectives"].as<std::vector<std::array<int, 2>>>();
	Choices.Cash = Data["Cash"].as<std::vector<int>>();
	Choices.SandboxCash = Data["SandboxCash"].as<int>();
	Choices.SuperSandboxCash = Data["SuperSandboxCash"].as<int>();
	Choices.Seconds = Data["Seconds"].as<std::vector<int>>();
	Choices.TowerLimits = Data["TowerLimits"].as<std::vector<int>>();
	Choices.Speeds = Data["Speeds"].as<std::vector<std::vector<int>>>();

	for (const YAML::Node& Row : Data["Sizes"])
	{
		if (!Row.IsMap() || Row.size() != (Row["Label"] ? 2 : 1))
		{
			throw std::runtime_error("Levels.yaml invalid custom wave size entry");
		}

		Choices.Sizes.push_back(Row["Values"].as<std::vector<int>>());

		if (Row["Label"])
		{
			Choices.SizeLabels.emplace(Choices.Sizes.back(), Strings::Source(Row["Label"].as<std::string>()));
		}
	}

	CheckChoices(Choices.Objectives, "Objectives");
	CheckChoices(Choices.Seconds, "Seconds");
	CheckChoices(Choices.TowerLimits, "TowerLimits");
	CheckChoices(Choices.Sizes, "Sizes");
	CheckChoices(Choices.Speeds, "Speeds");
	std::vector<int> Funds = Choices.Cash;
	Funds.push_back(Choices.SandboxCash);
	Funds.push_back(Choices.SuperSandboxCash);
	CheckChoices(Funds, "Cash");

	if (Choices.Cash.empty() || std::ranges::min(Funds) < 0 || std::ranges::min(Choices.Seconds) < 0 ||
		std::ranges::min(Choices.TowerLimits) < 0)
	{
		throw std::runtime_error("Levels.yaml invalid custom cash, time or tower limit");
	}

	for (const std::array<int, 2>& Goal : Choices.Objectives)
	{
		if (Goal[0] < 0 || Goal[1] < 0 || (Goal[0] && Goal[1]))
		{
			throw std::runtime_error("Levels.yaml invalid custom kills or waves");
		}
	}

	for (const std::vector<std::vector<int>>* Cycles : {&Choices.Sizes, &Choices.Speeds})
	{
		for (const std::vector<int>& Values : *Cycles)
		{
			if (Values.empty() || std::ranges::min(Values) < 1)
			{
				throw std::runtime_error("Levels.yaml custom wave sizes and speeds must be positive");
			}
		}
	}

	return Choices;
}

static const CustomChoices& ChallengeChoices()
{
	static const CustomChoices Choices = ReadCustomChoices();
	return Choices;
}

static std::string CycleText(const std::vector<int>& Values, bool ShowSizeLabel)
{
	if (ShowSizeLabel)
	{
		const std::map<std::vector<int>, std::string>& Labels = ChallengeChoices().SizeLabels;
		const std::map<std::vector<int>, std::string>::const_iterator Found = Labels.find(Values);

		if (Found != Labels.end())
		{
			return Found->second;
		}
	}

	std::string Label;

	for (const int Value : Values)
	{
		if (!Label.empty())
		{
			Label += ", ";
		}

		Label += std::to_string(Value);
	}

	return Label;
}

static std::string Objective(const Challenge& Goal, bool UseChinese)
{
	if (Goal.KillGoal)
	{
		return Strings::Format("Pattern.Kills", {std::to_string(Goal.KillGoal)}, UseChinese);
	}

	if (Goal.WaveGoal)
	{
		return Strings::Format("Pattern.Waves", {std::to_string(Goal.WaveGoal)}, UseChinese);
	}

	return Goal.Seconds > 0 ? "Options.SurviveTheTimer" : "Options.Endless";
}

template <typename Type> static void Cycle(Type& Value, const std::vector<Type>& Values, int Step)
{
	const typename std::vector<Type>::const_iterator Found = std::ranges::find(Values, Value);
	const int Current = static_cast<int>(Found - Values.begin());
	const int Count = static_cast<int>(Values.size());
	Value = Values[(Current + Count + Step) % Count];
}

static void ChangeRule(Challenge& Goal, int Row, int Step, const PlayerProgress& Progress)
{
	const CustomChoices& Choices = ChallengeChoices();
	Goal.Name = Strings::Source("Options.CustomChallenge");

	switch (Row)
	{
		case 0:
		{
			const int Count = static_cast<int>(Difficulty::Extreme) + (Progress.ExtremeOpen ? 1 : 0);
			Goal.Rank = static_cast<Difficulty>((static_cast<int>(Goal.Rank) + Count + Step) % Count);
			break;
		}
		case 1:
		{
			std::array<int, 2> Target{Goal.KillGoal, Goal.WaveGoal};
			Cycle(Target, Choices.Objectives, Step);
			Goal.KillGoal = Target[0];
			Goal.WaveGoal = Target[1];
			break;
		}
		case 2:
		{
			std::vector<int> Funds = Choices.Cash;

			if (Progress.SandboxOpen)
			{
				Funds.push_back(Choices.SandboxCash);
			}

			if (Progress.SuperSandboxOpen)
			{
				Funds.push_back(Choices.SuperSandboxCash);
			}

			Cycle(Goal.Cash, Funds, Step);
			break;
		}
		case 3:
		{
			Cycle(Goal.Seconds, Choices.Seconds, Step);
			break;
		}
		case 4:
		{
			Cycle(Goal.TowerLimit, Choices.TowerLimits, Step);
			break;
		}
		case 5:
		{
			Cycle(Goal.Sizes, Choices.Sizes, Step);
			break;
		}
		case 6:
		{
			Cycle(Goal.Speeds, Choices.Speeds, Step);
			break;
		}
	}
}

static void ChangeSetting(PlayerSettings& Settings, int Row, int Step, bool Shift)
{
	const int Delta = Step * (Shift ? 5 : 1);

	switch (Row)
	{
		case 0:
		{
			Settings.TimeScale = std::clamp(Settings.TimeScale + 5 * Delta, 50, 200);
			break;
		}
		case 1:
		{
			Settings.WaveSpace = std::clamp(Settings.WaveSpace + Delta, 1.0, 120.0);
			break;
		}
		case 2:
		{
			Settings.WaveFollow = !Settings.WaveFollow;
			break;
		}
		case 3:
		{
			Settings.WaveRemember = !Settings.WaveRemember;
			break;
		}
		case 4:
		{
			Settings.Sound = !Settings.Sound;
			break;
		}
		case 5:
		{
			Settings.SoundVolume = std::clamp(Settings.SoundVolume + Delta, 1, 99);
			break;
		}
		case 6:
		{
			Settings.SoundPan = std::clamp(std::round(Settings.SoundPan * 10 + Delta) / 10, 0.0, 2.0);
			break;
		}
		case 7:
		{
			Settings.SoundNextWave = !Settings.SoundNextWave;
			break;
		}
	}
}

static int PresetNumber(const Challenge& Goal)
{
	const std::vector<Challenge>& Presets = Session::Challenges();

	for (std::size_t Id = 0; Id < Presets.size(); ++Id)
	{
		if (Presets[Id].Name == Goal.Name)
		{
			return static_cast<int>(Id);
		}
	}

	return 0;
}

void Stage::OptionAction(int Code, bool Shift)
{
	if (Screen == Page::Settings)
	{
		if (Code == RestoreDefaults)
		{
			const bool Active = Prefs.ModActive;
			const bool Language = Prefs.UseChinese;
			Prefs = {};
			Prefs.ModActive = Active;
			Prefs.UseChinese = Language;
		}
		else if (Code == ApplyChanges)
		{
			Back();
		}
		else if (Code >= FirstSetting && Code < FirstSetting + 16)
		{
			const int Offset = Code - FirstSetting;
			ChangeSetting(Prefs, Offset / 2, Offset % 2 == 0 ? -1 : 1, Shift);
		}

		return;
	}

	if (Screen == Page::Records)
	{
		const int Last = std::max(0, static_cast<int>(User.GetRecords().size()) - 1) / PageSize;
		Index = std::clamp(Index + (Code == NextRecords ? 1 : -1), 0, Last);
		return;
	}

	if (Screen != Page::Challenge && Screen != Page::Custom)
	{
		return;
	}

	const std::vector<Challenge>& Presets = Session::Challenges();

	if (Code >= FirstPreset && Code < FirstPreset + static_cast<int>(Presets.size()))
	{
		Rules.Goal = Presets[Code - FirstPreset];
		CustomGoal = false;
		Change(Page::Challenge);
		return;
	}

	if (Screen == Page::Challenge)
	{
		Rules.Goal = Presets[PresetNumber(Rules.Goal)];
	}

	if (Code == Customise)
	{
		CustomGoal = Screen == Page::Challenge;
		Change(CustomGoal ? Page::Custom : Page::Challenge);
	}
	else if (Code == ChooseMap)
	{
		CustomGoal = Screen == Page::Custom;
		Rules.Mode = GameMode::Challenge;
		Rules.Rank = Rules.Goal.Rank;
		Change(Page::Maps);
	}
	else if (Screen == Page::Custom && Code >= FirstRule && Code < FirstRule + 14)
	{
		const int Offset = Code - FirstRule;
		ChangeRule(Rules.Goal, Offset / 2, Offset % 2 == 0 ? -1 : 1, User.GetProgress());
	}
}

void Stage::ChallengeMenu()
{
	Header("Options.Challenges");
	const bool Custom = Screen == Page::Custom;
	const std::vector<Challenge>& Presets = Session::Challenges();
	const int SelectedPreset = PresetNumber(Rules.Goal);
	const Challenge& Goal = Custom ? Rules.Goal : Presets[SelectedPreset];
	const PlayerProgress& Progress = User.GetProgress();
	const int Won = static_cast<int>(std::ranges::count(Progress.ChallengesWon, true));
	Text(28, 93, 19, "Options.Presets", Paper, true);
	Text(310,
		96,
		15,
		Strings::Format("Pattern.OfCleared", {std::to_string(Won), std::to_string(Presets.size())}, IsChinese()),
		Mint,
		false,
		0,
		false,
		true);

	for (int Id = 0; Id < static_cast<int>(Presets.size()); ++Id)
	{
		const double LeftEdge = 28 + 212 * (Id / 7);
		const double TopEdge = 132 + 46 * (Id % 7);
		const bool Chosen = !Custom && SelectedPreset == Id;
		Button(LeftEdge, TopEdge, 201, 38, Presets[Id].Name, FirstPreset + Id, Chosen);

		if (Progress.ChallengesWon[Id])
		{
			Disc(LeftEdge + 17, TopEdge + 19, 4, Chosen ? Ink : Mint);
		}
	}

	Button(28, 477, 413, 46, Custom ? "Options.ReturnToPresets" : "Options.CustomiseTheseRules", Customise);
	Plate(464, 88, 448, 448, Panel, 10);
	Text(484, 102, 22, Custom ? "Options.CustomChallenge" : Goal.Name, Amber, true);
	const std::string Key = Profile::ChallengeKey(Goal);
	const GameRecord* Best = User.Best(Key);

	if (Best)
	{
		const std::string Label = Goal.KillGoal
			? Strings::Format("Pattern.PersonalBestKills", {std::to_string(Best->Kills)}, IsChinese())
			: Strings::Format("Pattern.PersonalBest", {std::to_string(Best->Score)}, IsChinese());
		Text(484, 131, 14, Label, Mint, true, 0, false, true);
	}
	else
	{
		Text(484, 131, 14, Custom ? "Options.RuleHelp" : "Options.MapHelp", Muted);
	}

	const std::string Labels[] = {"Options.Difficulty",
		"Options.Objective",
		"Options.StartingCash",
		"Options.TimeLimit",
		"Options.TurretLimit",
		"Options.WaveSizes",
		"Options.SpeedPxS"};
	const std::string Values[] = {RankName(Goal.Rank),
		Objective(Goal, IsChinese()),
		"$" + std::to_string(Goal.Cash),
		Goal.Seconds == 0 ? "Options.Unlimited" : Clock(Goal.Seconds),
		Goal.TowerLimit == 0 ? "Options.Unlimited" : std::to_string(Goal.TowerLimit),
		CycleText(Goal.Sizes, true),
		CycleText(Goal.Speeds, false)};

	for (int Row = 0; Row < 7; ++Row)
	{
		const double Edge = 160 + Row * 42;
		Line(484, Edge, 892, Edge, Slate);
		Text(484, Edge + 11, 16, Labels[Row], Muted);
		Text(759, Edge + 10, 17, Values[Row], Paper, true, 184, true, Row == 1 && (Goal.KillGoal || Goal.WaveGoal));

		if (Custom)
		{
			Button(628, Edge + 5, 31, 31, "<", FirstRule + Row * 2);
			Button(861, Edge + 5, 31, 31, ">", FirstRule + Row * 2 + 1);
		}
	}

	Button(484, 477, 408, 46, "Options.ChooseMap", ChooseMap, true);
}

void Stage::Options()
{
	Header("Battle.Settings");
	Button(630, 18, 180, 32, HasChinese ? "Options.LanguageSwitch" : "Menu.English", 5, false, HasChinese);
	Plate(28, 88, 430, 384, Panel, 10);
	Plate(478, 88, 434, 384, Panel, 10);
	Insignia(18, 425, 118, 20, Muted);
	Insignia(2, 875, 118, 20, Muted);
	Text(48, 105, 21, "Options.Gameplay", Amber, true);
	Text(498, 105, 21, "Options.Audio", Amber, true);
	const std::string Labels[] = {"Options.GameSpeed",
		"Options.WaveInterval",
		"Options.SendOnClear",
		"Options.RememberWaves",
		"Options.SoundEffects",
		"Options.Volume",
		"Options.StereoWidth",
		"Options.WaveAlert"};
	const std::string Values[] = {std::to_string(Prefs.TimeScale) + "%",
		Strings::Format("Pattern.S2", {Amount(Prefs.WaveSpace)}, IsChinese()),
		Prefs.WaveFollow ? "Options.On" : "Options.Off",
		Prefs.WaveRemember ? "Options.On" : "Options.Off",
		Prefs.Sound ? "Options.On" : "Options.Off",
		std::to_string(Prefs.SoundVolume) + "%",
		std::format("{:.1f}", Prefs.SoundPan),
		Prefs.SoundNextWave ? "Options.On" : "Options.Off"};

	for (int Row = 0; Row < 8; ++Row)
	{
		const bool LeftSide = Row < 4;
		const double Start = LeftSide ? 48 : 498;
		const double Edge = 145 + (LeftSide ? Row : Row - 4) * 45;
		const bool Toggle = Row == 2 || Row == 3 || Row == 4 || Row == 7;
		const bool Enabled = LeftSide || Row == 4 || Prefs.Sound;
		const int Code = FirstSetting + Row * 2;
		Line(Start, Edge, Start + 390, Edge, Slate);
		Text(Start, Edge + 12, 17, Labels[Row], Enabled ? Paper : Muted);

		if (Toggle)
		{
			Button(Start + 227, Edge + 6, 163, 32, Values[Row], Code, Values[Row] == "Options.On", Enabled);
		}
		else
		{
			Button(Start + 227, Edge + 6, 33, 32, "-", Code, false, Enabled);
			Text(Start + 309, Edge + 12, 17, Values[Row], Enabled ? Mint : Muted, true, 90, true, true);
			Button(Start + 357, Edge + 6, 33, 32, "+", Code + 1, false, Enabled);
		}
	}

	Line(48, 325, 438, 325, Slate);
	Line(498, 325, 888, 325, Slate);

	Plate(490, 336, 408, 120, Ink, 7);

	for (int I = 1; I < 16; ++I)
	{
		const double XGrid = 490 + 25.5 * I;
		Line(XGrid, 342, XGrid, 450, IM_COL32(69, 115, 132, 85), 0.72);
	}

	for (int I = -2; I <= 2; ++I)
	{
		Line(496, 396 + I * 20, 892, 396 + I * 20, IM_COL32(69, 115, 132, 95), 0.8);
	}

	for (int I = 0; I < 45; ++I)
	{
		const double Band = std::abs(std::sin(I * 0.55) * std::sin(I * 0.217) * std::sin((I + 1) * 0.069));
		const double Height = Prefs.Sound ? 3 + Band * Prefs.SoundVolume : 3;
		const double Start = 499 + I * 8.7;
		Box(Start - 1.25, 394 - Height / 2, 7.5, Height + 4, Prefs.Sound ? IM_COL32(42, 245, 194, 36) : Ink, 2);
		Box(Start, 396 - Height / 2, 5, Height, Prefs.Sound ? Mint : Slate, 1);
		Box(Start, 396 - Height / 2, 5, 1, Prefs.Sound ? Paper : Muted);
	}

	Text(48, 344, 15, Prefs.WaveFollow ? "Options.SendOnClearHint" : "Options.SendOnTimerHint", Muted, false, 380);
	Text(48, 393, 15, Prefs.WaveRemember ? "Options.RememberHint" : "Options.ResetHint", Muted, false, 375);
	Text(28, 507, 15, "Options.ShiftHint", Muted);
	Button(544, 494, 167, 40, "Options.RestoreDefaults", RestoreDefaults);
	Button(724, 494, 188, 40, "Options.SaveAndReturn", ApplyChanges, true);
}

static std::string RecordTitle(const std::string& Key)
{
	if (!Key.starts_with("challenge;"))
	{
		std::string Title = Key;

		if (!Title.empty() && Title.front() >= 'a' && Title.front() <= 'z')
		{
			Title.front() = static_cast<char>(Title.front() - 'a' + 'A');
		}

		return Title;
	}

	for (const Challenge& Preset : Session::Challenges())
	{
		if (Key == Profile::ChallengeKey(Preset))
		{
			return Preset.Name;
		}
	}

	return "Options.CustomChallenge";
}

static std::string DateText(std::int64_t Timestamp)
{
	const std::time_t Seconds = static_cast<std::time_t>(Timestamp);
	std::tm Date{};

	if (Seconds < 0 || Seconds > 32535215999LL || localtime_s(&Date, &Seconds) != 0)
	{
		return "-";
	}

	return std::format("{:04}-{:02}-{:02}", Date.tm_year + 1900, Date.tm_mon + 1, Date.tm_mday);
}

void Stage::Journal()
{
	Header("Options.PersonalRecords");
	const PlayerProgress& Progress = User.GetProgress();
	const std::map<std::string, GameRecord>& Records = User.GetRecords();
	const int Cleared = static_cast<int>(std::ranges::count(Progress.ChallengesWon, true));
	const int Ranks = static_cast<int>(std::ranges::count(Progress.Completed, true));
	const int Pages = std::max(1, (static_cast<int>(Records.size()) + PageSize - 1) / PageSize);
	const std::string Names[] = {
		"Options.DifficultyClears", "Options.ChallengesWon", "Options.MapsSaved", "Options.PersonalBests"};
	const std::string Counts[] = {std::format("{} / 4", Ranks),
		std::format("{} / 14", Cleared),
		std::to_string(User.GetMaps().size()),
		std::to_string(Records.size())};

	for (int Id = 0; Id < 4; ++Id)
	{
		const double Start = 28 + Id * 224;
		Plate(Start, 88, 212, 80, Panel, 8);
		Text(Start + 16, 99, 15, Names[Id], Muted);
		Text(Start + 16, 121, 28, Counts[Id], Paper, true);
	}

	if (Records.empty())
	{
		Text(28, 197, 22, "Options.YourFirstRun", Amber, true);
		Text(28, 230, 16, "Journal.SaveHint", Muted);
		const std::string Goals[] = {"Options.OpenTheQuickTutorial",
			"Journal.ExtremeGoal",
			"Journal.SandboxGoal",
			"Journal.SuperSandboxGoal",
			"Options.CompleteEasyMediumAndHard"};
		const std::string Rewards[] = {"Options.Challenges",
			"Options.ExtremeMode",
			"Options.Sandbox",
			"Options.SuperSandbox",
			"Options.ModEditing"};
		const bool Ready[] = {Progress.ChallengeOpen,
			Progress.ExtremeOpen,
			Progress.SandboxOpen,
			Progress.SuperSandboxOpen,
			Progress.ModsOpen};

		for (int Row = 0; Row < 5; ++Row)
		{
			const double Edge = 273 + Row * 50;
			Line(28, Edge, 912, Edge, Slate);
			Disc(41, Edge + 25, 4, Ready[Row] ? Mint : Slate);
			Text(61, Edge + 14, 17, Goals[Row], Paper);
			Text(585, Edge + 14, 17, Rewards[Row], Ready[Row] ? Mint : Muted, true);
			Text(818, Edge + 15, 15, Ready[Row] ? "Options.Unlocked" : "Options.Locked", Ready[Row] ? Mint : Muted);
		}

		return;
	}

	const std::string Columns[] = {"Options.Mode",
		"Options.Map",
		"Options.Wave",
		"Journal.Kills",
		"Options.Spent",
		"Options.Score",
		"Options.Date"};
	constexpr double Centres[] = {111, 270, 389, 468, 568, 708, 851};
	constexpr double Widths[] = {150, 144, 68, 70, 112, 150, 104};

	for (int Column = 0; Column < 7; ++Column)
	{
		Text(Centres[Column], 195, 15, Columns[Column], Muted, true, Widths[Column], true);
	}

	std::map<std::string, GameRecord>::const_iterator It = Records.begin();
	std::advance(It, std::min(Index * PageSize, static_cast<int>(Records.size())));

	for (int Row = 0; Row < PageSize && It != Records.end(); ++Row, ++It)
	{
		const GameRecord& Entry = It->second;
		const double Edge = 224 + Row * 38;
		Line(28, Edge, 912, Edge, Slate);
		const std::string Values[] = {RecordTitle(It->first),
			FitName(Entry.Map, 142),
			std::to_string(Entry.Wave),
			std::to_string(Entry.Kills),
			"$" + std::to_string(Entry.Spent),
			std::to_string(Entry.Score),
			DateText(Entry.Date)};

		for (int Column = 0; Column < 7; ++Column)
		{
			const ImU32 Color = Column == 5 ? Amber : Column == 0 && User.Complete(It->first) ? Mint : Paper;
			Text(Centres[Column],
				Edge + 10,
				16,
				Values[Column],
				Color,
				Column == 0 || Column == 5,
				Widths[Column],
				true,
				Column == 1);
		}
	}

	Text(28, 509, 15, "Journal.ScoreHint", Muted);
	Button(668, 499, 72, 36, "Options.Prev", PreviousRecords, false, Index > 0);
	Text(790, 507, 16, std::format("{} / {}", Index + 1, Pages), Paper, true, 80, true);
	Button(840, 499, 72, 36, "Weapon.Next", NextRecords, false, Index + 1 < Pages);
}
