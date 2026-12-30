#include "Combat.h"
#include "Random.h"
#include "FrameClock.h"
#include "Settings.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

// RailLaser tests the outline of a stroked path. Keep all screen coordinates in
// quarter pixels, including the intermediate vertices used for hit testing.
class RailStroke final
{
	public:
		RailStroke(Vec Origin, double Angle);

		bool Contains(Vec Position) const;

	protected:
		struct Point
		{
			int X;
			int Y;
		};

		struct Quadratic
		{
			Point Start;
			Point Control;
			Point End;
		};

		void Append(Point A, Point Control, Point B);
		static int ControlOffset(double Component);
		static bool Crosses(const Quadratic& Edge, Point Probe);
		static int Interpolate(int A, int B, double T);
		static Point Midpoint(Point A, Point B);
		static int Project(double Value);

	private:
		// Two straight edges and eight arcs, each with at most one interior Y extremum.
		std::array<Quadratic, 18> Edges{};
		std::size_t Count = 0;
		Point Minimum{};
		Point Maximum{};
};

RailStroke::RailStroke(Vec Origin, double Angle)
{
	const double Rad = Angle * std::numbers::pi / 180;
	const Point Begin{Project(Origin.X), Project(Origin.Y)};
	const Point Axis{Project(900 * std::cos(Rad)), Project(900 * std::sin(Rad))};
	const Point End{Begin.X + Axis.X, Begin.Y + Axis.Y};
	constexpr int Radius = 20 * 4;
	Minimum = {std::min(Begin.X, End.X) - Radius, std::min(Begin.Y, End.Y) - Radius};
	Maximum = {std::max(Begin.X, End.X) + Radius, std::max(Begin.Y, End.Y) + Radius};

	// A 900-pixel rail uses half-pixel components for normalization only.
	// The arithmetic shift rounds negative odd components toward minus infinity.
	const Point HalfAxis{Axis.X >> 1, Axis.Y >> 1};
	const double Scale = Radius / std::hypot(HalfAxis.X, HalfAxis.Y);
	const Point Normal{
		static_cast<int>(std::round(HalfAxis.Y * Scale)), static_cast<int>(std::round(-HalfAxis.X * Scale))};

	// Rotate the cap controls from the snapped normal, using the same 16.16
	// angle and quarter-degree interpolation as the weapon transform.
	const double Degrees = std::atan2(Normal.X, -Normal.Y) * 180 / std::numbers::pi;
	const double Direction = std::trunc(Degrees * 65536) / 65536;

	for (int Sign : {-1, 1})
	{
		const Point From{Begin.X + Sign * Normal.X, Begin.Y + Sign * Normal.Y};
		const Point To{End.X + Sign * Normal.X, End.Y + Sign * Normal.Y};
		Append(From, Midpoint(From, To), To);

		const Point Center = Sign < 0 ? Begin : End;
		std::array<Point, 9> Arc{};
		Arc[0] = {Center.X + Sign * Normal.X, Center.Y + Sign * Normal.Y};
		Arc[8] = {Center.X - Sign * Normal.X, Center.Y - Sign * Normal.Y};

		for (int Part = 0; Part < 4; ++Part)
		{
			const double Theta = Direction + (Part - 1.5) * 45;
			const int Slot = 2 * Part + 1;
			Arc[Slot] = {Center.X + Sign * ControlOffset(Combat::WeaponSine(Theta + 90)),
				Center.Y + Sign * ControlOffset(Combat::WeaponSine(Theta))};

			if (Part > 0)
			{
				Arc[Slot - 1] = Midpoint(Arc[Slot - 2], Arc[Slot]);
			}
		}

		for (int Index = 0; Index < 8; Index += 2)
		{
			Append(Arc[Index], Arc[Index + 1], Arc[Index + 2]);
		}
	}
}

bool RailStroke::Contains(Vec Position) const
{
	const Point Probe{4 * static_cast<int>(std::nearbyint(std::trunc(Position.X * 20) / 20)),
		4 * static_cast<int>(std::nearbyint(std::trunc(Position.Y * 20) / 20))};

	if (Probe.X < Minimum.X || Probe.X > Maximum.X || Probe.Y < Minimum.Y || Probe.Y > Maximum.Y)
	{
		return false;
	}

	bool Inside = false;

	for (std::size_t Index = 0; Index < Count; ++Index)
	{
		Inside ^= Crosses(Edges[Index], Probe);
	}

	return Inside;
}

void RailStroke::Append(Point A, Point Control, Point B)
{
	// A vertical control overshoot of at most half a pixel is flattened
	// without moving the horizontal control or adding a subdivision.
	const int ClampedY = std::clamp(Control.Y, std::min(A.Y, B.Y), std::max(A.Y, B.Y));

	if (std::abs(Control.Y - ClampedY) <= 2)
	{
		Edges[Count++] = {A, {Control.X, ClampedY}, B};
		return;
	}

	// Split at the horizontal tangent. Round the 16.16 parameter and each
	// intermediate control before interpolating the shared endpoint.
	const double T = std::round(65536.0 * (Control.Y - A.Y) / (2 * Control.Y - A.Y - B.Y)) / 65536;
	const int FirstX = Interpolate(A.X, Control.X, T);
	const int LastX = Interpolate(Control.X, B.X, T);
	const Point Joint{Interpolate(FirstX, LastX, T), Interpolate(A.Y, Control.Y, T)};
	Edges[Count++] = {A, {FirstX, Joint.Y}, Joint};
	Edges[Count++] = {Joint, {LastX, Joint.Y}, B};
}

