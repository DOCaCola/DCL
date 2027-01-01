#pragma once
#include <dcl/windows_scrolling.hpp>
#include <dcl/accessibility.hpp>
#include <dcl/component_graph.hpp>
#include <tuple>
#include "child_viewport.hpp"

namespace Dcl::Detail
{
	struct TPagerValues
	{
		TComponentRef<TWinControl> Control = {};
		TRangeOrientation Orientation = TRangeOrientation::Horizontal;
		int ButtonSize = 12;
		int Margin = 0;
		bool AutoScroll = false;
		bool DragScroll = true;

		bool operator==(const TPagerValues& B) const
		{
			return Control.GetIdentity() == B.Control.GetIdentity() &&
				std::tie(Orientation, ButtonSize, Margin, AutoScroll, DragScroll) ==
				std::tie(B.Orientation, B.ButtonSize, B.Margin, B.AutoScroll, B.DragScroll);
		}
	};

	// Position is the view offset while no native child is assigned; it is
	// captured from the native pager when the assignment ends. Only Runtime
	// assigns a native child, so Design shows Control at its authored geometry.
	struct TPagerState final : TChildViewport
	{
		explicit TPagerState(TPageScroller& C)
			: Owner(C)
		{
		}

		TPageScroller& Owner;
		bool Manages(const TControl&) const override;
		void Created(TWinControl&) override;
		void Releasing(TWinControl&) override;
		void Detached(TControl&) override;
		void Disposing(TControl&) noexcept override;
		void ValidateAlign(const TControl&, TAlign) const override;
		void GeometryChanged(TControl&) override;
		void ValidateScroll(const TAccessibleRequest&) override;
		void Reveal(TControl&) override;
		TPagerValues Values;
		int Position = 0;
		std::uint64_t Revision = 1;
		HWND AssignedChild = nullptr;
		TComponentRef<TWinControl> AssignedControl = {};
	};

	struct TPagerAccess
	{
		enum class TProperty
		{
			Control,
			Orientation,
			ButtonSize,
			Margin,
			AutoScroll,
			DragScroll
		};
		struct TWrite;
		static DWORD Style(const TPageScroller&);
		static void Project(TPageScroller&);
		static void Disposing(TPageScroller&, TControl&) noexcept;
		static bool Message(TPageScroller&, HWND, UINT, WPARAM, LPARAM, LRESULT&);
		static bool Notify(TPageScroller&, LPARAM, LRESULT&);
		static void ValidateGraph(const TComponentGraphNode&, const TComponentGraphView&);
		static int GetPosition(const TPageScroller&);
		static void SetPosition(TPageScroller&, int);
		static void Write(TPageScroller&, TProperty, const TPropertyValue&);
		static std::unique_ptr<TPreparedPropertyWrite> Prepare(TComponent&, TProperty, const TPropertyValue&);
		static TAccessibleScroll AccessibleScroll(const TPageScroller&);
		static void ValidateAccessible(TPageScroller&, const TAccessibleRequest&);
		static void ExecuteAccessible(TPageScroller&, const TAccessibleRequest&);
		static void Reveal(TPageScroller&, TControl&);

	private:
		struct TView
		{
			HWND Pager = nullptr, Child = nullptr;
			TDpi Dpi{ 96 };
			int Position = 0, View = 0, Extent = 0, Last = 0;
			// A position in pixels limited to the scrollable range [0, Last].
			int Clamp(std::int64_t Pixels) const;
		};

		static std::optional<TView> View(const TPageScroller&);
		static TPixelSize AuthoredExtent(const TWinControl&, TDpi);
		static void Restore(TWinControl&, HWND);
		static std::optional<RECT> ScreenBounds(const TControl&);
	};
}
