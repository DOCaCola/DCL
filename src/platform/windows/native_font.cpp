#include "native_font.hpp"
#include "../../core/presentation_values.hpp"
#include <algorithm>
#include <atomic>
#include <mutex>
#include <system_error>
#include <type_traits>
#include <utility>

namespace Dcl::Detail
{
	namespace
	{
		std::atomic<std::uint64_t> Created = 0, Destroyed = 0;

		struct TFontRegistry
		{
			std::mutex Mutex;
			std::vector<std::weak_ptr<const TNativeFontResource>> Entries;
		};

		TFontRegistry& FontRegistry()
		{
			static TFontRegistry Registry;
			return Registry;
		}

		void RegisterFont(const TNativeFontLease& Font)
		{
			auto& Registry = FontRegistry();
			const std::lock_guard Lock(Registry.Mutex);
			std::erase_if(Registry.Entries,
				[](const auto& Entry)
				{
					return Entry.expired();
				});
			Registry.Entries.push_back(Font);
		}

		[[noreturn]] void FontError(const char* Operation)
		{
			throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), Operation);
		}

		HFONT CreateNativeFont(const LOGFONTW& Font)
		{
			const auto Handle = CreateFontIndirectW(&Font);
			if (!Handle)
				FontError("CreateFontIndirectW");
			++Created;
			return Handle;
		}

		HGDIOBJ SelectNativeFont(HDC Dc, HFONT Font)
		{
			const auto Previous = SelectObject(Dc, Font);
			if (!Previous || Previous == HGDI_ERROR)
				FontError("SelectObject font");
			return Previous;
		}
	}

	static LOGFONTW ProjectFont(const TFontValue& Resolved, TDpi Dpi, bool MenuFont)
	{
		ValidateFontValue(Resolved);
		return std::visit(
			[&](const auto& Font) -> LOGFONTW
			{
				using F = std::decay_t<decltype(Font)>;
				if constexpr (std::is_same_v<F, TParentFont>)
					throw std::invalid_argument("Resolve the visual Parent font before native preparation.");
				else if constexpr (std::is_same_v<F, TSystemMessageFont>)
				{
					NONCLIENTMETRICSW Metrics{};
					Metrics.cbSize = sizeof(Metrics);
					if (!SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(Metrics), &Metrics, 0, Dpi.GetValue()))
						FontError("SystemParametersInfoForDpi nonclient metrics");
					return MenuFont ? Metrics.lfMenuFont : Metrics.lfMessageFont;
				}
				else
				{
					LOGFONTW Native{};
					constexpr std::int64_t Divisor = 72 * 64;
					const auto Height = (static_cast<std::int64_t>(Font.PointSize64) * Dpi.GetValue() + Divisor / 2) / Divisor;
					if (Height > LONG_MAX)
						throw std::overflow_error("Font height exceeds the native pixel range.");
					Native.lfHeight = -static_cast<LONG>(std::max<std::int64_t>(1, Height));
					Native.lfWeight = Font.Weight;
					Native.lfItalic = Font.Italic;
					Native.lfUnderline = Font.Underline;
					Native.lfStrikeOut = Font.StrikeOut;
					Native.lfCharSet = DEFAULT_CHARSET;
					Native.lfOutPrecision = OUT_DEFAULT_PRECIS;
					Native.lfClipPrecision = CLIP_DEFAULT_PRECIS;
					Native.lfQuality = DEFAULT_QUALITY;
					Native.lfPitchAndFamily = DEFAULT_PITCH | FF_DONTCARE;
					std::copy(Font.Family.begin(), Font.Family.end(), Native.lfFaceName);
					return Native;
				}
			},
			Resolved);
	}

	LOGFONTW ProjectNativeFont(const TFontValue& Resolved, TDpi Dpi)
	{
		return ProjectFont(Resolved, Dpi, false);
	}

	TNativeFontCounts NativeFontCounts() noexcept
	{
		return { Created.load(), Destroyed.load() };
	}

	TNativeFontResource::TNativeFontResource(const TFontValue& Resolved, TDpi Dpi, std::uint64_t Epoch, bool MenuFont)
		: Requested_(Resolved)
		, Dpi_(Dpi)
		, Epoch_(Epoch)
		, MenuFont_(MenuFont)
		, Descriptor_(ProjectFont(Requested_, Dpi, MenuFont))
		, Handle_(CreateNativeFont(Descriptor_))
	{
	}

	TNativeFontResource::~TNativeFontResource() noexcept
	{
		if (!DeleteObject(Handle_))
			NativeCleanupFailure();
		++Destroyed;
	}

	TNativeFontPool::TNativeFontPool() = default;

	void TNativeFontPool::CheckThread() const
	{
		Thread_.Check("Native font pool belongs to another UI thread.");
	}

	TNativeFontLease TNativeFontPool::Prepare(const TFontValue& Resolved, TDpi Dpi, bool MenuFont)
	{
		CheckThread();
		ValidateFontValue(Resolved);
		if (std::holds_alternative<TParentFont>(Resolved))
			throw std::invalid_argument("Resolve the visual Parent font before native preparation.");
		std::erase_if(Entries_,
			[](const auto& Entry)
			{
				return Entry.expired();
			});
		for (const auto& Entry : Entries_)
			if (auto Font = Entry.lock();
				Font && Font->GetEpoch() == Epoch_ && Font->GetDpi() == Dpi && Font->GetRequested() == Resolved && Font->IsMenuFont() == MenuFont)
				return Font;
		auto Font = std::make_shared<TNativeFontResource>(Resolved, Dpi, Epoch_, MenuFont);
		RegisterFont(Font);
		Entries_.push_back(Font);
		return Font;
	}

	TNativeFontLease TNativeFontPool::FindOwned(HFONT Handle) const
	{
		CheckThread();
		auto& Registry = FontRegistry();
		const std::lock_guard Lock(Registry.Mutex);
		for (const auto& Entry : Registry.Entries)
			if (auto Font = Entry.lock(); Font && Font->GetHandle() == Handle)
				return Font;
		return {};
	}

	void TNativeFontPool::InvalidateSystemSettings()
	{
		CheckThread();
		if (Epoch_ == UINT64_MAX)
			throw std::overflow_error("Native font settings epoch exhausted.");
		++Epoch_;
	}

	TNativeFontSelection::TNativeFontSelection(HDC Dc, TNativeFontLease Font, TNativePaintLease Paint)
		: Font_(std::move(Font))
		, Dc_(Dc)
		, Previous_(SelectNativeFont(Dc, Font_->GetHandle()))
		, Paint_(std::move(Paint))
	{
	}

	TNativeFontSelection::TNativeFontSelection(HDC Dc, HFONT Borrowed, TNativeFontLease Pin, TNativePaintLease Paint)
		: Font_(std::move(Pin))
		, Dc_(Dc)
		, Previous_(SelectNativeFont(Dc, Borrowed))
		, Paint_(std::move(Paint))
	{
	}

	TNativeFontSelection::~TNativeFontSelection() noexcept
	{
		if (Paint_ && !Paint_->Current)
			return;
		const auto Restored = SelectObject(Dc_, Previous_);
		if (!Restored || Restored == HGDI_ERROR)
			std::terminate();
	}
}
