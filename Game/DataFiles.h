#pragma once

#include <string>
#include <yaml-cpp/yaml.h>

class DataFiles final
{
	public:
		DataFiles() = delete;

		static const YAML::Node& Levels();
		static YAML::Node Load(const std::string& Name);
		static std::string Read(const std::string& Name);

	protected:
		static void Validate(const YAML::Node& Value, unsigned Depth, std::size_t& Remaining);
};
