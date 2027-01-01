#pragma once
#include <dcl/api.hpp>
#include "native_thread.hpp"
#include <dcl/geometry.hpp>
#include <windows.h>
#include <uxtheme.h>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace Dcl::Detail
{
	struct TNativeThemeEnvironment
	{
		bool Enabled = false;
		bool operator==(const TNativeThemeEnvironment&) const = default;
	};

	DCL_API TNativeThemeEnvironment ReadNativeThemeEnvironment();

	struct TNativeThemeCounts
	{
		std::uint64_t Opened, Closed;
	};

	DCL_API TNativeThemeCounts NativeThemeCounts() noexcept;
	struct TNativeThemeEpoch;

	enum class TNativeThemeLookup
	{
		ColorMode,
		OptionalExact
	};

	class TNativeThemeResource final
	{
	public:
		DCL_API TNativeThemeResource(std::wstring_view, TDpi, std::shared_ptr<const TNativeThemeEpoch>, TNativeThemeLookup);
		DCL_API ~TNativeThemeResource() noexcept;
		TNativeThemeResource(const TNativeThemeResource&) = delete;
		TNativeThemeResource& operator=(const TNativeThemeResource&) = delete;
		DCL_API bool IsCurrent() const noexcept;
		// An installed lease remains drawable while its replacement is pending.
		// Part preparation and publication must separately require the current epoch.
		DCL_API HTHEME GetHandle() const;
		DCL_API bool DefinesPart(int Part) const;
		DCL_API void RequirePart(int Part) const;

		std::wstring_view GetClass() const noexcept
		{
			return Class_;
		}

		TDpi GetDpi() const noexcept
		{
			return Dpi_;
		}

		std::uint64_t GetEpoch() const noexcept
		{
			return Epoch_;
		}

	private:
		friend class TNativeThemePool;
		const TNativeThemeLookup Lookup_;
		const std::wstring Class_;
		const TDpi Dpi_;
		const std::shared_ptr<const TNativeThemeEpoch> Generation_;
		const std::uint64_t Epoch_;
		const HTHEME Handle_;
	};

	using TNativeThemeLease = std::shared_ptr<const TNativeThemeResource>;

	class TNativeThemePool final
	{
	public:
		DCL_API TNativeThemePool();
		DCL_API explicit TNativeThemePool(TNativeThemeEnvironment);
		DCL_API TNativeThemeLease Prepare(TDpi, std::wstring_view Class, TNativeThemeLookup Lookup = TNativeThemeLookup::ColorMode);
		DCL_API void UpdateEnvironment(TNativeThemeEnvironment);
		DCL_API std::uint64_t GetEpoch() const noexcept;

		const TNativeThemeEnvironment& GetEnvironment() const noexcept
		{
			return Environment_;
		}

		TNativeThemePool(const TNativeThemePool&) = delete;
		TNativeThemePool& operator=(const TNativeThemePool&) = delete;

	private:
		void CheckThread() const;
		const TNativeThreadAffinity Thread_;
		TNativeThemeEnvironment Environment_;
		std::shared_ptr<TNativeThemeEpoch> Epoch_;
		std::vector<std::weak_ptr<const TNativeThemeResource>> Entries_;
	};
}