int RailStroke::ControlOffset(double Component)
{
	const double Radius = std::round(80 / std::cos(std::numbers::pi / 8));
	return static_cast<int>(std::round(Radius * Component));
}

bool RailStroke::Crosses(const Quadratic& Edge, Point Probe)
{
	Point A = Edge.Start;
	Point Control = Edge.Control;
	Point B = Edge.End;

	if ((A.Y > Probe.Y) == (B.Y > Probe.Y))
	{
		return false;
	}

	if (A.Y > B.Y)
	{
		std::swap(A, B);
	}

	// The projector treats a line like a quadratic with its control at the midpoint.
	// The measured terminal chords have a length below five quarter pixels.
	for (;;)
	{
		if (Probe.X > std::max({A.X, Control.X, B.X}))
		{
			return false;
		}

		if (Probe.X <= std::min({A.X, Control.X, B.X}))
		{
			return true;
		}

		const int Width = B.X - A.X;
		const int Height = B.Y - A.Y;

		if (Width * Width + Height * Height < 25)
		{
			return Probe.X <= std::max(A.X, B.X);
		}

		const Point First = Midpoint(A, Control);
		const Point Last = Midpoint(Control, B);
		const Point Joint = Midpoint(First, Last);

		if (Joint.Y <= Probe.Y)
		{
			A = Joint;
			Control = Last;
		}
		else
		{
			B = Joint;
			Control = First;
		}
	}
}

int RailStroke::Interpolate(int A, int B, double T)
{
	return static_cast<int>(std::floor(A + T * (B - A) + 0.5));
}

RailStroke::Point RailStroke::Midpoint(Point A, Point B)
{
	return {(A.X + B.X) >> 1, (A.Y + B.Y) >> 1};
}

int RailStroke::Project(double Value)
{
	return static_cast<int>(std::round(std::trunc(Value * 20) / 5));
}

static bool CanHoldRockets(const Tower& Gun)
{
	const BattleSettings& Options = Settings::Get();
	return Gun.Upgrades[1] >= Options.RocketRangeLevel && Gun.Upgrades[2] >= Options.RocketRateLevel;
}

bool Combat::Aim(Tower& Gun, const Enemy& Target, double Time)
{
	if (Gun.Type == 3)
	{
		return true;
	}

	const double Deadline = Gun.Type == 15 ? std::max(Gun.NextShot, Gun.NextCombo) : Gun.NextShot;

	// A target can change on the firing event itself. Never defer a ready shot to another scan.
	if (Time + FrameClock::Precision() >= Deadline)
	{
		Gun.TurnStart = -1;
		Gun.Angle = Bearing(Gun.Pos, Target.Pos);
		return true;
	}

	// Start at the displayed pose, even when retargeting partway through a turn.
	const double Period = ScanPeriod(Gun);
	const double Reload = Deadline - Time;
	const double BearingAtEnd = Bearing(Gun.Pos, Project(Target, Time, std::min(Period, Reload)));
	Gun.Angle = FacingAt(Gun, Time);
	const double Arc = std::abs(std::remainder(BearingAtEnd - Gun.Angle, 360.0));
	const double Slew = Gun.TurnSpeed > 0 ? Arc / Gun.TurnSpeed : Reload;
	PlanTurn(Gun, BearingAtEnd, Time, std::min(Reload, std::max(Period, Slew)));

	// A targeter may show its tracking beam between shots once it can follow the target.
	return !Gun.MustFace || Slew <= Period;
}

