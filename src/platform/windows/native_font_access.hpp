#pragma once
#include "native_font.hpp"
#include "native_publication.hpp"
#include <dcl/windows.hpp>

namespace Dcl::Detail
{
	struct TNativeFontView;
	struct TPreparedNativeFontViews;
	class TManagedFontDelivery;

	struct TNativeFontDelivery
	{
		TNativePublicationPurpose Purpose;
		TNativePresentationMode Mode;
		TManagedFontDelivery* Managed = nullptr;
	};

	struct TNativeFontAccess
	{
		struct TCohort;
		struct TWrite;
		static std::unique_ptr<TPreparedPropertyWrite> PrepareWrite(TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);

		struct TSource
		{
			const TFontValue& Value;
			bool Menu;
		};

		static TSource ResolveSource(const TControl&, const TControl* Target = nullptr, const TFontValue* Proposed = nullptr, bool Menu = false);
		static bool UsesMenuFont(const TControl&);
		static void SetMenuFontSource(TWinControl&, bool) noexcept;
		static std::unique_ptr<TPreparedPropertyWrite> PrepareMenuFont(TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		static const TFontValue& Resolve(const TControl&);
		static std::shared_ptr<TNativeFontView> PrepareView(TWinControl&, TDpi);
		static std::shared_ptr<TPreparedNativeFontViews> PrepareViews(std::span<const TComponentRef<TWinControl>>, TDpi);
		static void Created(TWinControl&);
		static void Destroying(const TWinControl&, HWND) noexcept;
		static bool HasView(const TWinControl&) noexcept;
		static TNativeFontLease Pin(const TWinControl&) noexcept;
		static TNativeFontDelivery Observe(TWinControl&, HWND, UINT, WPARAM, LPARAM);
		static LRESULT Default(TWinControl&, HWND, UINT, WPARAM, LPARAM, bool, TNativeFontDelivery);
		static void Installed(TWinControl&, HWND, bool Subclass);
		static TNativePaintLease PaintLifetime(const TWinControl&);
		static TNativePaintLease PreparedPaintLifetime(const std::shared_ptr<TPreparedNativeFontViews>&, const TWinControl&);
		static TNativeFontSelection Select(const TWinControl&, HDC, TNativePaintLease Paint = {});
		static std::shared_ptr<TCohort> PrepareRefresh(std::span<const TComponentRef<TWinControl>>, TForm&);
		static bool CompleteRefresh(const std::shared_ptr<TCohort>&, TNativePresentationMode);
	};
}
