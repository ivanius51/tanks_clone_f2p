#include "core/CrashAttachments.h"

#include <algorithm>

namespace game
{
namespace
{
	TArray<CrashAttachments::Entry> GEntries;
}

void CrashAttachments::Set(const std::string_view InName, const std::string_view InPath)
{
	GEntries.Erase(std::remove_if(GEntries.begin(), GEntries.end(), [InName](const Entry& InEntry)
					   { return InEntry.Name == InName; }),
		GEntries.end());
	if (!InPath.empty())
	{
		GEntries.PushBack({ std::string(InName), std::string(InPath) });
	}
}

const TArray<CrashAttachments::Entry>& CrashAttachments::GetAll()
{
	return GEntries;
}
} // namespace game
