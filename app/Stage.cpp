#include "Stage.h"
#include "Strings.h"
#include <shlobj.h>
#include <commdlg.h>
#include <algorithm>
#include <cmath>
#include <format>
#include <fstream>
#include <numbers>
#include <random>
#include <stdexcept>

Stage::Stage(Renderer& Target) : Graphics(Target)
{
}

bool Stage::IsChinese() const
{
	return HasChinese && Prefs.UseChinese;
}

std::string Stage::Localize(const std::string& Text) const
{
	return IsChinese() ? Strings::Chinese(Text) : Strings::English(Text);
}

void Stage::Initialize(HWND Owner, bool ProbeMode)
{
	Window = Owner;
	Demo = ProbeMode;
	PWSTR Folder = nullptr;
	winrt::check_hresult(SHGetKnownFolderPath(FOLDERID_Fonts, 0, nullptr, &Folder));
	const std::filesystem::path Fonts(Folder);
	CoTaskMemFree(Folder);
	ImGuiIO& Io = ImGui::GetIO();
	// Leave room for the initial bilingual glyphs without growing and
	// uploading a second atlas in the first frame.
	Io.Fonts->TexMinHeight = 256;
	const std::filesystem::path Cjk =
		std::filesystem::is_regular_file(Fonts / L"msyh.ttc") ? Fonts / L"msyh.ttc" : Fonts / L"simsun.ttc";
	const std::filesystem::path CjkBold =
		std::filesystem::is_regular_file(Fonts / L"msyhbd.ttc") ? Fonts / L"msyhbd.ttc" : Cjk;
	Body = Graphics.LoadFont(Fonts / L"segoeui.ttf");

	if (Body && std::filesystem::is_regular_file(Cjk))
	{
		HasChinese = Graphics.LoadFont(Cjk, true) != nullptr;
	}

	Heavy = Graphics.LoadFont(Fonts / L"segoeuib.ttf");

	if (Heavy && HasChinese)
	{
		HasChinese = Graphics.LoadFont(CjkBold, true) != nullptr;
	}

	if (!Body || !Heavy)
	{
		winrt::throw_hresult(E_FAIL);
	}

	if (!Demo)
	{
		winrt::check_hresult(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &Folder));
		SavePath = std::filesystem::path(Folder) / L"Onslaught2" / L"Player.yaml";
		CoTaskMemFree(Folder);
		LoadProgress();

		Audio.Initialize();
	}

	Prefs = User.GetSettings();
	Prefs.ModActive = Prefs.ModActive && !User.GetMods().empty();
	ScanFields();
	Game.SetProgress(User.GetProgress());
}

void Stage::Save()
{
	// Explicit saves (including close) supersede queued progress. Never let
	// an older background rename land after the new profile.
	CheckpointDue = false;
	Writer.Finish();
	WriteProgress(false);
}

void Stage::UpdateCheckpoint()
{
	if (Writer.Busy())
	{
		return;
	}

	if (!Writer.Finish())
	{
		SaveFailed = true;
		Notice("Editor.CouldNotWriteLocalProgress");
	}

	if (CheckpointDue)
	{
		CheckpointDue = false;
		WriteProgress(true);
	}
}

void Stage::WriteProgress(bool Background)
{
	if (Demo)
	{
		return;
	}

	if (!TestingMap)
	{
		User.SetProgress(Game.GetProgress());
	}

	SaveFailed = !User.SetSettings(Prefs);

	if (!SaveFailed && (!Background || !Writer.Start(User, SavePath)))
	{
		SaveFailed = !User.Save(SavePath);
	}

	if (SaveFailed)
	{
		Notice("Editor.CouldNotWriteLocalProgress");
	}
}

