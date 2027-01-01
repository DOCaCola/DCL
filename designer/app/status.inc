TDesignerShell::TStatusContext TDesignerShell::StatusContext() const noexcept
{
	return { SessionSerial_, StatusContentRevision_, StatusSelectionRevision_, ToolRevision_ };
}

bool TDesignerShell::StatusSourceUnavailable(TDeferredFailureSource Source)
{
	if (Detail::TDeferredAccess::HasUnavailableView(*this, Source))
		return true;
	switch (Source)
	{
		case TDeferredFailureSource::EditorPreview:
			return ProjectionError_ || ModelError_ || !PreviewError_.empty() || (Preview_ && !IsModule() && !Canvas_->IsViewActive());
		case TDeferredFailureSource::Adornments:
			return RestorePending_ || RestoreQueued_ || !AdornmentError_.empty();
		case TDeferredFailureSource::Layout:
			return LayoutFailed_ || LayoutPending_ || GetLayoutStatus() == TLayoutStatus::Failed;
		case TDeferredFailureSource::Status:
			return StatusDirty_ || SelectionStatusDirty_ || HotStatusDirty_ || DescriptionDirty_;
		case TDeferredFailureSource::Continuations:
			return QuestionRetryBlocked_ || ImageEditorRetryBlocked_ || (QuestionPhase_ == TQuestionPhase::Pending && !QuestionQueued_) ||
				(ImageEditorRequest_ && !ImageEditorQueued_);
		default:
			return false;
	}
}

void TDesignerShell::RefreshStatusSources()
{
	for (const auto Source : DeferredSources)
	{
		auto& Record = DeferredFailures_[DeferredSourceDescription(Source).Index];
		if (!Record.Active)
			continue;
		const bool Retired =
			(Source == TDeferredFailureSource::EditorPreview || Source == TDeferredFailureSource::Adornments) && Record.Session != SessionSerial_;
		const bool Superseded =
			Source == TDeferredFailureSource::Continuations && (Record.Question != QuestionSerial_ || Record.ImageEditor != ImageEditorSerial_);
		if (Retired || Superseded || !StatusSourceUnavailable(Source))
		{
			Record.Active = false;
			StatusDirty_ = true;
		}
	}
}

TDesignerShell::TStatusPresentation TDesignerShell::ResolveStatus()
{
	TStatusPresentation Result;
	const auto Error = [&](std::wstring_view Text)
	{
		if (Text.empty())
			return;
		if (!Result.Text.empty())
			Result.Text += L"\n";
		Result.Text += Text;
		Result.Kind = TStatusKind::Error;
	};
	const auto ExceptionText = [](std::exception_ptr Failure)
	{
		try
		{
			std::rethrow_exception(Failure);
		}
		catch (const TFormError& E)
		{
			return Diagnostic(E);
		}
		catch (const std::exception&)
		{
			return ErrorText(Failure);
		}
		catch (...)
		{
			return std::wstring(L"View update failed.");
		}
	};
	if (Session_)
	{
		const auto ReportModules = [&](auto&& Self, const TFormDocument& Document) -> void
		{
			for (const auto& [Name, Source] : Document.GetData().ModuleSources)
			{
				if (!Source.Error.empty())
					Error(Source.Error);
				if (Source.Definition)
					Self(Self, *Source.Definition);
			}
		};
		ReportModules(ReportModules, Session_->GetSnapshot().GetDocument());
	}
	Error(PreviewError_);
	Error(AdornmentError_);
	Error(BrowserError_);
	if (SelectorError_ != BrowserError_)
		Error(SelectorError_);
	if (ProjectionError_)
		Error(ExceptionText(ProjectionError_));
	Error(PropertiesGrid_->GetError());
	Error(EventsGrid_->GetError());
	if (LayoutFailed_)
		Error(L"Designer layout unavailable. Use Retry Preview.");
	for (const auto Source : DeferredSources)
	{
		auto& Record = DeferredFailures_[DeferredSourceDescription(Source).Index];
		if (!Record.Active)
			continue;
		// A successful retry can finish while this presentation is being prepared.
		if (!StatusSourceUnavailable(Source))
		{
			Record.Active = false;
			continue;
		}
		Error(std::wstring(DeferredSourceDescription(Source).Name) + L": " + ExceptionText(Record.Error));
	}
	if (Result.Kind == TStatusKind::Error)
	{
		if (!ArmedClass_.empty())
		{
			const auto& Entry = ComponentCatalog_.Find(ArmedClass_);
			Result.Text += L"\n" + Entry.DisplayName + L" armed.";
			if (Entry.IsVisual() && (!Preview_ || !Canvas_->IsViewActive()))
				Result.Text += L" Placement waits for the preview; use Retry Preview or F5.";
		}
		return Result;
	}
	const auto Context = StatusContext();
	if (StatusNotice_ && StatusNotice_->Context != Context)
		StatusNotice_.reset();
	if (ModalCommandDepth_ || GetDialogActive() || QuestionPhase_ == TQuestionPhase::Showing)
	{
		Result.Text = L"An editor or question is open.";
		return Result;
	}
	if (StatusNotice_)
	{
		Result.Text = StatusNotice_->Text;
		Result.Kind = StatusNotice_->Kind;
		return Result;
	}
	if (!ArmedClass_.empty())
	{
		const auto& Entry = ComponentCatalog_.Find(ArmedClass_);
		Result.Text = Entry.DisplayName + L" armed. ";
		Result.Text += Entry.IsVisual() && (!Preview_ || !Canvas_->IsViewActive()) ? L"Placement waits for the preview; use Retry Preview or F5."
			: Entry.IsVisual()                                                     ? L"Click a container."
																				   : L"Click a container or the component tray.";
	}
	else if (!IsModule() && (!Preview_ || !Canvas_->IsViewActive()))
		Result.Text = L"Preview unavailable; use Retry Preview or F5.";
	else if (Session_->GetSelection().empty())
		Result.Text = L"No selection. Choose a component or a toolbox item.";
	else if (Session_->GetSelection().size() > 1)
		Result.Text = std::to_wstring(Session_->GetSelection().size()) + L" components selected.";
	else
	{
		const auto& Selected = Node(Session_->GetSnapshot().GetDocument(), Session_->GetSelection().back());
		Result.Text = Wide(Selected.Name) + (Selected.Opaque ? L" is unavailable; its preserved data is read-only." : L" selected.");
	}
	return Result;
}

