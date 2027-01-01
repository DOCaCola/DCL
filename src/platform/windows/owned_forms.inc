// Runtime top-level endpoints and scoped native owner leases.
namespace Detail
{
#include "form_geometry_requests.inc"

	void TFormAccess::ReapplyGeometry(TForm& Form)
	{
		TDispatchScope Scope(Form.GetContext());
		Form.CheckMutable();
		Form.CheckRealizationReady();
		TLayoutAccess::CompleteGeometry(Form, Form.GeometryRevision_);
	}

	TFormAccess::TClientFrameUpdate::TClientFrameUpdate(TForm& Form)
		: Dispatch_(Form.GetContext())
		, Form_(&Form)
		, Target_(Form)
		, Window_(Form.Handle_)
		, Generation_(Form.NativeGeneration_)
	{
		++Form.Suppressed_;
	}

	TFormAccess::TClientFrameUpdate::~TClientFrameUpdate() noexcept
	{
		if (Form_)
			--Form_->Suppressed_;
	}

	void TFormAccess::TClientFrameUpdate::Complete(TPreserve Preserve)
	{
		if (Target_ && Target_.Get()->Handle_ == Window_ && Target_.Get()->NativeGeneration_ == Generation_)
		{
			if (Preserve == TPreserve::ClientSize)
				CorrectClientSize(*Form_);
			else if (!IsIconic(Window_) && !IsZoomed(Window_))
				CaptureNativeGeometry(*Form_, false, true);
		}
		auto* Form = std::exchange(Form_, nullptr);
		--Form->Suppressed_;
		if (Target_ && Form->Handle_ == Window_ && Form->NativeGeneration_ == Generation_ && !Form->Suppressed_ && !PresentationDeliveryHeld(*Form))
			if (TLayoutAccess::DeliverSize(TLayoutAccess::Basis(*Form), true) && Preserve == TPreserve::WindowBounds)
				TLayoutAccess::Drain(*Form->Session_, TProjectionContext::Throwing);
	}

	// A form client includes its scroll bar area, so a bar never changes the window size.
	BOOL TFormAccess::FormClientRect(HWND Window, RECT* Client)
	{
		if (!GetClientRect(Window, Client))
			return FALSE;
		const auto Area = TScrollingAccess::BarArea(Window, TDpi(GetDpiForWindow(Window)));
		Client->right += Area.Width;
		Client->bottom += Area.Height;
		return TRUE;
	}

