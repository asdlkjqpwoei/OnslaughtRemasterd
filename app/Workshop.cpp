#include "Stage.h"
#include "Settings.h"
#include "Strings.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <stdexcept>

static constexpr int GroupRows = 8;
static constexpr int FieldRows = 7;

struct FieldRange
{
	int First = 0;
	int Count = 0;
};

class WorkshopLayout
{
	public:
		WorkshopLayout() = delete;

		static FieldRange GroupRange(const std::vector<ModField>& Fields, const std::string& Name);
		static std::string NewName(const std::vector<Level>& Maps);
		static std::string Number(double Value);
};

FieldRange WorkshopLayout::GroupRange(const std::vector<ModField>& Fields, const std::string& Name)
{
	std::vector<ModField>::const_iterator Start = std::ranges::find(Fields, Name, &ModField::Group);
	std::vector<ModField>::const_iterator End = Start;

	while (End != Fields.end() && End->Group == Name)
	{
		++End;
	}

	return {static_cast<int>(Start - Fields.begin()), static_cast<int>(End - Start)};
}

std::string WorkshopLayout::NewName(const std::vector<Level>& Maps)
{
	for (std::size_t Index = 1; Index <= Maps.size() + 1; ++Index)
	{
		std::string Name = std::format("Map {:02}", Index);

		if (std::ranges::find(Maps, Name, &Level::Name) == Maps.end())
		{
			return Name;
		}
	}

	return {};
}

std::string WorkshopLayout::Number(double Value)
{
	return std::format("{:.9g}", Value);
}

void Stage::ProbeMods(bool Capture)
{
	if (!Demo)
	{
		return;
	}

	const Profile Original = User;
	const bool Active = Prefs.ModActive;
	User = Profile{};

	if (!User.AddMod("Blue.mod.json", {{"TurretBlue.weapon_damage", 181}, {"TurretBlue.weapon_rate", 220}}) ||
		!User.AddMod("Economy.mod.json", {{"TurretBlue.weapon_damage", 42}, {"GameSettings.starting_cash_easy", 700}}))
	{
		throw std::runtime_error("Mod order fixture failed");
	}

	Prefs.ModActive = true;
	Change(Page::Mods);
	Group = 0;
	ScanFields();
	Frame(0.01);

	if (Capture)
	{
		Graphics.Capture(L"ModOrder.png");
	}

	Action(3012);
	const std::string Key = "TurretBlue.weapon_damage";

	if (User.GetMods().at(Key) != 181)
	{
		throw std::runtime_error("Mod reordering failed");
	}

	Action(3014);

	if (User.GetMods().at(Key) != 42 || User.GetMods().contains("TurretBlue.weapon_rate"))
	{
		throw std::runtime_error("Mod disable failed");
	}

	Action(3014);
	Action(3015);
	Action(3009);
	Frame(0.01);

	if (Capture)
	{
		Graphics.Capture(L"ModValues.png");
	}

	Action(3008);
	Action(3017);
	Action(3017);

	if (User.GetModLayers().size() != 1 || User.GetMods().at(Key) != 181)
	{
		throw std::runtime_error("Mod removal failed");
	}

	User = Original;
	Prefs.ModActive = Active;
	ScanFields();
}

void Stage::ScanFields()
{
	Fields = ModLibrary::Fields(User.GetMods());
	Groups.clear();

	for (const ModField& Field : Fields)
	{
		if (Groups.empty() || Groups.back() != Field.Group)
		{
			Groups.push_back(Field.Group);
		}
	}

	Group = std::clamp(Group, 0, static_cast<int>(Groups.size()) - 1);
	FieldRange Visible = WorkshopLayout::GroupRange(Fields, Groups[Group]);
	Subpage = std::clamp(Subpage, 0, (Visible.Count - 1) / FieldRows);
}

