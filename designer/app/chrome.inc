#include "resources/commands.h"

void TDesignerShell::CreateChrome()
{
	ToolbarTray_ = &Create<TControlBar>();
	ToolbarTray_->Name = "ToolbarTray";
	ToolbarTray_->Parent = this;
	ToolbarTray_->ControlId = ToolbarTrayControlId;
	ToolbarTray_->SetDrawingStyle(TBarDrawingStyle::Flat);
	ToolbarTray_->SetDockSite(false);
	ToolbarTray_->SetAutoDrag(false);
	ToolbarTray_->SetAutoDock(false);
	Toolbar_ = &Create<TToolBar>();
	Toolbar_->SetTabStop(true);
	Toolbar_->SetAlign(TAlign::None);
	Toolbar_->Name = "Toolbar";
	Toolbar_->Parent = ToolbarTray_;
	Toolbar_->ControlId = ToolbarControlId;
	Toolbar_->SetShowCaptions(true);
	Toolbar_->SetDrawingStyle(TBarDrawingStyle::Flat);
	StatusBar_ = &Create<TStatusBar>();
	StatusBar_->Name = "StatusBar";
	StatusBar_->Parent = this;
	StatusBar_->ControlId = StatusControlId;
	StatusBar_->SetPanels(
		std::array{ TStatusBarPanel{ L"", 200 }, TStatusBarPanel{ L"", 180 }, TStatusBarPanel{ L"", 200 }, TStatusBarPanel{ L"", -1 } });
	ClassImages_ = &Create<TImageList>();
	ClassImages_->Name = "ClassImages";
	TrayImages_ = &Create<TImageList>(TPixelSize{ 32, 32 });
	TrayImages_->Name = "TrayImages";
	Canvas_->ControlId = CanvasControlId;
	Components_->ControlId = ComponentsControlId;
	Toolbox_->ControlId = ToolboxControlId;
	Tray_->ControlId = TrayControlId;
	using K = TDesignerCommandKey;

	struct TTool
	{
		K Key;
		int Image;
		const wchar_t* Hint;
	};

	const std::array Tools{ TTool{ K::New, 0, L"Create a new form" }, TTool{ K::Open, 1, L"Open a form" }, TTool{ K::Save, 2, L"Save the form" },
		TTool{ K::SaveAs, 3, L"Save the form under another name" }, TTool{ K::Undo, 4, L"Undo the last edit" },
		TTool{ K::Redo, 5, L"Redo the last edit" }, TTool{ K::Delete, 6, L"Delete the selected component" },
		TTool{ K::Cut, static_cast<int>(Detail::TCommandGlyph::Cut), L"Cut the selection to the clipboard" },
		TTool{ K::Copy, static_cast<int>(Detail::TCommandGlyph::Copy), L"Copy the selection to the clipboard" },
		TTool{ K::Paste, static_cast<int>(Detail::TCommandGlyph::Paste), L"Paste components from the clipboard" } };
	const std::array MenuTools{ TTool{ K::AddItem, 7, L"Add a menu item" }, TTool{ K::AddSeparator, 8, L"Add a menu separator" },
		TTool{ K::AddSubmenu, 9, L"Add a submenu" }, TTool{ K::MoveUp, 10, L"Move the selected item up" },
		TTool{ K::MoveDown, 11, L"Move the selected item down" } };
	for (const auto& Tool : MenuTools)
		for (auto& Binding : CommandBindings_)
			if (Binding.Key == Tool.Key)
			{
				Binding.Action.Get()->Hint = Tool.Hint;
				Binding.Action.Get()->ImageIndex = Tool.Image;
			}
	auto& SavePopup = Create<TContextMenu>();
	SavePopup.Name = "SavePopup";
	for (const auto& Tool : Tools)
		for (auto& Binding : CommandBindings_)
			if (Binding.Key == Tool.Key)
			{
				Binding.Action.Get()->Hint = Tool.Hint;
				Binding.Action.Get()->ImageIndex = Tool.Image;
				if (Tool.Key == K::Save || Tool.Key == K::SaveAs)
				{
					auto& Item = SavePopup.AddItem(TMenuItemKind::Command);
					Item.SetAction(Binding.Action);
					Binding.PopupItem = TComponentRef<TMenuItem>(Item);
				}
			}
	for (auto& B : CommandBindings_)
		if (B.Key == K::TreeItems)
		{
			B.Action.Get()->ImageIndex = 12;
			B.Action.Get()->Hint = L"Edit one tree in the separate Tree Items Editor";
		}
	using G = Detail::TCommandGlyph;
	for (const auto& [Key, Glyph] : std::array{ std::pair{ K::AddCheck, G::Check }, std::pair{ K::AddCheckGroup, G::CheckGroup },
			 std::pair{ K::AddDropDown, G::DropDown }, std::pair{ K::OpenContextMenu, G::Popup }, std::pair{ K::RetryPreview, G::Retry } })
		for (auto& B : CommandBindings_)
			if (B.Key == Key)
				B.Action.Get()->ImageIndex = static_cast<int>(Glyph);
	for (auto Key : { K::New, K::Open, K::Save, K::Undo, K::Redo, K::Cut, K::Copy, K::Paste, K::Delete })
	{
		if (Key == K::Undo || Key == K::Cut)
			Toolbar_->AddItem(TToolBarButtonStyle::Separator);
		for (auto& Binding : CommandBindings_)
			if (Binding.Key == Key)
			{
				auto& Item = Toolbar_->AddItem(Key == K::Save ? TToolBarButtonStyle::DropDown : TToolBarButtonStyle::Push);
				Item.Name = Binding.Action.Get()->GetName();
				Item.SetAction(Binding.Action);
				if (Key == K::Save)
					Item.SetDropDownMenu(TComponentRef<TContextMenu>(SavePopup));
				Binding.ToolItem = TComponentRef<TToolBarButton>(Item);
			}
	}
	Toolbar_->GetOnHotItemChange().BindRuntime(*this,
		[this](TComponent&)
		{
			HotStatusDirty_ = true;
			DeferredProjection(TDeferredFailureSource::Status,
				[&]
				{
					RenderHotStatus();
				});
		});
	StatusBar_->GetOnPanelDoubleClick().BindRuntime(*this,
		[this](TComponent&)
		{
			if (StatusBar_->GetClickedPanel() == std::optional<std::size_t>{ 3 })
				Execute(TCommand::StatusDetails);
		});
}