void Combat::Attack(World& State, Tower& Gun, Enemy& Target)
{
	if (State.Time + FrameClock::Precision() < Gun.NextShot || Target.Hp <= 0)
	{
		return;
	}

	if (Combo(State, Gun, Target) || Gun.Type == 15)
	{
		return;
	}

	if (Gun.Type == 1)
	{
		const double Damage = Link(State, Gun, Target.Pos, Gun.Damage);
		Hit(State, Gun.Id, Target, Damage);
		return;
	}

	Fired(State, Gun);
	const Vec Start = Gun.LastMuzzle;

	if (Gun.Type == 0)
	{
		Round Shot;
		Shot.Owner = Gun.Id;
		Shot.Pos = Start;
		Shot.Target = Target.Id;
		Shot.Angle = Gun.Angle;
		Shot.Damage = Gun.Damage;
		Shot.Speed = Settings::Get().CannonSpeed;
		Shot.Birth = State.Time;
		Shot.PreviousPos = Shot.Pos;
		State.Rounds.push_back(Shot);
	}
	else if (Gun.Type == 2)
	{
		LaunchRocket(State, Gun, &Target);
	}
	else if (Gun.Type == 14)
	{
		Round Rail;
		Rail.Type = Round::Kind::Rail;
		Rail.Owner = Gun.Id;
		Rail.Pos = Start;
		Rail.Angle = Bearing(Start, Target.Pos);
		Rail.Goal = Forward(Start, Rail.Angle, 900);
		Rail.Damage = Gun.Damage;
		Rail.Next = State.Time + 0.032;
		State.Rounds.push_back(Rail);
		State.Effects.push_back({Start, Rail.Goal, 14, State.Time, State.Time + 0.125});
	}
	else
	{
		double Damage = Gun.Damage;
		double Poison = Gun.Poison;

		if (Gun.Type == 3)
		{
			const BattleSettings& Options = Settings::Get();

			if (Poison > 0)
			{
				Shock(State, Target, Poison + Gun.Charge * Options.TazerChargeBonus);
				Poison = 0;
			}

			Gun.Charge = std::max(0.0, Gun.Charge - Options.TazerChargeCost);
		}
		else if (Gun.Type == 13)
		{
			const double Stored = std::min(Gun.Damage, Gun.StoredDamage);
			Damage += Stored;
			Poison = std::min(100.0, Gun.StoredPoison);
			Gun.StoredDamage -= Stored;
			Gun.StoredPoison -= Poison;
		}

		if (Gun.Type == 12)
		{
			const double Length = Distance(Start, Target.Pos);
			const EventRandom Beam(State.Seed, Gun.Id, Gun.Shots);
			const double Begin = Beam.Draw(RandomUse::BeamStart) * 0.5;
			const double End = Begin + 0.1 + Beam.Draw(RandomUse::BeamLength) * 0.5;
			State.Effects.push_back({Forward(Start, Gun.Angle, Begin * Length),
				Forward(Start, Gun.Angle, End * Length),
				12,
				State.Time,
				State.Time + 0.032});
		}
		else
		{
			State.Effects.push_back({Start, Target.Pos, Gun.Type, State.Time, State.Time + 0.4});
		}

		Hit(State, Gun.Id, Target, Damage, Poison);
	}
}

void Combat::Charge(World& State, Tower& Gun, double Delta)
{
	if (Gun.Type == 3)
	{
		const BattleSettings& Options = Settings::Get();
		const double Capacity = Options.TazerCapacity + Gun.Upgrades[0] * Options.TazerCapacityUpgrade;
		const double Recharge = Options.TazerRecharge + Gun.Upgrades[2] * Options.TazerRechargeUpgrade;
		Gun.Charge = std::min(Capacity, Gun.Charge + Delta * Recharge);
	}
	else if (Gun.Type == 13)
	{
		const EventRandom ChargeEvent(State.Seed, Gun.Id, Gun.Charges);
		Tower* Donor = nullptr;
		int Candidates = 0;

		for (Tower& Other : State.Towers)
		{
			if ((Other.Type == 1 || Other.Type == 3) && Other.Enabled && State.Time > Other.NextShot &&
				Distance(Other.Pos, Gun.Pos) <= Gun.Range &&
				ChargeEvent.Draw(RandomUse::ChargeDonor, Other.Id) * ++Candidates < 1)
			{
				Donor = &Other;
			}
		}

		if (Donor)
		{
			++Gun.Charges;

			if (Donor->Type != 3)
			{
				SetFacing(*Donor, Bearing(Donor->Pos, Gun.Pos), State.Time);
			}

			Fired(State, *Donor);
			Gun.StoredDamage += Donor->Damage * 1.15;
			Gun.StoredPoison += Donor->Poison * 1.15;
			State.Effects.push_back({FirePoint(*Donor), Gun.Pos, Donor->Type, State.Time, State.Time + 0.35});
		}
	}
}

void Combat::Fired(World& State, Tower& Gun, bool Combination)
{
	MarkFire(Gun, State.Time);
	Gun.LastShot = State.Time;
	Gun.NextShot = State.Time + ReloadDuration(Gun);

	if (Combination)
	{
		// Combo counters were updated by the caller before choosing the launch port.
		Gun.LastMuzzle = FirePoint(Gun);
		return;
	}

	++Gun.Shots;
	++State.Shots;
	Gun.LastMuzzle = FirePoint(Gun);

	if (Gun.Reacquire)
	{
		Gun.TargetId = -1;
	}
}

double Combat::Link(World& State, Tower& Gun, Vec Destination, double Initial)
{
	Fired(State, Gun);
	return Relay(State, Gun, Destination, Initial);
}

double Combat::Relay(World& State, const Tower& Gun, Vec Destination, double Initial)
{
	const BattleSettings& Options = Settings::Get();
	double Damage = Initial;
	Group Donors;

	// Start every direct neighbor's cooldown before descending into a possible cycle.
	for (Tower& Other : State.Towers)
	{
		if (&Other == &Gun || !Other.Enabled || Other.Type != 1 || Distance(Other.Pos, Gun.Pos) > Gun.Range)
		{
			continue;
		}

		// An isolated relay passes the supplied input unchanged, even on a one-way link.
		Damage = Gun.Damage;

		// A target may enter or leave between the neighbor's scans. Keep its shot for any valid local target.
		if (Other.NextShot <= State.Time + FrameClock::Precision() && Other.LastShot != State.Time &&
			!Pick(State, Other.Pos, Other.Range, &Other))
		{
			SetFacing(Other, Bearing(Other.Pos, Gun.Pos), State.Time);
			++Other.Assists;
			Fired(State, Other);
			Donors.push_back(&Other);
		}
	}

	for (const Tower* Donor : Donors)
	{
		Damage += Options.LaserMultiplier * Relay(State, *Donor, Gun.Pos, 0);
	}

	if (Distance(Gun.Pos, Destination) > 0)
	{
		State.Effects.push_back({Gun.LastMuzzle, Destination, 1, State.Time, State.Time + Options.LaserDuration});
	}

	return Damage;
}

