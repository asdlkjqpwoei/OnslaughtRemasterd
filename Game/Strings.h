#pragma once

#include <array>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

class Strings final
{
	friend class ChineseTests;

	public:
		static std::string Chinese(const std::string& Text);
		static std::string English(const std::string& Text);
		static std::string Format(
			const std::string& Key, std::initializer_list<std::string_view> Values, bool UseChinese);
		static std::string Source(const std::string& Key);

	protected:
		explicit Strings(std::string_view Table);

		struct Message
		{
			std::string Key;
			std::string Source;
			std::string English;
			std::string Chinese;
		};

		using Row = std::array<std::string, 4>;

		static const Strings& Catalog();
		static const Message& Lookup(const std::string& Key);
		static std::vector<std::string_view> Placeholders(std::string_view Text);
		static Row ReadRow(std::string_view& Table);

		static std::string Expand(std::string_view Text, std::string_view Source, std::string_view Translation);
		static std::string Fill(std::string_view Translation, std::span<const std::string_view> Values);
		std::string Translate(const std::string& Text, bool UseChinese) const;

	private:
		static constexpr std::size_t MaxValues = 4;
		std::unordered_map<std::string, std::size_t> Index;
		std::vector<Message> Messages;
		std::vector<std::size_t> Patterns;
};
