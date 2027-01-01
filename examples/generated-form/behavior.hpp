#pragma once
#include "GeneratedExample.hpp"

namespace GeneratedExample
{
	// Application-owned behavior. Regeneration changes only the generated header.
	class TMainForm final : public Dcl::TForm
	{
	public:
		explicit TMainForm(Dcl::TConstructionKey Key);
		DclForm_GeneratedExample::Fields FormFields;
		unsigned ComboSelections = 0, ComboEdits = 0;
		Dcl::TComponentRef<Dcl::TComponent> LastComboSender;
		std::wstring LastComboDraft;
		void Handle_OnComboSelection(Dcl::TComponent& Sender);
		void Handle_OnComboEdit(Dcl::TComponent& Sender);
		unsigned ListSelections = 0;
		Dcl::TComponentRef<Dcl::TComponent> LastListSender;
		void Handle_OnListSelection(Dcl::TComponent& Sender);
		unsigned MenuOpenings = 0, BoundMenuClicks = 0, LocalMenuClicks = 0;
		Dcl::TComponentRef<Dcl::TComponent> LastMenuSender;
		void Handle_OnMenuOpening(Dcl::TComponent& Sender);
		void Handle_OnBoundMenuClick(Dcl::TComponent& Sender);
		void Handle_OnLocalMenuClick(Dcl::TComponent& Sender);
		unsigned PopupOpenings = 0, PopupLocalClicks = 0, PopupBoundClicks = 0;
		Dcl::TComponentRef<Dcl::TComponent> LastPopupSender;
		void Handle_OnPopupOpening(Dcl::TComponent&);
		void Handle_OnPopupLocalClick(Dcl::TComponent&);
		void Handle_OnPopupBoundClick(Dcl::TComponent&);
		unsigned StatusDoubleClicks = 0;
		std::optional<std::size_t> LastStatusBarPanel;
		Dcl::TComponentRef<Dcl::TComponent> LastStatusSender;
		void Handle_OnStatusBarPanel(Dcl::TComponent&);
		unsigned LocalToolbarClicks = 0, BoundToolbarClicks = 0, BoundButtonClicks = 0;
		Dcl::TComponentRef<Dcl::TComponent> LastToolbarSender;
		void Handle_OnLocalToolbarClick(Dcl::TComponent&);
		void Handle_OnBoundToolbarClick(Dcl::TComponent&);
		void Handle_OnBoundButtonClick(Dcl::TComponent&);
		unsigned Clicks = 0, ActionExecutions = 0, ActionUpdates = 0;
		Dcl::TComponentRef<Dcl::TComponent> LastActionSender;
		void Handle_OnActionExecute(Dcl::TComponent& Sender);
		void Handle_OnActionUpdate(Dcl::TComponent& Sender);
		unsigned TextChanges = 0, TextAccepts = 0, TextCancels = 0;
		std::wstring LastDraft, LastCancelled;
		Dcl::TComponentRef<Dcl::TComponent> LastTextSender;
		Dcl::TComponentRef<Dcl::TComponent> LastSender;
		void Handle_OnApply(Dcl::TComponent& Sender);
		void Handle_OnTextChange(Dcl::TComponent& Sender);
		void Handle_OnTextAccept(Dcl::TComponent& Sender);
		void Handle_OnTextCancel(Dcl::TComponent& Sender);
	};
} // namespace GeneratedExample