void Combat::Shock(const World& State, Enemy& Target, double Bonus)
{
	if (Target.Speed <= 0 || Target.Captured || Target.Hp <= 0)
	{
		return;
	}

	const BattleSettings& Options = Settings::Get();

	if (Target.TazerPenalty == 0)
	{
		Target.TazerPenalty = Target.Speed * Options.TazerSlowFraction + Bonus;
		RefreshSlow(Target);
	}

	Target.TazerUntil = State.Time + Options.TazerDuration;
}

void Combat::Update(World& State, Tower& Gun, double Delta)
{
	Charge(State, Gun, Delta);
	Approach Incoming;

	if (Gun.Type != 3 && Gun.Type != 11 && Gun.TurnSpeed > 0)
	{
		Incoming.Horizon = 180 / Gun.TurnSpeed;
	}

	Enemy* Target = Pick(State, Gun.Pos, Gun.Range, &Gun, Incoming.Horizon > 0 ? &Incoming : nullptr);
	Gun.TargetId = Target ? Target->Id : -1;

	if (Gun.Type == 2 && CanHoldRockets(Gun))
	{
		Release(State, Gun, Target);
	}

	if (!Target)
	{
		if (Gun.Type == 11)
		{
			const double Spin = Settings::Get().TargeterSpin;
			Gun.TurnOrigin = FacingAt(Gun, State.Time);
			Gun.TurnStart = State.Time;
			Gun.TurnDuration = std::numeric_limits<double>::infinity();
			Gun.TurnVelocity = Spin;
			Gun.Angle = std::remainder(Gun.Angle + Spin * Delta, 360.0);
		}
		else if (Incoming.Delay >= 0)
		{
			// Pre-position only the barrel. Range, lock, relay eligibility and cooldown stay unchanged.
			PlanTurn(Gun, Incoming.Angle, State.Time, std::max(Incoming.Delay, Gun.NextShot - State.Time));
		}

		return;
	}

	if (!Aim(Gun, *Target, State.Time))
	{
		return;
	}

	if (Gun.Type != 11)
	{
		Attack(State, Gun, *Target);
		return;
	}

	State.Effects.push_back({FirePoint(Gun), Target->Pos, 11, State.Time, State.Time + 0.085});

	if (State.Time + FrameClock::Precision() >= Gun.NextShot)
	{
		MarkFire(Gun, State.Time);
		Gun.LastShot = State.Time;
		Gun.NextShot = State.Time + ReloadDuration(Gun);
		Gun.LastMuzzle = FirePoint(Gun);

		for (const int Id : Gun.Links)
		{
			Tower* Other = Id < 0 ? nullptr : FindTower(State, Id);

			if (Other && Other->Enabled && Other->Type != 11 && Target->Hp > 0 && Aim(*Other, *Target, State.Time))
			{
				Attack(State, *Other, *Target);
			}
		}

		if (Gun.Reacquire && std::ranges::max(Gun.Links) >= 0)
		{
			Gun.TargetId = -1;
		}
	}
}

void Combat::Blast(World& State, const Round& Shot, double Delay)
{
	const bool Splash = Shot.Type == Round::Kind::Rocket && Shot.Combo < 0 && Shot.Fragment == 0;
	Round Area;
	Area.Type = Round::Kind::Blast;
	Area.Owner = Shot.Owner;
	// Only ordinary rockets exclude the direct hit from their delayed splash.
	Area.Target = Splash ? Shot.Target : -1;
	Area.Pos = Shot.Pos;
	Area.Radius = Shot.Radius;
	Area.Damage = Shot.Blast;
	Area.Combo = Shot.Combo;
	Area.Poison = Shot.Combo == Shockwave ? Shot.Poison : 1;
	Area.Birth = State.Time;
	Area.Next = Area.Birth + Delay;
	State.Rounds.push_back(Area);
	const bool Lingering = Shot.Combo == PoisonRocket || Shot.Combo == Shockwave || Shot.Combo == Bfg ||
		Shot.Combo == TazerBfg || Shot.Combo == RocketBfg || Shot.Radius >= 125;
	const double Decay = Splash ? Settings::Get().RocketDecay
		: Lingering             ? 2.5
		: Shot.Radius <= 50     ? 1.5
		: Shot.Radius <= 80     ? 1.75
								: 2.0;
	State.Effects.push_back({Shot.Pos, Shot.Pos, 16, Area.Birth, Area.Next + Decay, Shot.Radius, Shot.Combo, Delay});
}

