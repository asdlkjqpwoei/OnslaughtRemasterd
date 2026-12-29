#pragma once

#include "Renderer.h"
#include "Session.h"
#include "Combat.h"
#include "Profile.h"
#include "CheckpointWriter.h"
#include "Sound.h"
#include "EnemyBatch.h"

#include <cstdint>
#include <optional>

enum class Page
{
	Home,
	Maps,
	Challenge,
	Custom,
	Workshop,
	Mods,
	Editor,
	Records,
	Settings,
	Help,
	Recipes,
	Battle,
	Quit,
	Results
};

struct ButtonArea
{
	double X;
	double Y;
	double W;
	double H;
	int Action;
};

class Stage final
{
	public:
		explicit Stage(Renderer& Target);

		inline const std::string& GetDraftName() const { return DraftName; }

		inline bool IsNaming() const { return Naming; }

		bool IsChinese() const;
		std::string Localize(const std::string& Text) const;

		void CloseName(const std::string& Value);
		void Initialize(HWND Owner, bool Probe);
		void Save();

		void ClearPointer();
		void Key(int Code, bool Shift);
		void Move(double X, double Y);
		void Press(bool Right, bool Shift = false);
		void Release(bool Shift = false);
		void Wheel(int Steps);

		void Compare(bool Rocket);
		void EffectsPreview(bool Animate);
		void Frame(double Delta);
		void Probe(bool Capture);
		void Resize(int Width, int Height);

	protected:
		void Action(int Code, bool Shift = false);
		void Back();
		void Begin(const Level& Map);
		void Change(Page Next);
		void Finish();
		void Import(bool IsMod);
		void LoadProgress();
		void Notice(const std::string& Message);
		void Open(Page Overlay);
		void OptionAction(int Code, bool Shift);
		void Place(Vec Pos, bool Shift = false);
		void Play(int Id, double X = 360);
		void PreviewImpacts(double Time);
		void PreviewProjectiles(double Time);
		void ProbeBattle(bool Capture);
		void ProbeCash(bool Capture);
		void ProbeMods(bool Capture);
		void ProbeProgress();
		void ProbeTowers();
		void RenameMap();
		void ScanFields();
		void SelectTool(int Type);
		void SoundEvents(double Before);
		void Tick(double Delta);
		void UpdateCheckpoint();
		void WorkshopAction(int Code, bool Shift);
		void WriteProgress(bool Background);

		void CashInput(int Code);
		void DrawCashEditor();
		void OpenCashEditor();

		static std::string Amount(double Value);
		static std::string Clock(double Value);
		static double Distance(Vec A, Vec B);
		static std::string RankName(Difficulty Rank);

		std::string FitName(const std::string& Name, double Width) const;
		int Hit() const;
		bool Hover(double X, double Y, double W, double H) const;
		int PickTower(Vec P, int Exclude) const;
		ImVec2 Pixel(double X, double Y) const;
		Vec WorldPoint() const;

		void Area(double X, double Y, double W, double H, int Action);
		void Box(double X, double Y, double W, double H, ImU32 Color, double R = 0);
		void Button(double X,
			double Y,
			double W,
			double H,
			const std::string& Text,
			int Action,
			bool Accent = false,
			bool Enabled = true,
			bool Literal = false);
		void Disc(double X, double Y, double R, ImU32 Color, double Thickness = 0);
		void Line(double X, double Y, double X2, double Y2, ImU32 Color, double Width = 1);
		void Outline(double X, double Y, double W, double H, ImU32 Color, double R = 0);
		void Plate(double A, double B, double W, double H, ImU32 Color, double Corner = 5, bool Raised = false);
		void Rivet(double A, double B, double Size = 1.6);
		void Route(const Level& Map, double X, double Y, double Factor, bool Preview);
		void Text(double X,
			double Y,
			double Size,
			const std::string& Value,
			ImU32 Color = 0xffffffff,
			bool Bold = false,
			double Width = 0,
			bool Center = false,
			bool Literal = false);
		void Turret(int Type, double X, double Y, double Scale = 1, double Angle = -90, ImU32 Tint = 0xffffffff);

		void Beacon(double A, double B, double Size, double Time);
		void DrawConsole(int Height);
		void DrawFlank(double A, bool RightSide);
		void DrawFront();
		void DrawOutpost(const Level& Map, double A, double B, double Factor, bool Preview);
		void DrawTurret(
			int Type, double A, double B, double Size, double Angle, ImU32 Tint, double Time, double Fire, int Chamber);
		void Glow(double A, double B, double Radius, ImU32 Color);
		void Insignia(int Code, double A, double B, double Size, ImU32 Hue);
		void Invader(int Type, double A, double B, double Size, double Angle, ImU32 Tint, double Time);

