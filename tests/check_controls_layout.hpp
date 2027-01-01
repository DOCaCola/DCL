#pragma once
#include <dcl/windows_buttons.hpp>
#include "../src/platform/windows/layout_access.hpp"
#include "desktop_policy.hpp"
#include "test_support.hpp"
#include <array>
#include <limits>

namespace DclTests
{
	inline Dcl::TPixelBounds CheckedContentRectangle(Dcl::TWinControl& C)
	{
		RECT Client{};
		CHECK(GetClientRect(C.GetHandle(), &Client));
		const auto Dc = GetDC(C.GetHandle());
		CHECK(Dc);
		const auto Native = reinterpret_cast<HFONT>(NativeSendMessage(C.GetHandle(), WM_GETFONT, 0, 0));
		const auto Previous = SelectObject(Dc, Native ? Native : GetStockObject(SYSTEM_FONT));
		CHECK(Previous && Previous != HGDI_ERROR);
		TEXTMETRICW Text{};
		CHECK(GetTextMetricsW(Dc, &Text));
		CHECK(SelectObject(Dc, Previous) != HGDI_ERROR);
		CHECK(ReleaseDC(C.GetHandle(), Dc));
		const auto Edge = Dcl::LogicalToPixels(Dcl::TLogicalSize{ 2, 2 }, C.GetWindowDpi().value());
		return { Edge.Width, Text.tmHeight + Edge.Height, Client.right - 2 * Edge.Width, Client.bottom - Text.tmHeight - 2 * Edge.Height };
	}

	inline void CheckRadioContentParts(Dcl::TRadioGroup& C)
	{
		const auto Content = CheckedContentRectangle(C);
		const auto Count = C.GetItems().GetCount(), Columns = static_cast<std::size_t>(C.GetColumns());
		const auto Rows = (Count + Columns - 1) / Columns;
		for (std::size_t I = 0; I < Count; ++I)
		{
			const auto Child = GetDlgItem(C.GetHandle(), static_cast<int>(I + 1));
			CHECK(Child);
			RECT R{};
			CHECK(GetWindowRect(Child, &R));
			SetLastError(0);
			const auto Mapped = MapWindowPoints(nullptr, C.GetHandle(), reinterpret_cast<POINT*>(&R), 2);
			CHECK(Mapped || !GetLastError());
			const auto Column = I / Rows, Row = I % Rows;
			CHECK(R.left == Content.Left + static_cast<int>(Column * Content.Width / Columns));
			CHECK(R.right == Content.Left + static_cast<int>((Column + 1) * Content.Width / Columns));
			CHECK(R.top == Content.Top + static_cast<int>(Row * Content.Height / Rows));
			CHECK(R.bottom == Content.Top + static_cast<int>((Row + 1) * Content.Height / Rows));
			CHECK(R.left >= Content.Left && R.top >= Content.Top && R.right <= Content.Left + Content.Width &&
				R.bottom <= Content.Top + Content.Height);
			CHECK(NativeSendMessage(Child, WM_GETFONT, 0, 0) == NativeSendMessage(C.GetHandle(), WM_GETFONT, 0, 0));
		}
	}

