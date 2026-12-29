#include "Session.h"
#include "DataFiles.h"
#include "Profile.h"
#include "Strings.h"

#include <set>
#include <stdexcept>

static Vec MapPoint(const YAML::Node& Point)
{
	if (!Point.IsSequence() || Point.size() != 2)
	{
		throw std::runtime_error("Levels.yaml expected a two-coordinate point");
	}

	return {Point[0].as<double>(), Point[1].as<double>()};
}

static std::vector<Level> ReadMaps()
{
	const YAML::Node Rows = DataFiles::Levels()["Maps"];

	// The map picker has twelve slots. The tutorial is opened via Maps().back().
	if (!Rows.IsSequence() || Rows.size() != 13)
	{
		throw std::runtime_error("Levels.yaml requires twelve maps and a tutorial");
	}

	std::vector<Level> Layouts;
	Layouts.reserve(Rows.size());
	std::set<std::string> Names;

	for (const YAML::Node& Row : Rows)
	{
		const std::string Key = Row["Name"].as<std::string>();
		const YAML::Node Path = Row["Path"];

		if (Row.size() != 3 || !Path.IsSequence() || !Key.starts_with("Map.") || !Names.insert(Key).second ||
			(Key == "Map.QuickTutorial") != (Layouts.size() + 1 == Rows.size()))
		{
			throw std::runtime_error("Levels.yaml invalid map entry " + Key);
		}

		Level& Map = Layouts.emplace_back();
		Map.Name = Strings::Source(Key);
		Map.Base = MapPoint(Row["Base"]);
		Map.Path.reserve(Path.size());

		for (const YAML::Node& Point : Path)
		{
			Map.Path.push_back(MapPoint(Point));
		}

		if (!MapEditor::Valid(Map))
		{
			throw std::runtime_error("Levels.yaml invalid map geometry " + Key);
		}
	}

	return Layouts;
}

const std::vector<Level>& Session::Maps()
{
	static const std::vector<Level> Layouts = ReadMaps();
	return Layouts;
}
