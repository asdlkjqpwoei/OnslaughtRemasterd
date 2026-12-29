#include "FrameClock.h"

void FrameClock::Accumulate(double Seconds)
{
	if (std::isfinite(Seconds) && Seconds > 0 &&
		Seconds < FrameClock::Seconds(std::numeric_limits<Stamp>::max() - Time))
	{
		Pending += Seconds * Frequency();
	}
}

bool FrameClock::BeginStep()
{
	if (Pending + 1e-6 < StepSize() || Time > std::numeric_limits<Stamp>::max() - StepSize())
	{
		return false;
	}

	Pending = std::max(0.0, Pending - StepSize());
	Time += StepSize();
	return true;
}

double FrameClock::Fraction() const
{
	return std::clamp(Pending / StepSize(), 0.0, 1.0);
}

EventWindow::EventWindow(Stamp Start, Stamp End) : Start(Start), End(End)
{
}

void EventWindow::Consider(double Deadline)
{
	if (Deadline > FrameClock::Seconds(Start) && Deadline < FrameClock::Seconds(End))
	{
		const Stamp Due = std::llround(Deadline * FrameClock::Frequency());

		if (Due > Start)
		{
			End = std::min(End, Due);
		}
	}
}
