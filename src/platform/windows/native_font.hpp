#pragma once
#include <dcl/font.hpp>
#include "native_thread.hpp"
#include <dcl/geometry.hpp>
#include "native_paint.hpp"
#include <windows.h>
#include <cstdint>
#include <memory>
#include <vector>

namespace Dcl::Detail
{
	// Parent is resolved by the visual tree before requesting a native resource.
	DCL_API LOGFONTW ProjectNativeFont(const TFontValue& Resolved, TDpi Dpi);

	struct TNativeFontCounts
	{
		std::uint64_t Created, Destroyed;
	};

	DCL_API TNativeFontCounts NativeFontCounts() noexcept;

	class TNativeFontResource final
	{
	public:
		DCL_API TNativeFontResource(const TFontValue& Resolved, TDpi Dpi, std::uint64_t Epoch, bool MenuFont = false);
		DCL_API ~TNativeFontResource() noexcept;
		TNativeFontResource(const TNativeFontResource&) = delete;
		TNativeFontResource& operator=(const TNativeFontResource&) = delete;

		bool IsMenuFont() const noexcept
		{
			return MenuFont_;
		}

		HFONT GetHandle() const noexcept
		{
			return Handle_;
		}

		const TFontValue& GetRequested() const noexcept
		{
			return Requested_;
		}

		const LOGFONTW& GetDescriptor() const noexcept
		{
			return Descriptor_;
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
		const TFontValue Requested_;
		const TDpi Dpi_;
		const std::uint64_t Epoch_;
		const bool MenuFont_;
		const LOGFONTW Descriptor_;
		const HFONT Handle_;
	};

	using TNativeFontLease = std::shared_ptr<const TNativeFontResource>;

	class TNativeFontPool final
	{
	public:
		DCL_API TNativeFontPool();
		DCL_API TNativeFontLease Prepare(const TFontValue& Resolved, TDpi Dpi, bool MenuFont = false);
		// An external override can alias a font owned by another UI context.
		DCL_API TNativeFontLease FindOwned(HFONT Handle) const;
		DCL_API void InvalidateSystemSettings();

		std::uint64_t GetEpoch() const noexcept
		{
			return Epoch_;
		}

		TNativeFontPool(const TNativeFontPool&) = delete;
		TNativeFontPool& operator=(const TNativeFontPool&) = delete;

	private:
		void CheckThread() const;
		const TNativeThreadAffinity Thread_;
		std::uint64_t Epoch_ = 1;
		std::vector<std::weak_ptr<const TNativeFontResource>> Entries_;
	};

	// The selected resource remains alive until the previous HDC font is restored.
	class TNativeFontSelection final
	{
	public:
		DCL_API TNativeFontSelection(HDC Dc, TNativeFontLease Font, TNativePaintLease Paint = {});
		DCL_API TNativeFontSelection(HDC Dc, HFONT Borrowed, TNativeFontLease Pin, TNativePaintLease Paint = {});
		DCL_API ~TNativeFontSelection() noexcept;
		TNativeFontSelection(const TNativeFontSelection&) = delete;
		TNativeFontSelection& operator=(const TNativeFontSelection&) = delete;

	private:
		const TNativeFontLease Font_;
		const HDC Dc_;
		const HGDIOBJ Previous_;
		const TNativePaintLease Paint_;
	};
}
