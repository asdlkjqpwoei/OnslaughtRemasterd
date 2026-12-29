#include "Random.h"

// Enemy events use (wave, ordinal), weapons use (tower, local action count).
// Slots identify subevents such as a waypoint or a fragment within a volley.
EventRandom::EventRandom(std::uint32_t Seed, std::uint32_t Source, std::uint32_t Occurrence)
	: Key(Mix(Mix(Seed) ^ (static_cast<std::uint64_t>(Source) << 32 | Occurrence)))
{
}

double EventRandom::Draw(RandomUse Use, std::uint64_t Slot) const
{
	// Sample a 32-bit word without maintaining a mutable cursor. The exact power-of-two
	// scale preserves the original half-open interval, including zero but excluding one.
	const std::uint64_t Word = Mix(Mix(Key ^ static_cast<std::uint32_t>(Use)) ^ Slot);
	return static_cast<double>(Word >> 32) / 4294967296.0;
}

int EventRandom::Jitter(RandomUse Use, std::uint64_t Slot) const
{
	return static_cast<int>(Draw(Use, Slot) * 19.0) - 9;
}

std::uint64_t EventRandom::Mix(std::uint64_t Value)
{
	// SplitMix64 mixing function, using defined unsigned wraparound on every platform.
	Value += 0x9e3779b97f4a7c15ULL;
	Value = (Value ^ (Value >> 30)) * 0xbf58476d1ce4e5b9ULL;
	Value = (Value ^ (Value >> 27)) * 0x94d049bb133111ebULL;
	return Value ^ (Value >> 31);
}
