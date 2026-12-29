#pragma once

#include <string>

class Chinese
{
	public:
		Chinese() = delete;

		static std::string Translate(const std::string& Text);
};