std::wstring TDesignerShell::SelectionGeometry() const
{
	if (Session_->GetSelection().size() != 1)
		return {};
	const auto& Selected = Node(Session_->GetSnapshot().GetDocument(), Session_->GetSelection().front());
	if (Selected.Opaque || !HasActualPreview(Selected.Id))
		return L"Unavailable";
	if (&PreviewOriginal_.GetDocument() != &Session_->GetSnapshot().GetDocument())
		return L"Unavailable";
	const auto& Type = Detail::RequireEditingClass(Catalog_, Selected, "display geometry");
	if (!Type.GetVisualCapabilities().Visual)
		return L"Nonvisual";
	if (!Canvas_->IsViewActive() || LayoutFailed_ || LayoutPending_ || !PreviewError_.empty())
		return L"Unavailable";
	const auto Control = Preview_.GetReference<TControl>(Selected.Id);
	const auto* Window = Detail::TControlAccess::Window(*Control.Get());
	if (Window && !Window->HandleAllocated())
		return L"Unavailable";
	const auto Assigned = *Control.Get()->GetNativeBounds();
	const auto Text = [](std::int32_t X, std::int32_t Y, std::int32_t Width, std::int32_t Height)
	{
		return std::to_wstring(X) + L", " + std::to_wstring(Y) + L"  " + std::to_wstring(Width) + L" \u00d7 " + std::to_wstring(Height);
	};
	if (Type.FindProperty("Geometry"))
	{
		// A form shows its desktop position and client size, as authored.
		const auto Geometry = std::get<TControlGeometry>(Value(Selected, Type, "Geometry"));
		if (const auto* Form = std::get_if<TFormGeometry>(&Geometry))
			return Text(Form->DesktopPosition.X, Form->DesktopPosition.Y, Form->ClientSize.Width, Form->ClientSize.Height);
	}
	// Controls show the position and size their parent assigned, in logical units.
	const auto Dpi = Canvas_->GetWindowDpi().value();
	const auto Position = PixelsToLogical(TPixelPoint{ Assigned.Left, Assigned.Top }, Dpi);
	const auto Size = PixelsToLogical(TPixelSize{ Assigned.Width, Assigned.Height }, Dpi);
	return Text(Position.X, Position.Y, Size.Width, Size.Height);
}

