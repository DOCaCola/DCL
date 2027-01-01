#pragma once
#include <dcl/windows.hpp>
#include "../../core/accessibility_access.hpp"

namespace Dcl::Detail
{
	struct TControlAccess
	{
		static std::optional<std::size_t> ChildInsertionIndex(const TWinControl& Parent, TPixelPoint At, const TControl* Moving = nullptr)
		{
			return Parent.ChildInsertionIndex(At, Moving);
		}

		static TPixelPoint ChildOrderDirection(const TWinControl& Parent)
		{
			return Parent.ChildOrderDirection();
		}

		static bool IsStackOverlay(const TControl& Control)
		{
			return Control.IsStackOverlay();
		}

		static TGraphicControl* Graphic(TControl& Control)
		{
			return Control.GraphicControl();
		}

		static TWinControl* Window(TControl& Control)
		{
			return Control.WindowControl();
		}

		static const TWinControl* Window(const TControl& Control)
		{
			return Control.WindowControl();
		}

		static TForm* Form(TWinControl& Control)
		{
			return Control.FormWindow();
		}

		static bool IsWindowed(const TControl& Control)
		{
			return Control.WindowControl() != nullptr;
		}

		static bool IsRichEdit(const TControl& Control)
		{
			const auto* W = Window(Control);
			return W && W->Kind_ == TWinControl::TNativeKind::RichEdit;
		}

		template<class TPrepare>
		static void RecreateHandle(TWinControl& C, TPrepare&& Prepare)
		{
			TAccessiblePublicationBatch Accessibility(C.GetContext());
			C.ReleaseHandle();
			Prepare();
			C.Realize();
		}

		DCL_API static std::optional<TPixelBounds> MeasureViewPixels(const TControl&, const TWinControl& Surface, bool Client);

		static void AttachEditor(TWinControl&, TWinControl&);
		static bool IsCellEditor(const TWinControl&);

		static void AttachIntrinsic(TWinControl& Child, TWinControl& Host)
		{
			Child.SetParentCore(&Host, TControl::TParentRelation::Intrinsic);
		}

		static void SetViewPixelBounds(TWinControl&, TPixelBounds);
		enum class TKind
		{
			Caption,
			Enabled,
			Visible
		};
		struct TWrite;
		static std::unique_ptr<TPreparedPropertyWrite> PrepareCaption(TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		static std::unique_ptr<TPreparedPropertyWrite> PrepareEnabled(TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		static std::unique_ptr<TPreparedPropertyWrite> PrepareVisible(TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		static std::uint64_t AdvanceCaption(TControl&) noexcept;
		static std::uint64_t AdvanceEnabled(TControl&) noexcept;
		static std::uint64_t AdvanceVisible(TControl&) noexcept;
		static void PublishCaption(TControl&, std::wstring&) noexcept;
		static void PublishEnabled(TControl&, bool) noexcept;
		static void PublishVisible(TControl&, bool) noexcept;
		static bool ParentsEnabled(const TControl&);
		static void ProjectNativeEnabled(TWinControl&, bool Enabled);

		static void RefreshTabStop(TWinControl& Control)
		{
			TWinControl::ProjectTabStop(Control);
		}

		static void RefreshVisibility(TWinControl& Child)
		{
			Child.ApplyVisible(Child.GetVisible());
		}

		static void ParentEnabledChanged(TWinControl&);
		static void ReleaseHiddenPaintResources(TWinControl&) noexcept;
		static void RealizeIfShowing(TControl&, bool RestoreHandle = false);
		static void RealizePendingChildren(TWinControl&);
		static bool ProjectVisible(TControl&, bool, std::uint64_t, bool FocusSource = true);
	};
}
