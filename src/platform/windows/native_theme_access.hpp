#pragma once
#include "native_theme.hpp"
#include "native_color.hpp"
#include "native_paint.hpp"
#include "native_content_colors.hpp"
#include <dcl/windows_custom.hpp>
#include <optional>

namespace Dcl::Detail
{
	struct TPreparedNativeFontViews;

	struct TOwnedThemeElement
	{
		std::wstring ClassName;
		int Part;
		bool operator==(const TOwnedThemeElement&) const = default;
	};

	struct TNativeThemeDeclaration
	{
		std::optional<TOwnedThemeElement> Element;
		std::optional<TContentColorDefaults> Profile;
		bool operator==(const TNativeThemeDeclaration&) const = default;
	};

	struct TNativeThemeView
	{
		TNativeThemeDeclaration Declaration;
		TNativeThemeLease Theme;
		TNativeColorLease Text, Background;
		TNativeColorLease DisabledText;
		bool UseTheme = true;
		TComponentRef<TForm> Root;
		TNativePaintLease Paint;
		TDpi Dpi;
		std::uint64_t Epoch, PaletteEpoch;
		std::exception_ptr Undefined;

		explicit TNativeThemeView(TDpi Value)
			: Dpi(Value)
		{
		}
	};

	struct TPreparedNativeThemes
	{
		struct TEntry
		{
			TComponentRef<TWinControl> Control;
			std::shared_ptr<TNativeThemeView> View, Previous;
			HWND Window;
			std::uint64_t NativeGeneration, ParentRevision;
			std::optional<TDpi> SourceDpi;
			std::shared_ptr<TNativeContentColors> Colors;
			bool Published = false, Superseded = false;
		};

		std::vector<TEntry> Entries;
		TNativePresentationMode Mode;

		explicit TPreparedNativeThemes(TNativePresentationMode Value)
			: Mode(Value)
		{
		}
	};

	struct TNativeThemeAccess
	{
		static TNativeThemePool& Pool(const TWinControl&);
		static TNativeThemeDeclaration Read(TCustomControl&, TNativePresentationMode);
		static std::shared_ptr<TNativeThemeView> Prepare(TCustomControl&, TDpi, TForm&, TNativePaintLease, bool External, TNativePresentationMode,
			const std::shared_ptr<TNativeContentColors>& Colors = {});
		static std::shared_ptr<TPreparedNativeThemes> PrepareViews(std::span<const TComponentRef<TWinControl>>, TDpi, TForm&,
			const std::shared_ptr<TPreparedNativeFontViews>&, const TPreparedNativeContent* Colors = nullptr);
		static std::shared_ptr<TPreparedNativeThemes> PrepareRefresh(std::span<const TComponentRef<TWinControl>>, TDpi, TForm&,
			TNativePresentationMode, const TPreparedNativeContent* Colors = nullptr, bool External = true);
		static void Publish(const std::shared_ptr<TPreparedNativeThemes>&) noexcept;
		static void Require(const std::shared_ptr<TPreparedNativeThemes>&);
		static bool EntryCurrent(const TPreparedNativeThemes::TEntry&, bool ColorsReady);
		static bool Complete(const std::shared_ptr<TPreparedNativeThemes>&);
		static void Preparing(TWinControl&);
		static void Created(TWinControl&);
		static void Invalidate(TCustomControl&);
		static bool Current(const TCustomControl&, const std::shared_ptr<const TNativeThemeView>&);
		static std::shared_ptr<TNativeThemeView> View(const TCustomControl&);
		static void Retire(TWinControl&) noexcept;
	};
}