void Stage::DrawMapEditor()
{
	const Level& Map = Editor.GetLevel();
	const int Last = static_cast<int>(Map.Path.size()) - 1;
	const int Active = Editor.GetSelection();
	const bool Unsaved = SaveFailed || Editor.IsChanged() || CurrentMap < 0 || DraftName != Map.Name;
	Text(16, 10, 20, "Editor.MapEditor", Paper, true);
	Text(382, 11, 18, DraftName.empty() ? "Editor.Untitled" : DraftName, Paper, true, 440, true, !DraftName.empty());
	Disc(628, 21, 4, Unsaved ? Amber : Mint);
	Text(640, 12, 15, Unsaved ? "Editor.Unsaved" : "Editor.Saved", Unsaved ? Amber : Mint);
	Button(752, 6, 172, 30, "Editor.BackToMaps", 1);

	Canvas->PushClipRect(Pixel(16, 46), Pixel(736, 526), true);
	Route(Map, 16, 46, 1, false);

	if (Editor.IsSnapping())
	{
		for (int XGrid = 0; XGrid <= 720; XGrid += 20)
		{
			Line(16 + XGrid, 46, 16 + XGrid, 526, IM_COL32(25, 30, 39, 55));
		}

		for (int YGrid = 0; YGrid <= 480; YGrid += 20)
		{
			Line(16, 46 + YGrid, 736, 46 + YGrid, IM_COL32(25, 30, 39, 55));
		}
	}

	for (int I = 1; I <= Last; ++I)
	{
		Vec LeftPoint = Map.Path[I - 1];
		Vec RightPoint = Map.Path[I];
		double A = 16 + (LeftPoint.X + RightPoint.X) * 0.5;
		double B = 46 + (LeftPoint.Y + RightPoint.Y) * 0.5;

		if (Distance(LeftPoint, RightPoint) >= 60 && A >= 24 && A <= 728 && B >= 54 && B <= 511)
		{
			Disc(A, B, 8, Hover(A - 9, B - 9, 18, 18) ? Amber : Paper);
			Line(A - 4, B, A + 4, B, Ink, 2);
			Line(A, B - 4, A, B + 4, Ink, 2);
			Area(A - 9, B - 9, 18, 18, 5000 + I);
		}
	}

	Canvas->PopClipRect();
	Outline(16, 46, 720, 480, Slate);

	for (int I = 0; I <= Last; ++I)
	{
		Vec Point = I == Last ? Vec{Map.Base.X + 50, Map.Base.Y + 47} : Map.Path[I];
		double A = Point.X + 16;
		double B = Point.Y + 46;
		ImU32 Color = I == 0 ? Mint : (I == Last ? Coral : Paper);

		if (I == Active)
		{
			Disc(A, B, 15, Ink, 4);
			Disc(A, B, 15, Amber, 2);
		}

		Disc(A, B, 11, Ink);
		Disc(A, B, 9, I == Active ? Amber : Color);
		std::string Label = I == 0 ? "S" : (I == Last ? "B" : std::to_string(I));
		Text(A, B - 8, 14, Label, Ink, true, 17, true);
	}

	Plate(752, 46, 172, 480, Panel, 8);
	Text(766, 59, 13, "Editor.ROUTE", Amber, true);
	const std::string Count =
		Strings::Format(Last == 2 ? "Pattern.Waypoint2" : "Pattern.Waypoints", {std::to_string(Last - 1)}, IsChinese());
	Text(766, 80, 18, Count, Paper, true, 0, false, true);
	Button(
		764, 111, 148, 32, Editor.IsSnapping() ? "Editor.GridSnapOn" : "Editor.GridSnapOff", 3300, Editor.IsSnapping());
	Button(764, 150, 148, 32, "Editor.AlignToGrid", 3301);
	Line(764, 194, 912, 194, Slate);
	Text(766, 205, 13, "Editor.SELECTION", Muted, true);

	if (Active >= 0 && Active <= Last)
	{
		Vec Point = Active == Last ? Vec{Map.Base.X + 50, Map.Base.Y + 47} : Map.Path[Active];
		const std::string Label = Active == 0 || Active == Last
			? Localize(Active == 0 ? "Editor.Entrance" : "Editor.Base")
			: Strings::Format("Pattern.Waypoint", {std::to_string(Active)}, IsChinese());
		Text(766, 225, 16, Label, Paper, true, 0, false, true);
		Text(766, 246, 14, std::format("X {:.0f}     Y {:.0f}", Point.X, Point.Y), Muted);
	}
	else
	{
		Text(766, 225, 14, "Editor.DragHint", Muted, false, 140);
	}

	Button(764, 278, 148, 29, "Editor.DeletePoint", 3302, false, Active > 0 && Active < Last);
	Button(764, 314, 148, 29, WaitingDelete ? "Editor.ConfirmClear" : "Editor.ClearRoute", 3303, WaitingDelete);
	Line(764, 355, 912, 355, Slate);
	Button(764, 367, 148, 29, "Editor.Rename", 3304);
	Button(764, 403, 70, 31, "Editor.Save", 3305);
	Button(841, 403, 71, 31, "Editor.Copy", 3306, false, CurrentMap >= 0);
	Button(764, 451, 148, 46, "Editor.TestMap", 3307, true);
	Text(838, 502, 12, "Editor.NoScoreRecorded", Muted, false, 150, true);

	Text(18, 538, 15, "Editor.ToolHelp", Paper, true);
	Text(18, 558, 14, "Editor.ArrowHelp", Muted);
}

