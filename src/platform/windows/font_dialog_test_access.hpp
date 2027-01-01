#pragma once
#include <dcl/windows_dialogs.hpp>

namespace Dcl::Detail
{
	struct TFontEditorDialogAccess
	{
		DCL_API static void Opened(void (*)(TFontEditorDialog&));
		DCL_API static bool ActorArmed();
		DCL_API static int Visibility();
		DCL_API static void Visibility(int);
		DCL_API static void FontChange(TFontEditorDialog&);
		DCL_API static void Normalize(TFontEditorDialog&, HWND);

		static TRadioGroup& Mode(TFontEditorDialog& D)
		{
			return *D.Mode_;
		}

		static TComboBox& Family(TFontEditorDialog& D)
		{
			return *D.Family_;
		}

		static TComboBox& Size(TFontEditorDialog& D)
		{
			return *D.Size_;
		}

		static TComboBox& Weight(TFontEditorDialog& D)
		{
			return *D.Weight_;
		}

		static TCheckBox& Bold(TFontEditorDialog& D)
		{
			return *D.Bold_;
		}

		static TCheckBox& Italic(TFontEditorDialog& D)
		{
			return *D.Italic_;
		}

		static TCheckBox& Underline(TFontEditorDialog& D)
		{
			return *D.Underline_;
		}

		static TCheckBox& StrikeOut(TFontEditorDialog& D)
		{
			return *D.StrikeOut_;
		}

		static TButton& Ok(TFontEditorDialog& D)
		{
			return *D.Ok_;
		}

		static TButton& Cancel(TFontEditorDialog& D)
		{
			return *D.Cancel_;
		}

		static TLabel& Preview(TFontEditorDialog& D)
		{
			return *D.Preview_;
		}

		static bool Aborted(const TFontEditorDialog& D)
		{
			return D.Aborted_;
		}

		static bool PinnedCurrent(TFontEditorDialog& D)
		{
			return !D.Options_.Current || D.Options_.Current();
		}

		static std::wstring_view Status(TFontEditorDialog& D)
		{
			return D.Status_->GetCaption();
		}

		static std::wstring_view Realized(TFontEditorDialog& D)
		{
			return D.Realized_->GetCaption();
		}

		static std::wstring_view CatalogStatus(TFontEditorDialog& D)
		{
			return D.Catalog_->GetCaption();
		}

		static void TestCatalog(TFontEditorDialog& D, std::vector<std::wstring> Families)
		{
			D.Families_.swap(Families);
			D.CatalogPending_ = false;
			D.Changed();
		}

		static std::uint64_t CatalogGeneration(const TFontEditorDialog& D)
		{
			return D.CatalogGeneration_;
		}

		static std::span<const std::wstring> Families(const TFontEditorDialog& D)
		{
			return D.Families_;
		}

		DCL_API static void Refresh(TFontEditorDialog&);
	};
}
