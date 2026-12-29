#pragma once

#include "Session.h"
#include <cstdint>
#include <filesystem>
#include <set>
#include <stdexcept>

// Bound external and saved documents before accepting their contents. A repeated
// property is ambiguous even when one of its values happens to be valid.
class GameDataGuard
{
	public:
		template <typename Event, typename Value> bool operator()(int Depth, Event Kind, Value& Data)
		{
			if (Depth < 0 || Depth >= static_cast<int>(Keys.size()) - 1)
			{
				throw std::invalid_argument("Nested game data");
			}

			if (Kind == Event::object_start)
			{
				Keys[Depth + 1].clear();
			}
			else if (Kind == Event::key && !Keys[Depth].insert(Data.template get<std::string>()).second)
			{
				throw std::invalid_argument("Repeated property in game data");
			}

			return true;
		}

	private:
		std::array<std::set<std::string>, 10> Keys;
};

struct PlayerSettings
{
	std::string Quality = "high";
	int TimeScale = 100;
	double WaveSpace = Settings::WaveInterval();
	bool WaveFollow = false;
	bool WaveRemember = false;
	bool Sound = true;
	int SoundVolume = 80;
	double SoundPan = 1.7;
	bool SoundNextWave = true;
	bool Smoke = true;
	int SmokeMax = 10000;
	bool ModActive = false;
	bool UseChinese = true;

	int SmokeCapacity() const;
};

struct GameRecord
{
	std::int64_t Score = 0;
	int Kills = 0;
	int Spent = 0;
	int Wave = 0;
	std::int64_t Date = 0;
	std::string Map;
	bool Won = false;
};

struct ModLayer
{
	std::string Name;
	ModValues Values;
	bool Enabled = true;
	int Overridden = 0;
};

struct ModSource
{
	std::size_t Layer = 0;
	int Contributors = 0;
};

struct ModField
{
	std::string Key;
	std::string Group;
	std::string Title;
	std::string Description;
	double Default = 0;
	double Min = 0;
	double Max = 0;
	double Step = 1;
	bool Boolean = false;
};

class ModLibrary
{
	public:
		ModLibrary() = delete;

		static const std::vector<ModField>& Fields();
		static std::vector<ModField> Fields(const ModValues& Mods);
		static double Value(const ModValues& Mods, const ModField& Field);

		static bool Adjust(ModValues& Mods, const ModField& Field, int Steps);
		static void Reset(ModValues& Mods, const ModField& Field);
		static bool Set(ModValues& Mods, const ModField& Field, double Number);

		static std::string Export(const ModValues& Mods);
		static bool Import(const std::string& Text, ModValues& Mods);
};

class MapEditor
{
	public:
		MapEditor();

		inline const Level& GetLevel() const { return Current; }

		inline int GetSelection() const { return Selection; }

		inline bool IsChanged() const { return Changed; }

		inline bool IsSnapping() const { return Snapping; }

		inline void SetSnapping(bool Enabled) { Snapping = Enabled; }

		void Clear();
		bool Load(const Level& Map);
		static bool Valid(const Level& Map);

		void Align();
		bool Append(Vec Position, bool AtStart = false);
		bool Erase();
		bool Insert(int Before, Vec Position);
		bool Move(Vec Position);
		bool Nudge(int Dx, int Dy);
		bool Select(int Index);
		bool SelectAt(Vec Position, double Radius = 10);
		bool SetBase(Vec Position);
		bool SetStart(Vec Position);

		static std::string Export(const Level& Map);
		static bool Import(const std::string& Text, Level& Map);

	protected:
		void ConnectBase();
		Vec Snap(Vec Position) const;

	private:
		Level Current;
		int Selection = -1;
		bool Changed = false;
		bool Snapping = false;
};

class Profile
{
	public:
		inline const std::vector<Level>& GetMaps() const { return Maps; }

		inline const ModValues& GetModEdits() const { return ModEdits; }

		inline const std::vector<ModLayer>& GetModLayers() const { return ModLayers; }

		inline const ModValues& GetMods() const { return Mods; }

		inline const PlayerProgress& GetProgress() const { return ProgressData; }

		inline const std::map<std::string, GameRecord>& GetRecords() const { return Records; }

		inline const PlayerSettings& GetSettings() const { return Settings; }

		bool SetMods(const ModValues& Values);
		void SetProgress(const PlayerProgress& Data);
		bool SetSettings(const PlayerSettings& Values);

		bool Load(const std::filesystem::path& Path);
		bool Save(const std::filesystem::path& Path) const;

		bool DeleteMap(const std::string& Name);
		bool SaveMap(const Level& Map, bool Overwrite = false);

		bool AddMod(const std::string& Name, const ModValues& Values);
		bool AdjustMod(const ModField& Field, int Steps);
		bool DeleteMod(std::size_t Index);
		const ModSource* FindModSource(const std::string& Key) const;
		bool MoveMod(std::size_t Index, std::size_t Destination);
		void ResetMod(const ModField& Field);
		bool ToggleMod(std::size_t Index);

		bool Available(const std::string& Mode) const;
		const GameRecord* Best(const std::string& Key) const;
		static std::string ChallengeKey(const Challenge& Goal);
		bool Complete(const std::string& Mode) const;
		bool Progress(const std::string& Rank, int Kills);
		bool Record(const std::string& Key, const World& State, bool Won);

	protected:
		void ApplyLayer(const ModValues& Values, std::size_t Index);
		void MergeMods();

	private:
		PlayerSettings Settings;
		PlayerProgress ProgressData;
		std::vector<Level> Maps;
		ModValues Mods;
		ModValues ModEdits;
		std::vector<ModLayer> ModLayers;
		std::map<std::string, ModSource> ModSources;
		std::map<std::string, GameRecord> Records;
		std::set<std::string> Completed;
};
