namespace
{
	struct TDeferredSourceDescription
	{
		std::size_t Index;
		std::wstring_view Name;
	};

	constexpr std::array DeferredSources{ TDeferredFailureSource::CommandViews, TDeferredFailureSource::Accelerators, TDeferredFailureSource::Menus,
		TDeferredFailureSource::ToolBars, TDeferredFailureSource::Buttons, TDeferredFailureSource::ControlViews, TDeferredFailureSource::Status,
		TDeferredFailureSource::Adornments, TDeferredFailureSource::Layout, TDeferredFailureSource::EditorPreview,
		TDeferredFailureSource::Continuations };

	TDeferredSourceDescription DeferredSourceDescription(TDeferredFailureSource Source) noexcept
	{
		switch (Source)
		{
			case TDeferredFailureSource::CommandViews:
				return { 0, L"Commands" };
			case TDeferredFailureSource::Accelerators:
				return { 1, L"Keyboard shortcuts" };
			case TDeferredFailureSource::Menus:
				return { 2, L"Menus" };
			case TDeferredFailureSource::ToolBars:
				return { 3, L"Toolbars" };
			case TDeferredFailureSource::Buttons:
				return { 4, L"Buttons" };
			case TDeferredFailureSource::ControlViews:
				return { 5, L"Controls" };
			case TDeferredFailureSource::Status:
				return { 6, L"Status" };
			case TDeferredFailureSource::Adornments:
				return { 7, L"Selection display" };
			case TDeferredFailureSource::Layout:
				return { 8, L"Layout" };
			case TDeferredFailureSource::EditorPreview:
				return { 9, L"Editor preview" };
			case TDeferredFailureSource::Continuations:
				return { 10, L"Pending editor or question" };
		}
		std::terminate();
	}
}

void TDesignerShell::PrepareDeferredSite(TDeferredPreparationSite Site) noexcept
{
	if (!DeferredPreparation_)
		return;
	switch (Site)
	{
		case TDeferredPreparationSite::SelectionStatus:
		case TDeferredPreparationSite::Question:
		case TDeferredPreparationSite::ImageEditor:
		case TDeferredPreparationSite::FailureOutput:
		{
			if (DeferredPreparation_->Site != Site)
				return;
			const auto Hook = DeferredPreparation_->Hook;
			DeferredPreparation_.reset();
			DeferredPreparationConsumed_ = Site;
			++DeferredPreparationConsumptions_;
			Hook();
			return;
		}
	}
	std::terminate();
}

template<class F>
bool TDesignerShell::DeferredProjection(TDeferredFailureSource Source, F&& Work) noexcept
{
	Detail::TProjectionFailureScope Projection(Source);
	try
	{
		std::forward<F>(Work)();
		return true;
	}
	catch (const TObsolete&)
	{
		return false;
	}
	catch (...)
	{
		if (Self_)
			Detail::TFormAccess::ReportDeferred(*this, std::current_exception(), Detail::TProjectionFailureScope::CurrentSource(Source));
		return false;
	}
}

void TDesignerShell::ReceiveDeferredFailure(std::exception_ptr Error, TDeferredFailureSource Source) noexcept
{
	auto& Record = DeferredFailures_[DeferredSourceDescription(Source).Index];
	if (!Record.Pending)
		Record.Error = std::move(Error);
	Record.Pending = true;
	if (Record.Repeats != UINT64_MAX)
		++Record.Repeats;
	Record.Active = true;
	Record.Session = SessionSerial_;
	Record.Question = QuestionSerial_;
	Record.ImageEditor = ImageEditorSerial_;
	DeferredOutputDirty_ = true;
	StatusDirty_ = true;
}

bool TDesignerShell::DeferredRecoveryMessage(HWND, UINT Message) noexcept
{
	return Message != RestoreAdornmentMessage && Message != ModelErrorMessage && Message != QuestionMessage && Message != ImageEditorMessage &&
		Message != QueryCommandReady && Message != QueryToolbarCommandId && Message != QueryControlWindow && Message != QueryWidgetWindow &&
		Message != QueryPaneWindow && Message != QuerySplitterWindow;
}

