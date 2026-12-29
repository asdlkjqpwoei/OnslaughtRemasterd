#include "CheckpointWriter.h"
#include "Profile.h"

#include <chrono>
#include <system_error>

CheckpointWriter::~CheckpointWriter()
{
	Finish();
}

bool CheckpointWriter::Busy() const
{
	return Task.valid() && Task.wait_for(std::chrono::seconds(0)) != std::future_status::ready;
}

bool CheckpointWriter::Finish() noexcept
{
	try
	{
		return !Task.valid() || Task.get();
	}
	catch (...)
	{
		return false;
	}
}

bool CheckpointWriter::Start(const Profile& Source, const std::filesystem::path& Path)
{
	if (Task.valid())
	{
		return false;
	}

	try
	{
		// std::async copies both arguments before dispatch. It never accesses the live player or UI.
		Task = std::async(std::launch::async, &Profile::Save, Source, Path);
		return true;
	}
	catch (const std::system_error&)
	{
		return false;
	}
}