void Combat::Detonate(World& State, const Round& Shot)
{
	if (Shot.Combo == Napalm)
	{
		const int Count = static_cast<int>(std::clamp(Mod(State, "Combo_napalm.napalm_quantity"), 0.0, 256.0));
		const double Interval = Mod(State, "Combo_napalm.napalm_timing") * 0.001;

		for (int Index = 0; Index < Count; ++Index)
		{
			Round Flame;
			Flame.Type = Round::Kind::Ignition;
			Flame.Owner = Shot.Owner;
			Flame.LaunchIndex = Shot.LaunchIndex;
			Flame.Fragment = Index + 1;
			Flame.Combo = Napalm;
			Flame.Pos = Forward(Shot.Pos, Shot.Angle, 15.0 * Index);
			Flame.Radius = Shot.Radius;
			// BlastNapalm reads Projectile.blast_damage for each BlastSmall.
			Flame.Damage = Mod(State, "Combo_napalm.flame_damage");
			Flame.Birth = State.Time + Index * Interval;

			if (Flame.Birth <= State.Time)
			{
				Ignite(State, Flame);
			}

			State.Rounds.push_back(Flame);
		}
	}
	else if (Shot.Radius > 0)
	{
		const double Delay = Shot.Combo < 0 && Shot.Type == Round::Kind::Rocket ? Settings::Get().RocketImpactDelay
			: Shot.Radius <= 50                                                 ? 0.07
			: Shot.Radius >= 125                                                ? 0.09
																				: 0.08;
		Blast(State, Shot, Delay);
	}

	const bool Sparks = Shot.Combo == SparkBomb || Shot.Combo == SparkMine;
	std::vector<Enemy*> Targets;

	if (Sparks)
	{
		for (Enemy& Unit : State.Enemies)
		{
			if (!Unit.Captured && Unit.Hp > 0 && std::abs(Shot.Pos.X - Unit.Pos.X) <= 220 &&
				std::abs(Shot.Pos.Y - Unit.Pos.Y) <= 220)
			{
				Targets.push_back(&Unit);
			}
		}
	}

	for (int Index = 0; Index < Shot.Quantity; ++Index)
	{
		const double Angle = 360.0 * (Index + 1) / Shot.Quantity;

		if (Sparks)
		{
			if (Targets.empty())
			{
				break;
			}

			Enemy& Target = *Targets[Index % Targets.size()];
			State.Effects.push_back({Forward(Shot.Pos, Angle, 40), Target.Pos, 3, State.Time, State.Time + 0.4});
			Hit(State, Shot.Owner, Target, Shot.Cluster, 20);
		}
		else
		{
			Round Child;
			Child.Type = Round::Kind::Rocket;
			Child.Owner = Shot.Owner;
			Child.LaunchIndex = Shot.LaunchIndex;
			Child.Fragment = Index + 1;
			Child.Birth = State.Time;
			Child.Angle = Angle;
			Child.Pos = Forward(Shot.Pos, Angle, 30);
			Child.Damage = Shot.Cluster;
			Child.Speed = 250;
			Child.Orbit = Shot.Orbit;
			RollRocket(State, Child);
			Child.Laser = Shot.ClusterLaser;
			Child.Next = State.Time + 0.5;
			Child.PreviousPos = Child.Pos;
			State.Rounds.push_back(Child);
		}
	}
}

