#include "behavior.hpp"

namespace GeneratedExample
{
	TMainForm::TMainForm(Dcl::TConstructionKey Key)
		: TForm(Key)
	{
	}

	void TMainForm::Handle_OnApply(Dcl::TComponent& Sender)
	{
		LastSender = Dcl::TComponentRef<Dcl::TComponent>(Sender);
		GetActionList().Get()->Execute(
			Dcl::GetFormComponent<Dcl::TAction>(*FormFields.Field_ApplicationActions.Get(), "ApplyAction").Get()->GetActionId());
	}

	void TMainForm::Handle_OnActionUpdate(Dcl::TComponent& Sender)
	{
		++ActionUpdates;
		LastActionSender = Dcl::TComponentRef<Dcl::TComponent>(Sender);
	}

	void TMainForm::Handle_OnActionExecute(Dcl::TComponent& Sender)
	{
		++ActionExecutions;
		LastActionSender = Dcl::TComponentRef<Dcl::TComponent>(Sender);
		auto& Combo = *FormFields.Field_Choice.Get();
		if (Combo.GetEditStatus() == Dcl::TTextEditStatus::Ready)
		{
			if (const auto Index = Combo.GetCurrentIndex())
				Combo.SetSelectedIndex(Index);
			else
				Combo.SetText(Combo.GetEditText());
		}
		auto& List = *FormFields.Field_ListChoice.Get();
		List.SetSelectedIndex(List.GetCurrentIndex());
		const auto ListIndex = List.GetSelectedIndex();
		const auto Choice = ListIndex ? List.GetItem(*ListIndex) : std::wstring_view(L"(none)");
		SetCaption(
			L"Apply clicks: " + std::to_wstring(++Clicks) + L" | Choice: " + std::wstring(Combo.GetText()) + L" | List: " + std::wstring(Choice));
	}

	void TMainForm::Handle_OnTextChange(Dcl::TComponent& Sender)
	{
		LastDraft = static_cast<Dcl::TTextEdit&>(Sender).GetEditText();
		LastTextSender = Dcl::TComponentRef<Dcl::TComponent>(Sender);
		++TextChanges;
	}

	void TMainForm::Handle_OnTextAccept(Dcl::TComponent& Sender)
	{
		auto& Edit = static_cast<Dcl::TTextEdit&>(Sender);
		Edit.SetText(Edit.GetEditText());
		LastTextSender = Dcl::TComponentRef<Dcl::TComponent>(Sender);
		++TextAccepts;
	}

	void TMainForm::Handle_OnTextCancel(Dcl::TComponent& Sender)
	{
		LastCancelled = static_cast<Dcl::TTextEdit&>(Sender).GetEditText();
		LastTextSender = Dcl::TComponentRef<Dcl::TComponent>(Sender);
		++TextCancels;
	}

	void TMainForm::Handle_OnComboSelection(Dcl::TComponent& Sender)
	{
		LastComboSender = Dcl::TComponentRef<Dcl::TComponent>(Sender);
		++ComboSelections;
		LastComboDraft = static_cast<Dcl::TComboBox&>(Sender).GetEditText();
		SetCaption(L"Applied choice: " + std::wstring(static_cast<Dcl::TComboBox&>(Sender).GetText()));
	}

	void TMainForm::Handle_OnComboEdit(Dcl::TComponent& Sender)
	{
		LastComboSender = Dcl::TComponentRef<Dcl::TComponent>(Sender);
		++ComboEdits;
		LastComboDraft = static_cast<Dcl::TComboBox&>(Sender).GetEditText();
		SetCaption(L"Applied choice: " + std::wstring(static_cast<Dcl::TComboBox&>(Sender).GetText()));
	}

	void TMainForm::Handle_OnListSelection(Dcl::TComponent& Sender)
	{
		auto& List = static_cast<Dcl::TListBox&>(Sender);
		LastListSender = Dcl::TComponentRef<Dcl::TComponent>(Sender);
		++ListSelections;
		const auto Configured = List.GetSelectedIndex(), Current = List.GetCurrentIndex();
		SetCaption(L"Applied list: " + (Configured ? std::to_wstring(*Configured) : L"none") + L" | Current list: " +
			(Current ? std::to_wstring(*Current) : L"none"));
	}

	void TMainForm::Handle_OnMenuOpening(Dcl::TComponent& Sender)
	{
		++MenuOpenings;
		LastMenuSender = Dcl::TComponentRef<Dcl::TComponent>(Sender);
	}

	void TMainForm::Handle_OnBoundMenuClick(Dcl::TComponent& Sender)
	{
		++BoundMenuClicks;
		LastMenuSender = Dcl::TComponentRef<Dcl::TComponent>(Sender);
	}

	void TMainForm::Handle_OnLocalMenuClick(Dcl::TComponent& Sender)
	{
		++LocalMenuClicks;
		LastMenuSender = Dcl::TComponentRef<Dcl::TComponent>(Sender);
		SetCaption(L"Local menu: " + std::to_wstring(LocalMenuClicks));
	}

	void TMainForm::Handle_OnLocalToolbarClick(Dcl::TComponent& S)
	{
		++LocalToolbarClicks;
		LastToolbarSender = Dcl::TComponentRef<Dcl::TComponent>(S);
	}

	void TMainForm::Handle_OnBoundToolbarClick(Dcl::TComponent& S)
	{
		++BoundToolbarClicks;
		LastToolbarSender = Dcl::TComponentRef<Dcl::TComponent>(S);
	}

	void TMainForm::Handle_OnBoundButtonClick(Dcl::TComponent& S)
	{
		++BoundButtonClicks;
		LastToolbarSender = Dcl::TComponentRef<Dcl::TComponent>(S);
	}

	void TMainForm::Handle_OnPopupOpening(Dcl::TComponent& Sender)
	{
		++PopupOpenings;
		LastPopupSender = Dcl::TComponentRef<Dcl::TComponent>(Sender);
	}

	void TMainForm::Handle_OnPopupLocalClick(Dcl::TComponent& Sender)
	{
		++PopupLocalClicks;
		LastPopupSender = Dcl::TComponentRef<Dcl::TComponent>(Sender);
	}

	void TMainForm::Handle_OnPopupBoundClick(Dcl::TComponent& Sender)
	{
		++PopupBoundClicks;
		LastPopupSender = Dcl::TComponentRef<Dcl::TComponent>(Sender);
	}

	void TMainForm::Handle_OnStatusBarPanel(Dcl::TComponent& Sender)
	{
		auto& Status = static_cast<Dcl::TStatusBar&>(Sender);
		LastStatusBarPanel = Status.GetClickedPanel();
		LastStatusSender = Dcl::TComponentRef<Dcl::TComponent>(Sender);
		++StatusDoubleClicks;
		Status.SetPanelText(0, L"Activated panel " + std::to_wstring(*LastStatusBarPanel));
		SetCaption(L"Status panel: " + std::to_wstring(*LastStatusBarPanel));
	}
} // namespace GeneratedExample