void Stage::Frame(double Delta)
{
	// Exclude suspension gaps. Ordinary stalls advance the full elapsed time.
	Delta = Delta >= 0 && Delta <= 2.0 ? Delta : 0.0;
	Elapsed += Delta;

	if (Screen == Page::Battle && !Game.IsPaused())
	{
		Tick(Delta);
	}

	UpdateCheckpoint();
	ImGuiIO& Io = ImGui::GetIO();
	Io.DeltaTime = static_cast<float>(std::clamp(Delta, 0.0001, 0.1));
	ImGui_ImplDX12_NewFrame();
	ImGui::NewFrame();
	Canvas = ImGui::GetBackgroundDrawList();
	const int CanvasHeight = Screen == Page::Battle ? BattleHeight : 580;
	Canvas->PushClipRect(Pixel(0, 0), Pixel(940, CanvasHeight), true);
	Buttons.clear();
	Hint.clear();
	DrawConsole(CanvasHeight);

	switch (Screen)
	{
		case Page::Home:
		{
			Home();
			break;
		}
		case Page::Maps:
		{
			MapMenu();
			break;
		}
		case Page::Workshop:
		{
			MapMenu();
			break;
		}
		case Page::Custom:
		{
			ChallengeMenu();
			break;
		}
		case Page::Challenge:
		{
			ChallengeMenu();
			break;
		}
		case Page::Editor:
		{
			DrawMapEditor();
			break;
		}
		case Page::Mods:
		{
			ModMenu();
			break;
		}
		case Page::Settings:
		{
			Options();
			break;
		}
		case Page::Recipes:
		{
			Controls();
			break;
		}
		case Page::Help:
		{
			Controls();
			break;
		}
		case Page::Battle:
		{
			Battle();
			break;
		}
		case Page::Quit:
		{
			Result();
			break;
		}
		case Page::Results:
		{
			Result();
			break;
		}
		case Page::Records:
		{
			Journal();
			break;
		}
	}

	if (!CashEditor && Elapsed < ToastUntil && !Toast.empty())
	{
		const double NoticeY = Screen == Page::Battle ? BoardY + 436 : 538;
		Plate(205, NoticeY, 530, 32, Ink, 6);
		Text(470, NoticeY + 6, 16, Toast, Amber, true, 510, true);
	}

	Canvas->PopClipRect();
	ImGui::Render();
	Graphics.Draw();
}