void Stage::ModMenu()
{
	Header("Menu.Mods");
	const ModValues& Changes = User.GetMods();
	Button(160, 18, 114, 32, "Editor.LoadOrder", 3008, ShowOrder);
	Button(283, 18, 114, 32, "Editor.Parameters", 3009, !ShowOrder);
	Button(406, 18, 128, 32, "Menu.ImportJSON", 3000);
	Button(543,
		18,
		114,
		32,
		Prefs.ModActive ? "Editor.ModsOn" : "Editor.ModsOff",
		3001,
		Prefs.ModActive,
		!Changes.empty());
	Button(666,
		18,
		144,
		32,
		WaitingDelete ? "Editor.ConfirmReset" : "Editor.ClearEdits",
		3002,
		WaitingDelete,
		!User.GetModEdits().empty());

	if (ShowOrder)
	{
		ModOrder();
		return;
	}

	const bool Unlocked = User.Available("modding");
	const FieldRange Visible = WorkshopLayout::GroupRange(Fields, Groups[Group]);
	const int GroupsPage = Group / GroupRows;
	const int Total = static_cast<int>(Groups.size());
	const std::array<int, 6>& Steps = Settings::Get().ModSteps;
	const int Power = std::clamp(Choice, 0, static_cast<int>(Steps.size()) - 1);

	Text(28, 81, 14, "Editor.GROUPS", Muted, true);
	Text(293, 78, 20, Groups[Group], Paper, true, 405);
	const std::string Step = Strings::Format("Pattern.StepSizeX", {std::to_string(Steps[Power])}, IsChinese());
	Button(723, 75, 189, 30, Step, 3007, false, Unlocked, true);

	for (int I = 0; I < GroupRows; ++I)
	{
		int Id = GroupsPage * GroupRows + I;

		if (Id >= Total)
		{
			break;
		}

		double B = 116 + I * 44;
		bool Active = Id == Group;
		Plate(28, B, 246, 39, Active ? Amber : (Hover(28, B, 246, 39) ? Slate : Panel), 6);
		Text(151, B + 10, 16, Groups[Id], Active ? Ink : Paper, Active, 226, true);
		Area(28, B, 246, 39, 3100 + I);
	}

	Button(28, 475, 75, 31, "Options.Prev", 3003, false, GroupsPage > 0);
	Text(151,
		481,
		15,
		std::format("{} / {}", GroupsPage + 1, (Total + GroupRows - 1) / GroupRows),
		Muted,
		true,
		81,
		true);
	Button(199, 475, 75, 31, "Weapon.Next", 3004, false, (GroupsPage + 1) * GroupRows < Total);

	std::string Description;

	for (int I = 0; I < FieldRows; ++I)
	{
		int Id = Subpage * FieldRows + I;

		if (Id >= Visible.Count)
		{
			break;
		}

		const ModField& Entry = Fields[Visible.First + Id];
		double B = 116 + I * 50;
		bool Over = Hover(293, B, 619, 46);
		bool Modified = Changes.contains(Entry.Key);
		double Value = ModLibrary::Value(Changes, Entry);
		std::string Display =
			Entry.Boolean ? (Value != 0 ? "Options.On" : "Options.Off") : WorkshopLayout::Number(Value);
		Plate(293, B, 619, 46, Over ? IM_COL32(53, 59, 65, 255) : Panel, 6);

		if (Over)
		{
			Description = Entry.Description;
		}

		if (Modified)
		{
			Box(293, B + 8, 3, 30, Mint, 1);
		}

		Text(308, B + 5, 16, FitName(Localize(Entry.Title), 324), Paper, true, 0, false, true);
		const ModSource* Source = User.FindModSource(Entry.Key);
		const bool Edited = User.GetModEdits().contains(Entry.Key);

		if (Source)
		{
			const std::string Name =
				Edited ? Localize("Editor.PersonalEdits") : User.GetModLayers().at(Source->Layer).Name;
			const std::string Label =
				Source->Contributors > 1 ? Localize("Editor.Overrides") : Localize("Editor.Source");
			Text(308,
				B + 25,
				13,
				FitName(Label + "  " + Name, 385),
				Source->Contributors > 1 ? Amber : Mint,
				false,
				0,
				false,
				true);
		}
		else
		{
			const std::string Default = Entry.Boolean
				? Localize(Entry.Default != 0 ? "UI.DefaultOn" : "UI.DefaultOff")
				: Strings::Format("Pattern.Default", {WorkshopLayout::Number(Entry.Default)}, IsChinese());
			Text(308, B + 25, 13, Default, Muted, false, 0, false, true);
		}

		int Code = 3200 + I * 3;

		if (Entry.Boolean)
		{
			Button(644, B + 7, 171, 32, Display, Code + 1, false, Unlocked);
		}
		else
		{
			Button(644, B + 7, 32, 32, "-", Code, false, Unlocked && Value > std::min(Entry.Min, Entry.Default));
			Text(730, B + 12, 17, Display, Modified ? Mint : Paper, true, 96, true);
			Button(783, B + 7, 32, 32, "+", Code + 1, false, Unlocked && Value < std::max(Entry.Max, Entry.Default));
		}

		Button(827, B + 7, 73, 32, "Editor.Reset", Code + 2, false, Unlocked && Edited);
	}

	Button(293, 475, 75, 31, "Options.Prev", 3005, false, Subpage > 0);
	Text(602,
		481,
		15,
		Strings::Format("Pattern.Parameters",
			{std::to_string(Subpage + 1), std::to_string((Visible.Count + FieldRows - 1) / FieldRows)},
			IsChinese()),
		Muted,
		true,
		270,
		true,
		true);
	Button(837, 475, 75, 31, "Weapon.Next", 3006, false, (Subpage + 1) * FieldRows < Visible.Count);
	Line(28, 521, 912, 521, Slate);

	if (!Unlocked)
	{
		Text(28, 533, 15, "Editor.UnlockHint", Amber, true);
	}
	else
	{
		Text(28, 533, 15, "Editor.ShiftHint", Mint, true);
	}

	const std::string Preview = Prefs.ModActive ? "Editor.ChangesApplyToNewGames" : "Editor.PreviewHint";
	Text(28, 554, 14, Description.empty() ? Preview : Description, Muted, false, 877);
}

