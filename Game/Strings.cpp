#include "Strings.h"
#include "DataFiles.h"
#include "Settings.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

std::string Strings::Chinese(const std::string& Text)
{
	return Catalog().Translate(Text, true);
}

std::string Strings::English(const std::string& Text)
{
	return Catalog().Translate(Text, false);
}

std::string Strings::Format(const std::string& Key, std::initializer_list<std::string_view> Values, bool UseChinese)
{
	const Message& Pattern = Lookup(Key);
	return Fill(UseChinese ? Pattern.Chinese : Pattern.English, {Values.begin(), Values.size()});
}

std::string Strings::Source(const std::string& Key)
{
	// Built-in names also identify maps and challenges in saved records.
	return Lookup(Key).Source;
}

Strings::Strings(std::string_view Table)
{
	if (ReadRow(Table) != Row{"Key", "Source", "English", "Chinese"} || Table.empty())
	{
		throw std::runtime_error("Strings.csv requires a Key,Source,English,Chinese header and data");
	}

	while (!Table.empty())
	{
		try
		{
			Row Cells = ReadRow(Table);
			const std::string& Key = Cells[0];
			const std::string& Source = Cells[1];
			constexpr std::string_view Letters = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";
			constexpr std::string_view Symbols = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-";

			if (Key.empty() || Letters.find(Key.front()) == std::string_view::npos ||
				Key.find_first_not_of(Symbols) != std::string::npos)
			{
				throw std::runtime_error("invalid key " + Key);
			}

			for (const std::string& Cell : Cells)
			{
				if (Cell.find_first_not_of(" \t\r\n") == std::string::npos || Cell.find('\0') != std::string::npos)
				{
					throw std::runtime_error("empty field or embedded NUL for " + Key);
				}
			}

			if (!Index.emplace(Key, Messages.size()).second || !Index.emplace(Source, Messages.size()).second)
			{
				throw std::runtime_error("duplicate key or source for " + Key);
			}

			const std::vector<std::string_view> Slots = Placeholders(Source);

			if (Slots != Placeholders(Cells[2]) || Slots != Placeholders(Cells[3]))
			{
				throw std::runtime_error("placeholder mismatch for " + Key);
			}

			// Resolve settings once. Only the display columns change, never the stable lookup keys.
			for (const std::string_view Slot : Slots)
			{
				if (Slot != "{MoveCost}" && Slot != "{ExtremeKills}" && Slot != "{CompletionKills}")
				{
					continue;
				}

				const BattleSettings& Options = Settings::Get();
				const int Amount = Slot == "{MoveCost}" ? Options.MoveCost
					: Slot == "{ExtremeKills}"          ? Options.ExtremeKills
														: Options.CompletionKills;
				std::string Number = std::to_string(Amount);

				if (Slot != "{MoveCost}")
				{
					for (std::size_t End = Number.size(); End > 3; End -= 3)
					{
						Number.insert(End - 3, 1, ',');
					}
				}

				for (std::size_t Column = 2; Column < Cells.size(); ++Column)
				{
					std::string& Label = Cells[Column];
					std::size_t At = Label.find(Slot);

					while (At != std::string::npos)
					{
						Label.replace(At, Slot.size(), Number);
						At = Label.find(Slot, At + Number.size());
					}
				}
			}

			if (Source.find('#') != std::string::npos)
			{
				if (std::count(Source.begin(), Source.end(), '#') > MaxValues)
				{
					throw std::runtime_error("too many counters for " + Key);
				}

				Patterns.push_back(Messages.size());
			}

			Messages.push_back({std::move(Cells[0]), std::move(Cells[1]), std::move(Cells[2]), std::move(Cells[3])});
		}
		catch (const std::runtime_error& Error)
		{
			throw std::runtime_error("Strings.csv row " + std::to_string(Messages.size() + 2) + " " + Error.what());
		}
	}
}

const Strings& Strings::Catalog()
{
	static const Strings Table(DataFiles::Read("Strings.csv"));
	return Table;
}

const Strings::Message& Strings::Lookup(const std::string& Key)
{
	const Strings& Table = Catalog();
	const std::unordered_map<std::string, std::size_t>::const_iterator Found = Table.Index.find(Key);

	if (Found == Table.Index.end() || Table.Messages[Found->second].Key != Key)
	{
		throw std::runtime_error("Strings.csv missing key " + Key);
	}

	return Table.Messages[Found->second];
}