void Stage::Probe(bool Capture)
{
	Graphics.Resize(940, 580, 1, 1);
	Resize(940, 580);
	Frame(0.01);
	Graphics.Resize(1504, 928, 1.6f, 1.6f);
	Resize(1504, 928);
	Frame(0.01);

	if (Capture)
	{
		Graphics.Capture(L"Home.png");

		// Inspect the same painters used by the build palette and battlefield.
		ImGui_ImplDX12_NewFrame();
		ImGui::NewFrame();
		Canvas = ImGui::GetBackgroundDrawList();
		Box(0, 0, 940, 580, Ink);
		Text(32, 20, 24, "Onslaught 2", Paper, true);
		Text(805, 26, 15, "Preview.TowersAndEnemies", Mint, true, 202, true);
		Line(32, 66, 908, 66, Slate);

		for (int I = 0; I < 16; ++I)
		{
			const double X = 85 + I % 8 * 110;
			const double Y = 151 + I / 8 * 141;
			Box(X - 51, Y - 66, 102, 132, Panel, 9);
			DrawTurret(I, X, Y - 2, I == 12 ? 2.05 : 2.32, -51, 0xffffffff, 1.12, -1, 0);
			Text(X, Y + 40, 12, std::format("{:02}", I + 1), Muted, true, 60, true);
		}

		Line(32, 382, 908, 382, Slate);

		for (int I = 0; I < 9; ++I)
		{
			const double X = 82 + I * 97;
			Box(X - 45, 404, 90, 147, Panel, 9);
			Invader(I, X, 463, 3.24, I == 0 || I == 2 || I == 6 || I == 8 ? 0 : 90, 0xffffffff, 1.12);
			Text(X, 514, 13, std::to_string(I + 1), Mint, true, 60, true);
		}

		ImGui::Render();
		Graphics.Draw();
		Graphics.Capture(L"Units.png");

		ImGui_ImplDX12_NewFrame();
		ImGui::NewFrame();
		Canvas = ImGui::GetBackgroundDrawList();
		Box(0, 0, 940, 580, Ink);
		Text(42, 30, 27, "Onslaught 2", Paper, true);
		Text(42, 74, 17, "Preview.RocketLauncher", Mint, true);
		Line(42, 117, 898, 117, Slate);

		for (int I = 0; I < 3; ++I)
		{
			const double X = 186 + I * 284;
			const double Age = I == 0 ? -1 : I == 1 ? 0.13 : 0.37;
			Box(X - 134, 144, 268, 321, Panel, 14);
			DrawTurret(2, X, 285, 6.2, -90, 0xffffffff, 1.12, Age, 1);
			DrawTurret(2, X, 432, 1, -90, 0xffffffff, 1.12, Age, 1);
			const char* Labels[] = {"Preview.Ready", "Preview.Fired", "Preview.Reloading"};
			Text(X, 490, 19, Labels[I], Paper, true, 220, true);
		}

		ImGui::Render();
		Graphics.Draw();
		Graphics.Capture(L"Launcher.png");
		EffectsPreview(false);
	}

	if (HasChinese)
	{
		const std::string SwitchLabel = Localize("Menu.SwitchLanguage");

		if (!IsChinese() || Localize("Easy") != Strings::Chinese("Menu.Easy") || SwitchLabel == "Menu.SwitchLanguage")
		{
			throw std::runtime_error("Chinese startup failed");
		}

		Action(5);
		Frame(0.01);

		if (IsChinese() || Localize("Easy") != Strings::English("Menu.Easy") ||
			Localize("Menu.SwitchLanguage") == SwitchLabel)
		{
			throw std::runtime_error("Language switch failed");
		}

		if (Capture)
		{
			Graphics.Capture(L"HomeEnglish.png");
		}

		Action(5);
	}

	Move(Left + 370 * Ratio, Top + 185 * Ratio);
	Press(false);
	Release();

	if (Screen != Page::Maps)
	{
		throw std::runtime_error("Home difficulty button failed");
	}

	Frame(0.01);

	if (Capture)
	{
		Graphics.Capture(L"Maps.png");
	}

	Begin(Session::Maps().at(0));
	Frame(0.01);
	Key('1', false);
	Move(Left + (BoardX + 160) * Ratio, Top + (BoardY + 310) * Ratio);
	Press(false);
	Release();

	if (Game.GetWorld().Towers.size() != 1 || Game.GetWorld().Cash != 20)
	{
		throw std::runtime_error("Placement input failed");
	}

	Key(VK_SPACE, false);

	for (int I = 0; I < 45; ++I)
	{
		Tick(0.1);
	}

	if (Game.GetWorld().Wave != 1 || Game.GetWorld().Shots == 0)
	{
		throw std::runtime_error("Wave failed");
	}

	Key('P', false);
	const double At = Game.GetWorld().Time;
	Frame(0.03);

	if (!Game.IsPaused() || Game.GetWorld().Time != At)
	{
		throw std::runtime_error("Pause failed");
	}

	Key('P', false);
	Frame(0.02);

	if (Capture)
	{
		Graphics.Capture(L"Battle.png");
	}

	ProbeBattle(Capture);

	const Page Screens[] = {Page::Settings,
		Page::Help,
		Page::Recipes,
		Page::Records,
		Page::Workshop,
		Page::Mods,
		Page::Editor,
		Page::Challenge,
		Page::Custom,
		Page::Quit,
		Page::Results};

	for (Page Value : Screens)
	{
		Change(Value);
		Frame(0.01);

		if (Capture)
		{
			Graphics.Capture((std::to_wstring(static_cast<int>(Value)) + L".png").c_str());
		}
	}

	Rules.Mode = GameMode::Tutorial;
	Begin(Session::Maps().back());
	Frame(0.01);

	if (Capture)
	{
		Graphics.Capture(L"Tutorial.png");
	}

	Change(Page::Workshop);
	Level LongName = Session::Maps().front();
	LongName.Name = "离线地图 · 自定义防线 · An extra long name";

	if (!User.SaveMap(LongName))
	{
		throw std::runtime_error("Unicode map name failed");
	}

	Frame(0.02);

	if (Capture)
	{
		Graphics.Capture(L"Library.png");
	}

	ProbeMods(Capture);
	Graphics.WaitForIdle();
	ProbeProgress();
}