bool Combat::Fly(World& State, Round& Shot, double Delta)
{
	const bool Rocket = Shot.Type == Round::Kind::Rocket;
	const bool Sphere = Shot.Combo == Bfg || Shot.Combo == RocketBfg || Shot.Combo == TazerBfg;
	Enemy* Target = FindEnemy(State, Shot.Target);

	if (Shot.Waiting)
	{
		const Tower* Owner = FindTower(State, Shot.Owner);
		Shot.Waiting = Owner && Owner->Type == 2;

		if (!Shot.Waiting)
		{
			Tower Search;
			Search.TargetMode = 2;
			Target = Pick(State, Shot.Pos, 720, &Search);
			Shot.Target = Target ? Target->Id : -1;
		}
	}

	if (Rocket && !Shot.Waiting && (!Target || Distance(Shot.Pos, Target->Pos) > 1000))
	{
		Target = Pick(State, Shot.Pos, 1000);
		Shot.Target = Target ? Target->Id : -1;
	}

	if (!Target && !Rocket)
	{
		if (Shot.Type == Round::Kind::Cluster)
		{
			Detonate(State, Shot);
		}

		return false;
	}

	const double StepSize = Shot.Speed * Delta;
	const Vec Previous = Shot.Pos;
	const Vec Next = Forward(Shot.Pos, Shot.Angle, StepSize);

	if (Rocket)
	{
		// Sample the exhaust by distance along the trajectory, independent of presentation.
		constexpr double Spacing = 8.0;

		for (double Along = Shot.Trail; Along < StepSize; Along += Spacing)
		{
			const double T = Along / StepSize;
			const Vec Puff{std::lerp(Previous.X, Next.X, T), std::lerp(Previous.Y, Next.Y, T)};
			State.Effects.push_back({Puff, Puff, 2, State.Time, State.Time + 1.0});
			Shot.Trail = Along + Spacing;
		}

		Shot.Trail -= StepSize;
	}

	if (Target)
	{
		const double Range = Distance(Shot.Pos, Target->Pos);

		if (!Sphere)
		{
			const double Destination = Bearing(Shot.Pos, Target->Pos);

			if (Rocket)
			{
				Turn(Shot.Angle, Destination, Settings::Get().RocketTurn * Delta, 0);
			}
			else
			{
				Shot.Angle = Destination;
			}
		}

		if (Range < std::max(StepSize, Sphere ? 10.0 : Rocket ? 8.0 : 3.0))
		{
			if (Rocket)
			{
				Shot.Pos = Target->Pos;
			}

			Hit(State, Shot.Owner, *Target, Shot.Damage);
			Detonate(State, Shot);
			return false;
		}

		Shot.Pos = Rocket ? Next : Forward(Shot.Pos, Shot.Angle, StepSize);

		if (Shot.Laser > 0 && Range <= Shot.LaserRange && State.Time + FrameClock::Precision() >= Shot.Next)
		{
			Shot.Next = State.Time + Shot.LaserPeriod;
			State.Effects.push_back({Shot.Pos, Target->Pos, Shot.Poison > 0 ? 3 : 1, State.Time, State.Time + 0.35});
			const bool Electric = Shot.Combo == TazerRocket || Shot.Combo == TazerBfg;

			if (Electric && Shot.Poison > 0)
			{
				Shock(State, *Target, Shot.Poison);
			}

			Hit(State, Shot.Owner, *Target, Shot.Laser, Electric ? 0 : Shot.Poison);
		}

		if (Shot.Rocket > 0 && State.Time + FrameClock::Precision() >= Shot.NextRocket)
		{
			Shot.NextRocket = State.Time + 0.5;
			Round Child;
			Child.Type = Round::Kind::Rocket;
			Child.Pos = Shot.Pos;
			Child.Target = Target->Id;
			Child.Owner = Shot.Owner;
			Child.LaunchIndex = Shot.LaunchIndex;
			Child.Fragment = ++Shot.Fragment;
			Child.Angle = Bearing(Shot.Pos, Target->Pos);
			Child.Damage = Shot.Rocket;
			Child.Birth = State.Time;
			Child.Speed = 250;
			Child.Orbit = true;
			RollRocket(State, Child);
			Child.PreviousPos = Child.Pos;
			State.Rounds.push_back(Child);
		}
	}
	else
	{
		Shot.Pos = Next;

		if (Shot.Orbit && !Sphere)
		{
			Shot.Angle = std::remainder(Shot.Angle + Settings::Get().RocketTurn * Delta * Shot.Direction, 360.0);
		}
	}

	if (Shot.Type == Round::Kind::Cluster)
	{
		State.Effects.push_back({Previous, Shot.Pos, 0, State.Time, State.Time + 0.032});
	}

	return (!Sphere && (Target || Shot.Orbit)) ||
		(Shot.Pos.X >= -30 && Shot.Pos.Y >= -30 && Shot.Pos.X <= 750 && Shot.Pos.Y <= 565);
}

void Combat::Hit(World& State, int Owner, Enemy& Target, double Damage, double Poison)
{
	if (Target.Hp <= 0 || Target.Captured)
	{
		return;
	}

	if (Poison > 0 && Target.Speed > 0)
	{
		const BattleSettings& Options = Settings::Get();

		if (Target.ImpactSlow >= 1)
		{
			Target.RecoveryAt = State.Time + Options.SlowRecoveryPeriod;
		}

		const double Speed = std::max(Options.MinimumSpeed, Target.Speed * Target.ImpactSlow - Poison);
		Target.ImpactSlow = std::min(1.0, Speed / Target.Speed);
		RefreshSlow(Target);
		Target.LegSlow = 0;
	}

	Target.Hp -= std::max(0.0, Damage);

	if (Target.Hp <= 0)
	{
		Tower* Gun = FindTower(State, Owner);

		if (Gun)
		{
			++Gun->Kills;
		}
	}
}

void Combat::Ignite(World& State, Round& Flame)
{
	// Each flame is anchored to its launch, regardless of when ignition runs.
	const EventRandom Impact(State.Seed, Flame.Owner, Flame.LaunchIndex);
	const double Jitter = Mod(State, "Combo_napalm.napalm_jit");
	Flame.Pos.X += std::floor((Impact.Draw(RandomUse::NapalmX, Flame.Fragment) - 0.5) * Jitter + 0.5);
	Flame.Pos.Y += std::floor((Impact.Draw(RandomUse::NapalmY, Flame.Fragment) - 0.5) * Jitter + 0.5);
	Flame.Type = Round::Kind::Blast;
	Flame.Birth = State.Time;
	Flame.Next = Flame.Birth + 0.06;
	State.Effects.push_back({Flame.Pos, Flame.Pos, 16, Flame.Birth, Flame.Next + 1.5, Flame.Radius, Napalm, 0.06});
}

