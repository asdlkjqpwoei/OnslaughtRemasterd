#pragma once

#include "FrameClock.h"
#include "Model.h"
#include "Settings.h"

#include <cstdint>

enum class GameMode
{
	Normal,
	Tutorial,
	Challenge,
	Sandbox,
	SuperSandbox
};

enum class Difficulty
{
	Easy,
	Medium,
	Hard,
	Extreme
};

enum class Outcome
{
	Playing,
	Won,
	Lost
};

struct Challenge
{
	std::string Name;
	Difficulty Rank = Difficulty::Easy;
	int Cash = 30;
	int KillGoal = 0;
	int WaveGoal = 0;
	int Seconds = 0;
	int TowerLimit = 0;
	std::vector<int> Sizes{10};
	std::vector<int> Speeds{60};
};

struct TutorialPage
{
	std::string Title;
	std::string Text;
	std::string Target;
	bool ShowNow = false;
	int CashGrant = 0;
};

struct SessionRules
{
	GameMode Mode = GameMode::Normal;
	Difficulty Rank = Difficulty::Easy;
	Challenge Goal;
	ModValues Mods;
	double WaveInterval = Settings::WaveInterval();
	bool Follow = false;
	unsigned Seed = 2350;
};

struct PlayerProgress
{
	bool ChallengeOpen = false;
	bool TutorialDone = false;
	bool ExtremeOpen = false;
	bool SandboxOpen = false;
	bool SuperSandboxOpen = false;
	bool ModsOpen = false;
	std::array<bool, 4> Completed{};
	std::array<bool, 14> ChallengesWon{};
	std::array<std::int64_t, 14> Best{};
};

class Session
{

	public:
		static const std::vector<Challenge>& Challenges();
		static const std::vector<Level>& Maps();
		static const std::vector<TutorialPage>& Tutorial();

		inline Outcome GetOutcome() const { return Result; }

		inline const PlayerProgress& GetProgress() const { return Progress; }

		inline const SessionRules& GetRules() const { return Rules; }

		double DisplayAngle(const Tower& Gun) const;
		Vec DisplayPosition(const Enemy& Unit) const;
		Vec DisplayPosition(const World::Round& Shot) const;
		double DisplayTime() const;
		std::int64_t GetScore() const;
		double GetTimeLeft() const;
		double GetWaveLeft() const;

		inline const World& GetWorld() const { return State; }

		bool IsFiringFrame(const Tower& Gun) const;

		inline bool IsPaused() const { return Paused; }

		bool SetCash(int Value);

		inline void SetProgress(const PlayerProgress& Value) { Progress = Value; }

		void Pause(bool Value);
		bool SendWave();
		void SetWaves(double Interval, bool Follow);
		bool ShowTutorial(int Page);
		bool Start(const Level& Map, const SessionRules& Options = {});
		void Step(double Delta);

		int Build(int Type, Vec Position);
		bool CanBuild(int Type, Vec Position) const;
		bool CanMove(int TowerId, Vec Position) const;
		bool CanSpend(int Cost) const;
		const Tower* FindTower(int TowerId) const;
		bool IsUnlocked(int Type) const;
		bool Move(int TowerId, Vec Position);
		bool Sell(int TowerId);
		int UnlockKills(int Type) const;
		bool Upgrade(int TowerId, int Axis, bool Maximum = false);

		bool CycleTarget(int TowerId);
		bool Direct(int TowerId, double Direction, double Arc);
		bool Focus(int EnemyId);
		bool Freak(int TowerId);
		bool Fuse(int TowerId, int Color = -1);
		bool Join(int TargeterId, int TowerId);
		bool ToggleLock(int TowerId);

	protected:
		struct Wave
		{
			int Number;
			int Remaining;
			int Reward;
			double Hp;
			double Speed;
			double Scale;
			double NextSpawn;
			std::uint32_t Spawned = 0;
		};

		void AdvanceMoves();
		bool CanAct() const;
		void Complete(Outcome Value);
		Tower* EditTower(int TowerId);
		void Dispatch(FrameClock::Stamp Start, FrameClock::Stamp End);
		bool IsClear(Vec Position, int IgnoreId) const;
		double Mod(const std::string& Key, double Fallback) const;
		void UpdateProgress();

		void AdvanceEnemies(double Delta);
		void AdvanceWaves();
		void BeginLeg(Enemy& Unit, double Time);
		void CheckGoals();
		void ConfigureWaves();
		void FinishSending();
		bool MoveEnemy(Enemy& Unit);
		void Reap();
		void Spawn(Wave& Group);
		void SpawnDue(double Deadline);

	private:
		struct Relocation
		{
			int Id;
			Vec Destination;
			double Start;
			bool Arrived = false;
		};

		World State;
		SessionRules Rules;
		PlayerProgress Progress;
		Outcome Result = Outcome::Lost;
		bool Paused = false;
		bool BonusGiven = false;
		bool FinishedSending = false;
		int NextEnemy = 1;
		int NextTower = 1;
		double Energy = 0;
		double Growth = 0;
		double Speed = 0;
		double LastWave = 0;
		FrameClock Clock;
		double FrameStart = 0;
		double NextCheck = 0;
		double Spacing = 0;
		int Size = 0;
		std::map<int, double> Rates;
		std::vector<Wave> Waves;
		std::vector<Relocation> Moves;
};
