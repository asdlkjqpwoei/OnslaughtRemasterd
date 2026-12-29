#include "TestSuites.h"
#include "Chinese.h"
#include "Combat.h"
#include "Profile.h"
#include "Settings.h"
#include "Strings.h"

#include <initializer_list>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>

class ChineseTests
{
	public:
		ChineseTests() = delete;

		static void Captions();
		static void Csv();
		static void Format();
		static void GameData();
		static void ModFields();
		static void Numbers();
		static void Unchanged();

	protected:
		static void Expect(const std::string& Source, const std::string& Expected);
		static void Reject(const std::string& Table);
		static void RejectFormat(const std::string& Key, std::initializer_list<std::string_view> Values);
		static void RequireTranslation(const std::string& Source);
};

void ChineseTests::Captions()
{
	Expect("Onslaught", "Onslaught");
	Expect("Onslaught 2", "Onslaught 2");
	Expect("Welcome to Onslaught", "欢迎来到《Onslaught 2》");
	Expect("Onslaught data", "Onslaught 2 数据");
	Expect("Create a map here or import a local Onslaught map file.",
		"在这里新建地图，或从本机导入《Onslaught 2》地图文件。");
	Expect("Choose a map", "选择地图");
	Expect("Custom challenge", "自定义挑战");
	Expect("Personal records", "个人战绩");
	Expect("Wave interval", "波次间隔");
	Expect("Shift + click", "Shift + 单击");
	Expect("Press P to resume", "按 P 继续");
	Expect("Cash editor", "金钱修改器");
	Expect("This game only", "仅本局生效");
	Expect("Maximum cash is 2,147,483,647.", "余额不能超过 2,147,483,647。");
	Expect("Show damage numbers", "伤害数字");
	Expect("Tutorial complete", "教学完成");
	Expect("Enemy health", "敌方生命");
	Expect("Show health", "显示生命值");
	Expect("Health", "生命值");
	Expect("Import a local map", "导入本地地图");
	Expect("Import a local mod", "导入本地模组");
	Expect("Load order", "加载顺序");
	Expect("12 overridden", "12 项被覆盖");
	Expect("Personal edits", "个人修改");
	Expect("Initial attacks per minute", "初始射速（每分钟攻击次数）");
	Expect("Invalid mod. Previous settings kept.", "模组无效，已保留原有设置。");
	Expect("Map name", "地图名称");
	Expect("Map saved.", "地图已保存。");
	Expect("Unsaved changes. Go back again to discard.", "尚有改动未保存。再次返回将放弃这些改动。");
}

void ChineseTests::Csv()
{
	const std::string Header = "Key,Source,English,Chinese\r\n";
	const Strings Table(Header +
		"Menu.Save,Save,\"Save, \"\"again\"\"\",\"保存,\r\n再次\"\r\n"
		"Battle.Shots,Shots #,Fired # times,发射 # 次\n"
		"Battle.Time,Time {:02},Duration {:02},用时 {:02}");

	if (Table.Translate("Menu.Save", false) != "Save, \"again\"" || Table.Translate("Save", true) != "保存,\r\n再次" ||
		Table.Translate("Shots 02", false) != "Fired 02 times" || Table.Translate("Shots 02", true) != "发射 02 次" ||
		Table.Translate("Shots 02 (custom)", false) != "Shots 02 (custom)" ||
		Table.Translate("Time {:02}", false) != "Duration {:02}")
	{
		throw std::runtime_error("CSV quoting, English edits or counters");
	}

	if (Strings::Source("Tower.Laser") != "Laser" || Strings::English("Tower.Laser") != "Laser" ||
		Strings::Chinese("Tower.Laser") != "激光塔" || Strings::English("Switch language") != "中文" ||
		Strings::Chinese("Switch language") != "English")
	{
		throw std::runtime_error("CSV key and source lookup");
	}

	const std::string Price = "$" + std::to_string(Settings::Get().MoveCost);

	for (const char* Key : {"Help.SellOrMove", "Notice.MoveCost", "Notice.CannotMove"})
	{
		if (Strings::English(Key).find(Price) == std::string::npos ||
			Strings::Chinese(Key).find(Price) == std::string::npos)
		{
			throw std::runtime_error("Move price not reflected in both languages");
		}
	}

	for (const std::string& Invalid : {std::string("Missing.Key"), std::string("Laser")})
	{
		try
		{
			Strings::Source(Invalid);
		}
		catch (const std::runtime_error&)
		{
			continue;
		}

		throw std::runtime_error("Missing CSV key accepted");
	}

	Reject(Header);
	Reject("Key,Source,Chinese,English\nA,B,C,D");
	Reject(Header + "Bad name,B,C,D");
	Reject(Header + "A,B,C,D\nA,F,G,H");
	Reject(Header + "A,B,C,D\nE,B,G,H");
	Reject(Header + "A,B,C,D\nB,F,G,H");
	Reject(Header + "A,B,,D");
	Reject(Header + "A,B,C");
	Reject(Header + "A,B,C,D,E");
	Reject(Header + "A,B,C,\"D");
	Reject(Header + "A,B,\"C\"x,D");
	Reject(Header + "A,B,C\",D");
	Reject(Header + "A,B #,C,D #");
	Reject(Header + "A,B #,C #,D # #");
	Reject(Header + "A,B {:02},C {:02},D {}");
	Reject(Header + "A,B {MoveCost},C {MoveCost},D {Cost}");
	Reject(Header + "A,B,C,D {");
	Reject(Header + "A,B # # # # #,C # # # # #,D # # # # #");
}

