#pragma once
#include <dcl/windows_dialogs.hpp>

namespace Dcl::Detail
{
	struct TColorEditorDialogAccess
	{
		DCL_API static void Opened(void (*)(TColorEditorDialog&));
		DCL_API static bool ActorArmed();
		DCL_API static int Visibility();
		DCL_API static void Visibility(int);
		DCL_API static void ChooserCreated(void (*)(HWND));
		DCL_API static void Refresh(TColorEditorDialog&);

		static void ChooseRgb(TColorEditorDialog& D)
		{
			D.ChooseRgb();
		}

		static TRadioGroup& Mode(TColorEditorDialog& D)
		{
			return *D.Mode_;
		}

		static TComboBox& Role(TColorEditorDialog& D)
		{
			return *D.Role_;
		}

		static TTextEdit& Hex(TColorEditorDialog& D)
		{
			return *D.Hex_;
		}

		static TTextEdit& Byte(TColorEditorDialog& D, std::size_t I)
		{
			return *D.Bytes_.at(I);
		}

		static TButton& Choose(TColorEditorDialog& D)
		{
			return *D.Choose_;
		}

		static TButton& Ok(TColorEditorDialog& D)
		{
			return *D.Ok_;
		}

		static TButton& Cancel(TColorEditorDialog& D)
		{
			return *D.Cancel_;
		}

		static const TColorEditorDialogOptions& Options(const TColorEditorDialog& D)
		{
			return D.Options_;
		}

		static std::wstring_view Status(TColorEditorDialog& D)
		{
			return D.Status_->GetCaption();
		}

		static std::wstring_view Effective(TColorEditorDialog& D)
		{
			return D.Effective_->GetCaption();
		}
	};
}
