#pragma once

#include <cstdint>

// Explicit tags are part of the deterministic simulation contract.
// Rendering-only samples occupy a separate range and never advance combat randomness.
enum class RandomUse : std::uint32_t
{
	SpawnX = 1,
	SpawnY = 2,
	PathX = 3,
	PathY = 4,
	FreakDelay = 10,
	ChargeDonor = 11,
	RocketDirection = 12,
	ComboPartner = 20,
	ComboDirection = 21,
	ChildDirection = 22,
	MineSite = 23,
	MineX = 24,
	MineY = 25,
	NapalmX = 26,
	NapalmY = 27,
	BeamStart = 1000,
	BeamLength = 1001,
	SparkAngle = 1002,
	SparkLength = 1003,
	SparkDelay = 1004
};

class EventRandom final
{
	public:
		EventRandom(std::uint32_t Seed, std::uint32_t Source, std::uint32_t Occurrence);

		double Draw(RandomUse Use, std::uint64_t Slot = 0) const;
		int Jitter(RandomUse Use, std::uint64_t Slot = 0) const;

	protected:
		static std::uint64_t Mix(std::uint64_t Value);

	private:
		std::uint64_t Key;
};
