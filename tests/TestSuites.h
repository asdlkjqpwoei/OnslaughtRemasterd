#pragma once

class TestSuites final
{
	public:
		TestSuites() = delete;

		static int RunChinese();
		static int RunClock(int Count, char** Arguments);
		static int RunCombat();
		static int RunIntegration();
		static int RunLighting();
		static int RunProfile();
		static int RunRandom();
		static int RunSession();
};