void Stage::ProbeProgress()
{
	Change(Page::Editor);
	Rules = {};
	Rules.Rank = Difficulty::Hard;
	Editor.Load(Session::Maps().front());
	DraftName = "Local test";
	const Vec First = Editor.GetLevel().Path.at(1);
	Move((16 + First.X + 7) * Ratio, (46 + First.Y) * Ratio);
	Press(false);
	Move((16 + First.X + 7) * Ratio, (46 + First.Y) * Ratio);
	Release();

	if (Editor.IsChanged() || Editor.GetSelection() != 1)
	{
		throw std::runtime_error("Click moved the selected waypoint");
	}

	Back();

	if (Screen != Page::Editor)
	{
		throw std::runtime_error("Exit lost a draft");
	}

	Action(3307);

	if (!TestingMap || Screen != Page::Battle || Game.GetRules().Rank != Difficulty::Easy)
	{
		throw std::runtime_error("Map preview failed");
	}

	PlayerProgress Unlocks = User.GetProgress();
	Unlocks.SuperSandboxOpen = true;
	Game.SetProgress(Unlocks);
	Finish();
	Back();

	if (TestingMap || Screen != Page::Editor || Rules.Rank != Difficulty::Hard || Game.GetProgress().SuperSandboxOpen ||
		!User.GetRecords().empty())
	{
		throw std::runtime_error("Preview leaked progress or changed the selected difficulty");
	}

	const std::filesystem::path Root = std::filesystem::temp_directory_path() /
		std::format(L"OnslaughtProbe-{}-{}", GetCurrentProcessId(), GetTickCount64());

	if (!std::filesystem::create_directory(Root))
	{
		throw std::runtime_error("No test folder");
	}

	const std::filesystem::path Original = Root / L"Player.yaml";
	std::ofstream(Original) << "broken";
	SavePath = Original;
	LoadProgress();
	const std::filesystem::path Second = SavePath;

	if (Second == Original)
	{
		throw std::runtime_error("Damaged save not isolated");
	}

	std::ofstream(Second) << "broken again";
	SavePath = Original;
	LoadProgress();
	User.SetProgress(Unlocks);
	const std::filesystem::path Third = SavePath;

	if (Third == Original || Third == Second || !User.Save(Third))
	{
		throw std::runtime_error("Could not create recovery file");
	}

	User = Profile{};
	SavePath = Original;
	LoadProgress();

	if (SavePath != Third || !User.GetProgress().SuperSandboxOpen || std::filesystem::file_size(Original) != 6 ||
		std::filesystem::file_size(Second) != 12)
	{
		throw std::runtime_error("Recovery did not survive restart");
	}

	std::filesystem::remove(Third);
	std::filesystem::remove(Second);
	std::filesystem::remove(Original);
	std::filesystem::remove(Root);
}

void Stage::Resize(int Width, int Height)
{
	const double PointerX = Left + X * Ratio;
	const double PointerY = Top + Y * Ratio;
	const double CanvasHeight = Screen == Page::Battle ? BattleHeight : 580;
	Ratio = std::min(Width / 940.0, Height / CanvasHeight);
	Left = (Width - 940 * Ratio) * 0.5;
	Top = (Height - CanvasHeight * Ratio) * 0.5;
	X = (PointerX - Left) / Ratio;
	Y = (PointerY - Top) / Ratio;
	ImGui::GetIO().DisplaySize = ImVec2(static_cast<float>(Width), static_cast<float>(Height));
}

void Stage::Back()
{
	if (Screen == Page::Battle)
	{
		if (Tool != -1 || Selected != -1)
		{
			Tool = -1;
			Selected = -1;
		}
		else
		{
			Open(Page::Quit);
		}

		return;
	}

	if (Screen == Page::Results)
	{
		Change(TestingMap ? Page::Editor : Page::Home);
		return;
	}

	if (Screen == Page::Settings)
	{
		if (ReturnTo == Page::Battle)
		{
			Game.SetWaves(Prefs.WaveSpace, Prefs.WaveFollow);
		}

		Save();
	}

	if (Screen == Page::Mods)
	{
		Save();
	}

	if (Screen == Page::Settings || Screen == Page::Help || Screen == Page::Recipes || Screen == Page::Quit)
	{
		Change(ReturnTo);

		if (ReturnTo == Page::Battle)
		{
			Game.Pause(WasPaused);
		}

		return;
	}

	if (Screen == Page::Workshop && FromMaps)
	{
		Change(Page::Maps);
	}
	else if (Screen == Page::Editor)
	{
		if ((SaveFailed || Editor.IsChanged() || DraftName != Editor.GetLevel().Name) && Elapsed >= DiscardUntil)
		{
			DiscardUntil = Elapsed + 2.8;
			Notice("Editor.DiscardHint");
			return;
		}

		Change(Page::Workshop);
	}
	else if (Screen == Page::Maps && Rules.Mode == GameMode::Challenge)
	{
		Change(CustomGoal ? Page::Custom : Page::Challenge);
	}
	else
	{
		Change(Page::Home);
	}
}

