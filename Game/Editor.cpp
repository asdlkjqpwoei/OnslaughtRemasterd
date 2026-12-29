#include "Profile.h"

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>

using nlohmann::json;

class MapGeometry
{
	public:
		MapGeometry() = delete;

		static Vec Center(Vec Anchor);
		static Vec Entry(Vec Anchor, Vec From);
		static Vec Grid(Vec Position);
		static bool Inside(Vec Position, double Height);
		static Vec ReadPoint(const json& Point);
		static bool Same(Vec Left, Vec Right);
};

Vec MapGeometry::Center(Vec Anchor)
{
	return {Anchor.X + 50, Anchor.Y + 47};
}

Vec MapGeometry::Entry(Vec Anchor, Vec From)
{
	// BP1 through BP31 in the original WaypointBase sprite, in display order.
	static constexpr Vec Gates[] = {{8.5, 20.5},
		{14.95, 17},
		{24.9, 17},
		{34.85, 17},
		{44.8, 17},
		{54.75, 17},
		{64.7, 17},
		{74.65, 17},
		{84.6, 17},
		{91.05, 20.5},
		{95, 25.55},
		{95, 34.1},
		{95, 42.65},
		{95, 51.2},
		{95, 59.75},
		{95, 68.3},
		{91.5, 73.35},
		{85, 77},
		{75, 77},
		{65, 77},
		{55, 77},
		{45, 77},
		{35, 77},
		{25, 77},
		{15, 77},
		{8.5, 73.5},
		{5, 67},
		{5, 57},
		{5, 47},
		{5, 37},
		{5, 27}};
	Vec Best{};
	double Nearest = 1e8;

	for (Vec Offset : Gates)
	{
		Vec Point{Anchor.X + Offset.X, Anchor.Y + Offset.Y};
		double Distance = std::hypot(Point.X - From.X, Point.Y - From.Y);

		if (Distance < Nearest)
		{
			Nearest = Distance;
			Best = Point;
		}
	}

	return Best;
}

Vec MapGeometry::Grid(Vec Position)
{
	// The earlier point wins ties in the four-corner distance comparison.
	return {std::ceil((Position.X - 10) / 20) * 20, std::ceil((Position.Y - 10) / 20) * 20};
}

bool MapGeometry::Inside(Vec Position, double Height)
{
	return Position.X >= 0 && Position.X <= 720 && Position.Y >= 0 && Position.Y <= Height;
}

Vec MapGeometry::ReadPoint(const json& Point)
{
	return {Point.at("x").get<double>(), Point.at("y").get<double>()};
}

bool MapGeometry::Same(Vec Left, Vec Right)
{
	return std::hypot(Left.X - Right.X, Left.Y - Right.Y) < 0.001;
}

MapEditor::MapEditor()
{
	Clear();
}

void MapEditor::Clear()
{
	Current = {"", {{20, 240}, {595, 240}}, {590, 193}};
	Selection = -1;
	Changed = false;
}

bool MapEditor::Load(const Level& Map)
{
	if (!Valid(Map))
	{
		return false;
	}

	Current = Map;
	Selection = -1;
	Changed = false;
	return true;
}

bool MapEditor::Valid(const Level& Map)
{
	if (Map.Path.size() < 2 || Map.Path.size() > 1024 || !MapGeometry::Inside(MapGeometry::Center(Map.Base), 480))
	{
		return false;
	}

	for (std::size_t Index = 0; Index + 1 < Map.Path.size(); ++Index)
	{
		if (!MapGeometry::Inside(Map.Path[Index], 480) || MapGeometry::Same(Map.Path[Index], Map.Path[Index + 1]))
		{
			return false;
		}
	}

	Vec End = Map.Path.back();
	return std::abs(End.X - Map.Base.X - 50) <= 55 && std::abs(End.Y - Map.Base.Y - 47) <= 52;
}

void MapEditor::Align()
{
	Level Previous = Current;

	for (std::size_t Index = 0; Index + 1 < Current.Path.size(); ++Index)
	{
		Current.Path[Index] = MapGeometry::Grid(Current.Path[Index]);
	}

	Current.Base = MapGeometry::Grid(Current.Base);
	ConnectBase();

	if (!Valid(Current))
	{
		Current = std::move(Previous);
		return;
	}

	Changed = true;
}

bool MapEditor::Append(Vec Position, bool AtStart)
{
	return Insert(AtStart ? 1 : static_cast<int>(Current.Path.size()) - 1, Position);
}

bool MapEditor::Erase()
{
	if (Selection < 1 || Selection >= static_cast<int>(Current.Path.size()) - 1)
	{
		return false;
	}

	Level Previous = Current;
	Current.Path.erase(Current.Path.begin() + Selection);
	ConnectBase();

	if (!Valid(Current))
	{
		Current = std::move(Previous);
		return false;
	}

	Selection = -1;
	Changed = true;
	return true;
}

