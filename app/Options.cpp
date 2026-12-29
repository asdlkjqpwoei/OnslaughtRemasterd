#include "Stage.h"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <format>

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

static std::string CycleText(const std::vector<int>& Values)
{
	std::string Label;

	for (const int Value : Values)
	{
		if (!Label.empty())
		{
			Label += ", ";
		}

		Label += std::to_string(Value);
	}

	if (Values.size() == 10)
	{
		return "10 to 1";
	}

	if (Values.size() == 8)
	{
		return "10, 5 (x3), 10, 1";
	}

	return Label;
}

static std::string Objective(const Challenge& Goal)
{
	if (Goal.KillGoal)
	{
		return std::to_string(Goal.KillGoal) + " kills";
	}

	if (Goal.WaveGoal)
	{
		return std::to_string(Goal.WaveGoal) + " waves";
	}

	return Goal.Seconds > 0 ? "Survive the timer" : "Endless";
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
	Goal.Name = "Custom challenge";

	switch (Row)
	{
		case 0:
		{
			const int Count = Progress.ExtremeOpen ? 4 : 3;
			Goal.Rank = static_cast<Difficulty>((static_cast<int>(Goal.Rank) + Count + Step) % Count);
			break;
		}
		case 1:
		{
			const int Value = Goal.KillGoal ? Goal.KillGoal / 500 - 1 : Goal.WaveGoal / 50;
			const int Next = (Value + 21 + Step) % 21;
			Goal.KillGoal = Next % 2 == 1 ? ((Next + 1) / 2) * 1000 : 0;
			Goal.WaveGoal = Next % 2 == 0 ? Next * 50 : 0;
			break;
		}
		case 2:
		{
			std::vector<int> Funds{30, 500, 3000};

			if (Progress.SandboxOpen)
			{
				Funds.push_back(50000);
			}

			if (Progress.SuperSandboxOpen)
			{
				Funds.push_back(1000000);
			}

			Cycle(Goal.Cash, Funds, Step);
			break;
		}
		case 3:
		{
			Cycle(Goal.Seconds, {0, 60, 120, 180, 240, 280, 300, 360, 420, 480, 540, 600, 900, 1200, 1500, 1800}, Step);
			break;
		}
		case 4:
		{
			Cycle(Goal.TowerLimit, {0, 5, 7, 8, 9, 10, 15, 20, 30, 40, 50}, Step);
			break;
		}
		case 5:
		{
			static const std::vector<std::vector<int>> Sizes{{10},
				{5},
				{3},
				{2},
				{1},
				{1, 2, 3},
				{10, 9, 8, 7, 6, 5, 4, 3, 2, 1},
				{5, 4, 3, 2, 1},
				{10, 1},
				{10, 10, 10, 1},
				{10, 5, 10, 5, 10, 5, 10, 1}};
			Cycle(Goal.Sizes, Sizes, Step);
			break;
		}
		case 6:
		{
			static const std::vector<std::vector<int>> Speeds{
				{60}, {90}, {40}, {120}, {60, 40}, {90, 40}, {40, 60, 90}};
			Cycle(Goal.Speeds, Speeds, Step);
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
	Header("Challenges");
	const bool Custom = Screen == Page::Custom;
	const std::vector<Challenge>& Presets = Session::Challenges();
	const int SelectedPreset = PresetNumber(Rules.Goal);
	const Challenge& Goal = Custom ? Rules.Goal : Presets[SelectedPreset];
	const PlayerProgress& Progress = User.GetProgress();
	const int Won = static_cast<int>(std::ranges::count(Progress.ChallengesWon, true));
	Text(28, 93, 19, "Presets", Paper, true);
	Text(310, 96, 15, std::format("{} of {} cleared", Won, Presets.size()), Mint);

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

	Button(28, 477, 413, 46, Custom ? "Return to presets" : "Customise these rules", Customise);
	Plate(464, 88, 448, 448, Panel, 10);
	Text(484, 102, 22, Custom ? "Custom challenge" : Goal.Name, Amber, true);
	const std::string Key = Profile::ChallengeKey(Goal);
	const GameRecord* Best = User.Best(Key);

	if (Best)
	{
		const std::string Label = Goal.KillGoal ? std::format("{} kills", Best->Kills) : std::to_string(Best->Score);
		Text(484, 131, 14, "Personal best   " + Label, Mint, true);
	}
	else
	{
		Text(484,
			131,
			14,
			Custom ? "Use the arrows to change a rule." : "Select a map to make your first attempt.",
			Muted);
	}

	const std::string Labels[] = {
		"Difficulty", "Objective", "Starting cash", "Time limit", "Turret limit", "Wave sizes", "Speed (px/s)"};
	const std::string Values[] = {RankName(Goal.Rank),
		Objective(Goal),
		"$" + std::to_string(Goal.Cash),
		Goal.Seconds == 0 ? "Unlimited" : Clock(Goal.Seconds),
		Goal.TowerLimit == 0 ? "Unlimited" : std::to_string(Goal.TowerLimit),
		CycleText(Goal.Sizes),
		CycleText(Goal.Speeds)};

	for (int Row = 0; Row < 7; ++Row)
	{
		const double Edge = 160 + Row * 42;
		Line(484, Edge, 892, Edge, Slate);
		Text(484, Edge + 11, 16, Labels[Row], Muted);
		Text(759, Edge + 10, 17, Values[Row], Paper, true, 184, true);

		if (Custom)
		{
			Button(628, Edge + 5, 31, 31, "<", FirstRule + Row * 2);
			Button(861, Edge + 5, 31, 31, ">", FirstRule + Row * 2 + 1);
		}
	}

	Button(484, 477, 408, 46, "Choose map", ChooseMap, true);
}

void Stage::Options()
{
	Header("Settings");
	Button(630,
		18,
		180,
		32,
		IsChinese() ? "语言    /    English" : (HasChinese ? "Language    /    中文" : "English"),
		5,
		false,
		HasChinese);
	Plate(28, 88, 430, 384, Panel, 10);
	Plate(478, 88, 434, 384, Panel, 10);
	Insignia(18, 425, 118, 20, Muted);
	Insignia(2, 875, 118, 20, Muted);
	Text(48, 105, 21, "Gameplay", Amber, true);
	Text(498, 105, 21, IsChinese() ? "音频" : "Audio", Amber, true);
	const std::string Labels[] = {"Game speed",
		"Wave interval",
		"Send on clear",
		"Remember waves",
		"Sound effects",
		"Volume",
		"Stereo width",
		"Wave alert"};
	const std::string Values[] = {std::to_string(Prefs.TimeScale) + "%",
		Amount(Prefs.WaveSpace) + " s",
		Prefs.WaveFollow ? "On" : "Off",
		Prefs.WaveRemember ? "On" : "Off",
		Prefs.Sound ? "On" : "Off",
		std::to_string(Prefs.SoundVolume) + "%",
		std::format("{:.1f}", Prefs.SoundPan),
		Prefs.SoundNextWave ? "On" : "Off"};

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
			Button(Start + 227, Edge + 6, 163, 32, Values[Row], Code, Values[Row] == "On", Enabled);
		}
		else
		{
			Button(Start + 227, Edge + 6, 33, 32, "-", Code, false, Enabled);
			Text(Start + 309, Edge + 12, 17, Values[Row], Enabled ? Mint : Muted, true, 90, true);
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

	Text(48,
		344,
		15,
		Prefs.WaveFollow ? "Clearing the road sends the next wave early."
						 : "The next wave waits for the timer or the Space key.",
		Muted,
		false,
		380);
	Text(48,
		393,
		15,
		Prefs.WaveRemember ? "New games use this wave interval and send rule."
						   : "New games reset to a 20-second interval with Send on clear off.",
		Muted,
		false,
		375);
	Text(28, 507, 15, "Hold Shift to adjust numbers in larger steps.", Muted);
	Button(544, 494, 167, 40, "Restore defaults", RestoreDefaults);
	Button(724, 494, 188, 40, "Save and return", ApplyChanges, true);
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

	return "Custom challenge";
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
	Header("Personal records");
	const PlayerProgress& Progress = User.GetProgress();
	const std::map<std::string, GameRecord>& Records = User.GetRecords();
	const int Cleared = static_cast<int>(std::ranges::count(Progress.ChallengesWon, true));
	const int Ranks = static_cast<int>(std::ranges::count(Progress.Completed, true));
	const int Pages = std::max(1, (static_cast<int>(Records.size()) + PageSize - 1) / PageSize);
	const std::string Names[] = {"Difficulty clears", "Challenges won", "Maps saved", "Personal bests"};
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
		Text(28, 197, 22, "Your first run", Amber, true);
		Text(28, 230, 16, "Finish a game to save your best result for that mode on this computer.", Muted);
		const std::string Goals[] = {"Open the quick tutorial",
			"Get 2,000 kills in one normal game",
			"Get 4,000 kills on Medium",
			"Get 4,000 kills on Hard",
			"Complete Easy, Medium and Hard"};
		const std::string Rewards[] = {"Challenges", "Extreme mode", "Sandbox", "Super sandbox", "Mod editing"};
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
			Text(818, Edge + 15, 15, Ready[Row] ? "Unlocked" : "Locked", Ready[Row] ? Mint : Muted);
		}

		return;
	}

	const std::string Columns[] = {"Mode", "Map", "Wave", "Kills", "Spent", "Score", "Date"};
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

	Text(28, 509, 15, "Score equals cash spent times kills. Kill targets use your best kill count.", Muted);
	Button(668, 499, 72, 36, "Prev", PreviousRecords, false, Index > 0);
	Text(790, 507, 16, std::format("{} / {}", Index + 1, Pages), Paper, true, 80, true);
	Button(840, 499, 72, 36, "Next", NextRecords, false, Index + 1 < Pages);
}
