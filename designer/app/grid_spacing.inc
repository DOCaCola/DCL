namespace
{
	constexpr UINT GridSpacingOpened = WM_APP + 0xDF9;
	constexpr UINT_PTR GridSpacingObserver = 0xDCF9;
}

void TDesignerShell::ApplyGridSettings(const TDesignerGridSettings& Settings)
{
	(void)TGeometryGrid(Settings.SnapToGrid, Settings.Spacing);
	if (Settings == TDesignerGridSettings{ SnapToGrid_, ShowGrid_, GridSpacing_ })
		return;
	auto Prepared = Canvas_->PrepareGridView(TDesignGrid(Settings.ShowGrid, Settings.Spacing));
	GridSettings_->Save(Settings);
	CheckLive();
	CancelGesture();
	if (!Prepared.IsCurrent())
		throw std::logic_error("Grid presentation changed during settings save.");
	Prepared.Apply();
	SnapToGrid_ = Settings.SnapToGrid;
	ShowGrid_ = Settings.ShowGrid;
	GridSpacing_ = Settings.Spacing;
	RestorePending_ = true;
	Status(L"Grid view settings saved.");
}

void TDesignerShell::OpenGridSpacing()
{
	auto Dialog = MakeComponent<TGridSpacingDialog>(TConstructionContext(GetContext()), *this);
	TModalCommandScope Modal(*this);
	const auto Result = Dialog->Execute(IsWindowVisible(GetHandle()) ? SW_SHOWNORMAL : SW_HIDE);
	CheckLive();
	Status(Result == TModalResult::Accepted ? L"Grid spacing saved." : L"Grid spacing unchanged.");
}

TGridSpacingDialog::TGridSpacingDialog(TConstructionKey Key, TDesignerShell& Shell)
	: TForm(Key)
	, Shell_(Shell)
{
	Name = "GridSpacingDialog";
	Caption = L"Grid Spacing";
	SetGeometry(TFormGeometry{ { 0, 0 }, { 360, 180 } });
	MinWidth = 320;
	MinHeight = 180;
	Label_ = &Create<TLabel>();
	Label_->Parent = this;
	Label_->Caption = L"Spacing in logical units (1–256), for both axes:";
	Spacing_ = &Create<TTextEdit>();
	Spacing_->Name = "GridSpacingValue";
	Spacing_->Parent = this;
	Spacing_->Text = std::to_wstring(Shell.GridSpacing_);
	Status_ = &Create<TLabel>();
	Status_->Name = "GridSpacingStatus";
	Status_->Parent = this;
	Ok_ = &Create<TButton>();
	Ok_->Name = "GridSpacingOK";
	Ok_->Parent = this;
	Ok_->Caption = L"OK";
	Ok_->ControlId = IDOK;
	Cancel_ = &Create<TButton>();
	Cancel_->Name = "GridSpacingCancel";
	Cancel_->Parent = this;
	Cancel_->Caption = L"Cancel";
	Cancel_->ControlId = IDCANCEL;
	Ok_->GetOnClick().BindRuntime(*this,
		[this](TComponent&)
		{
			Detail::FrameworkCallback(
				[&]
				{
					Accept();
				});
		});
	Cancel_->GetOnClick().BindRuntime(*this,
		[this](TComponent&)
		{
			FinishModal(TModalResult::Cancelled);
		});
}

void TGridSpacingDialog::Resize(TPixelSize ClientPixels)
{
	const auto Client = PixelsToLogical(ClientPixels, *GetWindowDpi());
	Label_->SetGeometry(TChildGeometry{ { 12, 12 }, std::max(0, Client.Width - 24), 22 });
	Spacing_->SetGeometry(TChildGeometry{ { 12, 40 }, 100, 24 });
	Status_->SetGeometry(TChildGeometry{ { 12, 70 }, std::max(0, Client.Width - 24), 30 });
	Ok_->SetGeometry(TChildGeometry{ { std::max(12, Client.Width - 184), std::max(108, Client.Height - 40) }, 80, 28 });
	Cancel_->SetGeometry(TChildGeometry{ { std::max(100, Client.Width - 96), std::max(108, Client.Height - 40) }, 84, 28 });
}

void TGridSpacingDialog::Accept()
{
	if (!Shell_)
	{
		FinishModal(TModalResult::Aborted);
		return;
	}
	const auto Text = Utf8(Spacing_->GetText());
	int Value = 0;
	const auto [End, Error] = std::from_chars(Text.data(), Text.data() + Text.size(), Value);
	if (Error != std::errc{} || End != Text.data() + Text.size() || Value < 1 || Value > 256)
	{
		Status_->Caption = L"Enter a whole number from 1 to 256.";
		return;
	}
	try
	{
		Shell_.Get()->ApplyGridSettings({ Shell_.Get()->SnapToGrid_, Shell_.Get()->ShowGrid_, Value });
		FinishModal(TModalResult::Accepted);
	}
	catch (const std::bad_alloc&)
	{
		throw;
	}
	catch (const std::exception&)
	{
		Status_->Caption = ErrorText(std::current_exception());
	}
}

LRESULT CALLBACK TGridSpacingDialog::Message(HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR Id, DWORD_PTR Data) noexcept
{
	auto& Dialog = *reinterpret_cast<TGridSpacingDialog*>(Data);
	const TComponentRef<TGridSpacingDialog> Self(Dialog);
	TDispatchScope Dispatch(Dialog.GetContext());
	if (M == WM_CLOSE)
	{
		Dialog.FinishModal(TModalResult::Cancelled);
		return 0;
	}
	if (M == WM_NCDESTROY)
		RemoveWindowSubclass(W, Message, Id);
	if (M == GridSpacingOpened)
	{
		try
		{
			if (auto* Shell = Dialog.Shell_.Get())
				if (auto Actor = std::exchange(Shell->GridSpacingOpened_, nullptr))
					Actor(Dialog);
		}
		catch (...)
		{
			if (Self)
			{
				Dialog.ActorError_ = std::current_exception();
				if (Dialog.GetDialogActive())
					Dialog.FinishModal(TModalResult::Aborted);
			}
		}
		return 0;
	}
	return DefSubclassProc(W, M, A, B);
}

TModalResult TGridSpacingDialog::Execute(int Show)
{
	if (!Shell_)
		return TModalResult::Aborted;
	SetWindowOwner(TComponentRef<TForm>(*Shell_.Get()));
	SetBorderStyle(TFormBorderStyle::Dialog);
	SetPlacement(TFormPlacement::CenterOwner);
	SetDefaultButton(TComponentRef<TButton>(*Ok_));
	SetCancelButton(TComponentRef<TButton>(*Cancel_));
	Visible = false;
	Realize();
	Detail::PlaceEditorInOwnerWorkArea(*this);
	if (!SetWindowSubclass(GetHandle(), Message, GridSpacingObserver, reinterpret_cast<DWORD_PTR>(this)))
		throw std::system_error(GetLastError(), std::system_category(), "Grid spacing association");
	if (Shell_.Get()->GridSpacingOpened_ && !PostMessageW(GetHandle(), GridSpacingOpened, 0, 0))
		throw std::system_error(GetLastError(), std::system_category(), "Grid spacing actor delivery");
	const auto Result = ShowModal(*Shell_.Get(), Show);
	if (ActorError_)
		std::rethrow_exception(ActorError_);
	return Result;
}
