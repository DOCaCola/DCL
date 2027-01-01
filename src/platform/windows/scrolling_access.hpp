#pragma once
#include <dcl/windows_scrolling.hpp>
#include <dcl/accessibility.hpp>
#include "scroll_geometry.hpp"

namespace Dcl::Detail
{
	// An axis is engaged when its bar is visible and either AutoScroll measures
	// the content or an explicit Range is set.
	struct TScrollConfiguration
	{
		bool AutoScroll = false;
		TControlScrollBarValue Horizontal, Vertical;
		bool operator==(const TScrollConfiguration&) const = default;

		const TControlScrollBarValue& Bar(bool H) const noexcept
		{
			return H ? Horizontal : Vertical;
		}

		bool Engaged(bool H) const noexcept
		{
			const auto& B = Bar(H);
			return B.Visible && (AutoScroll || B.Range > 0);
		}

		TScrollAxes Axes() const noexcept
		{
			return { Engaged(true), Engaged(false) };
		}

		bool Active() const noexcept
		{
			return Engaged(true) || Engaged(false);
		}
	};

	struct TScrollingState
	{
		TComponentRef<TScrollingWinControl> Self;
		TScrollConfiguration Configuration;
		TBorderStyle Border = TBorderStyle::None;
		// A Single border is a flat 1 px window frame line instead of the sunken client edge.
		bool FrameLine = false;
		TLogicalPoint Offset;
		TScrollGeometry Geometry{};
		std::uint64_t ModelRevision = 1, ViewRevision = 1, NotifiedViewRevision = 0;
		int WheelVertical = 0, WheelHorizontal = 0;
		std::uint64_t ProjectedNativeGeneration = 0;
		// A failed publication on a form root left native scroll state partially applied.
		bool ProjectionIncomplete = false;

		TScrollingState(TScrollingWinControl& Control, bool Auto)
			: Self(Control)
		{
			Configuration.AutoScroll = Auto;
		}
	};

	struct TPreparedScrollLayout
	{
		std::shared_ptr<TScrollingState> State;
		TScrollGeometry Geometry;
		TLogicalPoint Offset;
		std::uint64_t ModelRevision = 0, ViewRevision = 0, NativeGeneration = 0;
		HWND Window = nullptr;
	};

	struct TScrollingAccess
	{
		struct TWrite;
		DCL_API static void Initialize(TScrollingWinControl&);
		DCL_API static std::shared_ptr<TScrollingState> State(const TWinControl&);
		DCL_API static bool Active(const TWinControl&);
		DCL_API static std::shared_ptr<TScrollingState> RequireView(const TScrollingWinControl&);
		DCL_API static void SetOffset(TScrollingWinControl&, TLogicalPoint);
		DCL_API static void Reveal(TScrollingWinControl&, TControl&);
		DCL_API static TPixelPoint OffsetPixels(const TWinControl&, TDpi);
		DCL_API static TPixelBounds ProjectChild(const TControl&, TPixelBounds, TDpi);
		DCL_API static TPixelBounds UnprojectChild(const TControl&, TPixelBounds, TDpi);
		DCL_API static TLogicalPoint ContentPoint(const TWinControl&, TPixelPoint, TDpi);
		// The client area taken by the visible scroll bars of a window, by its bar styles.
		static TPixelSize BarArea(HWND, TDpi);
		DCL_API static TPreparedScrollLayout PrepareLayout(
			TWinControl&, TPixelSize Content, TPixelSize Client, std::optional<TLogicalPoint> Offset = {});
		DCL_API static bool PublishLayout(TWinControl&, const TPreparedScrollLayout&);
		DCL_API static bool Message(TWinControl&, HWND, UINT, WPARAM, LPARAM, LRESULT&);
		DCL_API static void RevealAncestors(TControl&);
		DCL_API static bool HasScrollableAncestor(const TControl&);
		DCL_API static TAccessibleScroll AccessibleScroll(const TScrollingWinControl&);
		DCL_API static void ValidateAccessible(TScrollingWinControl&, const TAccessibleRequest&);
		DCL_API static void ExecuteAccessible(TScrollingWinControl&, const TAccessibleRequest&);
		DCL_API static std::unique_ptr<TPreparedPropertyWrite> PrepareWrite(TScrollingWinControl&, const TScrollConfiguration&, TBorderStyle);
		DCL_API static std::unique_ptr<TPreparedPropertyWrite> PrepareConfiguration(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		DCL_API static std::unique_ptr<TPreparedPropertyWrite> PrepareBorder(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		// Applies one Scrolling group member through the coupling and validation of the group.
		static void Write(TScrollingWinControl&, std::size_t Member, const TPropertyValue&);
	};
}
