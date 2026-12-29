#include "DataFiles.h"
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <set>
#include <stdexcept>

const YAML::Node& DataFiles::Levels()
{
	static const YAML::Node Levels = Load("Levels.yaml");
	return Levels;
}

YAML::Node DataFiles::Load(const std::string& Name)
{
	try
	{
		const std::vector<YAML::Node> Documents = YAML::LoadAll(Read(Name));

		if (Documents.size() != 1 || !Documents.front().IsMap())
		{
			throw std::invalid_argument("Expected a single YAML mapping");
		}

		std::size_t Remaining = 100000;
		Validate(Documents.front(), 0, Remaining);
		return Documents.front();
	}
	catch (const std::exception& Error)
	{
		throw std::runtime_error(Name + " - " + Error.what());
	}
}

std::string DataFiles::Read(const std::string& Name)
{
	std::wstring Module(32768, L'\0');
	const DWORD Length = GetModuleFileNameW(nullptr, Module.data(), static_cast<DWORD>(Module.size()));

	if (!Length || Length >= Module.size())
	{
		throw std::runtime_error("Cannot locate the application data directory");
	}

	Module.resize(Length);
	const std::filesystem::path Path = std::filesystem::path(Module).parent_path() / "Data" / Name;
	std::ifstream File(Path, std::ios::binary | std::ios::ate);
	const std::streamoff Size = File.tellg();

	if (Size <= 0 || Size > 16 * 1024 * 1024)
	{
		throw std::runtime_error("Missing, empty or oversized Data/" + Name);
	}

	std::string Text(static_cast<std::size_t>(Size), '\0');

	if (!File.seekg(0).read(Text.data(), Size) || Text.find('\0') != std::string::npos ||
		!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, Text.data(), static_cast<int>(Size), nullptr, 0))
	{
		throw std::runtime_error("Unreadable or invalid UTF-8 in Data/" + Name);
	}

	if (Text.starts_with("\xEF\xBB\xBF"))
	{
		Text.erase(0, 3);
	}

	return Text;
}

void DataFiles::Validate(const YAML::Node& Value, unsigned Depth, std::size_t& Remaining)
{
	if (Depth > 16 || !Remaining || Value.IsNull())
	{
		throw std::invalid_argument("Invalid or excessively nested YAML");
	}

	--Remaining;

	if (Value.IsMap())
	{
		std::set<std::string> Keys;

		for (YAML::const_iterator Item = Value.begin(); Item != Value.end(); ++Item)
		{
			if (!Item->first.IsScalar() || !Keys.insert(Item->first.Scalar()).second)
			{
				throw std::invalid_argument(
					"Invalid or duplicate key on line " + std::to_string(Item->first.Mark().line + 1));
			}

			Validate(Item->second, Depth + 1, Remaining);
		}
	}
	else if (Value.IsSequence())
	{
		for (const YAML::Node& Child : Value)
		{
			Validate(Child, Depth + 1, Remaining);
		}
	}
}
