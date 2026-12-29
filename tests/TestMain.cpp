#include "TestSuites.h"

#include <cstdlib>
#include <iostream>
#include <string_view>

struct TestEntry
{
	std::string_view Name;
	int (*Run)();
};

int main(int Count, char** Arguments)
{
	constexpr TestEntry Suites[] = {{"Chinese", TestSuites::RunChinese},
		{"Combat", TestSuites::RunCombat},
		{"Integration", TestSuites::RunIntegration},
		{"Lighting", TestSuites::RunLighting},
		{"Profile", TestSuites::RunProfile},
		{"Random", TestSuites::RunRandom},
		{"Session", TestSuites::RunSession}};

	if (Count >= 2 && std::string_view(Arguments[1]) == "Clock")
	{
		return TestSuites::RunClock(Count - 1, Arguments + 1);
	}

	if (Count == 2)
	{
		for (const TestEntry& Suite : Suites)
		{
			if (Suite.Name == Arguments[1])
			{
				return Suite.Run();
			}
		}
	}

	std::cerr << "Usage: Onslaught2Test <suite>\n       Onslaught2Test Clock [--standalone] <scenario>...\nSuites:";

	for (const TestEntry& Suite : Suites)
	{
		std::cerr << ' ' << Suite.Name;
	}

	std::cerr << '\n';
	return EXIT_FAILURE;
}