void Stage::Begin(const Level& Map)
{
	Rules.Mods = Prefs.ModActive ? User.GetMods() : ModValues{};

	// Leave deterministic test sessions on the explicit replay seed.
	if (!Demo)
	{
		Rules.Seed = std::random_device{}();
	}

	if (!Prefs.WaveRemember)
	{
		Prefs.WaveSpace = Settings::WaveInterval();
		Prefs.WaveFollow = false;
	}

	Rules.WaveInterval = Prefs.WaveSpace;
	Rules.Follow = Prefs.WaveFollow;

	if (!Game.Start(Map, Rules))
	{
		Notice("Editor.CheckTheRouteOrChallengeRules");
		return;
	}

	if (Screen != Page::Results && Screen != Page::Quit)
	{
		LocalLevel = TestingMap || Screen == Page::Workshop;
	}

	FocusedId = -1;
	RoundKey = RankName(Game.GetRules().Rank);
	RoundKey[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(RoundKey[0])));

	if (Rules.Mode == GameMode::Challenge)
	{
		RoundKey = Profile::ChallengeKey(Rules.Goal);
	}
	else if (Rules.Mode == GameMode::Tutorial)
	{
		RoundKey = "tutorial";
	}
	else if (Rules.Mode == GameMode::Sandbox || Rules.Mode == GameMode::SuperSandbox)
	{
		RoundKey = "sandbox";
	}

	ShowTutorial = Rules.Mode == GameMode::Tutorial;
	Finished = false;
	TutorialIndex = 0;
	Tool = -1;
	Choice = 0;
	Selected = -1;
	LastWave = 0;
	LastKills = 0;
	LastSound = -1;
	TutorialSide = false;
	HighlightUntil = 0;
	LastLives = Game.GetWorld().Lives;
	Change(Page::Battle);
	Save();
}

void Stage::Change(Page Next)
{
	if (TestingMap && (Next == Page::Editor || Next == Page::Home || Next == Page::Workshop))
	{
		Game.SetProgress(User.GetProgress());
		Rules = WorkshopRules;
		TestingMap = false;
	}

	const bool Reframe = (Screen == Page::Battle) != (Next == Page::Battle);
	Screen = Next;

	if (Next == Page::Mods)
	{
		ShowOrder = true;
		ModPage = 0;
		ModDelete = -1;
	}

	if (Reframe)
	{
		const ImVec2 ScreenSize = ImGui::GetIO().DisplaySize;

		if (ScreenSize.x > 0 && ScreenSize.y > 0)
		{
			Resize(static_cast<int>(ScreenSize.x), static_cast<int>(ScreenSize.y));
		}
	}

	DiscardUntil = 0;
	Index = 0;
	Subpage = 0;
	Pressed = -1;
	Dragging = false;
	WaitingDelete = false;
	Buttons.clear();

	if (!SaveFailed)
	{
		Toast.clear();
	}
}

void Stage::Finish()
{
	if (!Finished && !TestingMap)
	{
		Finished = true;
		User.SetProgress(Game.GetProgress());
		User.Record(RoundKey, Game.GetWorld(), Game.GetOutcome() == Outcome::Won);
		Game.SetProgress(User.GetProgress());
		Save();
	}

	Change(Page::Results);
}

void Stage::Import(bool IsMod)
{
	wchar_t Path[32768]{};
	OPENFILENAMEW Dialog{};
	Dialog.lStructSize = sizeof(Dialog);
	Dialog.hwndOwner = Window;
	const winrt::hstring Title =
		winrt::to_hstring(Localize(IsMod ? "Editor.ImportALocalMod" : "Editor.ImportALocalMap"));
	Dialog.lpstrTitle = Title.c_str();
	Dialog.lpstrFile = Path;
	Dialog.nMaxFile = static_cast<DWORD>(std::size(Path));
	// Each filter consists of a localized label and a fixed, NUL-separated file pattern.
	constexpr wchar_t DataPattern[] = L"\0*.json;*.txt;*.map;*.mod";
	constexpr wchar_t AllPattern[] = L"\0*.*";
	std::wstring Filter(winrt::to_hstring(Localize("UI.MapAndModData")).c_str());
	Filter.append(DataPattern, std::size(DataPattern));
	Filter.append(winrt::to_hstring(Localize("UI.AllFiles")).c_str());
	Filter.append(AllPattern, std::size(AllPattern));
	Dialog.lpstrFilter = Filter.c_str();
	Dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_DONTADDTORECENT;

	if (!GetOpenFileNameW(&Dialog))
	{
		return;
	}

	std::ifstream File(std::filesystem::path(Path), std::ios::binary | std::ios::ate);
	const std::streamoff Length = File.tellg();

	if (!File || Length <= 0 || Length > (IsMod ? 524288 : 131072))
	{
		Notice(IsMod ? "Editor.ModFileLimit" : "Editor.MapFileLimit");
		return;
	}

	std::string Data(static_cast<size_t>(Length), '\0');
	File.seekg(0);

	if (!File.read(Data.data(), Length))
	{
		Notice("Editor.CannotReadThisFile");
		return;
	}

	if (IsMod)
	{
		ModValues Values;

		if (!ModLibrary::Import(Data, Values) || Values.empty())
		{
			Notice("Editor.InvalidModPreviousSettingsKept");
			return;
		}

		const std::string Name = winrt::to_string(std::filesystem::path(Path).filename().wstring());

		if (!User.AddMod(Name, Values))
		{
			Notice("Editor.FilenameLimit");
			return;
		}

		ShowOrder = true;
		Group = 0;
		Subpage = 0;
		ModPage = static_cast<int>(User.GetModLayers().size() - 1) / ModRows;
		ScanFields();
		Prefs.ModActive = true;
		Save();
		Notice("Editor.ModLoaded");
	}
	else
	{
		Level Map;

		if (!MapEditor::Import(Data, Map) || !User.SaveMap(Map, false))
		{
			Notice("Editor.InvalidMap");
			return;
		}

		Save();
		Change(Page::Workshop);
		Index = static_cast<int>((User.GetMaps().size() - 1) / 12);
		Notice("Editor.MapAddedToYourLibrary");
	}
}

