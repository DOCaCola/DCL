#pragma once
#include <dcl/windows.hpp>

namespace Dcl::Detail
{
	struct TDockProjection
	{
		static const TDockProjection* Get(const TControl& Control) noexcept
		{
			return Control.GetContext().DockProjection_;
		}

		void Install(TUiContext& Context) const noexcept
		{
			Context.DockProjection_ = this;
		}

		virtual std::optional<LRESULT> Message(TWinControl&, HWND, UINT, WPARAM, LPARAM) const = 0;
		virtual void AfterPress(TWinControl&, WPARAM, LPARAM, bool NativeDrag) const = 0;
		virtual void Disposing(TControl&) const noexcept = 0;
		virtual void FocusChanged(TControl&, bool, HWND) const = 0;
		virtual bool HideFloatingClient(TForm&) const = 0;
		virtual bool HasClients(const TWinControl&) const = 0;
		virtual void CaptionChanged(TControl&) const = 0;
		virtual void VisibleChanged(TControl&) const = 0;
		virtual void ParentChanged(TControl&) const = 0;
		virtual bool Shown(const TControl&) const = 0;
		virtual void SelectTab(TWinControl&) const = 0;
		virtual bool Managed(const TWinControl&) const = 0;
		virtual bool Paint(TWinControl&, HDC) const = 0;
		virtual const TControl* Document(const TWinControl&) const = 0;
		virtual SIZE Minimum(const TWinControl&, TDpi) const = 0;
		virtual void Arrange(TWinControl&, RECT, TDpi, std::vector<TControl*>&, const std::function<void(TControl&, RECT)>&) const = 0;
		virtual TPropertyValue Capture(const TControl&, const TPropertyDescriptor&) const = 0;
		virtual std::vector<TControl*> Children(const TWinControl&) const = 0;

		static bool IsShown(const TControl& C)
		{
			const auto* Projection = Get(C);
			return !Projection || Projection->Shown(C);
		}
	};
}
