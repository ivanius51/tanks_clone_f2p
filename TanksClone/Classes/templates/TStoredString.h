#pragma once

#include <ostream>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>

/**
 * bPersistent = true  : Lives for the entire lifetime of the application.
 * bPersistent = false : Stored in a transient pool that can be flushed via ClearTransientStrings().
 * A string kept once in a global pool: the handle is a 4-byte id, so copying, comparing and
 * hashing are integer operations, and View() gives the text. Id 0 is the empty string. Names are never freed (config
 * keys, ids and event names live for the whole run). Intern adds a string; Find only looks it up, so a query with an
 * unknown text never grows the pool. ClearTransientStrings invalidates every transient handle still held: clear the
 * owner of the transient strings (e.g. GameEvents) first.
 */


class FStoredString
{
	class StringPool;

public:
	constexpr FStoredString() noexcept = default;

	constexpr explicit FStoredString(const bool bInPersistent) noexcept
		: Id(0)
		, bIsPersistent(bInPersistent)
	{
	}

	explicit FStoredString(const std::string_view InText, const bool bInPersistent = true)
		: Id(GetStringPool(bInPersistent).Intern(InText))
		, bIsPersistent(bInPersistent)
	{
	}

	explicit FStoredString(const char* InText, const bool bInPersistent = true)
		: FStoredString(InText ? std::string_view(InText) : std::string_view{}, bInPersistent)
	{
	}

	static constexpr FStoredString Empty(const bool bInPersistent = true) noexcept
	{
		FStoredString Result;
		Result.bIsPersistent = bInPersistent;
		return Result;
	}

	static constexpr FStoredString None(const bool bInPersistent = true) noexcept
	{
		return Empty(bInPersistent);
	}

	static FStoredString MakePersistent(const std::string_view InText)
	{
		return FStoredString(InText, true);
	}

	static FStoredString MakeTransient(const std::string_view InText)
	{
		return FStoredString(InText, false);
	}

	static void ClearTransientStrings()
	{
		GetStringPool(false).Clear();
	}

	static std::size_t GetStringCount(const bool bInPersistent = true)
	{
		return GetStringPool(bInPersistent).GetCount();
	}

	static std::size_t GetStringBytes(const bool bInPersistent = true)
	{
		return GetStringPool(bInPersistent).GetBytes();
	}

	static FStoredString Find(const std::string_view InText, const bool bInPersistent = true)
	{
		FStoredString Result;
		Result.Id = GetStringPool(bInPersistent).Find(InText);
		Result.bIsPersistent = bInPersistent;
		return Result;
	}

	// Converts this string into the target persistence pool (no-op if already in that pool)
	FStoredString ToPool(const bool bInPersistent) const
	{
		if (bIsPersistent == bInPersistent || IsEmpty())
		{
			FStoredString Result{ *this };
			Result.bIsPersistent = bInPersistent;
			return Result;
		}
		return FStoredString(View(), bInPersistent);
	}

	std::string_view View() const { return GetStringPool(bIsPersistent).View(Id); }
	std::string ToString() const { return std::string(View()); }

	constexpr std::uint32_t GetId() const noexcept { return Id; }
	constexpr bool IsPersistent() const noexcept { return bIsPersistent; }

	constexpr bool IsEmpty() const noexcept { return Id == 0; }
	constexpr bool IsValid() const noexcept { return !IsEmpty(); }
	constexpr explicit operator bool() const noexcept { return IsValid(); }

	friend bool operator==(const FStoredString InA, const FStoredString InB)
	{
		if (InA.bIsPersistent == InB.bIsPersistent)
		{
			return InA.Id == InB.Id;
		}
		return InA.View() == InB.View();
	}

	friend bool operator!=(const FStoredString InA, const FStoredString InB)
	{
		return !(InA == InB);
	}

	friend bool operator<(const FStoredString InA, const FStoredString InB)
	{
		if (InA.bIsPersistent == InB.bIsPersistent)
		{
			return InA.Id < InB.Id;
		}
		return InA.View() < InB.View();
	}

	template <typename TStringLike,
		typename = std::enable_if_t<
			!std::is_base_of_v<FStoredString, std::decay_t<TStringLike>> && std::is_convertible_v<TStringLike, std::string_view>>>
	friend bool operator==(const FStoredString InA, const TStringLike& InText)
	{
		return InA.View() == std::string_view(InText);
	}

	template <typename TStringLike,
		typename = std::enable_if_t<
			!std::is_base_of_v<FStoredString, std::decay_t<TStringLike>> && std::is_convertible_v<TStringLike, std::string_view>>>
	friend bool operator!=(const FStoredString InA, const TStringLike& InText)
	{
		return InA.View() != std::string_view(InText);
	}

