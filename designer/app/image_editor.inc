void TDesignerShell::QueueImageEditor(std::string_view Id)
{
	if (!Session_ || Session_->GetSelection().size() != 1 || Session_->GetSelection().front() != Id)
		return;
	const auto Snapshot = Session_->GetSnapshot();
	if (Node(Snapshot.GetDocument(), Id).Class != "TImageList")
		return;
	auto Prepared = TImageEditorRequest{ std::string(Id), SessionSerial_, Snapshot };
	static_assert(std::is_nothrow_move_assignable_v<TImageEditorRequest>);
	Advance(ImageEditorSerial_);
	ImageEditorRequest_ = std::move(Prepared);
	ImageEditorQueued_ = false;
	ImageEditorRetryBlocked_ = false;
	ScheduleImageEditor();
}

void TDesignerShell::ScheduleImageEditor()
{
	if (!ImageEditorRequest_ || ImageEditorQueued_ || ImageEditorRetryBlocked_ || ImageEditorPreparing_ || Busy_ || NativeAdornmentWork_ || !Self_ ||
		!HandleAllocated() || GetNativePopupActive() || GetDialogActive())
		return;
	if (!PostMessageW(GetHandle(), ImageEditorMessage, static_cast<WPARAM>(ImageEditorSerial_), 0))
		throw std::system_error(GetLastError(), std::system_category(), "Image editor continuation");
	ImageEditorQueued_ = true;
}

void TDesignerShell::ShowImageEditor(std::uint64_t Serial)
{
	TCommandScope Completion(*this);
	if (Serial != ImageEditorSerial_ || !ImageEditorRequest_)
		return;
	if (Busy_ || GetNativePopupActive() || GetDialogActive())
	{
		ScheduleImageEditor();
		return;
	}
	try
	{
		PrepareDeferredSite(TDeferredPreparationSite::ImageEditor);
		const auto Self = Self_;
		const auto Request = *ImageEditorRequest_;
		const auto Stale = [&]
		{
			ImageEditorRequest_.reset();
		};
		if (!Session_ || SessionSerial_ != Request.Session || Session_->GetSelection().size() != 1 || Session_->GetSelection().front() != Request.Id)
		{
			Stale();
			return;
		}
		const auto Current = Session_->GetSnapshot();
		if (!ImageProfileEqual(Request.Snapshot.GetDocument(), Current.GetDocument(), Request.Id, ComponentCatalog_) ||
			!ImageReferencesEqual(Request.Snapshot.GetDocument(), Current.GetDocument(), Request.Id, ComponentCatalog_))
		{
			Stale();
			return;
		}
		if (!AcceptPendingProperty())
		{
			Stale();
			return;
		}
		if (!Self || Serial != ImageEditorSerial_ || !ImageEditorRequest_)
			return;
		ImageEditorPreparing_ = true;

		struct TPreparation
		{
			TComponentRef<TDesignerShell> Self;

			~TPreparation()
			{
				if (Self)
					Self.Get()->ImageEditorPreparing_ = false;
			}
		} Preparation{ Self };

		struct THandoff
		{
			TComponentRef<TDesignerShell> Shell;
			std::uint64_t Serial;
		};

		THandoff State{ Self, Serial };
		Detail::TDialogHandoffScope Handoff(
			*this,
			+[](void* Data) noexcept
			{
				auto& S = *static_cast<THandoff*>(Data);
				if (S.Shell && S.Shell.Get()->ImageEditorSerial_ == S.Serial)
					S.Shell.Get()->ImageEditorRequest_.reset();
			},
			&State);
		try
		{
			FocusProperties();
			if (!PropertiesGrid_->SelectRow("property:Images") || !PropertiesGrid_->BeginEdit())
				throw std::runtime_error("Image editor view is unavailable; use Retry Preview.");
		}
		catch (...)
		{
			const auto Error = std::current_exception();
			if (Self && Serial == ImageEditorSerial_ && !Handoff.Entered())
			{
				ImageEditorRetryBlocked_ = true;
				try
				{
					PropertiesGrid_->CancelEdit();
				}
				catch (...)
				{
					Detail::TFormAccess::ReportDeferred(*this, std::current_exception(), TDeferredFailureSource::EditorPreview);
				}
			}
			std::rethrow_exception(Error);
		}
	}
	catch (...)
	{
		if (Self_ && ImageEditorRequest_ && Serial == ImageEditorSerial_)
			ImageEditorRetryBlocked_ = true;
		throw;
	}
}

bool TDesignerShell::OpenEditorContext(HWND Source, POINT Point)
{
	if (!Session_ || Busy_ || NativeAdornmentWork_ || GetNativePopupActive() || GetDialogActive())
		return false;
	std::string Id;
	if (Source == Tray_->GetHandle())
	{
		if (Point.x == -1 && Point.y == -1)
			Id = Tray_->GetSelectedKey();
		else
		{
			auto Local = Point;
			if (!ScreenToClient(Source, &Local))
				throw std::system_error(GetLastError(), std::system_category(), "Image tray context coordinates");
			Id = Tray_->HitTest({ Local.x, Local.y });
		}
	}
	else if (Source == Components_->GetHandle())
	{
		auto Ref = Components_->GetSelectedNode();
		if (Point.x != -1 || Point.y != -1)
		{
			TVHITTESTINFO Hit{};
			Hit.pt = Point;
			if (!ScreenToClient(Source, &Hit.pt))
				throw std::system_error(GetLastError(), std::system_category(), "Image tree context coordinates");
			const auto Item = reinterpret_cast<HTREEITEM>(SendMessageW(Source, TVM_HITTEST, 0, reinterpret_cast<LPARAM>(&Hit)));
			if (!Item || !(Hit.flags & (TVHT_ONITEMLABEL | TVHT_ONITEMICON)))
				return false;
			Ref = {};
			TVITEMW Value{};
			Value.mask = TVIF_PARAM;
			Value.hItem = Item;
			if (!SendMessageW(Source, TVM_GETITEMW, 0, reinterpret_cast<LPARAM>(&Value)))
				throw std::runtime_error("Image tree context identity readback failed.");
			for (const auto& E : BrowserEntries_)
				if (E.Node.GetIdentity() == static_cast<TComponentId>(Value.lParam))
					Ref = E.Node;
		}
		for (const auto& E : BrowserEntries_)
			if (E.Node.GetIdentity() == Ref.GetIdentity())
			{
				Id = E.Id;
				break;
			}
	}
	else
		return false;
	if (Id.empty())
		return false;
	const auto& Class = Node(Session_->GetSnapshot().GetDocument(), Id).Class;
	const bool Tree = Class == "TTreeView" || Class == "TTreeNode";
	auto* Popup = Tree ? TreeEditorPopup_ : Class == "TOleContainer" ? OleEditorPopup_ : Class == "TImageList" ? ImageEditorPopup_ : nullptr;
	if (!Popup)
		return false;
	TCommandScope Completion(*this);
	{
		TWork Work(*this);
		if (!RequestSelection(Id))
			return true;
	}
	if (Point.x == -1 && Point.y == -1)
	{
		RECT R{};
		if (!GetWindowRect(Source, &R))
			throw std::system_error(GetLastError(), std::system_category(), "Image context bounds");
		Point = { R.left + 12, R.top + 12 };
	}
	Popup->Popup(*this, TPixelPoint{ Point.x, Point.y });
	return true;
}