void Combat::LaunchRocket(World& State, const Tower& Gun, const Enemy* Target)
{
	const BattleSettings& Options = Settings::Get();
	Round Shot;
	Shot.Type = Round::Kind::Rocket;
	Shot.Owner = Gun.Id;
	Shot.Target = Target ? Target->Id : -1;
	Shot.Birth = State.Time;
	Shot.Pos = Gun.LastMuzzle;
	Shot.PreviousPos = Shot.Pos;
	Shot.Angle = Gun.Angle;
	Shot.Orbit = CanHoldRockets(Gun);
	Shot.Waiting = !Target;
	Shot.LaunchIndex = Gun.Shots;
	Shot.Speed = Options.RocketSpeed;
	Shot.Damage = Gun.Damage;
	Shot.Radius = Options.RocketRadius;
	Shot.Blast = Gun.Damage * Options.RocketSplash;
	RollRocket(State, Shot);
	State.Rounds.push_back(Shot);
}

bool Combat::Move(World& State, Round& Shot, double Delta)
{
	const double Elapsed = State.Time - std::max(Shot.Birth, Shot.LastMotion);

	if (Elapsed <= FrameClock::Precision())
	{
		return true;
	}

	Shot.LastMotion = State.Time;
	return Fly(State, Shot, std::min(Elapsed, Delta));
}

void Combat::Projectiles(World& State, double Delta, bool Motion)
{
	const std::size_t Count = State.Rounds.size();
	std::size_t Kept = 0;
	std::vector<Round> Holes;

	for (const Round& Shot : State.Rounds)
	{
		if (Shot.Type == Round::Kind::Hole && State.Time + FrameClock::Precision() >= Shot.Next)
		{
			Holes.push_back(Shot);
		}
	}

	// Effects may spawn more rounds. Copy one record before appending and start children next tick.
	for (std::size_t Index = 0; Index < Count; ++Index)
	{
		Round Shot = State.Rounds[Index];

		if (Shot.Type == Round::Kind::Ignition)
		{
			if (State.Time + FrameClock::Precision() < Shot.Birth)
			{
				State.Rounds[Kept++] = Shot;
				continue;
			}

			Ignite(State, Shot);
		}

		const bool Moving =
			Shot.Type == Round::Kind::Shell || Shot.Type == Round::Kind::Rocket || Shot.Type == Round::Kind::Cluster;

		// BlackHole.as checks a square for projectiles and a circle for enemies.
		if (!Holes.empty() && State.Time + FrameClock::Precision() >= Shot.Birth &&
			(Moving || Shot.Type == Round::Kind::Mine || Shot.Type == Round::Kind::Blast))
		{
			bool Captured = false;

			for (const Round& Hole : Holes)
			{
				if (std::abs(Shot.Pos.X - Hole.Pos.X) <= Hole.Radius &&
					std::abs(Shot.Pos.Y - Hole.Pos.Y) <= Hole.Radius)
				{
					const double Travel = Distance(Shot.Pos, Hole.Pos) / 500;
					const Tower* Owner = FindTower(State, Shot.Owner);
					Effect Image{Shot.Pos, Hole.Pos, 18, State.Time, State.Time + Travel};
					Image.Payload = Shot.Type;
					Image.Combo = Shot.Combo;
					Image.Angle = Shot.Angle;
					Image.Age = State.Time - Shot.Birth;
					Image.Upgrade = Owner ? Owner->Upgrades[0] : 0;
					Image.Fragment = Shot.Fragment > 0;
					Image.Laser = Shot.Laser > 0;
					State.Effects.push_back(Image);
					Captured = true;
					break;
				}
			}

			if (Captured)
			{
				continue;
			}
		}

		// Only step mobile rounds at 60 Hz or at their own auxiliary deadline.
		// Unrelated turret scans cannot change the trajectory or exhaust density.
		const bool Auxiliary = (Shot.Laser > 0 && Shot.Next > State.Time - Delta + FrameClock::Precision() &&
								   Shot.Next <= State.Time + FrameClock::Precision()) ||
			(Shot.Rocket > 0 && Shot.NextRocket > State.Time - Delta + FrameClock::Precision() &&
				Shot.NextRocket <= State.Time + FrameClock::Precision());

		if (Moving ? ((!Motion && !Auxiliary) || Move(State, Shot, std::max(Delta, 1.0 / 60)))
				   : Pulse(State, Shot, Delta))
		{
			State.Rounds[Kept++] = Shot;
		}
	}

	State.Rounds.erase(State.Rounds.begin() + Kept, State.Rounds.begin() + Count);
}