void ChineseTests::Format()
{
	if (Strings::Format("Pattern.NextWaveSSpace", {"10.5"}, true) != "下一波    10.5 秒    [空格]" ||
		Strings::Format("Pattern.Wave", {"08"}, false) != "Wave   08" ||
		Strings::Format("Pattern.TimeSpent", {"1:11", "9.9e+09"}, true) != "用时   1:11       花费   $9.9e+09" ||
		Strings::Format("Pattern.WavesKillsShotsCombos", {"6", "60", "83", "3"}, false) !=
			"6 waves     60 kills     83 shots     3 combos" ||
		Strings::Format("Pattern.Parameters", {"3", "11"}, true) != "参数   3 / 11" ||
		Strings::Format("Pattern.Default", {"-10.1"}, true) != "默认值   -10.1")
	{
		throw std::runtime_error("Keyed formatting changed the language, order or spelling of counters");
	}

	RejectFormat("Missing.Key", {"1"});
	RejectFormat("Wave   #", {"1"});
	RejectFormat("Pattern.Wave", {});
	RejectFormat("Pattern.Wave", {"1", "2"});
	RejectFormat("Pattern.TimeSpent", {"1:11"});
}

void ChineseTests::GameData()
{
	for (const TutorialPage& Page : Session::Tutorial())
	{
		RequireTranslation(Page.Title);

		if (!Page.Text.empty())
		{
			RequireTranslation(Page.Text);
		}
	}

	for (const Level& Map : Session::Maps())
	{
		RequireTranslation(Map.Name);
	}

	for (const Challenge& Goal : Session::Challenges())
	{
		RequireTranslation(Goal.Name);
	}

	for (const Recipe& Combo : Combat::Recipes())
	{
		RequireTranslation(Combo.Name);
	}

	for (int Index = 0; Index < 16; ++Index)
	{
		RequireTranslation(Combat::Name(Index));
	}
}

void ChineseTests::ModFields()
{
	std::set<std::string> Groups;

	for (const ModField& Field : ModLibrary::Fields())
	{
		Groups.insert(Field.Group);
		RequireTranslation(Field.Group);
		RequireTranslation(Field.Title);
		RequireTranslation(Field.Description);
	}

	if (Groups.size() != 38 || ModLibrary::Fields().size() < 650)
	{
		throw std::runtime_error("Incomplete mod catalog");
	}

	Expect("Attacker HP Progression (Medium) 128 wave", "敌人生命成长（中等） · 第 128 段起始波次");
	Expect("Attacker HP Progression (Hard) 128 multiplier", "敌人生命成长（困难） · 第 128 段倍率");
	Expect("Damage Upgrade Path 128 cost", "伤害升至 128 级 · 费用");
	Expect("Rate of Fire Upgrade Path 128 amount", "射速升至 128 级 · 提升量");
	Expect("Default   On", "默认值   开");
	Expect("Default   Off", "默认值   关");
	Expect("Default   -10.1", "默认值   -10.1");
	Expect("Step size   x100000", "调整步长   ×100000");
	Expect("Parameters   3 / 11", "参数   3 / 11");
}

