#include "Session.h"
#include "DataFiles.h"
#include "Profile.h"
#include "Strings.h"

#include <algorithm>
#include <iterator>
#include <set>
#include <stdexcept>
#include <string_view>

static std::vector<Challenge> ReadChallenges()
{
	constexpr std::string_view Ranks[] = {"Easy", "Medium", "Hard", "Extreme"};
	const YAML::Node Rows = DataFiles::Levels()["Challenges"];
	constexpr std::size_t Slots = PlayerProgress{}.ChallengesWon.size();

	if (!Rows.IsSequence() || Rows.size() != Slots)
	{
		throw std::runtime_error("Levels.yaml challenge count does not match saved progress");
	}

	std::vector<Challenge> Presets(Slots);
	std::set<std::string> Names;
	std::set<std::string> Records;

	for (const YAML::Node& Row : Rows)
	{
		const std::size_t Slot = Row["Slot"].as<std::size_t>();
		const std::string Key = Row["Name"].as<std::string>();
		const std::string Rank = Row["Difficulty"].as<std::string>();
		const std::string_view* Match = std::ranges::find(Ranks, std::string_view(Rank));

		if (Row.size() != 10 || Slot == 0 || Slot > Slots || !Presets[Slot - 1].Name.empty() ||
			!Key.starts_with("Challenge.") || !Names.insert(Key).second || Match == std::end(Ranks))
		{
			throw std::runtime_error("Levels.yaml invalid challenge entry " + Key);
		}

		Challenge& Goal = Presets[Slot - 1];
		Goal.Name = Strings::Source(Key);
		Goal.Rank = static_cast<Difficulty>(Match - Ranks);
		Goal.Cash = Row["Cash"].as<int>();
		Goal.KillGoal = Row["Kills"].as<int>();
		Goal.WaveGoal = Row["Waves"].as<int>();
		Goal.Seconds = Row["Seconds"].as<int>();
		Goal.TowerLimit = Row["TowerLimit"].as<int>();
		Goal.Sizes = Row["Sizes"].as<std::vector<int>>();
		Goal.Speeds = Row["Speeds"].as<std::vector<int>>();

		if (std::min({Goal.Cash, Goal.KillGoal, Goal.WaveGoal, Goal.Seconds, Goal.TowerLimit}) < 0 ||
			(!Goal.KillGoal && !Goal.WaveGoal && !Goal.Seconds) || (Goal.KillGoal && Goal.WaveGoal) ||
			Goal.Sizes.empty() || Goal.Speeds.empty() || std::ranges::min(Goal.Sizes) < 1 ||
			std::ranges::min(Goal.Speeds) < 1 || !Records.insert(Profile::ChallengeKey(Goal)).second)
		{
			throw std::runtime_error("Levels.yaml invalid or duplicate challenge rules " + Key);
		}
	}

	return Presets;
}

static std::vector<TutorialPage> ReadTutorial()
{
	const YAML::Node Rows = DataFiles::Levels()["Tutorial"];

	// The guide has fixed pages for selection, upgrades and the one-time cash grant.
	if (!Rows.IsSequence() || Rows.size() != 36)
	{
		throw std::runtime_error("Levels.yaml requires the complete tutorial");
	}

	std::vector<TutorialPage> Pages;
	Pages.reserve(Rows.size());

	for (const YAML::Node& Row : Rows)
	{
		const std::string Title = Row["Title"].as<std::string>();
		const std::string Text = Row["Text"].as<std::string>();
		const std::string Target = Row["Target"].as<std::string>();
		const bool ShowNow = Row["ShowNow"].as<bool>();

		const int CashGrant = Row["CashGrant"] ? Row["CashGrant"].as<int>() : 0;

		if (Row.size() != (Row["CashGrant"] ? 5 : 4) || !Title.starts_with("Tutorial.") ||
			(!Text.empty() && !Text.starts_with("Tutorial.")) || (ShowNow && Target.empty()) || CashGrant < 0 ||
			(CashGrant > 0 && Target != "Cash"))
		{
			throw std::runtime_error("Levels.yaml invalid tutorial entry " + Title);
		}

		Pages.push_back(
			{Strings::Source(Title), Text.empty() ? "" : Strings::Source(Text), Target, ShowNow, CashGrant});
	}

	return Pages;
}

const std::vector<Challenge>& Session::Challenges()
{
	static const std::vector<Challenge> Presets = ReadChallenges();
	return Presets;
}

const std::vector<TutorialPage>& Session::Tutorial()
{
	static const std::vector<TutorialPage> Pages = ReadTutorial();
	return Pages;
}