		void DrawBeam(const Effect& Item, Vec From, Vec To, double Time);
		void DrawCapture(const Effect& Item, Vec From, Vec To, double Time);
		void DrawPulse(Vec Center, double Radius, double Phase, ImU32 Color, int Count);
		void DrawReticle(Vec Center, double Phase, bool Cursor);
		void DrawRound(
			const World::Round& Shot, Vec Position, int Upgrade, double Time, double Scale = 1, double Fade = 1);
		void DrawSignals(const World& State, Vec Origin, double Time);
		void DrawWave(const World::Round& Shot, Vec Position, double Time);

		void AnimateTower(const Tower& Gun, double A, double B, double Time);
		void Battle();
		void ChallengeMenu();
		void Controls();
		void DrawField();
		void DrawMapEditor();
		void DrawRewards(const World& State);
		void DrawTowerPanel();
		void Header(const std::string& Label);
		void Home();
		void Journal();
		void MapMenu();
		void ModMenu();
		void ModOrder();
		void Options();
		void Result();
		void Tutorial();

	private:
		struct CashEdit
		{
			std::int64_t Value;
			bool WasPaused;
			bool Replace = true;
		};

		static constexpr int EditCash = 59;
		std::optional<CashEdit> CashEditor;

		Renderer& Graphics;
		Sound Audio;
		Session Game;
		Profile User;
		CheckpointWriter Writer;
		bool CheckpointDue = false;
		PlayerSettings Prefs;
		MapEditor Editor;
		static constexpr int ModRows = 6;
		bool ShowOrder = true;
		int ModDelete = -1;
		int ModPage = 0;
		SessionRules Rules;
		SessionRules WorkshopRules;
		HWND Window = nullptr;
		std::filesystem::path SavePath;
		ImFont* Body = nullptr;
		ImFont* Heavy = nullptr;
		ImDrawList* Canvas = nullptr;
		EnemyBatch Crowd;
		std::vector<ButtonArea> Buttons;
		Page Screen = Page::Home;
		Page ReturnTo = Page::Home;
		std::string DraftName;
		bool Naming = false;
		bool HasChinese = false;
		bool LocalLevel = false;
		bool SaveFailed = false;
		bool FromMaps = false;
		bool TutorialSide = false;
		std::string Toast;
		std::string RoundKey;
		std::string Hint;
		double ToastUntil = 0;
		double Elapsed = 0;
		double Ratio = 1;
		double Left = 0;
		double Top = 0;
		double X = -500;
		double Y = -500;
		double LastSound = -1;
		int Tool = -1;
		int Selected = -1;
		int FocusedId = -1;
		double FocusStart = 0;
		int Choice = 0;
		int Index = 0;
		int TutorialIndex = 0;

		int CurrentMap = -1;

		int Pressed = -1;

		int LastWave = 0;
		int LastKills = 0;
		int LastLives = 10;
		int Group = 0;
		int Subpage = 0;

		bool Dragging = false;
		Vec DragAnchor{};
		Vec DragNode{};
		bool DragMoved = false;
		double DiscardUntil = 0;
		bool Range = true;
		bool ComboView = false;
		bool Info = true;
		bool Demo = false;
		bool WasPaused = false;
		bool TestingMap = false;
		bool ShowTutorial = false;
		bool Finished = false;
		double HighlightUntil = 0;
		std::vector<ModField> Fields;
		std::vector<std::string> Groups;

		bool CustomGoal = false;

		bool WaitingDelete = false;
		static constexpr double BoardX = 110;
		static constexpr double BoardY = 40;
		static constexpr int BattleHeight = 664;
		static constexpr ImU32 Ink = IM_COL32(7, 22, 32, 255);
		static constexpr ImU32 Panel = IM_COL32(14, 40, 53, 255);
		static constexpr ImU32 Slate = IM_COL32(30, 65, 78, 255);
		static constexpr ImU32 Muted = IM_COL32(156, 188, 198, 255);
		static constexpr ImU32 Amber = IM_COL32(255, 193, 103, 255);
		static constexpr ImU32 Mint = IM_COL32(89, 244, 209, 255);
		static constexpr ImU32 Coral = IM_COL32(255, 113, 93, 255);
		static constexpr ImU32 Paper = IM_COL32(251, 245, 232, 255);
};