void ChineseTests::Numbers()
{
	Expect("Lives   10", "生命   10");
	Expect("Wave   8", "波次   8");
	Expect("Kills   135", "击杀   135");
	Expect("Next wave    10.5s    [Space]", "下一波    10.5 秒    [空格]");
	Expect("10.8s", "10.8 秒");
	Expect("1 s", "1 秒");
	Expect("Arc   60", "射界   60°");
	Expect("Unlock at 1200 kills", "击杀 1200 个敌人解锁");
	Expect("Target   1000 kills", "目标   击杀 1000");
	Expect("Target   50 waves", "目标   坚守 50 波");
	Expect("Target   Survive", "目标   坚守");
	Expect("Time left   2:05", "剩余时间   2:05");
	Expect("Tower limit   None", "塔数不限");
	Expect("Tower limit   15", "塔数上限   15");
	Expect("Shots       72", "开火   72");
	Expect("Combos   5", "组合技   5");
	Expect("Score       9876543210", "得分   9876543210");
	Expect("Sell $7", "出售 $7");
	Expect("Sell for $14,500", "出售可得 $14,500");
	Expect("Time   1:11       Spent   $9.9e+09", "用时   1:11       花费   $9.9e+09");
	Expect("Kills 7   Shots 20   Combos 2", "击杀 7   开火 20   组合 2");
	Expect("6 waves     60 kills     83 shots     3 combos", "6 波     击杀 60     开火 83     组合技 3");
	Expect("TUTORIAL   02  /  36", "教程   02  /  36");
	Expect("10 of 14 cleared", "已完成 10 / 14");
	Expect("Personal best   201 kills", "个人最佳   击杀 201");
	Expect("Personal best   80000", "个人最佳   80000");
	Expect("300 kills", "击杀 300");
	Expect("150 waves", "坚守 150 波");
	Expect("0 waypoints", "0 个路点");
	Expect("1 waypoint", "1 个路点");
	Expect("Waypoint 12", "路点 12");
}

void ChineseTests::Unchanged()
{
	const char* Samples[] = {"",
		"English",
		"Runway",
		"地图 3 / Δ",
		"My Range - 20",
		"9:01",
		"X 12     Y 3",
		"$30",
		"10%",
		"B",
		"G",
		"R",
		"Y",
		"Shift + Q W E",
		"Off Road",
		"Wave   zero",
		"Sell for $50 extra",
		"999 kills today",
		"TurretBlue.weapon_damage",
		"GameSettings.starting_cash"};

	for (const char* Value : Samples)
	{
		Expect(Value, Value);
	}
}

void ChineseTests::Expect(const std::string& Source, const std::string& Expected)
{
	const std::string Actual = Chinese::Translate(Source);

	if (Actual != Expected || Chinese::Translate(Actual) != Actual)
	{
		throw std::runtime_error("Unexpected translation of [" + Source + "] to [" + Actual + "]");
	}
}

void ChineseTests::Reject(const std::string& Table)
{
	try
	{
		const Strings Invalid(Table);
	}
	catch (const std::runtime_error&)
	{
		return;
	}

	throw std::runtime_error("Malformed translation table accepted");
}

void ChineseTests::RejectFormat(const std::string& Key, std::initializer_list<std::string_view> Values)
{
	try
	{
		Strings::Format(Key, Values, false);
	}
	catch (const std::runtime_error&)
	{
		return;
	}

	throw std::runtime_error("Invalid pattern key or counter count accepted");
}

void ChineseTests::RequireTranslation(const std::string& Source)
{
	const std::string Actual = Chinese::Translate(Source);

	if (Actual.empty() || Actual == Source || Chinese::Translate(Actual) != Actual)
	{
		throw std::runtime_error("Missing or unstable translation of [" + Source + "]");
	}
}

int TestSuites::RunChinese()
{
	try
	{
		ChineseTests::Captions();
		ChineseTests::Csv();
		ChineseTests::Format();
		ChineseTests::GameData();
		ChineseTests::ModFields();
		ChineseTests::Numbers();
		ChineseTests::Unchanged();
		std::cout << "Chinese interface and game data passed, including " << ModLibrary::Fields().size()
				  << " mod fields\n";
		return 0;
	}
	catch (const std::exception& Error)
	{
		std::cerr << Error.what() << '\n';
		return 1;
	}
}