void Stage::ModOrder()
{
	const std::vector<ModLayer>& Layers = User.GetModLayers();
	const int Count = static_cast<int>(Layers.size());
	const int Pages = std::max(1, (Count + ModRows - 1) / ModRows);
	Text(32, 84, 15, "Editor.FILESINLOADORDER", Muted, true);

	if (Layers.empty())
	{
		Plate(28, 118, 884, 318, Panel, 8);
		Text(470, 217, 23, "Editor.NoImportedMods", Paper, true, 810, true);
		Text(470, 260, 16, "Editor.ImportHelp", Muted, false, 810, true);
		Button(384, 300, 172, 36, "Menu.ImportJSON", 3000, true);
	}

	for (int Row = 0; Row < ModRows; ++Row)
	{
		const int Id = ModPage * ModRows + Row;

		if (Id >= Count)
		{
			break;
		}

		const ModLayer& Layer = Layers[Id];
		const double B = 116 + Row * 54;
		const int Code = 3010 + Row * 4;
		Plate(28, B, 884, 48, Panel, 6);
		Box(28, B + 6, 3, 36, Layer.Enabled ? Mint : Muted, 1);
		Text(56, B + 14, 16, std::to_string(Id + 1), Layer.Enabled ? Mint : Muted, true, 36, true);
		Text(88, B + 13, 16, FitName(Layer.Name, 278), Layer.Enabled ? Paper : Muted, true, 0, false, true);
		const std::string Status = Layer.Enabled && Layer.Overridden > 0
			? Strings::Format("Pattern.Overridden", {std::to_string(Layer.Overridden)}, IsChinese())
			: Localize(Layer.Enabled ? "Editor.NoOverrides" : "Editor.Disabled");
		Text(445, B + 15, 14, Status, Layer.Overridden > 0 ? Amber : Muted, false, 135, true, true);
		Button(528, B + 8, 90, 32, Layer.Enabled ? "Editor.Disable" : "Editor.Enable", Code, false);
		Button(628, B + 8, 78, 32, "Editor.Up", Code + 1, false, Id > 0);
		Button(716, B + 8, 78, 32, "Editor.Down", Code + 2, false, Id + 1 < Count);
		Button(804, B + 8, 96, 32, Id == ModDelete ? "Editor.Confirm" : "Editor.Remove", Code + 3, Id == ModDelete);
	}

	Text(32,
		451,
		15,
		User.GetModEdits().empty() ? "Editor.NoPersonalEdits" : "Editor.PersonalEditsTakeFinalPriority",
		User.GetModEdits().empty() ? Muted : Mint,
		true);
	Button(28, 480, 80, 31, "Options.Prev", 3005, false, ModPage > 0);
	Text(470, 487, 15, std::format("{} / {}", ModPage + 1, Pages), Paper, true, 320, true);
	Button(832, 480, 80, 31, "Weapon.Next", 3006, false, ModPage + 1 < Pages);
	Line(28, 521, 912, 521, Slate);
	Text(28, 532, 15, "Editor.PriorityHint", Paper, true);
	Text(28, 554, 14, Prefs.ModActive ? "Editor.ChangesApplyToNewGames" : "Editor.PreviewHint", Muted);
}