bool Combat::Pulse(World& State, Round& Shot, double Delta)
{
	if (Shot.Type == Round::Kind::Mine)
	{
		if (State.Time - Shot.Birth + FrameClock::Precision() < 1)
		{
			const Vec Previous = Shot.Pos;
			const double Left = 1 - (State.Time - Shot.Birth);
			Shot.Pos =
				Forward(Shot.Pos, Bearing(Shot.Pos, Shot.Goal), Distance(Shot.Pos, Shot.Goal) * Delta / (Left + Delta));
			State.Effects.push_back({Previous, Shot.Pos, 0, State.Time, State.Time + 0.065});
			return true;
		}

		Shot.Pos = Shot.Goal;

		if (State.Time + FrameClock::Precision() >= Shot.Next)
		{
			Shot.Next += 0.15;

			for (const Enemy& Unit : State.Enemies)
			{
				if (!Unit.Captured && Unit.Hp > 0 && std::abs(Shot.Pos.X - Unit.Pos.X) <= 20 &&
					std::abs(Shot.Pos.Y - Unit.Pos.Y) <= 20)
				{
					Detonate(State, Shot);
					return false;
				}
			}

			State.Effects.push_back({Shot.Pos, Shot.Pos, 17, State.Time, Shot.Next, 6});
		}

		return true;
	}

	if (Shot.Type == Round::Kind::Wave)
	{
		double Remaining = Delta * 150;

		while (Remaining > 0)
		{
			if (Shot.Target < 0 || Shot.Target >= static_cast<int>(State.Map.Path.size()) ||
				State.Time + FrameClock::Precision() >= Shot.Birth + 3)
			{
				return false;
			}

			const Vec Goal = State.Map.Path[Shot.Target];
			const double Length = Distance(Shot.Pos, Goal);

			if (Remaining < Length)
			{
				Shot.Pos = Forward(Shot.Pos, Bearing(Shot.Pos, Goal), Remaining);
				break;
			}

			Remaining -= Length;
			Shot.Pos = Goal;
			Shot.Target += Shot.Direction;
		}
	}

	if (State.Time + FrameClock::Precision() < Shot.Next)
	{
		return true;
	}

	if (Shot.Type == Round::Kind::Hole)
	{
		Shot.Next += 0.2;

		for (Enemy& Unit : State.Enemies)
		{
			if (!Unit.Captured && Unit.Hp > 0 && Distance(Shot.Pos, Unit.Pos) <= Shot.Radius)
			{
				Unit.Captured = true;
				Unit.Goal = Shot.Pos;
				Unit.Bounty = 0;
				const double Travel = Distance(Shot.Pos, Unit.Pos) / 500;
				Effect Image{Unit.Pos, Shot.Pos, 18, State.Time, State.Time + Travel};
				Image.SubjectType = Unit.Type;
				Image.Angle = Unit.Angle;
				State.Effects.push_back(Image);
			}
		}

		return State.Time + FrameClock::Precision() < Shot.NextRocket;
	}

	if (Shot.Type == Round::Kind::Rail)
	{
		const RailStroke Beam(Shot.Pos, Shot.Angle);

		for (Enemy& Unit : State.Enemies)
		{
			if (Beam.Contains(Unit.Pos))
			{
				Hit(State, Shot.Owner, Unit, Shot.Damage);
			}
		}

		return false;
	}

	const bool Wave = Shot.Type == Round::Kind::Wave;
	const double Factor = Wave ? std::max(0.0, 1 - (State.Time - Shot.Birth) / 3) : 1;
	const double Radius = Wave ? 10 : Shot.Radius;

	for (Enemy& Unit : State.Enemies)
	{
		const bool Inside = Wave
			? std::abs(Unit.Pos.X - Shot.Pos.X) <= Radius && std::abs(Unit.Pos.Y - Shot.Pos.Y) <= Radius
			: Distance(Unit.Pos, Shot.Pos) <= Radius;

		if (!Unit.Captured && Unit.Hp > 0 && Inside && (Wave || Unit.Id != Shot.Target))
		{
			if (Shot.Combo == PoisonRocket)
			{
				Unit.GasUntil = State.Time + Settings::Get().PoisonDuration;
				RefreshSlow(Unit);
			}

			const double Poison = Wave ? Shot.Poison * Factor
				: Shot.Poison > 1      ? Unit.Speed * Unit.ImpactSlow * (1 - 1 / Shot.Poison)
									   : 0;
			Hit(State, Wave ? -1 : Shot.Owner, Unit, Shot.Damage * Factor, Poison);
		}
	}

	if (Wave)
	{
		Shot.Next += 0.032;
		State.Effects.push_back({Shot.Pos, Shot.Pos, 3, State.Time, State.Time + 0.05, 10});
	}

	return Wave;
}

void Combat::Release(World& State, Tower& Gun, Enemy* Target)
{
	int Holding = 0;

	for (Round& Shot : State.Rounds)
	{
		if (Shot.Owner == Gun.Id && Shot.Waiting)
		{
			++Holding;

			if (Target)
			{
				Shot.Waiting = false;
				Shot.Target = Target->Id;
			}
		}
	}

	if (!Target && Holding < Settings::Get().RocketStock && State.Time + FrameClock::Precision() >= Gun.NextShot)
	{
		Gun.Angle = FacingAt(Gun, State.Time);
		Fired(State, Gun);
		LaunchRocket(State, Gun, nullptr);
	}
}

void Combat::RollRocket(World& State, Round& Shot)
{
	const EventRandom Rocket(State.Seed, Shot.Owner, Shot.LaunchIndex);
	const RandomUse Use = Shot.Fragment > 0 ? RandomUse::ChildDirection
		: Shot.Combo >= 0                   ? RandomUse::ComboDirection
											: RandomUse::RocketDirection;
	Shot.Direction = Rocket.Draw(Use, Shot.Fragment) < 0.5 ? 1 : -1;
}