std::vector<std::string_view> Strings::Placeholders(std::string_view Text)
{
	std::vector<std::string_view> Slots;
	std::size_t At = Text.find_first_of("#{}");

	while (At != std::string_view::npos)
	{
		const std::size_t End = Text[At] == '#' ? At : Text.find_first_of("#{}", At + 1);

		if (Text[At] == '}' || End == std::string_view::npos || (End != At && Text[End] != '}'))
		{
			throw std::runtime_error("malformed placeholder");
		}

		Slots.push_back(Text.substr(At, End - At + 1));
		At = Text.find_first_of("#{}", End + 1);
	}

	return Slots;
}

// Excel quotes cells containing commas, double quotes or embedded line breaks.
Strings::Row Strings::ReadRow(std::string_view& Table)
{
	Row Cells;

	for (std::size_t Column = 0; Column < Cells.size(); ++Column)
	{
		std::string& Cell = Cells[Column];

		if (Table.starts_with('"'))
		{
			Table.remove_prefix(1);

			for (;;)
			{
				const std::size_t End = Table.find('"');

				if (End == std::string_view::npos)
				{
					throw std::runtime_error("unclosed quote");
				}

				Cell.append(Table.substr(0, End));
				Table.remove_prefix(End + 1);

				if (!Table.starts_with('"'))
				{
					break;
				}

				Cell.push_back('"');
				Table.remove_prefix(1);
			}
		}
		else
		{
			Cell = Table.substr(0, Table.find_first_of(",\"\r\n"));
			Table.remove_prefix(Cell.size());
		}

		if (Column + 1 < Cells.size() && Table.starts_with(','))
		{
			Table.remove_prefix(1);
		}
		else if (Column + 1 == Cells.size() && (Table.empty() || Table.starts_with('\n') || Table.starts_with("\r\n")))
		{
			Table.remove_prefix(Table.empty() ? 0 : Table.front() == '\r' ? 2 : 1);
		}
		else
		{
			throw std::runtime_error("expected four CSV fields with valid quoting");
		}
	}

	return Cells;
}

// Match the entire legacy string, preserving clocks, leading zeros and exponents.
std::string Strings::Expand(std::string_view Text, std::string_view Source, std::string_view Translation)
{
	std::array<std::string_view, MaxValues> Values{};
	std::size_t Count = 0;
	std::size_t Slot = Source.find('#');

	while (Slot != std::string_view::npos)
	{
		if (!Text.starts_with(Source.substr(0, Slot)))
		{
			return {};
		}

		Text.remove_prefix(Slot);
		Source.remove_prefix(Slot + 1);
		const std::string_view Number = Text.substr(0, Text.find_first_not_of("0123456789.,:eE+-"));

		if (Number.find_first_of("0123456789") == std::string_view::npos)
		{
			return {};
		}

		Values[Count++] = Number;
		Text.remove_prefix(Number.size());
		Slot = Source.find('#');
	}

	if (Text != Source)
	{
		return {};
	}

	return Fill(Translation, {Values.data(), Count});
}

std::string Strings::Fill(std::string_view Translation, std::span<const std::string_view> Values)
{
	std::string Result;

	for (const std::string_view Value : Values)
	{
		const std::size_t Slot = Translation.find('#');

		if (Slot == std::string_view::npos)
		{
			throw std::runtime_error("Too many values for Strings.csv pattern");
		}

		Result.append(Translation.substr(0, Slot));
		Result.append(Value);
		Translation.remove_prefix(Slot + 1);
	}

	if (Translation.find('#') != std::string_view::npos)
	{
		throw std::runtime_error("Too few values for Strings.csv pattern");
	}

	Result.append(Translation);
	return Result;
}

std::string Strings::Translate(const std::string& Text, bool UseChinese) const
{
	const std::unordered_map<std::string, std::size_t>::const_iterator Found = Index.find(Text);

	if (Found != Index.end())
	{
		const Message& Match = Messages[Found->second];
		return UseChinese ? Match.Chinese : Match.English;
	}

	if (Text.find_first_of("0123456789") != std::string::npos &&
		Text.find_first_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ") != std::string::npos)
	{
		for (const std::size_t Id : Patterns)
		{
			const Message& Pattern = Messages[Id];
			std::string Result = Expand(Text, Pattern.Source, UseChinese ? Pattern.Chinese : Pattern.English);

			if (!Result.empty())
			{
				return Result;
			}
		}
	}

	return Text;
}