void Stage::LoadProgress()
{
	std::error_code Error;
	int Number = 0;

	while (std::filesystem::exists(SavePath, Error) && !User.Load(SavePath))
	{
		++Number;
		SavePath.replace_filename(Number == 1 ? L"Recovery.yaml" : std::format(L"Recovery-{}.yaml", Number));
	}

	if (Number)
	{
		Notice("Editor.Recovery");
	}
}

void Stage::Notice(const std::string& Message)
{
	Toast = SaveFailed ? "Editor.SaveFailed" : Message;
	ToastUntil = Elapsed + 2.8;
}

void Stage::Open(Page Overlay)
{
	if (Screen != Page::Help && Screen != Page::Recipes)
	{
		ReturnTo = Screen;
		WasPaused = Game.IsPaused();

		if (Screen == Page::Battle)
		{
			Game.Pause(true);
		}
	}

	Change(Overlay);
}

void Stage::Play(int Id, double Position)
{
	if (!Demo)
	{
		Audio.Play(Id, Prefs, Position);
	}
}

void Stage::Tick(double Delta)
{
	const World& State = Game.GetWorld();
	const double Before = State.Time;
	const int Shots = State.Shots;
	const int Combos = State.Combos;

	Game.Step(Delta * Prefs.TimeScale / 100);

	SoundEvents(Before);

	if (State.Wave != LastWave && Prefs.SoundNextWave)
	{
		Play(968);
	}

	if (Combos != State.Combos)
	{
		Play(985);
	}
	else if (Shots != State.Shots && State.Time - LastSound > 0.07)
	{
		for (const Tower& Gun : State.Towers)
		{
			if (Gun.Shots && Gun.LastShot > Before)
			{
				static constexpr int Sounds[] = {
					975, 970, 961, 959, 964, 964, 964, 964, 964, 964, 964, 964, 956, 980, 959, 985};
				const int Sample = Gun.Type == 0 ? 975 + (Gun.Shots - 1) % 2
					: Gun.Type == 2              ? 961 + (Gun.Shots - 1) % 3
												 : Sounds[Gun.Type];
				Play(Sample, Gun.Pos.X);
				LastSound = State.Time;
				break;
			}
		}
	}

	if (State.Kills != LastKills && (State.Kills / 100 != LastKills / 100))
	{
		CheckpointDue = true;
	}

	LastWave = State.Wave;
	LastLives = State.Lives;
	LastKills = State.Kills;

	if (Game.GetOutcome() != Outcome::Playing)
	{
		Finish();
	}
}

std::string Stage::Amount(double Value)
{
	if (Value >= 1e9)
	{
		return std::format("{:.2g}", Value);
	}

	return std::format("{:.0f}", Value);
}

std::string Stage::Clock(double Value)
{
	const int Seconds = static_cast<int>(std::max(0.0, Value));
	return std::format("{}:{:02}", Seconds / 60, Seconds % 60);
}

double Stage::Distance(Vec A, Vec B)
{
	return std::hypot(A.X - B.X, A.Y - B.Y);
}

std::string Stage::RankName(Difficulty Rank)
{
	static const char* Names[] = {"Easy", "Medium", "Hard", "Extreme"};
	return Names[static_cast<int>(Rank)];
}