void Stage::WorkshopAction(int Code, bool Shift)
{
	const bool Confirmed = WaitingDelete;
	const int DeleteId = ModDelete;
	ModDelete = -1;
	WaitingDelete = false;

	if (Screen == Page::Editor)
	{
		DiscardUntil = 0;
		const Level& Draft = Editor.GetLevel();

		if (Code >= 5001 && Code < 5000 + static_cast<int>(Draft.Path.size()))
		{
			int Before = Code - 5000;
			Vec A = Draft.Path[Before - 1];
			Vec B = Draft.Path[Before];

			if (!Editor.Insert(Before, {(A.X + B.X) * 0.5, (A.Y + B.Y) * 0.5}))
			{
				Notice("Editor.NoRoomForAnotherPointHere");
			}

			return;
		}

		if (Code == 3300)
		{
			Editor.SetSnapping(!Editor.IsSnapping());
		}
		else if (Code == 3301)
		{
			Editor.Align();
		}
		else if (Code == 3302)
		{
			Editor.Erase();
		}
		else if (Code == 3303)
		{
			if (!Confirmed)
			{
				WaitingDelete = true;
				return;
			}

			Editor.Clear();
			Notice("Editor.RouteCleared");
		}
		else if (Code == 3304)
		{
			RenameMap();
		}
		else if (Code == 3305 || Code == 3306)
		{
			Level Map = Draft;
			const std::vector<Level>& Maps = User.GetMaps();
			const bool Existing = Code == 3305 && CurrentMap >= 0 && CurrentMap < static_cast<int>(Maps.size());
			const std::string Original = Existing ? Maps[CurrentMap].Name : "";
			Map.Name = Code == 3306 || DraftName.empty() ? WorkshopLayout::NewName(Maps) : DraftName;

			if (!User.SaveMap(Map, Existing && Original == Map.Name))
			{
				Notice("Editor.CheckRoute");
				return;
			}

			if (Existing && Original != Map.Name)
			{
				User.DeleteMap(Original);
			}

			CurrentMap = static_cast<int>(std::ranges::find(Maps, Map.Name, &Level::Name) - Maps.begin());
			Editor.Load(Map);
			DraftName = Map.Name;
			Notice("Editor.MapSaved");
			Save();
		}
		else if (Code == 3307)
		{
			Level Map = Draft;
			// Landscape generation uses the stable name as part of its seed.
			Map.Name = DraftName.empty() ? Strings::Source("Editor.TestMap") : DraftName;
			WorkshopRules = Rules;
			TestingMap = true;
			Rules = {};
			Begin(Map);

			if (Screen != Page::Battle)
			{
				TestingMap = false;
				Rules = WorkshopRules;
			}
		}

		return;
	}

	if (Screen != Page::Mods)
	{
		return;
	}

	if (Code == 3000)
	{
		Import(true);
		return;
	}

	if (Code == 3001 && !User.GetMods().empty())
	{
		Prefs.ModActive = !Prefs.ModActive;
		Save();
		return;
	}

	if (Code == 3002 && !User.GetModEdits().empty())
	{
		if (!Confirmed)
		{
			WaitingDelete = true;
			return;
		}

		User.SetMods({});
		ScanFields();
		Prefs.ModActive = Prefs.ModActive && !User.GetMods().empty();
		Notice("Editor.EditsCleared");
		Save();
		return;
	}

	if (Code == 3008 || Code == 3009)
	{
		ShowOrder = Code == 3008;
		return;
	}

	if (ShowOrder)
	{
		const int Count = static_cast<int>(User.GetModLayers().size());

		if (Code == 3005 || Code == 3006)
		{
			ModPage = std::clamp(ModPage + (Code == 3005 ? -1 : 1), 0, std::max(0, Count - 1) / ModRows);
			return;
		}

		if (Code < 3010 || Code >= 3010 + ModRows * 4)
		{
			return;
		}

		const int Id = ModPage * ModRows + (Code - 3010) / 4;
		const int Operation = (Code - 3010) % 4;

		if (Id >= Count)
		{
			return;
		}

		if (Operation == 0)
		{
			User.ToggleMod(Id);

			if (User.GetModLayers()[Id].Enabled)
			{
				Prefs.ModActive = true;
			}
		}
		else if (Operation == 3)
		{
			if (DeleteId != Id)
			{
				ModDelete = Id;
				return;
			}

			User.DeleteMod(Id);
			ModPage = std::min(ModPage, std::max(0, Count - 2) / ModRows);
		}
		else
		{
			const int Target = Id + (Operation == 1 ? -1 : 1);

			if (Target < 0 || Target >= Count || !User.MoveMod(Id, Target))
			{
				return;
			}

			ModPage = Target / ModRows;
		}

		Prefs.ModActive = Prefs.ModActive && !User.GetMods().empty();
		ScanFields();
		Save();
		return;
	}

	if (Code == 3003 || Code == 3004 || (Code >= 3100 && Code < 3100 + GroupRows))
	{
		int Offset = Code == 3003 ? -GroupRows : (Code == 3004 ? GroupRows : Code - 3100);
		Group = std::clamp((Group / GroupRows) * GroupRows + Offset, 0, static_cast<int>(Groups.size()) - 1);
		Subpage = 0;
		return;
	}

	FieldRange Visible = WorkshopLayout::GroupRange(Fields, Groups[Group]);

	if (Code == 3005 || Code == 3006)
	{
		Subpage = std::clamp(Subpage + (Code == 3005 ? -1 : 1), 0, (Visible.Count - 1) / FieldRows);
		return;
	}

	if (!User.Available("modding"))
	{
		return;
	}

	const std::array<int, 6>& Steps = Settings::Get().ModSteps;

	if (Code == 3007)
	{
		Choice = (Choice + 1) % static_cast<int>(Steps.size());
		return;
	}

	if (Code >= 3200 && Code < 3200 + FieldRows * 3)
	{
		int Row = Subpage * FieldRows + (Code - 3200) / 3;

		if (Row >= Visible.Count)
		{
			return;
		}

		const ModField& Field = Fields[Visible.First + Row];
		int Command = (Code - 3200) % 3;

		if (Command == 2)
		{
			User.ResetMod(Field);
		}
		else
		{
			const int Scale = Steps[std::clamp(Choice, 0, static_cast<int>(Steps.size()) - 1)];
			int Delta = (Command == 0 ? -1 : 1) * Scale * (Shift ? 10 : 1);

			if (!User.AdjustMod(Field, Delta))
			{
				Notice("Editor.CheckValue");
				return;
			}
		}

		if (Field.Key.ends_with(".count") || Command == 2)
		{
			ScanFields();
		}

		Prefs.ModActive = !User.GetMods().empty();
		Save();
	}
}