void TDesignerShell::RenderHotStatus()
{
	HotStatusDirty_ = true;
	if (!Busy_ && !CompletingCommands_ && !CommandCompletionDepth_)
		RenderStatus();
}

void TDesignerShell::UpdateSelectionStatus()
{
	SelectionStatusDirty_ = true;
	StatusDirty_ = true;
	if (!Busy_ && !CompletingCommands_ && !CommandCompletionDepth_)
		RenderStatus();
}

void TDesignerShell::ShowStatusDetails()
{
	auto Message = StatusMessage_;
	const auto Failures = DeferredFailureText();
	for (const auto& [Label, Failure] : std::array<std::pair<std::wstring_view, std::exception_ptr>, 4>{ { { L"\nOperation: ", OperationError_ },
			 { L"\nComponent browser: ", BrowserFailure_ }, { L"\nComponent selector: ", SelectorFailure_ }, { L"\nPreview: ", PreviewFailure_ } } })
		if (Failure)
			try
			{
				std::rethrow_exception(Failure);
			}
			catch (const TFormError& Error)
			{
				Message += std::wstring(Label) + Diagnostic(Error);
			}
			catch (const std::exception&)
			{
				Message += std::wstring(Label) + ErrorText(std::current_exception());
			}
	if (!Failures.empty())
	{
		if (!Message.empty())
			Message.append(2, wchar_t{ 10 });
		Message += L"Recent view errors:";
		Message.push_back(wchar_t{ 10 });
		Message += Failures;
	}
	MessageDialog_->Caption = L"Direct Component Library Designer";
	MessageDialog_->Title = L"Status details";
	MessageDialog_->Text = Message;
	MessageDialog_->MainIcon = TTaskDialogIcon::Information;
	{
		TModalCommandScope Modal(*this);
		MessageDialog_->Execute(*this);
	}
	CheckLive();
}