void TDesignerShell::MeasureStatusBarPanels(std::array<TStatusBarPanel, 4>& Panels)
{
	const auto Window = StatusBar_->GetHandle();
	if (!Window)
		return;
	const auto Dpi = *StatusBar_->GetWindowDpi();
	RECT Client{};
	if (!GetClientRect(Window, &Client))
		throw std::system_error(GetLastError(), std::system_category(), "Status client bounds");
	const auto Dc = GetDC(Window);
	if (!Dc)
		throw std::system_error(GetLastError(), std::system_category(), "Status text DC");

	struct TRelease
	{
		HWND Window;
		HDC Dc;
		HGDIOBJ Previous = nullptr;

		~TRelease()
		{
			if (Previous)
			{
				const auto Restored = SelectObject(Dc, Previous);
				if (!Restored || Restored == HGDI_ERROR)
					std::terminate();
			}
			if (!ReleaseDC(Window, Dc))
				std::terminate();
		}
	} Release{ Window, Dc };

	const auto NativeFont = reinterpret_cast<HFONT>(SendMessageW(Window, WM_GETFONT, 0, 0));
	if (!NativeFont)
		throw std::runtime_error("Status native font is unavailable.");
	const auto Previous = SelectObject(Dc, NativeFont);
	if (!Previous || Previous == HGDI_ERROR)
		throw std::runtime_error("Status native font selection failed.");
	Release.Previous = Previous;
	const auto TextWidth = [&](const TStatusBarPanel& Panel)
	{
		SIZE Size{};
		if (!GetTextExtentPoint32W(Dc, Panel.Text.data(), static_cast<int>(Panel.Text.size()), &Size))
			throw std::system_error(GetLastError(), std::system_category(), "Status text measurement");
		return PixelsToLogical(TPixelSize{ static_cast<int>(Size.cx), 0 }, Dpi).Width + 20;
	};
	const int Available = PixelsToLogical(TPixelSize{ static_cast<int>(Client.right - Client.left), 0 }, Dpi).Width;
	const int Reserve = std::min(140, Available / 4), Leading = Available - Reserve;
	Panels[2].Width = std::min(std::max(90, TextWidth(Panels[2])), Leading / 2);
	Panels[0].Width = std::min(std::max(100, TextWidth(Panels[0])), (Leading - Panels[2].Width) / 2);
	Panels[1].Width = std::min(std::max(100, TextWidth(Panels[1])), Leading - Panels[2].Width - Panels[0].Width);
	Panels[3].Width = -1;
}

void TDesignerShell::Status(std::wstring_view Message, TStatusKind Kind, TStatusSource Source)
{
	StatusSource_ = Source;
	if (Source == TStatusSource::General)
		StatusNotice_ = TStatusNotice{ std::wstring(Message), StatusContext(), Kind };
	StatusDirty_ = true;
	if (!Busy_ && !CompletingCommands_ && !CommandCompletionDepth_)
		RenderStatus();
}

void TDesignerShell::RenderStatus()
{
	RefreshStatusSources();
	if (!StatusDirty_ && !SelectionStatusDirty_ && !HotStatusDirty_)
		return;
	const bool Selection = std::exchange(SelectionStatusDirty_, false);
	StatusDirty_ = false;
	HotStatusDirty_ = false;

	struct TRestore
	{
		TComponentRef<TDesignerShell> Shell;
		bool Selection, Complete = false;

		~TRestore()
		{
			if (!Complete)
				if (auto* S = Shell.Get())
				{
					S->StatusDirty_ = true;
					S->SelectionStatusDirty_ |= Selection;
				}
		}
	} Restore{ Self_, Selection };

	if (Selection)
		PrepareDeferredSite(TDeferredPreparationSite::SelectionStatus);
	auto Presentation = ResolveStatus();
	StatusKind_ = Presentation.Kind;
	StatusMessage_ = std::move(Presentation.Text);
	auto StatusHint = StatusMessage_;
	if (StatusKind_ != TStatusKind::Error && !ModalCommandDepth_ && QuestionPhase_ != TQuestionPhase::Showing)
		if (auto Hot = Toolbar_->GetHotItem(); Hot && *Hot < Toolbar_->GetItemCount())
			if (auto Action = Toolbar_->GetItem(*Hot).GetAction())
				StatusHint = Action.Get()->GetHint();
	for (auto& Character : StatusHint)
		if (Character == L'\r' || Character == L'\n')
			Character = L' ';
	const auto Snapshot = Session_->GetSnapshot();
	const auto& Root = Node(Snapshot.GetDocument(), Snapshot.GetDocument().GetData().Root);
	auto Document = Wide(Root.Name) + (Session_->IsContentModified() ? L" — modified" : L" — saved");
	Document += SavedPath_.empty() ? L" — [unsaved]" : L" — " + SavedPath_.filename().native();
	std::wstring Identity = L"No selection";
	const auto Selected = Session_->GetSelection();
	if (Selected.size() > 1)
		Identity = std::to_wstring(Selected.size()) + L" components selected";
	else if (!Selected.empty())
	{
		const auto& Component = Node(Snapshot.GetDocument(), Selected.front());
		Identity = Wide(Component.Name) + L" : " + ComponentCatalog_.NodeDisplayName(Component);
	}
	std::array Panels{ TStatusBarPanel{ Document, 0 }, TStatusBarPanel{ Identity, 0 }, TStatusBarPanel{ SelectionGeometry(), 0 },
		TStatusBarPanel{ StatusHint, -1, StatusKind_ == TStatusKind::Error ? TStatusBarPanelKind::Error : TStatusBarPanelKind::Information } };
	MeasureStatusBarPanels(Panels);
	StatusBar_->SetPanels(Panels);
	CheckLive();
	Restore.Complete = true;
}