	void TFormAccess::CorrectClientSize(TForm& Form)
	{
		const TComponentRef<TForm> Self(Form);
		const auto Window = Form.Handle_;
		if (IsIconic(Window) || IsZoomed(Window) || (Form.Endpoint_ && Form.Endpoint_->UserGeometryActive))
			return;
		const auto Geometry = std::get<TFormGeometry>(Form.GetGeometry());
		const auto GeometryRevision = Form.GeometryRevision_, NativeGeneration = Form.NativeGeneration_;
		const auto Scale = *Form.GetWindowDpi();
		const auto Desired = LogicalToPixels(TLayoutAccess::ConstrainedClient(Form, Geometry.ClientSize), Scale);
		RECT Client{}, Outer{};
		if (!FormClientRect(Window, &Client) || !GetWindowRect(Window, &Outer))
			NativeError("Form client frame measurement");
		const auto Width = static_cast<std::int64_t>(Outer.right) - Outer.left + Desired.Width - Client.right;
		const auto Height = static_cast<std::int64_t>(Outer.bottom) - Outer.top + Desired.Height - Client.bottom;
		if (Width < 0 || Height < 0 || Width > INT_MAX || Height > INT_MAX)
			throw std::out_of_range("Corrected form frame exceeds native extent range.");
		if (Client.right != Desired.Width || Client.bottom != Desired.Height)
		{
			const auto BeforeClient = Client, BeforeOuter = Outer;
			const auto Receipt =
				SetNativeBounds(Form, { 0, 0, static_cast<int>(Width), static_cast<int>(Height) }, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
			if (!Self || Form.Handle_ != Window)
				throw std::logic_error("Form frame projection was superseded.");
			if (!FormClientRect(Window, &Client))
				NativeError("Corrected form client readback");
			// A new scale supersedes the correction and its geometry receipt.
			if (Form.GetWindowDpi() != Scale)
				return;
			if (Client.right != Desired.Width || Client.bottom != Desired.Height)
			{
				RECT ActualOuter{};
				if (!GetWindowRect(Window, &ActualOuter))
					NativeError("Corrected form outer readback");
				const bool OuterRead = true;
				const auto Dpi = GetDpiForWindow(Window);
				const TNativeGeometryIdentity Identity{ reinterpret_cast<std::uintptr_t>(Window), Form.NativeGeneration_,
					Form.NativePresentation_.GeometryRequestSerial, Form.GeometryRevision_, TDpi(Dpi) };
				const bool ReceiptCurrent = Receipt && Receipt->Identity == Identity;
				const bool Explained =
					FormClientSizeMatches(Desired, { Client.right, Client.bottom }, { static_cast<int>(Width), static_cast<int>(Height) },
						{ ActualOuter.right - ActualOuter.left, ActualOuter.bottom - ActualOuter.top }, Receipt, Identity);
				if (!Explained)
				{
					const auto Menu = GetMenu(Window);
					MENUBARINFO Bar{ sizeof(Bar) };
					const bool BarRead = GetMenuBarInfo(Window, OBJID_MENU, 0, &Bar) != FALSE;
					unsigned Rows = 0;
					const int Count = Menu ? GetMenuItemCount(Menu) : 0;
					for (int I = 0; I < Count; ++I)
					{
						RECT Item{};
						if (!GetMenuItemRect(Window, Menu, I, &Item))
							continue;
						bool New = true;
						for (int J = 0; J < I; ++J)
						{
							RECT Previous{};
							if (GetMenuItemRect(Window, Menu, J, &Previous) && Previous.top == Item.top)
							{
								New = false;
								break;
							}
						}
						if (New)
							++Rows;
					}
					MONITORINFO Monitor{ sizeof(Monitor) };
					const bool WorkRead = GetMonitorInfoW(MonitorFromWindow(Window, MONITOR_DEFAULTTONEAREST), &Monitor) != FALSE;
					char ReceiptText[128] = "absent";
					if (Receipt)
						std::snprintf(ReceiptText, sizeof(ReceiptText), "request:%llu requested:%d,%d accepted:%d,%d source:%s",
							Receipt->Identity.Request, Receipt->Requested.Width, Receipt->Requested.Height, Receipt->Accepted.Width,
							Receipt->Accepted.Height, Receipt->Source == TNativeGeometrySource::Entry ? "entry" : "default");
					const auto Name = Form.GetName();
					const auto Caption = Form.GetCaption();
					std::fprintf(stderr,
						"FORM_CLIENT_FRAME_FAILURE hwnd=%p name=%.*s caption=%.*ls dpi=%u desired=%d,%d requested_outer=%lld,%lld before_client=%ld,%ld,%ld,%ld before_outer=%ld,%ld,%ld,%ld actual_client=%ld,%ld,%ld,%ld actual_outer=%ld,%ld,%ld,%ld outer_read=%d style=%lx exstyle=%lx menu=%d menubar_read=%d menu_rows=%u menubar=%ld,%ld,%ld,%ld work_read=%d work=%ld,%ld,%ld,%ld normalization_current=%d normalization=%s geometry_revision_before=%llu geometry_revision_after=%llu native_generation_before=%llu native_generation_after=%llu\n",
						Window, static_cast<int>(Name.size()), Name.data(), static_cast<int>(Caption.size()), Caption.data(), Dpi, Desired.Width,
						Desired.Height, static_cast<long long>(Width), static_cast<long long>(Height), BeforeClient.left, BeforeClient.top,
						BeforeClient.right, BeforeClient.bottom, BeforeOuter.left, BeforeOuter.top, BeforeOuter.right, BeforeOuter.bottom,
						Client.left, Client.top, Client.right, Client.bottom, ActualOuter.left, ActualOuter.top, ActualOuter.right,
						ActualOuter.bottom, OuterRead, static_cast<unsigned long>(GetWindowLongPtrW(Window, GWL_STYLE)),
						static_cast<unsigned long>(GetWindowLongPtrW(Window, GWL_EXSTYLE)), Menu != nullptr, BarRead, Rows, Bar.rcBar.left,
						Bar.rcBar.top, Bar.rcBar.right, Bar.rcBar.bottom, WorkRead, Monitor.rcWork.left, Monitor.rcWork.top, Monitor.rcWork.right,
						Monitor.rcWork.bottom, ReceiptCurrent, ReceiptText, GeometryRevision, Form.GeometryRevision_, NativeGeneration,
						Form.NativeGeneration_);
					throw std::runtime_error("One measured frame correction did not produce the authored client size.");
				}
			}
		}
		Form.NativeBounds_ = *Form.GetNativeBounds();
	}

	bool TFormAccess::DeferRestoreGeometry(TForm& Form)
	{
		if (!Form.Endpoint_ || !Form.Handle_ || (!IsIconic(Form.Handle_) && !IsZoomed(Form.Handle_)))
			return false;
		Form.Endpoint_->RestoreGeometryPending = true;
		return true;
	}

	thread_local void (*ModalSetupHook)(TForm&) = nullptr;

	void TFormTestAccess::BeforeModalLoop(void (*Hook)(TForm&))
	{
		ModalSetupHook = Hook;
	}

	void TFormTestAccess::InvalidateCommandContext(TForm& Form)
	{
		Form.InvalidateCommandContext();
	}

	void TFormAccess::Report(TForm& F, std::exception_ptr E) noexcept
	{
		F.Session_->Report(E);
	}

	void TFormAccess::ReportDeferred(TForm& F, std::exception_ptr E, TDeferredFailureSource Source) noexcept
	{
		F.Session_->ReportDeferred(std::move(E), Source);
	}

	void TFormAccess::ConfigureDeferred(TForm& F, void (*Work)(TForm&) noexcept, bool (*Message)(HWND, UINT) noexcept)
	{
		F.Endpoint_->DeferredWork = Work;
		if (Message)
			F.Session_->DeferredRecoveryMessage = Message;
	}

	void TFormAccess::UpdateCommands(TForm& Form, TProjectionContext Context)
	{
		TProjectionFailureScope Projection(TDeferredFailureSource::CommandViews);
		const auto Commands = Form.Commands_;
		const auto Session = Form.Session_;
		try
		{
			TCallbackFailureScope Callbacks(Context);
			if (auto* Actions = Form.ActionList_.Get())
			{
				Actions->Invalidate();
				TCommandAccess::UpdateActions(*Actions, Context);
			}
			TCallbackFailureScope::Check();
		}
		catch (...)
		{
			TCommandAccess::ProjectionFailure(Commands, Session, std::current_exception(), Context);
			throw;
		}
	}

	void TFormAccess::UpdateCommandsNoThrow(TForm& Form) noexcept
	{
		try
		{
			UpdateCommands(Form, TProjectionContext::Reporting);
		}
		catch (...)
		{
		}
	}

	void TFormAccess::Initialize(TForm& Form, const std::shared_ptr<TNativeSession>& Session)
	{
		Form.Presentation_ = std::make_shared<TFormPresentation>(Form);
		std::erase_if(Session->Presentations,
			[](const auto& Weak)
			{
				return Weak.expired();
			});
		Session->Presentations.push_back(Form.Presentation_);
		if (Form.GetMode() != TCreationMode::Runtime)
			return;
		Form.Endpoint_ = std::make_shared<TFormEndpoint>(Form);
		Form.Endpoint_->Session = Session;
		TPumpRegistration Registration(*Session, Form.Endpoint_);
		Registration.Commit();
	}

	TForm* TFormAccess::Physical(const TWinControl& Control)
	{
		auto* Current = const_cast<TWinControl*>(&Control);
		while (Current)
		{
			if (auto* Form = Current->FormWindow())
				return Form;
			Current = Current->GetParent();
		}
		return nullptr;
	}

	TForm* TFormAccess::CommandRoot(TForm& Form)
	{
		auto* Current = &Form;
		while (Current && Current->UseOwnerCommands_)
			Current = Current->WindowOwner_.Get();
		return Current;
	}

	bool TFormAccess::InputHostEligible(const TForm& Form)
	{
		const auto State = Form.Endpoint_;
		if (!State || !State->Self || !State->Window || Form.Handle_ != State->Window || !Form.GetEnabled() || !IsWindowEnabled(State->Window))
			return false;
		const auto Session = State->Session.lock();
		if (!Session || Session->Error || (Session->RunningId && Session->Stopped))
			return false;
		if (Session->Modals.empty())
			return true;
		auto* Current = const_cast<TForm*>(&Form);
		const auto Active = Session->Modals.back()->Dialog;
		while (Current)
		{
			if (Current->Endpoint_ == Active)
				return true;
			Current = Current->WindowOwner_.Get();
		}
		return false;
	}

	bool TFormAccess::Eligible(const TForm& Form)
	{
		return InputHostEligible(Form) && PresentationInputReady(Form);
	}

	bool TFormAccess::Input(const TWinControl& Control)
	{
		auto* Form = Physical(Control);
		return Form && Eligible(*Form);
	}

	void TFormAccess::RememberFocus(TWinControl& Control, HWND Window)
	{
		if (auto* Form = Physical(Control); Form && Form->Endpoint_ && IsChild(Form->Handle_, Window))
			Form->Endpoint_->FocusSave = Window;
	}

	void TFormAccess::Focus(const TWinControl& Control, HWND Target)
	{
		const auto* Form = Physical(Control);
		if (Form && IsWindowVisible(Target) && GetAncestor(Target, GA_ROOT) == GetActiveWindow() && InputHostEligible(*Form))
		{
			if (GetFocus() != Target)
				NotePresentationInput(*const_cast<TWinControl*>(&Control));
			TNativeAccessibilityAccess::ObserveFocus("native-focus-call", Control, Target);
			SetFocus(Target);
		}
	}

	bool TFormAccess::ReverseTabEntry(const TWinControl& C)
	{
		return C.Session_->ReverseTabTarget == C.GetHandle();
	}

	HWND TFormAccess::NextTabStop(TWinControl& Root, HWND Focused, bool Reverse, const TWinControl* SkipSubtree)
	{
		struct TEntry
		{
			HWND Window;
			bool Stop;
		};

		std::vector<TEntry> Order;
		const auto Append = [&](auto& Visit, TWinControl& Parent) -> void
		{
			for (auto* Child : Parent.NativeState_->TabList)
			{
				if (Child == SkipSubtree)
				{
					Order.push_back({ Child->GetHandle(), false });
					continue;
				}
				if (!MnemonicEntry(*Child))
					continue;
				const HWND Window = Child->GetHandle();
				Order.push_back({ Window, (GetWindowLongPtrW(Window, GWL_STYLE) & WS_TABSTOP) != 0 });
				if (const auto Additional = Child->AdditionalTabStop())
					Order.push_back({ Additional, true });
				if (auto* Group = TCheckAccess::ChoiceGroup(*Child); Group)
				{
					for (auto Part : TCheckAccess::GroupParts(*Group))
					{
						const auto Item = TCheckAccess::GroupWindow(*Group, Part);
						if (!Item || !Item->Presented)
							continue;
						const auto Style = GetWindowLongPtrW(Item->Window, GWL_STYLE);
						Order.push_back({ Item->Window, (Style & (WS_DISABLED | WS_VISIBLE | WS_TABSTOP)) == (WS_VISIBLE | WS_TABSTOP) });
					}
				}
				Visit(Visit, *Child);
			}
		};
		Append(Append, Root);
		if (Order.empty())
			return nullptr;
		auto Position = Reverse ? Order.begin() : Order.end() - 1;
		for (auto W = Focused; W && W != Root.Handle_; W = ::GetParent(W))
		{
			const auto Found = std::ranges::find(Order, W, &TEntry::Window);
			if (Found != Order.end())
			{
				Position = Found;
				break;
			}
		}
		for (std::size_t I = 0; I < Order.size(); ++I)
		{
			if (Reverse)
				Position = (Position == Order.begin() ? Order.end() : Position) - 1;
			else if (++Position == Order.end())
				Position = Order.begin();
			if (Position->Stop)
				return Position->Window;
		}
		return nullptr;
	}

	bool TFormAccess::DefocusDisabled(TWinControl& Control)
	{
		const auto Window = Control.Handle_, Focused = GetFocus();
		if (Control.GetMode() != TCreationMode::Runtime || !Window || (Focused != Window && !IsChild(Window, Focused)))
			return true;
		auto* Form = Physical(Control);
		if (!Form || Form == &Control || !IsWindowVisible(Form->Handle_) || GetActiveWindow() != Form->Handle_ || !Input(*Form))
			return true;
		const TComponentRef<TWinControl> Source(Control);
		const TComponentRef<TForm> Root(*Form);
		const auto Native = Control.NativeGeneration_, Revision = Control.EnabledRevision_;
		const auto Meaning = Control.NativePopupGeneration();
		const auto ParentRevision = Control.ParentRevision_, RootNative = Form->NativeGeneration_;
		const auto InputGeneration = Form->Endpoint_->InputGeneration;
		const auto RootWindow = Form->Handle_;
		const auto EligibleTarget = [&](HWND Candidate) -> TWinControl*
		{
			if (Candidate == Window || IsChild(Window, Candidate) || !IsWindowVisible(Candidate) || !IsWindowEnabled(Candidate) ||
				GetAncestor(Candidate, GA_ROOT) != RootWindow)
				return nullptr;
			auto* Target = InputControl(Candidate);
			if (!Target || Physical(*Target) != Form || !Input(*Target) || !TCollectionAccess::InputActive(*Target))
				return nullptr;
			for (auto* Ancestor = static_cast<TControl*>(Target); Ancestor; Ancestor = Ancestor->GetParent())
				if (!Ancestor->GetEnabled() || !Ancestor->GetVisible())
					return nullptr;
			return Target;
		};
		auto Candidate = NextTabStop(*Form, Window, false, &Control);
		auto* Target = Candidate ? EligibleTarget(Candidate) : nullptr;
		if (!Target)
		{
			Target = Form;
			Candidate = RootWindow;
		}
		TAccessibilityAccess::Changed(Control, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::State } });
		NativeAccessibleDialogChanged(Control);
		Focus(*Target, Candidate);
		return Source && Root && Source.Get()->Handle_ == Window && Source.Get()->NativeGeneration_ == Native &&
			Source.Get()->EnabledRevision_ == Revision && Source.Get()->ParentRevision_ == ParentRevision &&
			Source.Get()->NativePopupGeneration() == Meaning && !Source.Get()->GetEnabled() && Root.Get()->Handle_ == RootWindow &&
			Root.Get()->NativeGeneration_ == RootNative && Root.Get()->Endpoint_->InputGeneration == InputGeneration &&
			Physical(*Source.Get()) == Root.Get();
	}

	bool TFormAccess::Leased(const TForm& Form)
	{
		for (const auto& Frame : Form.Session_->Modals)
			for (const auto& Lease : Frame->Leases)
				if (Lease.Endpoint == Form.Endpoint_ && Lease.Window == Form.Handle_ && Lease.Generation == Form.Endpoint_->Generation)
					return true;
		return false;
	}

	bool TFormAccess::CanConfigureAuthored(const TForm& Form)
	{
		if (Form.GetMode() == TCreationMode::Runtime && ((!Form.IsLoading() && !Form.IsApplicationReady()) || Form.Handle_ || Form.Creating_))
			return false;
		return std::none_of(Form.Session_->Modals.begin(), Form.Session_->Modals.end(),
			[&](const auto& Frame)
			{
				return Frame->Dialog == Form.Endpoint_;
			});
	}

	void TFormAccess::ConfigureAuthored(TForm& Form)
	{
		Form.CheckMutable();
		if (Form.GetMode() == TCreationMode::Runtime && ((!Form.IsLoading() && !Form.IsApplicationReady()) || Form.Handle_ || Form.Creating_))
			throw std::logic_error("Authored window configuration requires an unrealized Runtime form.");
		for (const auto& Frame : Form.Session_->Modals)
			if (Frame->Dialog == Form.Endpoint_)
				throw std::logic_error("A modal frame owns the form configuration.");
	}

	static bool ToolBorder(TFormBorderStyle Style)
	{
		return Style == TFormBorderStyle::ToolWindow || Style == TFormBorderStyle::SizeToolWindow;
	}

	static bool FocusableWindow(HWND Form, HWND Child)
	{
		if (!Child || Child == Form || !IsWindowVisible(Child))
			return false;
		while (Child && Child != Form && IsWindowEnabled(Child))
			Child = GetParent(Child);
		return Child == Form;
	}

	static bool ActiveChild(TForm& Form, TWinControl& Control)
	{
		return &Control != &Form && TFormAccess::Physical(Control) == &Form &&
			(Control.GetClassIdentity().GetTraits().TabStop || Control.GetTabStop());
	}

	static bool AvailableForFocus(TForm& Form, TWinControl& Control)
	{
		return !IsWindowVisible(Form.GetHandle()) || FocusableWindow(Form.GetHandle(), Control.GetHandle());
	}

	void TFormAccess::ValidateAuthored(TForm& Form, TAuthoredProperty Kind, const TPropertyValue& Value)
	{
		switch (Kind)
		{
			case TAuthoredProperty::FormStyle:
				if (std::get<std::int64_t>(Value) < 0 || std::get<std::int64_t>(Value) > 3)
					throw std::invalid_argument("Invalid FormStyle.");
				if (Form.Handle_ && static_cast<TFormStyle>(std::get<std::int64_t>(Value)) == TFormStyle::MDIChild &&
					Form.FormStyle_ != TFormStyle::MDIChild)
				{
					auto* Frame = MDIFrame(Form);
					if (!Frame || Frame == &Form || !Frame->Presentation_->MDIClient)
						throw std::invalid_argument("An MDI document needs a realized MDI frame.");
					ValidateMDIMenus(*Frame, Form);
				}
				break;
			case TAuthoredProperty::BorderIcons:
				if (std::get<std::int64_t>(Value) < 0 || std::get<std::int64_t>(Value) > 15)
					throw std::invalid_argument("Invalid BorderIcons.");
				break;
			case TAuthoredProperty::WindowState:
				if (std::get<std::int64_t>(Value) < 0 || std::get<std::int64_t>(Value) > 2)
					throw std::invalid_argument("Invalid WindowState.");
				break;
			case TAuthoredProperty::TileMode:
				if (std::get<std::int64_t>(Value) < 0 || std::get<std::int64_t>(Value) > 1)
					throw std::invalid_argument("Invalid TileMode.");
				break;
			case TAuthoredProperty::AlphaBlendValue:
				if (std::get<std::int64_t>(Value) < 0 || std::get<std::int64_t>(Value) > 255)
					throw std::invalid_argument("Invalid AlphaBlendValue.");
				break;
			case TAuthoredProperty::WindowMenu:
			{
				const auto Ref = std::get<TComponentRef<TComponent>>(Value);
				if (Ref.GetIdentity() && (!Ref || !Ref.Get()->GetClassIdentity().IsA(TMenuItem::StaticIdentity())))
					throw std::invalid_argument("WindowMenu requires a live menu item.");
				if (Ref)
				{
					Form.CheckRelationship(*Ref.Get());
					const auto& Item = static_cast<TMenuItem&>(*Ref.Get());
					if (Item.GetKind() != TMenuItemKind::Submenu || (Form.MainMenu_ && Item.GetOwner() != Form.MainMenu_.Get()))
						throw std::invalid_argument("WindowMenu must be a submenu of the form's main menu.");
				}
				break;
			}
			case TAuthoredProperty::BorderStyle:
			{
				const auto N = std::get<std::int64_t>(Value);
				if (N < 0 || N > 5)
					throw std::invalid_argument("Unknown form border style.");
				if (Form.UseOwnerCommands_ && !ToolBorder(static_cast<TFormBorderStyle>(N)))
					throw std::invalid_argument("Delegated commands require a tool window.");
				break;
			}
			case TAuthoredProperty::Placement:
			{
				const auto N = std::get<std::int64_t>(Value);
				if (N < 0 || N > 3)
					throw std::invalid_argument("Unknown form placement.");
				if (Form.Handle_ && Form.GetMode() == TCreationMode::Runtime && Form.FormStyle_ != TFormStyle::MDIChild &&
					static_cast<TFormPlacement>(N) == TFormPlacement::CenterOwner &&
					(!Form.WindowOwner_ || !Form.WindowOwner_.Get()->HandleAllocated()))
					throw std::invalid_argument("Centered placement requires a realized window owner.");
				break;
			}
			case TAuthoredProperty::ActiveControl:
			{
				const auto Target = StoredReferenceValue<TWinControl>(Value);
				if (!Target.GetIdentity())
					break;
				auto* Child = Target.Get();
				Form.CheckRelationship(*Child);
				if (Child->GetMode() != Form.GetMode() || !Child->IsConstructionComplete() || !ActiveChild(Form, *Child))
					throw std::invalid_argument("ActiveControl must be a focusable child of this form.");
				if (Form.Endpoint_ && Form.Endpoint_->Activated && !AvailableForFocus(Form, *Child))
					throw std::invalid_argument("ActiveControl is hidden or disabled.");
				break;
			}
			case TAuthoredProperty::DefaultButton:
			case TAuthoredProperty::CancelButton:
			{
				const auto& Ref = std::get<TComponentRef<TComponent>>(Value);
				auto* Button = Ref && Ref.Get()->GetClassIdentity().IsA(TButton::StaticIdentity()) ? static_cast<TButton*>(Ref.Get()) : nullptr;
				if (Ref.GetIdentity() && !Button)
					throw std::invalid_argument("Form command requires a live Button.");
				if (Button)
				{
					Form.CheckRelationship(*Button);
					if (Button->GetMode() != Form.GetMode() || !Button->IsConstructionComplete() || Physical(*Button) != &Form)
						throw std::invalid_argument("Form command button must belong to this visual form in the same creation mode.");
				}
				break;
			}
		}
	}

	void TFormAccess::PublishAuthored(TForm& Form, TAuthoredProperty Kind, const TPropertyValue& Value) noexcept
	{
		switch (Kind)
		{
			case TAuthoredProperty::FormStyle:
				Form.FormStyle_ = static_cast<TFormStyle>(std::get<std::int64_t>(Value));
				break;
			case TAuthoredProperty::BorderIcons:
				Form.BorderIcons_ = static_cast<TBorderIcons>(std::get<std::int64_t>(Value));
				break;
			case TAuthoredProperty::WindowState:
				Form.WindowState_ = static_cast<TWindowState>(std::get<std::int64_t>(Value));
				break;
			case TAuthoredProperty::TileMode:
				Form.TileMode_ = static_cast<TTileMode>(std::get<std::int64_t>(Value));
				break;
			case TAuthoredProperty::ShowInTaskbar:
				Form.ShowInTaskbar_ = std::get<bool>(Value);
				break;
			case TAuthoredProperty::AlphaBlend:
				Form.AlphaBlend_ = std::get<bool>(Value);
				break;
			case TAuthoredProperty::AlphaBlendValue:
				Form.AlphaBlendValue_ = std::get<std::int64_t>(Value);
				break;
			case TAuthoredProperty::TransparentColor:
				Form.TransparentColor_ = std::get<bool>(Value);
				break;
			case TAuthoredProperty::TransparentColorValue:
				Form.TransparentColorValue_ = std::get<TColorValue>(Value);
				break;
			case TAuthoredProperty::WindowMenu:
				Form.WindowMenu_ = std::get<TComponentRef<TComponent>>(Value)
					? TComponentRef<TMenuItem>(*static_cast<TMenuItem*>(std::get<TComponentRef<TComponent>>(Value).Get()))
					: TComponentRef<TMenuItem>{};
				break;
			case TAuthoredProperty::BorderStyle:
				Form.BorderStyle_ = static_cast<TFormBorderStyle>(std::get<std::int64_t>(Value));
				break;
			case TAuthoredProperty::Placement:
				Form.Placement_ = static_cast<TFormPlacement>(std::get<std::int64_t>(Value));
				break;
			case TAuthoredProperty::ActiveControl:
				Form.Presentation_->InitialFocus = StoredReferenceValue<TWinControl>(Value);
				break;
			case TAuthoredProperty::DefaultButton:
			case TAuthoredProperty::CancelButton:
			{
				auto* Button = static_cast<TButton*>(std::get<TComponentRef<TComponent>>(Value).Get());
				const auto Ref = Button ? TComponentRef<TButton>(*Button) : TComponentRef<TButton>{};
				if (Kind == TAuthoredProperty::DefaultButton)
					Form.DefaultButton_ = Ref;
				else
					Form.CancelButton_ = Ref;
				break;
			}
		}
	}

	struct TFormAccess::TTabOrderWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TWinControl> Target, Parent;
		std::vector<TWinControl*> Before;
		std::int64_t Position;
		bool Moved = false;

		TTabOrderWrite(TWinControl& Child, std::int64_t Value)
			: Target(Child)
			, Position(Value)
		{
			Child.CheckMutable();
			if (Child.Parent_)
			{
				Parent = TComponentRef<TWinControl>(*Child.Parent_);
				Before = Child.Parent_->NativeState_->TabList;
			}
		}

		bool IsCurrent() const override
		{
			return Target && Target.Get()->Parent_ == Parent.Get() &&
				(!Parent.GetIdentity() || (Parent && Before == Parent.Get()->NativeState_->TabList));
		}

		void Publish() noexcept override
		{
			if (Parent)
				Moved = Parent.Get()->NativeState_->MoveTab(*Target.Get(), Position);
		}

		void Complete() override
		{
			if (!Moved || !Target)
				return;
			if (auto* Radio = TCheckAccess::RadioMember(*Target.Get()))
				TCheckAccess::RefreshParent(Radio->GetParent());
			if (Target)
				NativeAccessibleDialogChanged(*Target.Get());
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> TFormAccess::PrepareTabOrder(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
	{
		return std::make_unique<TTabOrderWrite>(DescriptorReceiver<TWinControl>(C), std::get<std::int64_t>(Values.front()));
	}

	struct TFormAccess::TKeyPreviewWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TForm> Target;
		std::uint64_t Revision;
		bool Value;

		TKeyPreviewWrite(TForm& F, bool V)
			: Target(F)
			, Revision(F.Input_->KeyPreviewRevision)
			, Value(V)
		{
			F.CheckMutable();
			if (Revision == UINT64_MAX)
				throw std::overflow_error("Key preview revision exhausted.");
		}

		bool IsCurrent() const override
		{
			auto* F = Target.Get();
			return F && F->Input_->KeyPreviewRevision == Revision;
		}

		void Publish() noexcept override
		{
			auto& F = *Target.Get();
			F.Input_->KeyPreview = Value;
			++F.Input_->KeyPreviewRevision;
		}

		void Complete() override
		{
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> TFormAccess::PrepareKeyPreview(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
	{
		return std::make_unique<TKeyPreviewWrite>(DescriptorReceiver<TForm>(C), std::get<bool>(Values[0]));
	}

	struct TFormWindowIcons
	{
		struct TDeleter
		{
			void operator()(HICON Handle) const noexcept
			{
				if (!DestroyIcon(Handle))
					FatalNativeCleanup();
			}
		};

		using TOwnedIcon = std::unique_ptr<std::remove_pointer_t<HICON>, TDeleter>;
		TOwnedIcon Big, Small;
	};

	namespace
	{
		struct TApplicationIconRequest
		{
			TPixelSize Size;
			HICON Icon = nullptr;
			HRESULT Result = S_OK;
			bool Found = false;
		};

		BOOL CALLBACK LoadApplicationIcon(HMODULE Module, LPCWSTR, LPWSTR Name, LONG_PTR Data)
		{
			auto& Request = *reinterpret_cast<TApplicationIconRequest*>(Data);
			Request.Found = true;
			Request.Result = LoadIconWithScaleDown(Module, Name, Request.Size.Width, Request.Size.Height, &Request.Icon);
			return FALSE;
		}

		// The form image at one icon size, or the first icon resource of the executable,
		// or no icon when the executable has none.
		TFormWindowIcons::TOwnedIcon FormWindowIcon(const TImageCollection& Asset, UINT Dpi, int WidthMetric, int HeightMetric)
		{
			const TPixelSize Size{ GetSystemMetricsForDpi(WidthMetric, Dpi), GetSystemMetricsForDpi(HeightMetric, Dpi) };
			if (Asset.GetCount())
				return TFormWindowIcons::TOwnedIcon(CreateAssetIcon(Asset.GetAsset(0), TDpi(Dpi), Size));
			TApplicationIconRequest Request{ Size };
			if (!EnumResourceNamesW(GetModuleHandleW(nullptr), RT_GROUP_ICON, LoadApplicationIcon, reinterpret_cast<LONG_PTR>(&Request)))
			{
				const auto Error = GetLastError();
				if (!Request.Found && Error != ERROR_RESOURCE_TYPE_NOT_FOUND && Error != ERROR_RESOURCE_DATA_NOT_FOUND)
					throw std::system_error(Error, std::system_category(), "Enumerate application icons");
			}
			if (Request.Found && FAILED(Request.Result))
				throw std::system_error(Request.Result, std::system_category(), "Load application icon resource");
			return TFormWindowIcons::TOwnedIcon(Request.Icon);
		}
	}

	bool TFormAccess::HasRuntimeWindow(const TForm& Form) noexcept
	{
		return Form.Endpoint_ && Form.Endpoint_->Window;
	}

	void TFormAccess::ApplyIcon(TForm& Form, UINT Dpi)
	{
		if (Form.BorderStyle_ == TFormBorderStyle::Dialog)
			return;
		auto Icons = std::make_shared<TFormWindowIcons>();
		Icons->Big = FormWindowIcon(Form.Icon_, Dpi, SM_CXICON, SM_CYICON);
		Icons->Small = FormWindowIcon(Form.Icon_, Dpi, SM_CXSMICON, SM_CYSMICON);
		SendMessageW(Form.Handle_, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(Icons->Big.get()));
		SendMessageW(Form.Handle_, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(Icons->Small.get()));
		// The previous icons are released after the window stopped using them.
		Form.WindowIcons_ = std::move(Icons);
	}

	struct TFormAccess::TIconWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TForm> Target;
		TImageCollection Value;

		TIconWrite(TForm& Form, const TImageCollection& V)
			: Target(Form)
			, Value(V)
		{
			Form.CheckMutable();
			ValidateSingleIcon(Value);
		}

		bool IsCurrent() const override
		{
			return static_cast<bool>(Target);
		}

		void Publish() noexcept override
		{
			Target.Get()->Icon_ = Value;
		}

		void Complete() override
		{
			auto& Form = *Target.Get();
			if (HasRuntimeWindow(Form))
				ApplyIcon(Form, GetDpiForWindow(Form.Handle_));
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> TFormAccess::PrepareIcon(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
	{
		return std::make_unique<TIconWrite>(DescriptorReceiver<TForm>(C), std::get<TImageCollection>(Values[0]));
	}

	static bool SameOption(const TPropertyValue& A, const TPropertyValue& B)
	{
		if (const auto* Ref = std::get_if<TComponentRef<TComponent>>(&A))
			return Ref->GetIdentity() == std::get<TComponentRef<TComponent>>(B).GetIdentity();
		if (const auto* V = std::get_if<bool>(&A))
			return *V == std::get<bool>(B);
		if (const auto* V = std::get_if<TColorValue>(&A))
			return *V == std::get<TColorValue>(B);
		return std::get<std::int64_t>(A) == std::get<std::int64_t>(B);
	}

	TPropertyValue TFormAccess::OptionValue(const TForm& Form, TAuthoredProperty Kind)
	{
		switch (Kind)
		{
			case TAuthoredProperty::ActiveControl:
				return TComponentRef<TComponent>(Form.Presentation_->InitialFocus);
			case TAuthoredProperty::DefaultButton:
				return TComponentRef<TComponent>(Form.DefaultButton_);
			case TAuthoredProperty::CancelButton:
				return TComponentRef<TComponent>(Form.CancelButton_);
			case TAuthoredProperty::BorderStyle:
				return static_cast<std::int64_t>(Form.BorderStyle_);
			case TAuthoredProperty::Placement:
				return static_cast<std::int64_t>(Form.Placement_);
			case TAuthoredProperty::FormStyle:
				return static_cast<std::int64_t>(Form.GetFormStyle());
			case TAuthoredProperty::BorderIcons:
				return static_cast<std::int64_t>(Form.GetBorderIcons());
			case TAuthoredProperty::WindowState:
				return static_cast<std::int64_t>(Form.GetWindowState());
			case TAuthoredProperty::TileMode:
				return static_cast<std::int64_t>(Form.GetTileMode());
			case TAuthoredProperty::ShowInTaskbar:
				return Form.GetShowInTaskbar();
			case TAuthoredProperty::AlphaBlend:
				return Form.GetAlphaBlend();
			case TAuthoredProperty::AlphaBlendValue:
				return Form.GetAlphaBlendValue();
			case TAuthoredProperty::TransparentColor:
				return Form.GetTransparentColor();
			case TAuthoredProperty::TransparentColorValue:
				return Form.GetTransparentColorValue();
			case TAuthoredProperty::WindowMenu:
				return TComponentRef<TComponent>(Form.GetWindowMenu());
		}
		throw std::logic_error("Unknown form option.");
	}

	void TFormAccess::SetOption(TForm& Form, TAuthoredProperty Kind, const TPropertyValue& Value)
	{
		TDispatchScope Dispatch(Form.GetContext());
		Form.CheckMutable();
		ValidateAuthored(Form, Kind, Value);
		if (Kind != TAuthoredProperty::ActiveControl && SameOption(OptionValue(Form, Kind), Value))
			return;
		PublishAuthored(Form, Kind, Value);
		ProjectOption(Form, Kind);
	}

	struct TFormAccess::TAuthoredWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TForm> Target;
		TAuthoredProperty Kind;
		TPropertyValue Value;
		std::uint64_t NativeGeneration;
		TPropertyValue Before;
		bool Delegated;
		TComponentRef<TButton> Previous;

		TAuthoredWrite(TForm& Form, TAuthoredProperty K, const TPropertyValue& V)
			: Target(Form)
			, Kind(K)
			, Value(V)
			, NativeGeneration(Form.NativeGeneration_)
			, Before(OptionValue(Form, K))
			, Delegated(Form.UseOwnerCommands_)
			, Previous(K == TAuthoredProperty::DefaultButton ? Form.DefaultButton_ : TComponentRef<TButton>{})
		{
			if (Kind == TAuthoredProperty::DefaultButton || Kind == TAuthoredProperty::CancelButton)
				ConfigureAuthored(Form);
			else
				Form.CheckMutable();
			ValidateAuthored(Form, Kind, Value);
		}

		bool IsCurrent() const override
		{
			auto* Form = Target.Get();
			if (!Form || Form->NativeGeneration_ != NativeGeneration || !SameOption(OptionValue(*Form, Kind), Before))
				return false;
			if (Kind == TAuthoredProperty::BorderStyle)
				return Form->UseOwnerCommands_ == Delegated;
			if (Kind == TAuthoredProperty::ActiveControl)
			{
				const auto& Ref = std::get<TComponentRef<TComponent>>(Value);
				if (!Ref.GetIdentity())
					return true;
				auto* Child = static_cast<TWinControl*>(Ref.Get());
				return Child && ActiveChild(*Form, *Child) && (!Form->Endpoint_ || !Form->Endpoint_->Activated || AvailableForFocus(*Form, *Child));
			}
			if (Kind == TAuthoredProperty::DefaultButton || Kind == TAuthoredProperty::CancelButton)
			{
				const auto& Ref = std::get<TComponentRef<TComponent>>(Value);
				if (Ref.GetIdentity())
				{
					auto* Button = Ref.Get();
					return Button && Physical(static_cast<TButton&>(*Button)) == Form;
				}
			}
			return true;
		}

		void Publish() noexcept override
		{
			PublishAuthored(*Target.Get(), Kind, Value);
		}

		void Complete() override
		{
			if (Kind == TAuthoredProperty::DefaultButton)
				ProjectDefaultButtons(*Target.Get(), Previous);
			else if (Kind == TAuthoredProperty::ActiveControl || !SameOption(Value, Before))
				ProjectOption(*Target.Get(), Kind);
		}
	};

	// A focused push button takes the default frame without changing the form's
	// configured Enter command. Keep the two projections local to the physical form.
	const TButton* TFormAccess::ActiveButton(const TForm& Form)
	{
		if (Form.GetMode() == TCreationMode::Runtime)
		{
			if (auto* Button = TComponentAccess::As<TButton>(InputControl(GetFocus())); Button && Physical(*Button) == &Form)
				return Button;
		}
		return Form.DefaultButton_.Get();
	}

	void TFormAccess::ProjectDefaultButtons(TForm& Form, const TComponentRef<TButton>& Previous)
	{
		TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
		const std::array Buttons{ Previous, Form.DefaultButton_ };
		for (const auto& Button : Buttons)
			if (auto* Live = Button.Get(); Live && Live->HandleAllocated())
			{
				const auto Style = TCheckAccess::ButtonStyle(*Live);
				if ((GetWindowLongPtrW(Live->GetHandle(), GWL_STYLE) & BS_TYPEMASK) != (Style & BS_TYPEMASK))
				{
					SendMessageW(Live->GetHandle(), BM_SETSTYLE, Style, TRUE);
					TCallbackFailureScope::Check();
				}
			}
	}

	template<TFormAccess::TAuthoredProperty Kind>
	std::unique_ptr<TPreparedPropertyWrite> TFormAccess::PrepareAuthored(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return std::make_unique<TAuthoredWrite>(DescriptorReceiver<TForm>(C), Kind, V[0]);
	}

	void TFormAccess::Configure(TForm& Form)
	{
		ConfigureAuthored(Form);
		if (Form.GetMode() != TCreationMode::Runtime || !Form.IsApplicationReady())
			throw std::logic_error("Window ownership requires a ready Runtime form.");
	}

	// Apply the same work area to the authored minimum for layout and window tracking.
	TPixelSize TFormAccess::ConstrainMinimum(const TForm& Form, TPixelSize Size)
	{
		if (Form.Placement_ != TFormPlacement::CenterScreen && Form.Placement_ != TFormPlacement::CenterOwner)
			return Size;
		MONITORINFO Monitor{ sizeof(Monitor) };
		if (!GetMonitorInfoW(MonitorFromWindow(Form.Handle_, MONITOR_DEFAULTTONEAREST), &Monitor))
			NativeError("Centered window work area");
		return { std::min<int>(Size.Width, Monitor.rcWork.right - Monitor.rcWork.left),
			std::min<int>(Size.Height, Monitor.rcWork.bottom - Monitor.rcWork.top) };
	}

	TFormAccess::TTracking TFormAccess::Tracking(const TForm& Form, HWND Window)
	{
		TTracking Result{ static_cast<DWORD>(GetWindowLongPtrW(Window, GWL_STYLE)), static_cast<DWORD>(GetWindowLongPtrW(Window, GWL_EXSTYLE)),
			GetMenu(Window) != nullptr, TDpi(GetDpiForWindow(Window)) };
		Result.Layout = Form.IsApplicationReady();
		if (Result.Layout)
		{
			Result.Minimum = TLayoutAccess::Minimum(Form);
			Result.Maximum = { Form.GetMaxWidth(), Form.GetMaxHeight() };
		}
		return Result;
	}

	void TFormAccess::WindowTracking(const TForm& Form, HWND Window, MINMAXINFO& Info)
	{
		const auto Frame = Tracking(Form, Window);
		Track(Info, Frame);
		if (Form.GetShowTitleBar() || (Frame.Style & WS_CHILD))
			return;
		MONITORINFO Monitor{ sizeof(Monitor) };
		if (!GetMonitorInfoW(MonitorFromWindow(Window, MONITOR_DEFAULTTONEAREST), &Monitor))
			NativeError("Maximized form work area");
		// The sizing frame extends outside the work area. The menu and client share the space inside it.
		RECT Bounds = Monitor.rcWork;
		if (!AdjustWindowRectExForDpi(&Bounds, Frame.Style, FALSE, Frame.ExStyle, Frame.Dpi.GetValue()))
			NativeError("Maximized form frame");
		Info.ptMaxPosition = { Bounds.left - Monitor.rcMonitor.left, Bounds.top - Monitor.rcMonitor.top };
		Info.ptMaxSize = { Bounds.right - Bounds.left, Bounds.bottom - Bounds.top };
	}

	// The tracking range of a form window starts from the system's minimum tracking
	// size for its DPI, which no frame style keeps narrower. It rises to the window
	// around the layout minimum and is capped at the window around MaxWidth/MaxHeight.
	void TFormAccess::Track(MINMAXINFO& Info, const TTracking& Tracking)
	{
		const auto Dpi = Tracking.Dpi.GetValue();
		Info.ptMinTrackSize = { GetSystemMetricsForDpi(SM_CXMINTRACK, Dpi), GetSystemMetricsForDpi(SM_CYMINTRACK, Dpi) };
		if (!Tracking.Layout)
			return;
		RECT Minimum{ 0, 0, Tracking.Minimum.cx, Tracking.Minimum.cy };
		if (!AdjustWindowRectExForDpi(&Minimum, Tracking.Style, Tracking.Menu, Tracking.ExStyle, Dpi))
			NativeError("Layout tracking minimum");
		const auto Maximum = LogicalToPixels(Tracking.Maximum, Tracking.Dpi);
		RECT Limit{ 0, 0, Maximum.Width, Maximum.Height };
		if (!AdjustWindowRectExForDpi(&Limit, Tracking.Style, Tracking.Menu, Tracking.ExStyle, Dpi))
			NativeError("Layout tracking maximum");
		const LONG MinimumWidth = Minimum.right - Minimum.left;
		const LONG MinimumHeight = Minimum.bottom - Minimum.top;
		if (Tracking.Maximum.Width)
			Info.ptMaxTrackSize.x = std::max(MinimumWidth, Limit.right - Limit.left);
		if (Tracking.Maximum.Height)
			Info.ptMaxTrackSize.y = std::max(MinimumHeight, Limit.bottom - Limit.top);
		Info.ptMinTrackSize.x = std::max(Info.ptMinTrackSize.x, MinimumWidth);
		Info.ptMinTrackSize.y = std::max(Info.ptMinTrackSize.y, MinimumHeight);
	}

	// The size the system gives the window when it creates or sizes it: windows with
	// a sizing frame and overlapped windows stay within their tracking range.
	TPixelBounds TFormAccess::Tracked(TPixelBounds Bounds, const TTracking& Tracking)
	{
		if (!(Tracking.Style & WS_THICKFRAME) && (Tracking.Style & (WS_POPUP | WS_CHILD)))
			return Bounds;
		const auto Dpi = Tracking.Dpi.GetValue();
		MINMAXINFO Info{};
		Info.ptMaxTrackSize = { GetSystemMetricsForDpi(SM_CXMAXTRACK, Dpi), GetSystemMetricsForDpi(SM_CYMAXTRACK, Dpi) };
		Track(Info, Tracking);
		Bounds.Width = std::max(std::min<LONG>(Bounds.Width, Info.ptMaxTrackSize.x), Info.ptMinTrackSize.x);
		Bounds.Height = std::max(std::min<LONG>(Bounds.Height, Info.ptMaxTrackSize.y), Info.ptMinTrackSize.y);
		return Bounds;
	}

	// Manual placement keeps bounds that touch a monitor work area and moves other
	// bounds onto the nearest work area.
	TPixelBounds TFormAccess::OnWorkArea(TPixelBounds Bounds, bool FitEntireWindow)
	{
		struct TWorkAreas
		{
			std::vector<TPixelBounds> Values;
			std::exception_ptr Error;

			static BOOL CALLBACK Read(HMONITOR Monitor, HDC, LPRECT, LPARAM Parameter) noexcept
			{
				auto& Areas = *reinterpret_cast<TWorkAreas*>(Parameter);
				try
				{
					MONITORINFO Info{ sizeof(Info) };
					if (!GetMonitorInfoW(Monitor, &Info))
						NativeError("Initial placement monitor work area");
					const auto& Work = Info.rcWork;
					Areas.Values.push_back({ Work.left, Work.top, Work.right - Work.left, Work.bottom - Work.top });
					return TRUE;
				}
				catch (...)
				{
					Areas.Error = std::current_exception();
					return FALSE;
				}
			}
		} Areas;

		if (!FitEntireWindow)
		{
			const auto Enumerated = EnumDisplayMonitors(nullptr, nullptr, &TWorkAreas::Read, reinterpret_cast<LPARAM>(&Areas));
			if (Areas.Error)
				std::rethrow_exception(Areas.Error);
			if (!Enumerated)
				NativeError("Initial placement monitor enumeration");
		}
		RECT Rectangle{ Bounds.Left, Bounds.Top, PixelEdge(Bounds.Left, Bounds.Width), PixelEdge(Bounds.Top, Bounds.Height) };
		MONITORINFO Nearest{ sizeof(Nearest) };
		if (!GetMonitorInfoW(MonitorFromRect(&Rectangle, MONITOR_DEFAULTTONEAREST), &Nearest))
			NativeError("Initial placement nearest work area");
		const auto& Work = Nearest.rcWork;
		return PlaceInitialPixelBounds(Bounds, Areas.Values, { Work.left, Work.top, Work.right - Work.left, Work.bottom - Work.top });
	}

	// Placement prepares the bounds the created window must have, so they already
	// lie within the window's tracking range.
	TPixelBounds TFormAccess::Placement(TForm& Form, TPixelBounds Bounds)
	{
		const auto Frame = Tracking(Form, Form.GetHandle());
		Bounds = Tracked(Bounds, Frame);
		if (Form.FormStyle_ == TFormStyle::MDIChild)
		{
			Form.Endpoint_->PreparedBounds = Bounds;
			return Bounds;
		}
		if (Form.Placement_ != TFormPlacement::CenterOwner && Form.Placement_ != TFormPlacement::CenterScreen)
		{
			if (Form.Placement_ == TFormPlacement::DefaultPosition)
			{
				RECT Chosen{};
				if (!GetWindowRect(Form.GetHandle(), &Chosen))
					NativeError("System-chosen window position");
				Bounds.Left = Chosen.left;
				Bounds.Top = Chosen.top;
			}
			Bounds = OnWorkArea(Bounds, Form.Placement_ == TFormPlacement::DefaultPosition);
			Form.Endpoint_->PreparedBounds = Bounds;
			return Bounds;
		}
		auto* Owner = Form.WindowOwner_.Get();
		if (Form.Placement_ == TFormPlacement::CenterOwner && (!Owner || !Owner->HandleAllocated()))
			throw std::logic_error("Centered placement requires a realized window owner.");
		const HWND Reference = Owner ? Owner->GetHandle() : Form.GetHandle();
		RECT Rect{};
		if (!GetWindowRect(Reference, &Rect))
			NativeError("Owner placement rectangle");
		MONITORINFO Monitor{ sizeof(Monitor) };
		if (!GetMonitorInfoW(MonitorFromWindow(Reference, MONITOR_DEFAULTTONEAREST), &Monitor))
			NativeError("Owner monitor work area");
		const auto& Work = Monitor.rcWork;
		if (Form.Placement_ == TFormPlacement::CenterScreen)
			Rect = Work;
		const auto Width = static_cast<std::int64_t>(Work.right) - Work.left, Height = static_cast<std::int64_t>(Work.bottom) - Work.top;
		Bounds.Width = std::min(Bounds.Width, static_cast<int>(Width));
		Bounds.Height = std::min(Bounds.Height, static_cast<int>(Height));
		const auto Left = (static_cast<std::int64_t>(Rect.left) + Rect.right - Bounds.Width) / 2;
		const auto Top = (static_cast<std::int64_t>(Rect.top) + Rect.bottom - Bounds.Height) / 2;
		Bounds.Left = static_cast<int>(std::clamp(Left, static_cast<std::int64_t>(Work.left), static_cast<std::int64_t>(Work.right) - Bounds.Width));
		Bounds.Top = static_cast<int>(std::clamp(Top, static_cast<std::int64_t>(Work.top), static_cast<std::int64_t>(Work.bottom) - Bounds.Height));
		Form.Endpoint_->PreparedBounds = Bounds;
		return Bounds;
	}

	void TFormAccess::ApplyPlacement(TForm& Form, TPixelBounds Requested, bool CorrectUnchangedClient)
	{
		const auto Placed = Placement(Form, Requested);
		const bool Centered = Form.Placement_ == TFormPlacement::CenterScreen || Form.Placement_ == TFormPlacement::CenterOwner;
		if (Centered && (Placed.Width < Requested.Width || Placed.Height < Requested.Height))
		{
			// The monitor constrained the initial extent. Adopt its actual client size so later layout uses it too.
			TClientFrameUpdate Update(Form);
			SetNativeBounds(Form, Placed, SWP_NOZORDER | SWP_NOACTIVATE);
			Update.Complete(TClientFrameUpdate::TPreserve::WindowBounds);
		}
		else if (Placed != *Form.GetNativeBounds())
			Form.ApplyNativePixelBounds(Placed);
		else if (CorrectUnchangedClient)
			CorrectClientSize(Form);
	}

	constexpr DWORD TitleBarBits = WS_DLGFRAME | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX;
#include "form_window_styles.inc"
#include "form_mdi.inc"

	bool TFormAccess::SetTitleStyle(const TForm& Form, HWND Window)
	{
		const auto Current = GetWindowLongPtrW(Window, GWL_STYLE);
		if (Current & WS_POPUP)
			return false;
		const auto Desired = (Current & ~static_cast<LONG_PTR>(TitleBarBits)) | (FrameStyle(Form) & TitleBarBits);
		if (Desired == Current)
			return false;
		SetLastError(0);
		if (!SetWindowLongPtrW(Window, GWL_STYLE, Desired) && GetLastError())
			NativeError("Set form title bar style");
		return true;
	}

	void TFormAccess::RefreshFrame(TForm& Form)
	{
		if (auto* Presentation = Form.Session_->FramePresentation)
			Presentation->Refresh(Form);
		else if (!SetWindowPos(Form.GetHandle(), nullptr, 0, 0, 0, 0,
					 SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER))
			NativeError("Update form frame");
	}

	void TFormAccess::ProjectTitleBar(TForm& Form)
	{
		if (!HasRuntimeWindow(Form))
			return;
		TClientFrameUpdate Update(Form);
		if (!SetTitleStyle(Form, Form.Handle_))
			return;
		RefreshFrame(Form);
		Update.Complete(TClientFrameUpdate::TPreserve::WindowBounds);
	}

	struct TFormAccess::TTitleBarWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TForm> Target;
		bool Value, Previous;

		TTitleBarWrite(TForm& Form, bool V)
			: Target(Form)
			, Value(V)
			, Previous(Form.GetShowTitleBar())
		{
			Form.CheckMutable();
		}

		bool IsCurrent() const override
		{
			return Target && Target.Get()->GetShowTitleBar() == Previous;
		}

		void Publish() noexcept override
		{
			Target.Get()->Presentation_->ShowTitleBar = Value;
		}

		void Complete() override
		{
			if (Value != Previous)
				ProjectTitleBar(*Target.Get());
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> TFormAccess::PrepareTitleBar(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
	{
		return std::make_unique<TTitleBarWrite>(DescriptorReceiver<TForm>(C), std::get<bool>(Values[0]));
	}

	void TFormAccess::Creating(TForm& Form, DWORD& Style, DWORD& ExStyle, HWND& Owner)
	{
		if (Form.WindowOwner_.GetIdentity())
		{
			auto* Live = Form.WindowOwner_.Get();

			if (!Live || !Live->IsApplicationReady() || !Live->HandleAllocated())
				throw std::logic_error("Window owner is unavailable.");
			Owner = Live->GetHandle();
		}
		Form.ConfigureFrame(Style, ExStyle);
		if (Form.FormStyle_ == TFormStyle::MDIChild)
		{
			auto* Frame = MDIFrame(Form);
			if (Frame)
				ValidateMDIMenus(*Frame, Form);
			if (!Frame || !Frame->Presentation_->MDIClient)
				throw std::logic_error("An MDI document needs a realized MDI frame.");
			Form.Presentation_->DocumentFrame = TComponentRef<TForm>(*Frame);
			Owner = Frame->Presentation_->MDIClient;
		}
		else
			Owner = TaskbarOwner(Form);
	}

	static UINT TaskbarButtonMessage()
	{
		static const UINT Message = RegisterWindowMessageW(L"TaskbarButtonCreated");
		return Message;
	}

	void TFormAccess::WithdrawTaskbarButton(TForm& Form)
	{
		if (std::exchange(Form.Presentation_->TaskbarReady, false))
			for (auto* Bar : Form.Session_->Taskbars)
				Bar->Refresh(nullptr);
	}

	HWND TFormAccess::TaskbarButton(const TForm& Form)
	{
		return Form.Presentation_->TaskbarReady && Form.ShowInTaskbar_ ? Form.GetHandle() : nullptr;
	}

	void TFormAccess::Created(TForm& Form, HWND Window)
	{
		const auto State = Form.Endpoint_;
		const bool Document = Form.FormStyle_ == TFormStyle::MDIChild;
		if (Document ? ::GetParent(Window) != MDIFrame(Form)->Presentation_->MDIClient
					 : (GetWindow(Window, GW_OWNER) != TaskbarOwner(Form) || (GetWindowLongPtrW(Window, GWL_STYLE) & WS_CHILD)))
			throw std::runtime_error("Native owned-window relationship differs.");
		// An unowned form can enable ShowInTaskbar or add a taskbar component later.
		if (!Document && !Form.WindowOwner_.GetIdentity())
		{
			const auto Message = TaskbarButtonMessage();
			if (!Message || !AllowShellNotification(Window, Message))
				NativeError("Allow TaskbarButtonCreated");
		}
		if (!Document &&
			(Form.WindowOwner_.GetIdentity() || Form.BorderStyle_ != TFormBorderStyle::Window || Form.Placement_ != TFormPlacement::Manual))
		{
			const auto Style = GetWindowLongPtrW(Window, GWL_STYLE), ExStyle = GetWindowLongPtrW(Window, GWL_EXSTYLE);
			if (!(Style & WS_POPUP) && (Style & WS_OVERLAPPEDWINDOW) != (FrameStyle(Form) & WS_OVERLAPPEDWINDOW))
				throw std::runtime_error("Native owned-window style differs.");
			if (Form.BorderStyle_ == TFormBorderStyle::ToolWindow && (!(ExStyle & WS_EX_TOOLWINDOW) || (ExStyle & WS_EX_APPWINDOW)))
				throw std::runtime_error("Native tool-window extended style differs.");
			RECT Rect{};
			if (!GetWindowRect(Window, &Rect))
				NativeError("Owned-window placement readback");
			const auto Actual = *Form.GetNativeBounds();
			if (Actual != State->PreparedBounds)
				throw std::runtime_error("Native owned-window placement differs.");
			Form.NativeBounds_ = Actual;
			if (Form.Placement_ == TFormPlacement::DefaultPosition)
				CaptureNativeGeometry(Form, true, false);
		}
		TCommandAccess::Advance(State->Generation);
		State->Window = Window;
		SetMDIClient(Form);
		if (Document)
		{
			// CreateMDIWindow supplies the MDI styles itself and has no extended-style argument.
			SetFrameWord(Window, GWL_EXSTYLE, GetWindowLongPtrW(Window, GWL_EXSTYLE) | FrameExStyle(Form));
			RefreshMDIMenu(*MDIFrame(Form));
		}
		ProjectLayer(Form);
		RegisterColorWindow(Window);
		if (Form.Session_->ColorRevision != ApplicationColorRevision())
			PostMessageW(Window, ColorChangeMessage(), 0, 0);
		ApplyIcon(Form, GetDpiForWindow(Window));
		// Mnemonic underlines and focus rectangles start hidden unless the user
		// always shows keyboard cues. Keyboard use of the form shows them.
		BOOL Cues = FALSE;
		if (!SystemParametersInfoW(SPI_GETKEYBOARDCUES, 0, &Cues, 0))
			NativeError("Keyboard cue setting");
		if (!Cues)
			SendMessageW(Window, WM_CHANGEUISTATE, MAKEWPARAM(UIS_SET, UISF_HIDEACCEL | UISF_HIDEFOCUS), 0);
	}

	void TFormAccess::AbortModal(TForm& Form)
	{
		TDispatchScope Scope(Form.GetContext());
		Form.CheckMutable();
		const auto Session = Form.Session_;
		auto& Frames = Session->Modals;
		const auto First = std::find_if(Frames.begin(), Frames.end(),
			[&](const auto& Frame)
			{
				return Frame->Dialog && Frame->Dialog == Form.Endpoint_;
			});
		if (First == Frames.end())
			throw std::logic_error("Modal abort requires the form's existing modal frame.");
		const auto Active = Frames.back();
		for (auto I = First; I != Frames.end(); ++I)
			if (!(*I)->Result)
				(*I)->Result = TModalResult::Aborted;
		Session->Wake();
		Active->CancelNativeWindow();
	}

	// A top-level window that hides or closes while active passes activation to the next visible, enabled window of its
	// thread. The system does this only for the foreground thread, so a background application would otherwise be left
	// without an active window.
	HWND TFormAccess::ActivationSuccessor(HWND Window)
	{
		if (!Window || GetActiveWindow() != Window || IsIconic(Window) || (GetWindowLongPtrW(Window, GWL_STYLE) & WS_CHILD))
			return nullptr;

		struct TSearch
		{
			HWND Departing;
			HWND Normal = nullptr;
			HWND Topmost = nullptr;
		} Search{ Window };

		EnumThreadWindows(
			GetCurrentThreadId(),
			[](HWND Candidate, LPARAM Data) -> BOOL
			{
				auto& Found = *reinterpret_cast<TSearch*>(Data);
				if (Candidate != Found.Departing && IsWindowVisible(Candidate) && IsWindowEnabled(Candidate))
				{
					auto& Slot = (GetWindowLongPtrW(Candidate, GWL_EXSTYLE) & WS_EX_TOPMOST) ? Found.Topmost : Found.Normal;
					if (!Slot)
						Slot = Candidate;
				}
				return TRUE;
			},
			reinterpret_cast<LPARAM>(&Search));
		return Search.Normal ? Search.Normal : Search.Topmost;
	}

	void TFormAccess::HandOffActivation(HWND Departed, HWND Successor)
	{
		const auto Active = GetActiveWindow();
		if (Successor && (!Active || Active == Departed) && IsWindow(Successor) && IsWindowVisible(Successor) && IsWindowEnabled(Successor))
			SetActiveWindow(Successor);
	}

	void TFormAccess::Retire(TForm& Form)
	{
		const auto Endpoint = Form.Endpoint_;
		const auto Session = Form.Session_;
		if (!Endpoint)
			return;
		const auto Identity = Form.GetIdentity();
		bool Related = std::any_of(Session->Modals.begin(), Session->Modals.end(),
			[&](const auto& Frame)
			{
				return Frame->Dialog == Endpoint || Frame->Owner == Endpoint;
			});
		if (!Related)
			for (const auto& Weak : Session->Forms)
				if (auto State = Weak.lock(); State && State->Window)
				{
					if (auto* Child = State->Self.Get();
						Child && (Child->WindowOwner_.GetIdentity() == Identity || Child->Presentation_->DocumentFrame.GetIdentity() == Identity))
					{
						Related = true;
						break;
					}
				}
		if (!Related)
			return;
		for (const auto& Frame : Session->Modals)
			if (Frame->Dialog == Endpoint || Frame->Owner == Endpoint)
			{
				if (!Frame->Result)
					Frame->Result = TModalResult::Aborted;
				Session->Wake();
				Frame->CancelNativeWindow();
			}
		const auto Snapshot = Session->Forms;
		for (const auto& Weak : Snapshot)
			if (auto State = Weak.lock(); State && State->Window)
			{
				if (auto* Child = State->Self.Get(); Child &&
					(Child->WindowOwner_.GetIdentity() == Identity || Child->Presentation_->DocumentFrame.GetIdentity() == Identity) &&
					!Child->CloseCompanion())
					Child->ReleaseHandle();
			}
	}

	void TFormAccess::Destroyed(TForm& Form)
	{
		CancelDpiTransition(Form);
		WithdrawTaskbarButton(Form);
		Form.Presentation_->NativeGeneration = 0;
		if (!Form.Presentation_->Recreating)
		{
			Form.Presentation_->Showing = false;
			Form.Presentation_->Active = false;
		}
		const auto State = Form.Endpoint_;
		if (!State)
			return;
		UnregisterColorWindow(State->Window);
		Retire(Form);
		State->Window = nullptr;
		TCommandAccess::Advance(State->Generation);
		Form.WindowIcons_.reset();
		Form.Presentation_->MDIClient = nullptr;
		Form.Presentation_->MergedMenu.reset();
		Form.Presentation_->DocumentFrame = {};
		if (auto Owner = std::exchange(Form.Presentation_->TaskbarOwner, nullptr))
			DestroyWindow(Owner);
		State->UserGeometryActive = false;
		State->UserMoved = false;
		State->UserSized = false;
		State->NonRestored = false;
		State->RestoreGeometryPending = false;
		Form.Session_->Wake();
	}

	static TButton* DialogCommandButton(TForm& Form, UINT Command)
	{
		auto* Button = (Command == IDOK ? Form.GetDefaultButton() : Form.GetCancelButton()).Get();
		if (!Button || !TFormAccess::Eligible(Form) || TFormAccess::Physical(*Button) != &Form || !Button->HandleAllocated())
			return nullptr;
		for (TWinControl* Control = Button; Control && Control != &Form; Control = Control->GetParent())
		{
			if (!Control->GetEnabled() || !Control->GetVisible() || !IsWindowEnabled(Control->GetHandle()))
				return nullptr;
		}
		return Button;
	}

	bool TFormAccess::Message(TForm& Form, UINT Message, WPARAM W, LPARAM L, LRESULT& Result)
	{
		if (Message >= 0xc000 && Message == TaskbarButtonMessage() && (GetWindowLongPtrW(Form.Handle_, GWL_EXSTYLE) & WS_EX_APPWINDOW))
		{
			Form.Presentation_->TaskbarReady = true;
			for (auto* Bar : Form.Session_->Taskbars)
				Bar->Refresh(&Form);
			Result = 0;
			return true;
		}
		const auto State = Form.Endpoint_;
		if (Message == WM_MDIACTIVATE && reinterpret_cast<HWND>(L) == Form.Handle_ && Form.Endpoint_->Window && Form.Presentation_->DocumentFrame)
			RefreshMDIMenu(*Form.Presentation_->DocumentFrame.Get());
		if ((Message == WM_ACTIVATE && LOWORD(W) == WA_INACTIVE) || (Message == WM_MDIACTIVATE && reinterpret_cast<HWND>(W) == Form.Handle_))
		{
			// Focus may already be gone (minimize clears it first) or belong to another window; keep the remembered child then.
			const auto Focus = GetFocus();
			if (Focus && IsChild(Form.Handle_, Focus))
				State->FocusSave = Focus;
		}
		if ((Message == WM_ACTIVATE && LOWORD(W) != WA_INACTIVE && !HIWORD(W)) ||
			(Message == WM_MDIACTIVATE && reinterpret_cast<HWND>(L) == Form.Handle_ && Form.Endpoint_->Window))
		{
			auto Saved = State->FocusSave;
			if (!std::exchange(State->Activated, true))
			{
				if (auto* Initial = Form.Presentation_->InitialFocus.Get(); Initial && ActiveChild(Form, *Initial))
					Saved = Initial->GetHandle();
			}
			if (FocusableWindow(Form.Handle_, Saved))
			{
				SetFocus(Saved);
				Result = 0;
				return true;
			}
			if (const auto First = NextTabStop(Form, nullptr, false))
			{
				Focus(Form, First);
				Result = 0;
				return true;
			}
		}
		if (Message == WM_ENTERSIZEMOVE)
		{
			State->UserGeometryActive = true;
			State->UserMoved = false;
			State->UserSized = false;
		}
		if (State->UserGeometryActive && !Form.ApplyingBounds_ && !Form.Suppressed_ && !PresentationDeliveryHeld(Form))
		{
			if (Message == WM_MOVING)
				State->UserMoved = true;
			if (Message == WM_SIZING)
				State->UserSized = true;
		}
		if (Message == WM_EXITSIZEMOVE)
		{
			const bool Active = std::exchange(State->UserGeometryActive, false);
			const bool Moved = std::exchange(State->UserMoved, false), Sized = std::exchange(State->UserSized, false);
			if (Active && (Moved || Sized) && !IsIconic(Form.Handle_) && !IsZoomed(Form.Handle_))
			{
				CaptureNativeGeometry(Form, Moved, Sized);
			}
		}
		if (Message == WM_SIZE)
		{
			if (!Form.Creating_ && IsWindowVisible(Form.Handle_))
				Form.WindowState_ = W == SIZE_MINIMIZED ? TWindowState::Minimized
					: W == SIZE_MAXIMIZED               ? TWindowState::Maximized
														: TWindowState::Normal;
			if (Form.Presentation_->DocumentFrame && (W == SIZE_MAXIMIZED || State->NonRestored))
				if (auto* Bar = Form.Session_->Menus ? Form.Session_->Menus->FindMenu(*Form.Presentation_->DocumentFrame.Get(), false) : nullptr;
					Bar && Bar->HandleAllocated())
					InvalidateRect(Bar->GetHandle(), nullptr, FALSE);
			if (W == SIZE_MAXIMIZED || W == SIZE_MINIMIZED)
				State->NonRestored = true;
			else if (W == SIZE_RESTORED && std::exchange(State->NonRestored, false) && !Form.Creating_)
			{
				const bool Authored = std::exchange(State->RestoreGeometryPending, false);
				if (Authored)
					Form.ApplyNativePixelBounds(ProjectControlGeometry(Form, Form.GetGeometry(), *Form.GetWindowDpi()));
				else
				{
					TClientFrameUpdate Frame(Form);
					Frame.Complete();
				}
			}
		}
		if (Message == DM_GETDEFID)
		{
			auto* Button = Form.DefaultButton_.Get();
			Result = Button && Button->HandleAllocated() ? MAKELRESULT(IDOK, DC_HASDEFID) : 0;
			return true;
		}
		if (Message == DM_SETDEFID)
		{
			if (auto* Button = Form.DefaultButton_.Get(); Button && Button->HandleAllocated())
				SendMessageW(Button->GetHandle(), BM_SETSTYLE, TCheckAccess::ButtonStyle(*Button), TRUE);
			Result = TRUE;
			return true;
		}
		if (Message == WM_COMMAND && !L && !HIWORD(W) && (LOWORD(W) == IDOK || LOWORD(W) == IDCANCEL))
		{
			if (auto* Button = DialogCommandButton(Form, LOWORD(W)))
				TButtonAccess::DialogClick(*Button);
			Result = 0;
			return true;
		}
		return false;
	}

	namespace
	{
		bool EndpointCurrent(const std::shared_ptr<TFormEndpoint>& State, HWND Window, std::uint64_t Generation)
		{
			return State->Self && State->Window == Window && State->Generation == Generation && State->Self.Get()->GetHandle() == Window;
		}

		// Native dropdowns such as a combo list or a date picker calendar are top-level windows outside
		// the window tree of their control. Their input belongs to the form that hosts the control:
		// a combo list is reached through its control, an owned dropdown through its owner.
		HWND InputRoot(const TPumpFrame& Pump, HWND Window)
		{
			const auto& Endpoints = Pump.Endpoints();
			if (const auto Host = TWidgetAccess::PopupHost(Pump.Widgets(), Window))
				Window = Host;
			const auto Root = GetAncestor(Window, GA_ROOT);
			const auto Top = std::ranges::find(Endpoints, Root, &TPumpEndpointStamp::Window);
			if (Top != Endpoints.end() && Top->State->Self && Top->State->Self.Get()->GetFormStyle() != TFormStyle::MDIForm)
				return Root;
			for (auto Candidate = Window; Candidate;
				Candidate = (GetWindowLongPtrW(Candidate, GWL_STYLE) & WS_CHILD) ? GetParent(Candidate) : GetWindow(Candidate, GW_OWNER))
			{
				const auto Endpoint = std::ranges::find(Endpoints, Candidate, &TPumpEndpointStamp::Window);
				if (Endpoint != Endpoints.end())
					return Candidate;
			}
			// Some native popup lists have neither a visual parent nor a Win32 owner.
			if (const auto Registered = TControlInputAccess::PopupRoot(Pump.Mouse(), Root))
				return Registered;
			return Root;
		}

		bool ModalOwnerCurrent(const std::shared_ptr<TNativeSession>& Session, const std::shared_ptr<TFormEndpoint>& Owner)
		{
			if (Session->Modals.empty())
				return true;
			const auto& Top = Session->Modals.back();
			return Top->Dialog == Owner && !Top->Result && EndpointCurrent(Owner, Top->DialogWindow, Top->DialogGeneration) &&
				TFormAccess::Input(*Owner->Self.Get());
		}

		void RestoreLeases(const std::shared_ptr<TModalFrame>& Frame) noexcept
		{
			for (auto& Lease : Frame->Leases)
				if (EndpointCurrent(Lease.Endpoint, Lease.Window, Lease.Generation) &&
					(Lease.Disabled || Lease.Endpoint->Self.Get()->GetEnabled() != Lease.LogicalEnabled))
				{
					Lease.Disabled = false;
					auto* Form = Lease.Endpoint->Self.Get();
					SetNativeEnabledIfChanged(Lease.Window, Form->GetEnabled() && !TFormAccess::Leased(*Form));
				}
		}
	}
} // namespace Detail

void TForm::ConfigureFrame(DWORD& Style, DWORD& ExStyle) const
{
	Style = (Style & ~WS_OVERLAPPEDWINDOW) | Detail::TFormAccess::FrameStyle(*this);
	ExStyle |= Detail::TFormAccess::FrameExStyle(*this);
}

bool TForm::GetKeyPreview() const
{
	GetContext().CheckThread();
	return Input_->KeyPreview;
}

void TForm::SetKeyPreview(bool Value)
{
	CheckMutable();
	if (Input_->KeyPreview == Value)
		return;
	if (Input_->KeyPreviewRevision == UINT64_MAX)
		throw std::overflow_error("Key preview revision exhausted.");
	Input_->KeyPreview = Value;
	++Input_->KeyPreviewRevision;
}

TImageCollection TForm::GetIcon() const
{
	GetContext().CheckThread();
	return Icon_;
}

void TForm::SetIcon(const TImageCollection& Value)
{
	CheckMutable();
	Detail::ValidateSingleIcon(Value);
	if (Value == Icon_)
		return;
	const auto Previous = std::exchange(Icon_, Value);
	if (!Detail::TFormAccess::HasRuntimeWindow(*this))
		return;
	try
	{
		Detail::TFormAccess::ApplyIcon(*this, GetDpiForWindow(GetHandle()));
	}
	catch (...)
	{
		Icon_ = Previous;
		throw;
	}
}

TComponentRef<TForm> TForm::GetWindowOwnerReference() const
{
	GetContext().CheckThread();
	return WindowOwner_;
}

bool TForm::GetShowTitleBar() const
{
	GetContext().CheckThread();
	return Presentation_->ShowTitleBar;
}

void TForm::SetShowTitleBar(bool Value)
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	if (Presentation_->ShowTitleBar == Value)
		return;
	Presentation_->ShowTitleBar = Value;
	Detail::TFormAccess::ProjectTitleBar(*this);
}

TFormBorderStyle TForm::GetBorderStyle() const
{
	GetContext().CheckThread();
	return BorderStyle_;
}

TFormPlacement TForm::GetPlacement() const
{
	GetContext().CheckThread();
	return Placement_;
}

bool TForm::GetUseOwnerCommands() const
{
	GetContext().CheckThread();
	return UseOwnerCommands_;
}

TComponentRef<TWinControl> TForm::GetConfiguredActiveControl() const
{
	GetContext().CheckThread();
	return Presentation_->InitialFocus;
}

TComponentRef<TWinControl> TForm::GetActiveControl() const
{
	GetContext().CheckThread();
	if (!Endpoint_ || !Endpoint_->Activated)
		return GetConfiguredActiveControl();
	const auto Focused = GetFocus();
	if (!IsChild(GetHandle(), Focused))
		return {};
	if (auto* Control = Detail::TFormAccess::InputControl(Focused); Control && Detail::TFormAccess::Physical(*Control) == this && Control != this)
		return TComponentRef<TWinControl>(*Control);
	return {};
}

void TForm::SetActiveControl(TComponentRef<TWinControl> Value)
{
	Detail::TFormAccess::SetOption(*this, Detail::TFormAccess::TAuthoredProperty::ActiveControl, TComponentRef<TComponent>(Value));
}

TComponentRef<TButton> TForm::GetDefaultButton() const
{
	GetContext().CheckThread();
	return DefaultButton_;
}

TComponentRef<TButton> TForm::GetCancelButton() const
{
	GetContext().CheckThread();
	return CancelButton_;
}

void TForm::SetWindowOwner(TComponentRef<TForm> Value)
{
	TDispatchScope Scope(GetContext());
	Detail::TFormAccess::Configure(*this);
	if (Value.GetIdentity())
	{
		auto* Candidate = Value.Get();
		if (!Candidate)
			throw std::invalid_argument("Window owner expired.");
		CheckRelationship(*Candidate);
		if (Candidate->GetMode() != TCreationMode::Runtime || !Candidate->IsApplicationReady())
			throw std::invalid_argument("Window owner must be a ready Runtime form.");
		for (auto* Current = Candidate; Current; Current = Current->WindowOwner_.Get())
			if (Current == this)
				throw std::invalid_argument("Window ownership cannot be cyclic.");
	}
	else if (UseOwnerCommands_)
		throw std::invalid_argument("Delegated commands require a window owner.");
	Detail::TPopupAccess::ValidateRootConfiguration(*this, Value.Get(), UseOwnerCommands_);
	WindowOwner_ = Value;
}

void TForm::SetBorderStyle(TFormBorderStyle Value)
{
	Detail::TFormAccess::SetOption(*this, Detail::TFormAccess::TAuthoredProperty::BorderStyle, static_cast<std::int64_t>(Value));
}

void TForm::SetPlacement(TFormPlacement Value)
{
	Detail::TFormAccess::SetOption(*this, Detail::TFormAccess::TAuthoredProperty::Placement, static_cast<std::int64_t>(Value));
}

TFormStyle TForm::GetFormStyle() const
{
	GetContext().CheckThread();
	return FormStyle_;
}

void TForm::SetFormStyle(TFormStyle Value)
{
	Detail::TFormAccess::SetOption(*this, Detail::TFormAccess::TAuthoredProperty::FormStyle, static_cast<std::int64_t>(Value));
}

TBorderIcons TForm::GetBorderIcons() const
{
	GetContext().CheckThread();
	return BorderIcons_;
}

void TForm::SetBorderIcons(TBorderIcons Value)
{
	Detail::TFormAccess::SetOption(*this, Detail::TFormAccess::TAuthoredProperty::BorderIcons, static_cast<std::int64_t>(Value));
}

TWindowState TForm::GetWindowState() const
{
	GetContext().CheckThread();
	return WindowState_;
}

void TForm::SetWindowState(TWindowState Value)
{
	Detail::TFormAccess::SetOption(*this, Detail::TFormAccess::TAuthoredProperty::WindowState, static_cast<std::int64_t>(Value));
}

TTileMode TForm::GetTileMode() const
{
	GetContext().CheckThread();
	return TileMode_;
}

void TForm::SetTileMode(TTileMode Value)
{
	Detail::TFormAccess::SetOption(*this, Detail::TFormAccess::TAuthoredProperty::TileMode, static_cast<std::int64_t>(Value));
}

bool TForm::GetShowInTaskbar() const
{
	GetContext().CheckThread();
	return ShowInTaskbar_;
}

void TForm::SetShowInTaskbar(bool Value)
{
	Detail::TFormAccess::SetOption(*this, Detail::TFormAccess::TAuthoredProperty::ShowInTaskbar, Value);
}

bool TForm::GetAlphaBlend() const
{
	GetContext().CheckThread();
	return AlphaBlend_;
}

void TForm::SetAlphaBlend(bool Value)
{
	Detail::TFormAccess::SetOption(*this, Detail::TFormAccess::TAuthoredProperty::AlphaBlend, Value);
}

std::int64_t TForm::GetAlphaBlendValue() const
{
	GetContext().CheckThread();
	return AlphaBlendValue_;
}

void TForm::SetAlphaBlendValue(std::int64_t Value)
{
	Detail::TFormAccess::SetOption(*this, Detail::TFormAccess::TAuthoredProperty::AlphaBlendValue, Value);
}

bool TForm::GetTransparentColor() const
{
	GetContext().CheckThread();
	return TransparentColor_;
}

void TForm::SetTransparentColor(bool Value)
{
	Detail::TFormAccess::SetOption(*this, Detail::TFormAccess::TAuthoredProperty::TransparentColor, Value);
}

TColorValue TForm::GetTransparentColorValue() const
{
	GetContext().CheckThread();
	return TransparentColorValue_;
}

void TForm::SetTransparentColorValue(TColorValue Value)
{
	Detail::TFormAccess::SetOption(*this, Detail::TFormAccess::TAuthoredProperty::TransparentColorValue, Value);
}

TComponentRef<TMenuItem> TForm::GetWindowMenu() const
{
	GetContext().CheckThread();
	return WindowMenu_;
}

void TForm::SetWindowMenu(TComponentRef<TMenuItem> Value)
{
	Detail::TFormAccess::SetOption(*this, Detail::TFormAccess::TAuthoredProperty::WindowMenu, TComponentRef<TComponent>(Value));
}

std::vector<TComponentRef<TForm>> TForm::GetMDIChildren() const
{
	GetContext().CheckThread();
	std::vector<TComponentRef<TForm>> Children;
	if (Presentation_->MDIClient)
		for (const auto& Weak : Session_->Forms)
		{
			const auto State = Weak.lock();
			if (State && State->Window && State->Self && State->Self.Get()->Presentation_->DocumentFrame.Get() == this)
				Children.push_back(State->Self);
		}
	return Children;
}

std::size_t TForm::GetMDIChildCount() const
{
	return GetMDIChildren().size();
}

TComponentRef<TForm> TForm::GetActiveMDIChild() const
{
	GetContext().CheckThread();
	if (!Presentation_->MDIClient)
		return {};
	HWND Active = reinterpret_cast<HWND>(SendMessageW(Presentation_->MDIClient, WM_MDIGETACTIVE, 0, 0));
	if (Active)
		for (const auto& Weak : Session_->Forms)
			if (const auto Endpoint = Weak.lock(); Endpoint && Endpoint->Window == Active)
				return Endpoint->Self;
	return {};
}

void TForm::Cascade()
{
	TDispatchScope Dispatch(GetContext());
	if (Presentation_->MDIClient)
		SendMessageW(Presentation_->MDIClient, WM_MDICASCADE, MDITILE_SKIPDISABLED, 0);
}

void TForm::Tile()
{
	TDispatchScope Dispatch(GetContext());
	if (Presentation_->MDIClient)
		SendMessageW(Presentation_->MDIClient, WM_MDITILE, TileMode_ == TTileMode::Horizontal ? MDITILE_HORIZONTAL : MDITILE_VERTICAL, 0);
}

void TForm::ArrangeIcons()
{
	TDispatchScope Dispatch(GetContext());
	if (Presentation_->MDIClient)
		SendMessageW(Presentation_->MDIClient, WM_MDIICONARRANGE, 0, 0);
}

void TForm::Next()
{
	TDispatchScope Dispatch(GetContext());
	if (Presentation_->MDIClient)
		SendMessageW(Presentation_->MDIClient, WM_MDINEXT, 0, 0);
}

void TForm::Previous()
{
	TDispatchScope Dispatch(GetContext());
	if (Presentation_->MDIClient)
		SendMessageW(Presentation_->MDIClient, WM_MDINEXT, 0, TRUE);
}

void TForm::SetUseOwnerCommands(bool Value)
{
	TDispatchScope Scope(GetContext());
	Detail::TFormAccess::Configure(*this);
	if (Value && (!WindowOwner_ || !Detail::ToolBorder(BorderStyle_) || ActionList_.GetIdentity() || MainMenu_.GetIdentity()))
		throw std::invalid_argument("Owner commands require an owned tool window without local commands.");
	Detail::TPopupAccess::ValidateRootConfiguration(*this, WindowOwner_.Get(), Value);
	UseOwnerCommands_ = Value;
}

void TForm::SetDefaultButton(TComponentRef<TButton> Value)
{
	TDispatchScope Scope(GetContext());
	Detail::TFormAccess::ConfigureAuthored(*this);
	const TPropertyValue Candidate{ TComponentRef<TComponent>(Value) };
	Detail::TFormAccess::ValidateAuthored(*this, Detail::TFormAccess::TAuthoredProperty::DefaultButton, Candidate);
	const auto Previous = DefaultButton_;
	Detail::TFormAccess::PublishAuthored(*this, Detail::TFormAccess::TAuthoredProperty::DefaultButton, Candidate);
	Detail::TFormAccess::ProjectDefaultButtons(*this, Previous);
}

void TForm::SetCancelButton(TComponentRef<TButton> Value)
{
	TDispatchScope Scope(GetContext());
	Detail::TFormAccess::ConfigureAuthored(*this);
	const TPropertyValue Candidate{ TComponentRef<TComponent>(Value) };
	Detail::TFormAccess::ValidateAuthored(*this, Detail::TFormAccess::TAuthoredProperty::CancelButton, Candidate);
	Detail::TFormAccess::PublishAuthored(*this, Detail::TFormAccess::TAuthoredProperty::CancelButton, Candidate);
}

void TForm::FinishModal(TModalResult Result)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Result < TModalResult::Accepted || Result > TModalResult::All)
		throw std::invalid_argument("Unknown modal result.");
	const auto Session = Session_;
	if (Session->Modals.empty() || Session->Modals.back()->Dialog != Endpoint_)
		throw std::logic_error("FinishModal requires the active dialog.");
	auto Frame = Session->Modals.back();
	if (!Frame->Result)
	{
		Frame->Result = Result;
		if (Result != TModalResult::Aborted)
		{
			try
			{
				Presentation_->Notify(Presentation_->OnClose);
			}
			catch (...)
			{
				Frame->Result.reset();
				throw;
			}
		}
	}
	Session->Wake();
}

std::optional<TModalResult> Detail::TFormTestAccess::ModalResult(const TForm& Form)
{
	Form.GetContext().CheckThread();
	for (const auto& Frame : Form.Session_->Modals)
		if (Frame->Dialog == Form.Endpoint_)
			return Frame->Result;
	return {};
}

namespace Detail
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	thread_local int (*ErrorDialogSubstitute)(const TASKDIALOGCONFIG&) = nullptr;

	void TFormTestAccess::SubstituteErrorDialog(int (*Dialog)(const TASKDIALOGCONFIG&))
	{
		ErrorDialogSubstitute = Dialog;
	}
#endif

	bool ContinueAfterException(TNativeSession& Session, HWND Owner, const std::exception_ptr& Error)
	{
		std::wstring Message;
		try
		{
			Message = ErrorText(Error);
		}
		catch (...)
		{
			// A thrown object need not derive from std::exception.
			Message = L"An unexpected error occurred.";
		}
		const auto Active = GetActiveWindow();
		const std::wstring Title(TApplication(Session.Context).GetTitle());
		const TASKDIALOG_BUTTON Buttons[]{ { IDCONTINUE, L"Continue" }, { IDCLOSE, L"Close program" } };
		TASKDIALOGCONFIG Config{ sizeof(Config) };
		Config.hwndParent = Owner && Active ? Active : Owner;
		Config.pszWindowTitle = Title.c_str();
		Config.pszMainIcon = TD_ERROR_ICON;
		Config.pszContent = Message.c_str();
		Config.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW;
		Config.cButtons = static_cast<UINT>(std::size(Buttons));
		Config.pButtons = Buttons;
		Config.nDefaultButton = IDCONTINUE;
		TNativeCommandDrain::TNativeLoop Drain(NativeCommandDrain);
#ifdef DCL_RUNTIME_INSTRUMENTED
		if (ErrorDialogSubstitute)
			return ErrorDialogSubstitute(Config) != IDCLOSE;
#endif
		bool Failed = false;
		Config.lpCallbackData = reinterpret_cast<LONG_PTR>(&Failed);
		Config.pfCallback = [](HWND Window, UINT Message, WPARAM, LPARAM, LONG_PTR Data) noexcept -> HRESULT
		{
			if (Message == TDN_CREATED)
			{
				try
				{
					SetTaskDialogThemeWindow(Window);
					ApplyTaskDialogTheme(Window);
				}
				catch (...)
				{
					*reinterpret_cast<bool*>(Data) = true;
					SendMessageW(Window, TDM_CLICK_BUTTON, IDCLOSE, 0);
				}
			}
			return S_OK;
		};
		int Button = 0, Radio = 0;
		BOOL Verified = FALSE;
		if (const auto* Test = TDialogTestAccess::Presentation)
			Test->TaskOptions(Config);
		const auto Result = ShowNativeTaskDialog(Config, Button, Radio, Verified);
		if (FAILED(Result))
			throw std::system_error(static_cast<int>(Result), std::system_category(), "Application error dialog");
		return !Failed && Button != IDCLOSE;
	}

	void TNativeSession::HandleExceptions(HWND Owner) noexcept
	{
		if (Exceptions->Pending.empty() || ReportingException)
			return;
		// Native callbacks and publication have unwound by this loop boundary.
		TCallbackLoopBarrier Barrier;
		ReportingException = true;
		for (const auto& Failure : std::exchange(Exceptions->Pending, {}))
		{
			if (Error || EndingSession)
				break;
			try
			{
				if (const auto Capture = GetCapture())
				{
					SendMessageW(Capture, WM_CANCELMODE, 0, 0);
					if (GetCapture() == Capture && !ReleaseCapture())
						NativeError("Release capture after exception");
				}
				if (Error || EndingSession)
					break;
				if (ApplicationEvents.HasListener(&TApplicationEvents::GetOnException))
				{
					TDispatchScope Dispatch(Context);
					ApplicationEvents.Dispatch(&TApplicationEvents::GetOnException,
						[&](auto& Slot)
						{
							Slot.Invoke(Failure);
							return !Error;
						});
				}
				else if (!ContinueAfterException(*this, Owner, Failure))
					ReportFatal(Failure);
			}
			catch (...)
			{
				ReportFatal(Failure);
			}
		}
		ReportingException = false;
	}

}

TModalResult TForm::ShowModal(TForm& Owner, int ShowCommand)
{
	Detail::TCallbackLoopBarrier CallbackBarrier;
	TDispatchScope Scope(GetContext());
	CheckRealizationReady();
	if (FormStyle_ == TFormStyle::MDIChild)
		throw std::invalid_argument("An MDI document cannot be shown modally.");
	if (GetMode() != TCreationMode::Runtime || Owner.GetMode() != TCreationMode::Runtime || &Owner.GetContext() != &GetContext() ||
		!Owner.IsApplicationReady() || !Owner.HandleAllocated() || GetParent() || UseOwnerCommands_ || &Owner == this)
		throw std::invalid_argument("Modal execution requires a ready Runtime dialog and realized local owner.");
	const auto Session = Session_;
	const auto Dialog = Endpoint_;
	const auto OwnerEndpoint = Owner.Endpoint_;
	const TComponentRef<TForm> Self(*this);
	if (Session->Error || (Session->RunningId && Session->Stopped))
		throw std::logic_error("Native session is unavailable.");
	if (!Detail::ModalOwnerCurrent(Session, OwnerEndpoint))
		throw std::logic_error("Nested modal owner must be the active dialog.");
	for (const auto& Frame : Session->Modals)
		if (Frame->Dialog == Dialog)
			throw std::logic_error("Dialog modal execution is already active.");
	if (Session->FileDialogDepth || Owner.GetNativePopupActive())
		throw std::logic_error("Modal entry requires completed native popup tracking.");
	Detail::TModalRetirementFrame Retirement(GetContext());
	if (!WindowOwner_.GetIdentity())
		SetWindowOwner(TComponentRef<TForm>(Owner));
	if (WindowOwner_.Get() != &Owner)
		throw std::invalid_argument("Modal owner differs from the configured window owner.");
	if (!Session->RunningId && Session->Modals.empty())
		Session->Stopped = false;
	Detail::TProcessPumpLifetime ProcessLifetime{ !Session->RunningId && Session->Modals.empty() ? Session.get() : nullptr };
	Detail::TPumpFrame Pump(*Session);
	auto Frame = std::make_shared<Detail::TModalFrame>();
	Frame->Dialog = Dialog;
	Frame->Owner = OwnerEndpoint;
	Frame->OwnerWindow = OwnerEndpoint->Window;
	Frame->OwnerGeneration = OwnerEndpoint->Generation;
	const auto PreviousActive = GetActiveWindow();
	Frame->Focus = GetFocus();
	const auto Snapshot = Session->Forms;
	for (const auto& Weak : Snapshot)
		if (auto Endpoint = Weak.lock(); Endpoint && Endpoint->Window && Endpoint != Dialog)
		{
			auto* Form = Endpoint->Self.Get();
			auto* Current = Form;
			while (Current && Current != &Owner)
				Current = Current->WindowOwner_.Get();
			if (Current)
			{
				Frame->Leases.push_back({ Endpoint, Endpoint->Window, Endpoint->Generation, false, Form->GetEnabled() });
				Detail::TFormAccess::PrepareInputs(*Form, *Frame);
			}
		}
	Detail::TExceptionLoop Exceptions(Session->Exceptions);
	Session->Modals.push_back(Frame);
	Detail::TModalPublicationCompletion Publication(Session->Context);
	bool Quit = false;
	int QuitCode = 0;
	std::exception_ptr SetupFailure;
	try
	{
		Detail::TCallbackFailureScope Callbacks(Detail::TProjectionContext::Throwing);
		Frame->DialogWindow = Dialog->Window;
		Frame->DialogGeneration = Dialog->Generation;
		Visible_ = ShowCommand != SW_HIDE;
		RealizeNative(false);
		if (!Self || !Detail::EndpointCurrent(OwnerEndpoint, Frame->OwnerWindow, Frame->OwnerGeneration))
			throw std::logic_error("Modal realization was superseded.");
		Frame->DialogWindow = Dialog->Window;
		Frame->DialogGeneration = Dialog->Generation;
		Detail::TFormAccess::Barrier(Session, Frame);
		for (auto& Lease : Frame->Leases)
			if (Detail::EndpointCurrent(Lease.Endpoint, Lease.Window, Lease.Generation))
			{
				Detail::CallbackSendMessage(Lease.Window, WM_CANCELMODE, 0, 0);
				if (!Detail::EndpointCurrent(Lease.Endpoint, Lease.Window, Lease.Generation) || Frame->Result)
					break;
				Lease.Disabled = IsWindowEnabled(Lease.Window) != FALSE;
				if (Lease.Disabled)
					Detail::CallbackNative(
						[&]
						{
							EnableWindow(Lease.Window, FALSE);
						});
			}
		if (!Frame->Result && Detail::EndpointCurrent(Dialog, Frame->DialogWindow, Frame->DialogGeneration))
		{
			Detail::TCallbackLoopBarrier Boundary;
			Detail::ShowFormWindow(Frame->DialogWindow, ShowCommand == SW_SHOWNORMAL ? Detail::StateShowCommand(WindowState_) : ShowCommand);
		}
		if (auto Hook = std::exchange(Detail::ModalSetupHook, nullptr); Hook && Self)
			Hook(*Self.Get());
		Detail::TCallbackFailureScope::Check();
	}
	catch (...)
	{
		SetupFailure = std::current_exception();
	}
	if (!SetupFailure)
		Detail::TDialogHandoffScope::Enter(Owner);
	std::optional<Detail::TModalEventScope> EventScope(std::in_place, *Session, !SetupFailure);
	if (!SetupFailure)
		Detail::TAccessibilityAccess::Checkpoint(Session->Context);
	if (!SetupFailure)
		try
		{
			while (!Frame->Result && !Session->Stopped && !Session->Error && !Session->Modals.empty() && Session->Modals.back() == Frame &&
				Detail::EndpointCurrent(Dialog, Frame->DialogWindow, Frame->DialogGeneration) &&
				Detail::EndpointCurrent(OwnerEndpoint, Frame->OwnerWindow, Frame->OwnerGeneration))
			{
				Session->HandleExceptions(Frame->DialogWindow);
				if (Session->Stopped || Frame->Result || !Self)
					break;
				const bool Continue = Detail::TFormAccess::Step(Session, Self, QuitCode, Pump, Frame);
				Retirement.Drain();
				Detail::TAccessibilityAccess::Checkpoint(Session->Context);
				if (!Continue)
				{
					Quit = true;
					break;
				}
			}
		}
		catch (...)
		{
			Session->ReportFatal(std::current_exception());
		}
	if (!SetupFailure)
		Session->HandleExceptions(Detail::EndpointCurrent(Dialog, Frame->DialogWindow, Frame->DialogGeneration) ? Frame->DialogWindow : nullptr);
	Session->Modals.pop_back();
	for (const auto& Lease : Frame->Leases)
		if (Detail::EndpointCurrent(Lease.Endpoint, Lease.Window, Lease.Generation))
			Detail::TCommandAccess::Advance(Lease.Endpoint->InputGeneration);
	Detail::RestoreLeases(Frame);
	const auto Previous = std::ranges::find(Frame->Leases, PreviousActive, &Detail::TEnableLease::Window);
	if (Previous != Frame->Leases.end() && Detail::EndpointCurrent(Previous->Endpoint, PreviousActive, Previous->Generation) &&
		IsWindowVisible(PreviousActive) && IsWindowEnabled(PreviousActive))
	{
		auto* Focus = Frame->FocusControl.Get();
		const bool RestoreFocus = Focus && Focus->Handle_ == Frame->FocusHandle && Focus->NativeGeneration_ == Frame->FocusGeneration &&
			IsChild(PreviousActive, Frame->Focus) && IsWindowVisible(Frame->Focus) && IsWindowEnabled(Frame->Focus);
		const auto Active = GetActiveWindow();
		if (Active && Active == Frame->DialogWindow && Detail::EndpointCurrent(Dialog, Active, Frame->DialogGeneration))
		{
			if (RestoreFocus)
				Previous->Endpoint->FocusSave = Frame->Focus;
			SetActiveWindow(PreviousActive);
		}
		else if (Active == PreviousActive && RestoreFocus)
			Detail::TFormAccess::Focus(*Focus, Frame->Focus);
	}
	// Restore the owner before hiding the active dialog so Windows can return focus to it.
	if (Self && Frame->Result && !SetupFailure && !Session->Error && !Session->Stopped && !Quit &&
		Detail::EndpointCurrent(Dialog, Frame->DialogWindow, Frame->DialogGeneration))
	{
		try
		{
			const auto State = Self.Get()->Presentation_;
			const Detail::TFormPresentation::TChange Closing(State->Closing);
			Self.Get()->SetVisible(false);
		}
		catch (...)
		{
			Session->ReportFatal(std::current_exception());
		}
	}
	Session->ApplicationEvents.ObserveException(*Session);
	if (Self && Dialog->Window == Frame->DialogWindow && Dialog->Generation == Frame->DialogGeneration)
		Self.Get()->ReleaseHandle();
	Publication.Complete();
	EventScope.reset();
	if (Quit)
		PostQuitMessage(QuitCode);
	if (!Session->RunningId && Session->Modals.empty())
		Detail::StopIdleTimers(*Session);
	if (SetupFailure)
		std::rethrow_exception(SetupFailure);
	if (Session->Error || Session->Stopped || Quit || !Self || !Detail::EndpointCurrent(OwnerEndpoint, Frame->OwnerWindow, Frame->OwnerGeneration))
		return TModalResult::Aborted;
	return Frame->Result.value_or(TModalResult::Aborted);
}

namespace Detail
{
	bool TFormAccess::Step(const std::shared_ptr<TNativeSession>& Session, TComponentRef<TForm> Loop, int& QuitCode, TPumpFrame& Pump,
		const std::shared_ptr<TModalFrame>& Modal, TPumpMode Mode)
	try
	{
		// Only idle work and a retrieved message can fail as application
		// turns. A failure during retrieval must not repeat the same turn.
		Pump.Delivering = false;
		const bool Drain = Mode == TPumpMode::Drain;
		const auto PreviousTurn = Session->DeferredTurn;
		if (Session->DeferredNextTurn == UINT64_MAX)
			FatalNativeCleanup();
		Session->DeferredTurn = ++Session->DeferredNextTurn;

		struct TTurnIdentity
		{
			TNativeSession& S;
			std::uint64_t Previous;

			~TTurnIdentity()
			{
				S.DeferredTurn = Previous;
			}
		} Identity{ *Session, PreviousTurn };

		Pump.BeginTurn();

		struct TTurn
		{
			TPumpFrame& Pump;

			~TTurn()
			{
				Pump.EndTurn();
			}
		} Turn{ Pump };

		TCallbackLoopBarrier CallbackBarrier;
		const auto Alive = [&]
		{
			return (Loop ? Loop.Get()->HandleAllocated() : Drain && !Session->RunningId && !Modal) &&
				(!Session->Stopped || (Drain && !Session->RunningId)) && !Session->Error &&
				(!Modal ||
					(!Session->Modals.empty() && Session->Modals.back() == Modal &&
						EndpointCurrent(Modal->Dialog, Modal->DialogWindow, Modal->DialogGeneration) &&
						EndpointCurrent(Modal->Owner, Modal->OwnerWindow, Modal->OwnerGeneration))) &&
				(Session->Modals.empty() || !Session->Modals.back()->Result);
		};
		if ((Modal || Drain) && !Alive())
			return !Drain;
		MSG Queued{};
		const auto QueueEmpty = [&]
		{
			TNativeCommandDrain::TNativeLoop Native(NativeCommandDrain);
			TModalPublicationRetrieval Publication(Modal ? &Session->Context : nullptr, TModalPublicationRetrieval::TKind::Peek);
			return !PeekMessageW(&Queued, nullptr, 0, 0, PM_NOREMOVE);
		};
		const bool IdleBoundary = QueueEmpty();
		if (!Alive())
			return !Drain;
		if (Drain && Queued.message == WM_QUIT)
			return false;
		if (IdleBoundary && !(Session->Exceptions && Session->Exceptions->IdleFailed))
		{
			NativeCommandDrain.ObserveEmpty();
			if (Drain)
				return false;

			Pump.Delivering = true;

			struct TIdleAttempt
			{
				TNativeSession& Session;
				int Thrown = std::uncaught_exceptions();

				~TIdleAttempt()
				{
					if (Session.Exceptions && (!Session.Exceptions->Pending.empty() || std::uncaught_exceptions() > Thrown))
						Session.Exceptions->IdleFailed = true;
				}
			} Attempt{ *Session };

			const bool EnteringIdle = !std::exchange(Session->InIdleEpisode, true);
			if (EnteringIdle && Session->IdleTimers)
			{
				Session->IdleTimers->Publish(TIdleTimerAutoEvent::OnIdle);
				if (!Alive())
					return true;
			}
			bool Done = true;
			const bool NotifyIdle = Session->ApplicationEvents.HasListener(&TApplicationEvents::GetOnIdle);
			if (NotifyIdle)
			{
				Session->ApplicationEvents.Publish(*Session, &TApplicationEvents::GetOnIdle, Done);
				if (!Done || !Alive())
					return true;
			}
			if ((NotifyIdle || (EnteringIdle && Session->IdleTimers)) && (!QueueEmpty() || !Alive()))
				return true;
			if (Session->IdleTimers && Session->IdleTimers->RunIdleWork(Done))
			{
				if (!Done || !Alive())
					return true;
				if (!QueueEmpty() || !Alive())
					return true;
			}
			TDispatchScope Idle(Session->Context);
			TCommandAccess::TUpdatedLists Updated;
			const auto& Snapshot = Pump.CaptureForms();
			for (std::size_t I = 0; I < Snapshot.size(); ++I)
				if (auto State = Snapshot[I].lock(); State && State->Window)
				{
					auto* Physical = State->Self.Get();
					if (!Physical || !Eligible(*Physical))
						continue;
					auto* Root = CommandRoot(*Physical);
					if (!Root)
						continue;
					bool Previous = false;
					for (std::size_t J = 0; J < I; ++J)
						if (auto Prior = Snapshot[J].lock();
							Prior && Prior->Window && Prior->Self && Eligible(*Prior->Self.Get()) && CommandRoot(*Prior->Self.Get()) == Root)
						{
							Previous = true;
							break;
						}
					if (!Previous)
						TCommandAccess::Update(TCommandAccess::State(*Root), TProjectionContext::Reporting, &Updated);
					if (!Alive())
						return true;
				}
		}
		Pump.Delivering = false;
		if (IdleBoundary && Modal)
			TAccessibilityAccess::Checkpoint(Session->Context);
		if (!Alive())
			return true;
		Pump.CaptureInput();
		const auto& Widgets = Pump.Widgets();
		const auto& Bars = Pump.Bars();
		const auto& Endpoints = Pump.Endpoints();
		const auto Design = Session->Design.lock();
		const auto Retrieved = Design ? Design->Epoch : nullptr;
		const auto QueuedSource = Design ? Design->Projection.CaptureQueuedSource(Design, Queued.hwnd) : TQueuedDesignSource{};
		const auto FocusSource = Design ? Design->Projection.CaptureQueuedSource(Design, GetFocus()) : TQueuedDesignSource{};
		const auto StaleProjection = [&](const MSG& M)
		{
			return Design && Design->Projection.StaleRetrievedInput(Design, Retrieved, M);
		};
		auto Popup = TPopupAccess::Capture(Queued);
		MSG Message{};
		const auto Status = [&]
		{
			TNativeCommandDrain::TNativeLoop Native(NativeCommandDrain);
			TModalPublicationRetrieval Publication(Modal ? &Session->Context : nullptr, TModalPublicationRetrieval::TKind::Get);
			// Sent messages can run another pump between the two peeks.
			if (Drain)
				return PeekMessageW(&Message, nullptr, 0, 0, PM_REMOVE);
			return GetMessageW(&Message, nullptr, 0, 0);
		}();
		if (Status == -1)
			NativeError("GetMessageW");
		if (Status == 0 && Drain)
			return false;
		if (Message.message == WM_QUIT)
		{
			QuitCode = static_cast<int>(Message.wParam);
			if (Drain)
				PostQuitMessage(QuitCode);
			return false;
		}
		Pump.Delivering = true;
		// A receiver wake belongs to the context even if the form changed during GetMessage.
		if (Message.message == TTimerService::DispatcherMessage && Message.hwnd &&
			GetClassLongPtrW(Message.hwnd, GCLP_WNDPROC) == reinterpret_cast<ULONG_PTR>(&TTimerService::WindowProc))
		{
			DispatchMessageW(&Message);
			return true;
		}
		TMenuCommandRequest MenuCommand;
		const auto MenuEndpoint = TCommandAccess::RawMenuCommand(Message) ? std::find_if(Endpoints.begin(), Endpoints.end(),
																				[&](const auto& E)
																				{
																					return E.Window == Message.hwnd;
																				})
																		  : Endpoints.end();
		const bool MenuTarget = MenuEndpoint != Endpoints.end();
		if (MenuTarget && EndpointCurrent(MenuEndpoint->State, MenuEndpoint->Window, MenuEndpoint->Generation))
			MenuCommand = TCommandAccess::CaptureMenu(*MenuEndpoint->State->Self.Get(), LOWORD(Message.wParam));
		// A key can arrive while GetMessage waits on an initially empty queue.
		// Both possible native bindings were captured before sent callbacks can run.
		const auto& Source = QueuedSource.Control && QueuedSource.Window == Message.hwnd ? QueuedSource : FocusSource;
		const auto SourceEndpoint = std::find_if(Endpoints.begin(), Endpoints.end(),
			[&](const auto& Entry)
			{
				return Source.Control && Entry.Window == Source.PhysicalWindow;
			});
		TQueuedShortcut Shortcut{};
		if (Source.Control && Source.Window == Message.hwnd && SourceEndpoint != Endpoints.end() &&
			EndpointCurrent(SourceEndpoint->State, SourceEndpoint->Window, SourceEndpoint->Generation))
			Shortcut = TCommandAccess::CaptureShortcut(*SourceEndpoint->State->Self.Get(), SourceEndpoint->Commands, Message);
		if (Message.hwnd != Queued.hwnd || Message.message != Queued.message || Message.wParam != Queued.wParam || Message.lParam != Queued.lParam)
			Popup = TPopupAccess::Capture(Message);
		TDispatchScope Dispatch(Session->Context);
		if (ConsumeGestureEscape(Message.message, Message.wParam, (HIWORD(Message.lParam) & KF_REPEAT) != 0) ||
			DragModifier(*Session, Message.message, Message.wParam))
			return true;
		TPopupMessageFrame PopupFrame(*Session, Popup, Message);
		TDesignMessageFrame DesignFrame(*Session, Retrieved, Message);
		TWidgetMessageFrame WidgetFrame(*Session, Widgets, Pump.Mouse(), Message);
		TNativeOwnerMessageFrame BarFrame(*Session, Bars, Message);
		if (Modal && !Alive())
			return true;
		const bool RecoveryTrigger = Message.message != WakeMessage && Message.message != LayoutMessage && Message.message != DpiCompletionMessage &&
			Message.message != WM_PAINT && Message.message != WM_NCPAINT && Message.message != WM_SYNCPAINT && Message.message != WM_ERASEBKGND &&
			(!Session->DeferredRecoveryMessage || Session->DeferredRecoveryMessage(Message.hwnd, Message.message));
		if (RecoveryTrigger)
		{
			if (Session->Exceptions)
				Session->Exceptions->IdleFailed = false;
			Session->DeliverDeferred();
			TDeferredAccess::Recover(*Session, Pump);
			if (!Session->Error && Loop)
				TLayoutAccess::NativeMessage(*Loop.Get(), false);
		}
		TNativeControlOwnerAccess::RetrievedHook(Message);
		TWidgetAccess::RetrievedHook(Widgets, Message, Pump.Mouse());
#ifdef DCL_RUNTIME_INSTRUMENTED
		if (Retrieved)
			Design->Projection.Retrieved(*Retrieved, Message);
#endif
		if (!Alive() || (Message.message == WakeMessage && !Message.hwnd))
			return true;
		if (TControlInputAccess::Stale(Pump.Mouse(), Message) || TWidgetAccess::Stale(Widgets, Message) ||
			TNativeControlOwnerAccess::Stale(Bars, Message) || TPopupAccess::Stale(Popup))
			return true;
		if (Session->HintSource && CancelsHoverHint(Message.message))
		{
			CancelHoverHint(*Session);
			if (!Alive())
				return true;
		}
		if (RouteFindDialogMessage(Message))
			return true;
		const auto RootWindow = Message.hwnd ? InputRoot(Pump, Message.hwnd) : nullptr;
		auto Endpoint = std::find_if(Endpoints.begin(), Endpoints.end(),
			[&](const auto& Entry)
			{
				return Entry.Window == RootWindow;
			});
		const bool InputMessage =
			WidgetUserInput(Message.message) || Message.message == BM_CLICK || Message.message == WM_COMMAND || Message.message == WM_NOTIFY;
		const bool ApplicationMessage = Endpoint != Endpoints.end() && EndpointCurrent(Endpoint->State, Endpoint->Window, Endpoint->Generation) &&
			Message.message != WakeMessage && Message.message != LayoutMessage && Message.message != DpiCompletionMessage &&
			Message.message != GridFocusMessage && Message.message != AccessibilityCommandMessage;
		if (ApplicationMessage)
		{
			const bool EndIdle = std::exchange(Session->InIdleEpisode, false);
			if (Session->IdleTimers && !Session->IdleTimers->Timers.empty())
			{
				const auto Current = [&]
				{
					return Alive() && EndpointCurrent(Endpoint->State, Endpoint->Window, Endpoint->Generation) &&
						!TWidgetAccess::Stale(Widgets, Message) && !TControlInputAccess::Stale(Pump.Mouse(), Message) &&
						!TNativeControlOwnerAccess::Stale(Bars, Message) && !TPopupAccess::Stale(Popup);
				};
				if (EndIdle)
				{
					Session->IdleTimers->Publish(TIdleTimerAutoEvent::OnIdleEnd);
					if (!Current())
						return true;
				}
				const auto Code = Message.message;
				const bool UserInput = (Code >= WM_KEYFIRST && Code <= WM_KEYLAST) || (Code >= WM_MOUSEFIRST && Code <= WM_MOUSELAST) ||
					(Code >= WM_NCMOUSEMOVE && Code <= WM_NCXBUTTONDBLCLK);
				if (UserInput && Endpoint->State->InputGeneration == Endpoint->InputGeneration && Eligible(*Endpoint->State->Self.Get()) &&
					!StaleProjection(Message))
				{
					Session->IdleTimers->Publish(TIdleTimerAutoEvent::OnUserInput);
					if (!Current() || Endpoint->State->InputGeneration != Endpoint->InputGeneration || !Eligible(*Endpoint->State->Self.Get()))
						return true;
				}
			}
		}
		if (Endpoint != Endpoints.end() && EndpointCurrent(Endpoint->State, Endpoint->Window, Endpoint->Generation))
			if (auto* Target = InputControl(Message.hwnd);
				Target && !PrepareInput(*Target, Message.hwnd, Message.message, Message.wParam, Message.lParam))
				return true;
		if (TControlInputAccess::Stale(Pump.Mouse(), Message) || TWidgetAccess::Stale(Widgets, Message) ||
			TNativeControlOwnerAccess::Stale(Bars, Message) || TPopupAccess::Stale(Popup))
			return true;
		if (InputMessage &&
			(Endpoint == Endpoints.end() || !EndpointCurrent(Endpoint->State, Endpoint->Window, Endpoint->Generation) ||
				Endpoint->State->InputGeneration != Endpoint->InputGeneration || !Eligible(*Endpoint->State->Self.Get())))
			return true;
		auto* Physical = Endpoint != Endpoints.end() && EndpointCurrent(Endpoint->State, Endpoint->Window, Endpoint->Generation)
			? Endpoint->State->Self.Get()
			: nullptr;
		if (Physical && Message.message == WM_COMMAND &&
			(!TCommandAccess::SemanticCurrent(*Physical, Endpoint->Commands) || (!MenuTarget && TCommandAccess::Stale(Endpoint->Commands, Message))))
			return true;
		if (MenuTarget && !TCommandAccess::MenuRequestCurrent(MenuCommand))
			return true;
		if (StaleProjection(Message))
		{
			if (Physical && Shortcut.Action)
			{
				const auto Current = [&]
				{
					return Alive() && Design->Projection.QueuedSourceCurrent(Source) &&
						EndpointCurrent(Endpoint->State, Endpoint->Window, Endpoint->Generation) &&
						Endpoint->State->InputGeneration == Endpoint->InputGeneration;
				};
				TCommandAccess::DispatchShortcut(*Physical, Shortcut, Current);
			}
			return true;
		}
		if (Physical && Eligible(*Physical) && Message.message >= WM_KEYFIRST && Message.message <= WM_KEYLAST)
		{
			auto* Frame = Physical->FormStyle_ == TFormStyle::MDIForm ? Physical : Physical->Presentation_->DocumentFrame.Get();
			if (Frame && Frame->Presentation_->MDIClient && TranslateMDISysAccel(Frame->Presentation_->MDIClient, &Message))
				return true;
		}
		if (Physical && Eligible(*Physical))
		{
			auto& Hooks = Session->ApplicationEvents;
			const auto Offer = [&](auto Event, const auto& Argument)
			{
				auto* Control = InputControl(Message.hwnd);
				const auto Target = Control ? TComponentRef<TWinControl>(*Control) : TComponentRef<TWinControl>{};
				const auto Generation = Control ? TNativeAccessibilityAccess::Generation(*Control) : 0;
				const auto Current = [&]
				{
					return Alive() && EndpointCurrent(Endpoint->State, Endpoint->Window, Endpoint->Generation) &&
						Endpoint->State->InputGeneration == Endpoint->InputGeneration && Eligible(*Physical) &&
						InputRoot(Pump, Message.hwnd) == Endpoint->Window &&
						(!Control ||
							(Target && Target.Get() == InputControl(Message.hwnd) &&
								TNativeAccessibilityAccess::Generation(*Control) == Generation)) &&
						!TControlInputAccess::Stale(Pump.Mouse(), Message) && !TWidgetAccess::Stale(Widgets, Message) &&
						!TNativeControlOwnerAccess::Stale(Bars, Message) && !TPopupAccess::Stale(Popup) && !StaleProjection(Message) &&
						TCommandAccess::SemanticCurrent(*Physical, Endpoint->Commands) && !TCommandAccess::Stale(Endpoint->Commands, Message) &&
						(!MenuTarget || TCommandAccess::MenuRequestCurrent(MenuCommand));
				};
				if (!Current())
					return false;
				return Hooks.Offer(Event, Argument, Current) || !Current();
			};
			const bool CanOffer = ApplicationMessage && (!Endpoint->Commands.State || !Endpoint->Commands.State->RetiringInput);
			if (CanOffer && Hooks.HasListener(&TApplicationEvents::GetOnMessage) && Offer(&TApplicationEvents::GetOnMessage, Message))
				return true;
			if (TEmbeddedFrame::RouteKey(Physical->GetHandle(), Message))
				return true;
			if (Session->Menus && Session->Menus->Route(*Physical, Message.hwnd, Message.message, Message.wParam, Message.lParam))
				return true;
			if (TCollectionAccess::LocalKey(*Physical, Message))
				return true;
			if (CanOffer && Hooks.HasListener(&TApplicationEvents::GetOnShortCut))
			{
				if (const auto Chord = TCommandAccess::ApplicationShortcut(*Session, *Physical, Message);
					Chord && Offer(&TApplicationEvents::GetOnShortCut, *Chord))
					return true;
			}
			if (TCommandAccess::Translate(*Physical, Message, Endpoint->Commands))
				return true;
		}
		if (StaleProjection(Message) || TWidgetAccess::Stale(Widgets, Message) || TPopupAccess::Stale(Popup) || !Alive())
			return true;
		if ((Design && Design->Projection.DeliverPreviewKey(Design, Message)))
			return true;
		UINT DialogCommand = 0;
		bool TraverseTab = false;
		HWND TabFocus = nullptr;
		bool FocusedPushButton = false;
		Physical = Endpoint != Endpoints.end() && EndpointCurrent(Endpoint->State, Endpoint->Window, Endpoint->Generation)
			? Endpoint->State->Self.Get()
			: nullptr;
		if (Physical && Eligible(*Physical))
		{
			if (Message.message == WM_SYSCHAR)
			{
				if (TFormMnemonicAccess::Dispatch(*Physical, static_cast<wchar_t>(Message.wParam)))
					return true;
			}
			else
			{
				TMenuMessageFrame MenuFrame(*Session, MenuCommand, Message);
				TNativeCommandDrain::TNativeLoop Native(NativeCommandDrain);
				const bool CommandKey = (Message.message == WM_KEYDOWN || Message.message == WM_SYSKEYDOWN) &&
					(Message.wParam == VK_ESCAPE || Message.wParam == VK_RETURN);
				// Unclaimed modified Tab keys go to preview and the focused control.
				// The native dialog manager would treat them as ordinary tab traversal.
				const bool Tab = Message.wParam == VK_TAB && Message.message >= WM_KEYFIRST && Message.message <= WM_KEYLAST;
				if (Tab && Message.message == WM_KEYDOWN && !((GetKeyState(VK_CONTROL) | GetKeyState(VK_MENU)) & 0x8000))
				{
					TabFocus = GetFocus();
					const auto Code = SendMessageW(TabFocus, WM_GETDLGCODE, VK_TAB, reinterpret_cast<LPARAM>(&Message));
					if (GetFocus() != TabFocus)
						return true;
					TraverseTab = !(Code & (DLGC_WANTTAB | DLGC_WANTMESSAGE));
				}
				else if (CommandKey)
				{
					// A control may claim the key or change its input state while answering this query.
					const auto Code = SendMessageW(Message.hwnd, WM_GETDLGCODE, Message.wParam, reinterpret_cast<LPARAM>(&Message));
					if (!(Code & DLGC_WANTMESSAGE) && Message.message == WM_KEYDOWN &&
						!((GetKeyState(VK_CONTROL) | GetKeyState(VK_SHIFT) | GetKeyState(VK_MENU)) & 0x8000))
					{
						DialogCommand = Message.wParam == VK_RETURN ? IDOK : IDCANCEL;
						FocusedPushButton = DialogCommand == IDOK && (Code & (DLGC_DEFPUSHBUTTON | DLGC_UNDEFPUSHBUTTON));
					}
				}
				else if (!Tab && IsDialogMessageW(Physical->GetHandle(), &Message))
					return true;
			}
		}
		if (!Alive() || StaleProjection(Message) || (Design && Design->Projection.DeliverPreviewKey(Design, Message)) ||
			TWidgetAccess::Stale(Widgets, Message) || TPopupAccess::Stale(Popup))
			return true;
		if (InputMessage &&
			(Endpoint == Endpoints.end() || !EndpointCurrent(Endpoint->State, Endpoint->Window, Endpoint->Generation) ||
				Endpoint->State->InputGeneration != Endpoint->InputGeneration || !Eligible(*Endpoint->State->Self.Get())))
			return true;
		if (Physical && Message.message == WM_COMMAND &&
			(!TCommandAccess::SemanticCurrent(*Physical, Endpoint->Commands) || (!MenuTarget && TCommandAccess::Stale(Endpoint->Commands, Message))))
			return true;
		if (MenuTarget && !TCommandAccess::MenuRequestCurrent(MenuCommand))
			return true;
		if (TraverseTab)
		{
			const bool Reverse = GetKeyState(VK_SHIFT) < 0;
			const auto Next = NextTabStop(*Physical, TabFocus, Reverse);
			if (Next)
			{
				// Composite stops need the traversal direction during WM_SETFOCUS.
				const auto Previous = std::exchange(Session->ReverseTabTarget, Reverse ? Next : nullptr);
				SetFocus(Next);
				Session->ReverseTabTarget = Previous;
			}
			return true;
		}
		if (DialogCommand)
		{
			if (FocusedPushButton && Message.hwnd == GetFocus() && FocusableWindow(Physical->GetHandle(), Message.hwnd))
			{
				auto* Button = TComponentAccess::As<TButtonControl>(InputControl(Message.hwnd));
				if (Button && Button->GetHandle() == Message.hwnd)
					TButtonAccess::DialogClick(*Button);
				else
					SendMessageW(Message.hwnd, BM_CLICK, 0, 0);
				return true;
			}
			if (auto* Button = DialogCommandButton(*Physical, DialogCommand))
			{
				TButtonAccess::DialogClick(*Button);
				return true;
			}
		}
		TranslateMessage(&Message);
		{
			TMenuMessageFrame MenuFrame(*Session, MenuCommand, Message);
			TNativeCommandDrain::TNativeLoop Native(NativeCommandDrain);
			DispatchMessageW(&Message);
		}
		return true;
	}
	catch (...)
	{
		if (Pump.Delivering)
			Session->Report(std::current_exception());
		else
			Session->ReportFatal(std::current_exception());
		return true;
	}
}

namespace Detail
{
	std::uint64_t TFormTestAccess::CurrentTurn(const TForm& F) noexcept
	{
		return F.Session_->DeferredTurn;
	}

	std::uint64_t TFormTestAccess::WakePosts(const TForm& F) noexcept
	{
		return F.Session_->WakePosts;
	}

	void TFormTestAccess::ProjectButton(TButton& C) noexcept
	{
		TButtonAccess::ProjectNoThrow(C, Detail::TNativePublicationPurpose::SourceChange, Detail::TNativePresentationMode::Live);
	}

	void TFormTestAccess::RaiseDeferred(TForm& F, std::exception_ptr Error, TDeferredFailureSource Source) noexcept
	{
		F.Session_->ReportDeferred(std::move(Error), Source);
	}

	void TFormTestAccess::DeliverDeferred(TForm& F) noexcept
	{
		F.Session_->DeliverDeferred();
	}

	void TFormTestAccess::WithPump(TForm& Form, void (*Actor)(TForm&, TPumpFrame&, void*), void* Data)
	{
		TPumpFrame Pump(*Form.Session_);
		Actor(Form, Pump, Data);
	}

	bool TFormTestAccess::PumpStep(TForm& Form, TPumpFrame& Pump, int& Quit)
	{
		return TFormAccess::Step(Form.Session_, TComponentRef<TForm>(Form), Quit, Pump);
	}

	TPumpObservation TFormTestAccess::ObservePump(TForm& Form, TPumpFrame& Pump)
	{
		const auto& S = *Form.Session_;
		const auto& P = *Pump.Data;
		const auto* B = P.Published ? &P.Published->Banks[P.Bank] : nullptr;
		return { S.Forms.size(), S.Widgets.size(), S.NativeOwners.size(), S.Forms.capacity(), S.Widgets.capacity(), S.NativeOwners.capacity(),
			P.Ready.get(), P.Published.get(), B ? B->Widgets.data() : nullptr, B ? B->Bars.data() : nullptr, B ? B->Endpoints.data() : nullptr,
			B ? B->Widgets.size() : 0, B ? B->Bars.size() : 0, B ? B->Endpoints.size() : 0 };
	}

	void TFormTestAccess::PrepareRegistration(TForm& Form, TWinControl& Control)
	{
		if (auto* F = Control.FormWindow())
		{
			TPumpRegistration Preparation(*Form.Session_, F->Endpoint_);
		}
		else if (Control.Widget_)
		{
			TPumpRegistration Preparation(*Form.Session_, Control.Widget_);
		}
		else if (Control.NativeOwner_)
		{
			TPumpRegistration Preparation(*Form.Session_, Control.NativeOwner_);
		}
		else
			throw std::invalid_argument("Pump registration probe requires a registered control kind.");
	}

	void TFormTestAccess::Reports(void (*Observer)(std::exception_ptr, std::source_location) noexcept)
	{
		NativeReportObserver = Observer;
	}

	bool TFormTestAccess::DeliverQueuedMessage(TForm& Form, int& QuitCode)
	{
		Form.GetContext().CheckThread();
		TPumpFrame Pump(*Form.Session_);
		return TFormAccess::Step(Form.Session_, TComponentRef<TForm>(Form), QuitCode, Pump);
	}

	TFormCounts TFormTestAccess::Counts(TForm& Form)
	{
		Form.GetContext().CheckThread();
		const auto Session = Form.Session_;
		TFormCounts Counts{ 0, Session->Modals.size(), 0 };
		for (const auto& Weak : Session->Forms)
			if (auto Endpoint = Weak.lock(); Endpoint && Endpoint->Window)
				++Counts.Endpoints;
		for (const auto& Frame : Session->Modals)
			Counts.EnableLeases += Frame->Leases.size();
		return Counts;
	}
}

namespace Detail
{
	void TFormAccess::PrepareInputs(TWinControl& Control, TModalFrame& Frame)
	{
		if (!Control.Handle_)
			return;
		Frame.Inputs.emplace_back(Control);
		if (Control.Handle_ == Frame.Focus || (Control.Widget_ && Control.Widget_->Editor == Frame.Focus))
		{
			Frame.FocusControl = TComponentRef<TWinControl>(Control);
			Frame.FocusGeneration = Control.NativeGeneration_;
			Frame.FocusHandle = Control.Handle_;
		}
		for (auto* Child : Control.Controls_)
			if (auto* Window = Child->WindowControl())
				PrepareInputs(*Window, Frame);
	}

	void TFormAccess::Barrier(const std::shared_ptr<TNativeSession>& Session, const std::shared_ptr<TModalFrame>& Frame)
	{
		for (const auto& Lease : Frame->Leases)
			if (EndpointCurrent(Lease.Endpoint, Lease.Window, Lease.Generation))
				TCommandAccess::Advance(Lease.Endpoint->InputGeneration);
		for (const auto& Ref : Frame->Inputs)
			if (auto* Control = Ref.Get(); Control && Control->Handle_)
			{
				const auto Window = Control->Handle_;
				const auto Generation = Control->NativeGeneration_;
				CallbackSendMessage(Window, WM_CANCELMODE, 0, 0);
				if (!Ref || Ref.Get()->Handle_ != Window || Ref.Get()->NativeGeneration_ != Generation)
					continue;
				Control = Ref.Get();
				if (Control->NativeOwner_)
					Control->NativeOwner_->Retire(*Control, false, true);
				if (Control->Widget_)
				{
					const auto State = Control->Widget_;
					TWidgetAccess::Advance(*State);
					const auto Epoch = State->Generation;
					TWidgetSuppression Suppress(State);
					TWidgetAccess::Purge(State, Window, Epoch);
					if (State->Composing)
					{
						const auto Editor = State->Editor ? State->Editor : Window;
						const auto Context = ImmGetContext(Editor);
						if (!Context)
							throw std::runtime_error("Active composition has no native input context.");

						struct TContext
						{
							HWND Window;
							HIMC Context;

							~TContext()
							{
								ImmReleaseContext(Window, Context);
							}
						} Release{ Editor, Context };

						if (!ImmNotifyIME(Context, NI_COMPOSITIONSTR, CPS_CANCEL, 0))
							NativeError("Modal composition cancellation");
						TWidgetAccess::Require(State, Epoch, Window);
						State->Composing = false;
						State->CompositionLimited = false;
						State->CompositionChanged = false;
						TWidgetAccess::Sample(*Ref.Get(), false);
					}
				}
				if (!Ref || Ref.Get()->Handle_ != Window || Ref.Get()->NativeGeneration_ != Generation)
					continue;
				if (GetCapture() == Window &&
					!CallbackNative(
						[&]
						{
							return ReleaseCapture();
						}))
					NativeError("Modal capture release");
				bool Quit = false;
				int Code = 0;

				struct TQuit
				{
					bool& Pending;
					int& Code;

					~TQuit()
					{
						if (Pending)
							PostQuitMessage(Code);
					}
				} Restore{ Quit, Code };

				const auto Drain = [&](UINT First, UINT Last)
				{
					MSG M{};
					while (PeekMessageW(&M, Window, First, Last, PM_REMOVE))
						if (M.message == WM_QUIT && !Quit)
						{
							Quit = true;
							Code = static_cast<int>(M.wParam);
						}
				};
				Drain(WM_KEYFIRST, WM_KEYLAST);
				Drain(WM_MOUSEFIRST, WM_MOUSELAST);
				Drain(WM_CONTEXTMENU, WM_CONTEXTMENU);
				Drain(BM_CLICK, BM_CLICK);
				Drain(WM_COMMAND, WM_COMMAND);
				if (Session->Error || Frame->Result)
					return;
			}
	}
}

namespace Detail
{
	std::shared_ptr<TModalFrame> TFormAccess::BeginNativeDialog(TForm& Owner)
	{
		Owner.CheckRealizationReady();
		const auto Session = Owner.Session_;
		if (Owner.GetMode() != TCreationMode::Runtime || !Owner.HandleAllocated() || Session->Error || !ModalOwnerCurrent(Session, Owner.Endpoint_) ||
			Session->FileDialogDepth || Owner.GetNativePopupActive())
			throw std::logic_error("Native dialog requires a ready Runtime owner with current modal ownership.");
		auto Frame = std::make_shared<TModalFrame>();
		Frame->Owner = Owner.Endpoint_;
		Frame->OwnerWindow = Owner.Handle_;
		Frame->OwnerGeneration = Owner.Endpoint_->Generation;
		Frame->OwnerNativeEnabled = IsWindowEnabled(Owner.Handle_) != FALSE;
		Frame->OwnerLogicalEnabled = Owner.GetEnabled();
		Frame->Focus = GetFocus();
		const auto Snapshot = Session->Forms;
		for (const auto& Weak : Snapshot)
			if (auto Endpoint = Weak.lock(); Endpoint && Endpoint->Window)
			{
				auto* Form = Endpoint->Self.Get();
				auto* Current = Form;
				while (Current && Current != &Owner)
					Current = Current->WindowOwner_.Get();
				if (Current)
				{
					Frame->Leases.push_back({ Endpoint, Endpoint->Window, Endpoint->Generation, false, Form->GetEnabled() });
					PrepareInputs(*Form, *Frame);
				}
			}
		Session->Modals.push_back(Frame);
		try
		{
			Barrier(Session, Frame);
			for (auto& Lease : Frame->Leases)
				if (Lease.Endpoint != Frame->Owner && EndpointCurrent(Lease.Endpoint, Lease.Window, Lease.Generation))
				{
					Lease.Disabled = IsWindowEnabled(Lease.Window) != FALSE;
					if (Lease.Disabled)
						EnableWindow(Lease.Window, FALSE);
				}
		}
		catch (...)
		{
			EndNativeDialog(Frame);
			throw;
		}
		return Frame;
	}

	void TFormAccess::EndNativeDialog(const std::shared_ptr<TModalFrame>& Frame)
	{
		const auto Session = Frame->Owner->Session.lock();
		if (!Session || Session->Modals.empty() || Session->Modals.back() != Frame)
			throw std::logic_error("Native dialog activity was superseded.");
		Session->Modals.pop_back();
		Frame->ClearNativeWindow();
		for (const auto& Lease : Frame->Leases)
			if (EndpointCurrent(Lease.Endpoint, Lease.Window, Lease.Generation))
				TCommandAccess::Advance(Lease.Endpoint->InputGeneration);
		RestoreLeases(Frame);
		if (EndpointCurrent(Frame->Owner, Frame->OwnerWindow, Frame->OwnerGeneration))
		{
			auto* Owner = Frame->Owner->Self.Get();
			const bool Desired = Owner->GetEnabled() != Frame->OwnerLogicalEnabled ? Owner->GetEnabled() : Frame->OwnerNativeEnabled;
			SetNativeEnabledIfChanged(Frame->OwnerWindow, Desired);
		}
	}
}

bool TForm::GetDialogActive() const
{
	GetContext().CheckThread();
	return Session_->FileDialogDepth || !Session_->Modals.empty();
}
