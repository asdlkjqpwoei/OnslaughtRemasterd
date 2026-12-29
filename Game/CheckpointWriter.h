#pragma once

#include <filesystem>
#include <future>

class Profile;

// One immutable snapshot at a time. Finish consumes the result before
// a subsequent write can replace the same local profile.
class CheckpointWriter final
{
	public:
		~CheckpointWriter();

		bool Busy() const;
		bool Finish() noexcept;
		bool Start(const Profile& Source, const std::filesystem::path& Path);

	private:
		std::future<bool> Task;
};
