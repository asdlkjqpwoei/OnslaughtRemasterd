#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

// One 60 Hz step is exactly one million units. Carry the fractional input
// across presents, including at refresh rates which do not divide 60.
class FrameClock final
{
	public:
		using Stamp = std::int64_t;

		static constexpr Stamp Frequency() { return 60000000; }

		static constexpr double Precision() { return 0.51 / Frequency(); }

		static constexpr double Seconds(Stamp Value) { return static_cast<double>(Value) / Frequency(); }

		static constexpr Stamp StepSize() { return Frequency() / 60; }

		inline Stamp GetTime() const { return Time; }

		void Accumulate(double Seconds);
		bool BeginStep();
		double Fraction() const;

	private:
		Stamp Time = 0;
		double Pending = 0;
};

// A bounded event calendar. Owners retain their deadlines, so removing a
// tower or round also cancels its events; no heap pointers survive a step.
class EventWindow final
{
	public:
		using Stamp = FrameClock::Stamp;

		EventWindow(Stamp Start, Stamp End);

		inline Stamp GetEnd() const { return End; }

		void Consider(double Deadline);

	private:
		Stamp Start;
		Stamp End;
};