bool MapEditor::Insert(int Before, Vec Position)
{
	if (Before < 1 || Before >= static_cast<int>(Current.Path.size()) || Current.Path.size() >= 1024 ||
		!MapGeometry::Inside(Position, 465))
	{
		return false;
	}

	if (Snapping)
	{
		Position = {std::floor(Position.X / 20) * 20, std::floor(Position.Y / 20) * 20};
	}

	for (const Vec& Point : Current.Path)
	{
		if (MapGeometry::Same(Position, Point))
		{
			return false;
		}
	}

	if (Before == static_cast<int>(Current.Path.size()) - 1 &&
		MapGeometry::Same(Position, MapGeometry::Entry(Current.Base, Position)))
	{
		return false;
	}

	Current.Path.insert(Current.Path.begin() + Before, Position);
	Selection = Before;
	ConnectBase();
	Changed = true;
	return true;
}

bool MapEditor::Move(Vec Position)
{
	if (Selection < 0)
	{
		return false;
	}

	if (Selection == static_cast<int>(Current.Path.size()) - 1)
	{
		return SetBase(Position);
	}

	if (Selection == 0)
	{
		return SetStart(Position);
	}

	if (!MapGeometry::Inside(Position, 480))
	{
		return false;
	}

	Vec Previous = Current.Path[Selection];
	Current.Path[Selection] = Snap(Position);
	ConnectBase();

	if (!Valid(Current))
	{
		Current.Path[Selection] = Previous;
		ConnectBase();
		return false;
	}

	Changed = Changed || !MapGeometry::Same(Previous, Current.Path[Selection]);
	return true;
}

bool MapEditor::Nudge(int Dx, int Dy)
{
	if (Selection < 1 || Selection >= static_cast<int>(Current.Path.size()) - 1)
	{
		return false;
	}

	Vec Position = Current.Path[Selection];
	Position.X = std::clamp(Position.X + Dx, 0.0, 720.0);
	Position.Y = std::clamp(Position.Y + Dy, 0.0, 480.0);
	bool SnapBefore = Snapping;
	Snapping = false;
	bool Moved = Move(Position);
	Snapping = SnapBefore;
	return Moved;
}

bool MapEditor::Select(int Index)
{
	Selection = Index >= 0 && Index < static_cast<int>(Current.Path.size()) ? Index : -1;
	return Selection >= 0;
}

bool MapEditor::SelectAt(Vec Position, double Radius)
{
	Selection = -1;

	for (int Index = 0; Index < static_cast<int>(Current.Path.size()); ++Index)
	{
		Vec Point = Current.Path[Index];
		double Distance = std::hypot(Position.X - Point.X, Position.Y - Point.Y);

		if (Index == static_cast<int>(Current.Path.size()) - 1)
		{
			Point = MapGeometry::Center(Current.Base);
			Distance = std::min(Distance, std::hypot(Position.X - Point.X, Position.Y - Point.Y));
		}

		if (Distance <= Radius)
		{
			Radius = Distance;
			Selection = Index;
		}
	}

	return Selection >= 0;
}

bool MapEditor::SetBase(Vec Position)
{
	Vec Anchor = Snap({Position.X - 50, Position.Y - 47});

	if (!MapGeometry::Inside(MapGeometry::Center(Anchor), 445))
	{
		return false;
	}

	Vec Entry = MapGeometry::Entry(Anchor, Current.Path[Current.Path.size() - 2]);

	if (MapGeometry::Same(Entry, Current.Path[Current.Path.size() - 2]))
	{
		return false;
	}

	Current.Base = Anchor;
	Current.Path.back() = Entry;
	Changed = true;
	return true;
}

bool MapEditor::SetStart(Vec Position)
{
	Position = Snap(Position);

	if (!MapGeometry::Inside(Position, 465) || MapGeometry::Same(Position, Current.Path[1]))
	{
		return false;
	}

	if (Current.Path.size() == 2 && MapGeometry::Same(Position, MapGeometry::Entry(Current.Base, Position)))
	{
		return false;
	}

	Current.Path.front() = Position;
	ConnectBase();
	Changed = true;
	return true;
}

std::string MapEditor::Export(const Level& Map)
{
	if (!Valid(Map))
	{
		return {};
	}

	json Path = json::array();

	for (const Vec& Point : Map.Path)
	{
		Path.push_back({{"x", Point.X}, {"y", Point.Y}});
	}

	json Data = {{"name", Map.Name}, {"base", {{"x", Map.Base.X}, {"y", Map.Base.Y}}}, {"road", std::move(Path)}};
	return Data.dump();
}

bool MapEditor::Import(const std::string& Text, Level& Map)
{
	if (Text.size() > 131072)
	{
		return false;
	}

	try
	{
		json Data = json::parse(Text, GameDataGuard{});
		const json& Path = Data.at("road");
		Level Result;
		Result.Name = Data.at("name").get<std::string>();
		Result.Base = MapGeometry::ReadPoint(Data.at("base"));

		if (!Path.is_array() || Path.size() > 1024 || Result.Name.size() > 256 ||
			Result.Name.find('\0') != std::string::npos)
		{
			return false;
		}

		for (const json& Point : Path)
		{
			Result.Path.push_back(MapGeometry::ReadPoint(Point));
		}

		if (!Valid(Result))
		{
			return false;
		}

		Map = std::move(Result);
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

void MapEditor::ConnectBase()
{
	Current.Path.back() = MapGeometry::Entry(Current.Base, Current.Path[Current.Path.size() - 2]);
}

Vec MapEditor::Snap(Vec Position) const
{
	return Snapping ? MapGeometry::Grid(Position) : Position;
}