void TDesignerShell::InstallDeferredFailureHandler(TApplication& Application)
{
	Application.GetOnDeferredFailure().Bind<&TDesignerShell::ReceiveDeferredFailure>(*this);
	Detail::TFormAccess::ConfigureDeferred(
		*this,
		+[](TForm& Form) noexcept
		{
			static_cast<TDesignerShell&>(Form).RecoverDeferredViews();
		},
		DeferredRecoveryMessage);
}

std::wstring TDesignerShell::DeferredFailureText() const
{
	std::wstring Text;
	for (const auto Source : DeferredSources)
	{
		const auto Description = DeferredSourceDescription(Source);
		const auto& Record = DeferredFailures_[Description.Index];
		if (!Record.Error)
			continue;
		if (!Text.empty())
			Text += L"\n";
		Text += Description.Name;
		Text += L": ";
		try
		{
			Text += ErrorText(Record.Error);
		}
		catch (...)
		{
			Text += L"View update failed.";
		}
		if (Record.Repeats > 1)
			Text += L" (" + std::to_wstring(Record.Repeats) + L" occurrences)";
	}
	return Text;
}

void TDesignerShell::RenderDeferredFailures()
{
	std::array<bool, 11> Consumed{};
	for (std::size_t I = 0; I < DeferredFailures_.size(); ++I)
		Consumed[I] = std::exchange(DeferredFailures_[I].Pending, false);

	struct TRestore
	{
		decltype(DeferredFailures_)& Records;
		const decltype(Consumed)& Pending;
		bool& Dirty;
		bool Complete = false;

		~TRestore()
		{
			if (Complete)
				return;
			for (std::size_t I = 0; I < Records.size(); ++I)
				if (Pending[I])
				{
					Records[I].Pending = true;
					Dirty = true;
				}
		}
	} Restore{ DeferredFailures_, Consumed, DeferredOutputDirty_ };

	PrepareDeferredSite(TDeferredPreparationSite::FailureOutput);
	StatusDirty_ = true;
	RenderStatus();
	DeferredOutputDirty_ = std::any_of(DeferredFailures_.begin(), DeferredFailures_.end(),
		[](const auto& R)
		{
			return R.Pending;
		});
	Restore.Complete = true;
}

void TDesignerShell::RecoverDeferredViews() noexcept
{
	if (RecoveringDeferred_ || Busy_ || NativeAdornmentWork_ || !Self_ || !HandleAllocated())
		return;
	RecoveringDeferred_ = true;

	struct TRecovery
	{
		TComponentRef<TDesignerShell> Self;

		~TRecovery()
		{
			if (Self)
				Self.Get()->RecoveringDeferred_ = false;
		}
	} Recovery{ Self_ };

	QuestionRetryBlocked_ = false;
	ImageEditorRetryBlocked_ = false;
	if (ModelContentPending_ || ModelSelectionPending_)
		try
		{
			FlushModelChanges();
		}
		catch (...)
		{
			ProjectionFailure(std::current_exception());
		}
	if (LayoutFailed_)
		DeferredProjection(TDeferredFailureSource::Layout,
			[&]
			{
				CoordinateLayout();
			});
	if (LayoutPending_)
		DeferredProjection(TDeferredFailureSource::Layout,
			[&]
			{
				SettleLayout();
			});
	if (RestorePending_)
		DeferredProjection(TDeferredFailureSource::Adornments,
			[&]
			{
				DrainAdornment();
			});
	if (SelectionStatusDirty_)
		DeferredProjection(TDeferredFailureSource::Status,
			[&]
			{
				UpdateSelectionStatus();
			});
	if (ModelError_)
		DeferredProjection(TDeferredFailureSource::Status,
			[&]
			{
				ShowModelError();
			});
	if (DescriptionDirty_)
		DeferredProjection(TDeferredFailureSource::Status,
			[&]
			{
				DescribeProperty();
			});
	DeferredProjection(TDeferredFailureSource::Continuations,
		[&]
		{
			ScheduleQuestion();
			ScheduleImageEditor();
		});
	if (DeferredOutputDirty_)
		DeferredProjection(TDeferredFailureSource::Status,
			[&]
			{
				RenderDeferredFailures();
			});
	else
		DeferredProjection(TDeferredFailureSource::Status,
			[&]
			{
				RenderStatus();
			});
}