	template <typename TStringLike,
		typename = std::enable_if_t<
			!std::is_base_of_v<FStoredString, std::decay_t<TStringLike>> && std::is_convertible_v<TStringLike, std::string_view>>>
	friend bool operator<(const FStoredString InA, const TStringLike& InText)
	{
		return InA.View() < std::string_view(InText);
	}

private:
	class StringPool
	{
	public:
		StringPool(bool bInPersistent = true)
			: bIsPersistent(bInPersistent)
		{
			Reset();
		}

		std::uint32_t Intern(const std::string_view InText)
		{
			if (InText.empty())
			{
				return 0;
			}

			const std::lock_guard<std::mutex> Lock(Guard);
			const auto Found{ Ids.find(InText) };
			if (Found != Ids.end())
			{
				return Found->second;
			}

			Texts.emplace_back(InText);
			CStrs.push_back(Texts.back().c_str());
			if (bIsPersistent)
			{
				GPersistentStringTexts = CStrs.data();
			}
			else
			{
				GTransientStringTexts = CStrs.data();
			}
			Bytes += InText.size();
			const std::uint32_t NewId{ static_cast<std::uint32_t>(Texts.size() - 1) };
			Ids.emplace(std::string_view(Texts.back()), NewId);
			return NewId;
		}

		std::uint32_t Find(const std::string_view InText) const
		{
			if (InText.empty())
			{
				return 0;
			}

			const std::lock_guard<std::mutex> Lock(Guard);
			const auto Found{ Ids.find(InText) };
			return Found != Ids.end() ? Found->second : 0;
		}

		std::string_view View(const std::uint32_t InId) const
		{
			if (InId == 0)
			{
				return {};
			}

			const std::lock_guard<std::mutex> Lock(Guard);
			return InId < Texts.size() ? std::string_view(Texts[InId]) : std::string_view{};
		}

		std::size_t GetCount() const
		{
			const std::lock_guard<std::mutex> Lock(Guard);
			return Texts.size() - 1;
		}

		std::size_t GetBytes() const
		{
			const std::lock_guard<std::mutex> Lock(Guard);
			return Bytes;
		}

		void Clear()
		{
			const std::lock_guard<std::mutex> Lock(Guard);
			Reset();
		}

	private:
		void Reset()
		{
			Ids.clear();
			Texts.clear();
			CStrs.clear();
			Bytes = 0;
			Texts.emplace_back();
			CStrs.push_back(Texts.back().c_str());
			if (bIsPersistent)
			{
				GPersistentStringTexts = CStrs.data();
			}
			else
			{
				GTransientStringTexts = CStrs.data();
			}
			Ids.emplace(std::string_view(Texts.back()), 0);
		}

		mutable std::mutex Guard;
		std::deque<std::string> Texts;
		std::vector<const char*> CStrs;
		std::size_t Bytes{ 0 };
		std::unordered_map<std::string_view, std::uint32_t> Ids;
		bool bIsPersistent{ true };
	};

	static StringPool& GetStringPool(const bool bInPersistent)
	{
		static StringPool PersistentInstance(true);
		static StringPool TransientInstance(false);
		PersistentPoolPtr = &PersistentInstance;
		TransientPoolPtr = &TransientInstance;
		return bInPersistent ? PersistentInstance : TransientInstance;
	}

public:
	static inline StringPool* PersistentPoolPtr = nullptr;
	static inline StringPool* TransientPoolPtr = nullptr;

	inline static const char* const* GPersistentStringTexts = nullptr;
	inline static const char* const* GTransientStringTexts = nullptr;

private:
	std::uint32_t Id{ 0 };
	bool bIsPersistent{ true };
};

// Optional compatibility aliases if existing code references these names:
using FPersistentString = FStoredString;
class FTransientString : public FStoredString
{
public:
	constexpr FTransientString() noexcept
		: FStoredString(false)
	{
	}

	explicit FTransientString(const std::string_view InText)
		: FStoredString(InText, false)
	{
	}

	explicit FTransientString(const char* InText)
		: FStoredString(InText, false)
	{
	}

	FTransientString(const FStoredString InOther)
		: FStoredString(InOther.ToPool(false))
	{
	}

	static constexpr FTransientString Empty() noexcept { return FTransientString{}; }
	static constexpr FTransientString None() noexcept { return FTransientString{}; }
	static std::size_t GetStringCount() { return FStoredString::GetStringCount(false); }
	static std::size_t GetStringBytes() { return FStoredString::GetStringBytes(false); }
	static FTransientString Find(const std::string_view InText)
	{
		return FTransientString(FStoredString::Find(InText, false));
	}
};

inline constexpr FStoredString EmptyStoredString = FStoredString::Empty();
inline constexpr FPersistentString EmptyPersistentString = FStoredString::Empty(true);

template <>
struct std::hash<FTransientString>
{
	std::size_t operator()(const FTransientString InName) const noexcept
	{
		return (static_cast<std::size_t>(InName.GetId()) << 1) | static_cast<std::size_t>(InName.IsPersistent());
	}
};

inline std::ostream& operator<<(std::ostream& OutStream, const FStoredString InText)
{
	return OutStream << InText.View();
}