	inline void CheckGroupContentLayout(Dcl::TForm& Owner)
	{
		using namespace Dcl;
		const auto FailuresBefore = Failures;
		auto& Host = Owner.Create<TPanel>();
		Host.SetGeometry(TChildGeometry{ { 0, 0 }, 400, 210 });
		Host.BevelOuter = TPanelBevel::Raised;
		Host.Parent = &Owner;
		auto& Frame = Owner.Create<TGroupBox>();
		Frame.SetGeometry(TChildGeometry{ { 0, 0 }, 400, 210 });
		Frame.Parent = &Host;
		Frame.Align = TAlign::Client;
		Frame.Caption = L"Layout caption";
		auto& Top = Owner.Create<TPanel>();
		Top.SetGeometry(TChildGeometry{ { 0, 0 }, 100, 24 });
		Top.Parent = &Frame;
		Top.Align = TAlign::Top;
		Top.MinHeight = 20;
		auto& Client = Owner.Create<TPanel>();
		Client.Parent = &Frame;
		Client.Align = TAlign::Client;
		Client.MinWidth = 80;
		Client.MinHeight = 40;
		auto& Choices = Owner.Create<TRadioGroup>();
		Choices.SetGeometry(TChildGeometry{ { 0, 220 }, 400, 180 });
		Choices.Parent = &Owner;
		Choices.SetItems(std::array<std::wstring_view, 5>{ L"one", L"two", L"three", L"four", L"five" }, 2);
		Choices.Columns = 2;
		Frame.SetFont(TExplicitFont{ L"Segoe UI", 576, 400, false, false, false });
		Choices.SetFont(Frame.GetFont());
		if (!Owner.HandleAllocated())
			RealizeHost(Owner, TDesktopPolicy::Hidden);
		Host.Realize();
		Frame.Realize();
		Choices.Realize();
		const auto Check = [&]
		{
			const auto Content = CheckedContentRectangle(Frame), TopBounds = Top.GetNativeBounds().value(),
					   ClientBounds = Client.GetNativeBounds().value();
			const auto Dpi = Frame.GetWindowDpi().value();
			const auto Height = LogicalToPixels(TLogicalSize{ 0, 24 }, Dpi).Height;
			CHECK((TopBounds == TPixelBounds{ Content.Left, Content.Top, Content.Width, Height }));
			CHECK((ClientBounds == TPixelBounds{ Content.Left, Content.Top + Height, Content.Width, Content.Height - Height }));
			const auto Min = Frame.GetMinimumClientPixelSize().value(), HostMin = Host.GetMinimumClientPixelSize().value();
			const auto Edge = LogicalToPixels(TLogicalSize{ 2, 2 }, Dpi), ChildrenMin = LogicalToPixels(TLogicalSize{ 80, 60 }, Dpi);
			CHECK(Min.Width == ChildrenMin.Width + 2 * Edge.Width && Min.Height == ChildrenMin.Height + Content.Top + Edge.Height);
			// The host panel adds its raised bevel on every side.
			const auto Bevel = LogicalToPixels(TLogicalSize{ 1, 0 }, Dpi).Width;
			CHECK(HostMin.Width == Min.Width + 2 * Bevel && HostMin.Height == Min.Height + 2 * Bevel);
			const std::array Proposals{ Detail::TLayoutBoundsProposal{ TComponentRef<TControl>(Top), Top.GetGeometry(), {} },
				Detail::TLayoutBoundsProposal{ TComponentRef<TControl>(Client), Client.GetGeometry(), {} } };
			const auto Preview = Detail::PreviewLayoutBounds(Frame, Proposals);
			CHECK(Preview.size() == 2 && Preview[0].Assigned == TopBounds && Preview[1].Assigned == ClientBounds);
			CheckRadioContentParts(Choices);
			return Content.Top;
		};
		const auto Small = Check();
		Frame.SetFont(TExplicitFont{ L"Segoe UI", 1152, 400, false, false, false });
		Choices.SetFont(Frame.GetFont());
		const auto Large = Check();
		CHECK(Large > Small);
		LOGFONTW Description{};
		Description.lfHeight = -37;
		Description.lfWeight = 400;
		const auto External = CreateFontIndirectW(&Description);
		CHECK(External);
		NativeSendMessage(Frame.GetHandle(), WM_SETFONT, reinterpret_cast<WPARAM>(External), FALSE);
		NativeSendMessage(Choices.GetHandle(), WM_SETFONT, reinterpret_cast<WPARAM>(External), FALSE);
		const auto Borrowed = Check();
		CHECK(NativeSendMessage(Frame.GetHandle(), WM_GETFONT, 0, 0) == reinterpret_cast<LRESULT>(External));
		Frame.ClearNativeFontOverride();
		Choices.ClearNativeFontOverride();
		CHECK(Check() == Large);
		CHECK(DeleteObject(External));
		const auto Configured = Top.GetGeometry();
		const auto Assigned = Top.GetNativeBounds();
		const std::array TooLarge{ Detail::TLayoutBoundsProposal{ TComponentRef<TControl>(Top), TChildGeometry{ { 0, 0 }, 100, 1000 }, {} } };
		const auto Clamped = Detail::PreviewLayoutBounds(Frame, TooLarge);
		const auto Content = CheckedContentRectangle(Frame);
		const auto Dpi = Frame.GetWindowDpi().value();
		const auto ClientMinimum = LogicalToPixels(TLogicalSize{ 0, Client.GetMinHeight() }, Dpi).Height;
		CHECK(Clamped.size() == 1 && Clamped[0].Projected.Height == LogicalToPixels(TLogicalSize{ 0, 1000 }, Dpi).Height);
		CHECK((Clamped[0].Assigned == TPixelBounds{ Content.Left, Content.Top, Content.Width, Content.Height - ClientMinimum }));
		const std::array TooLargeResize{ Detail::TLayoutBoundsProposal{
			TComponentRef<TControl>(Top), TChildGeometry{ { 0, 0 }, 100, 1000 }, Detail::TLayoutResizeIntent{ 1, Detail::TGeometryGrid{} } } };
		CHECK(Throws<std::out_of_range>(
			[&]
			{
				Detail::PreviewLayoutBounds(Frame, TooLargeResize);
			}));
		CHECK(Top.GetGeometry() == Configured && Top.GetNativeBounds() == Assigned);
		const auto OldMinimum = Client.GetMinWidth();
		CHECK(Throws<std::overflow_error>(
			[&]
			{
				Client.SetMinWidth(static_cast<int>(std::numeric_limits<int>::max() * 96LL / Dpi.GetValue()));
			}));
		CHECK(Client.GetMinWidth() == OldMinimum);
		const auto Before = Client.GetNativeBounds();
		Host.SetGeometry(TChildGeometry{ { 0, 0 }, 30, 20 });
		CHECK(Host.GetLayoutStatus() == TLayoutStatus::Overflow && Client.GetNativeBounds() == Before);
		Host.SetGeometry(TChildGeometry{ { 0, 0 }, 400, 210 });
		CHECK(Host.GetLayoutStatus() == TLayoutStatus::Ready);
		Check();
		if (Failures == FailuresBefore)
			std::printf(
				"CHECKED_GROUP_CONTENT mode=%d font_top=%d,%d borrowed_top=%d native_override_restored=1 minima=1 overflow=1 preview=1 columns_inside=1\n",
				static_cast<int>(Owner.GetMode()), Small, Large, Borrowed);
		Owner.Erase(Choices);
		Owner.Erase(Client);
		Owner.Erase(Top);
		Owner.Erase(Frame);
		Owner.Erase(Host);
	}
}
