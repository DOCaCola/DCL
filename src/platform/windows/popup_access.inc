std::span<const TComponentRef<TContextMenu>> TButton::DropDownMenus() const
{
	return { &DropDownMenu_, 1 };
}

bool TForm::PreparePopupPoint(POINT Point, bool Keyboard)
{
	if (Keyboard)
		return true;
	RECT Client{};
	if (!GetClientRect(GetHandle(), &Client))
		NativeError("Form context client rectangle");
	if (!ScreenToClient(GetHandle(), &Point))
		NativeError("Form context client mapping");
	return PtInRect(&Client, Point) != FALSE;
}

bool TListView::PreparePopupPoint(POINT Point, bool Keyboard)
{
	if (Keyboard)
		List_->ContextRow = GetFocusedRow();
	else
	{
		LVHITTESTINFO Hit{};
		Hit.pt = Point;
		ScreenToClient(GetHandle(), &Hit.pt);
		List_->ContextRow = ListView_SubItemHitTest(GetHandle(), &Hit);
	}
	return true;
}

namespace Detail
{
	TWinControl* TPopupAccess::LogicalSource(TWinControl& Control)
	{
		auto* Parent = Control.GetParent();
		return !Control.ContextMenu_.GetIdentity() && Parent ? Parent->NativePopupSource(Control) : &Control;
	}

	std::uint64_t TPopupAccess::InputGeneration(TWinControl& Control)
	{
		return Control.NativePopupGeneration();
	}

	namespace
	{
		void ValidatePopupItem(
			const TMenuItem& Item, const TMenuActionScope& Scope, const TMenuItem* Override = nullptr, TComponentRef<TAction> Action = {})
		{
			const auto Ref = &Item == Override ? Action : Item.GetAction();
			if (Ref.GetIdentity() && (!Ref || !Scope.Includes(Ref.Get()->GetActionList().Get())))
				throw std::invalid_argument("Popup action is outside the menu document and the consuming form's action scope.");
			for (std::size_t I = 0; I < Item.GetComponentCount(); ++I)
				ValidatePopupItem(static_cast<const TMenuItem&>(Item.GetComponent(I)), Scope, Override, Action);
		}

		void ValidatePopupItems(
			const TComponent& Popup, const TMenuActionScope& Scope, const TMenuItem* Override = nullptr, TComponentRef<TAction> Action = {})
		{
			for (std::size_t I = 0; I < Popup.GetComponentCount(); ++I)
				ValidatePopupItem(static_cast<const TMenuItem&>(Popup.GetComponent(I)), Scope, Override, Action);
		}
	}

	bool TMenuActionScope::Includes(const TActionList* Actions) const
	{
		if (!Actions)
			return false;
		if (ModuleCommand(*Actions) || Actions == FormActions)
			return true;
		if (!Menu || !Menu->GetClassIdentity().IsA(TContextMenu::StaticIdentity()))
			return false;
		const auto* Document = CommandDocument(*Actions);
		if (!Document)
			return false;
		if (Document == CommandDocument(*Menu))
			return true;
		return Form && FrameCommandRoot(*Actions, Moving, Parent) == Form;
	}

	void TPopupAccess::Register(TContextMenu& Popup)
	{
		auto Session = TNativeSession::Acquire(Popup.GetContext());
		Session->ContextMenus.push_back(Popup.State_);
		Popup.State_->Session = std::move(Session);
	}

	TForm* TPopupAccess::Root(const TPopupConsumer& Consumer, const TControl* Override, TWinControl* Parent)
	{
		return ComponentCommandRoot(*Consumer.Get(), Consumer.Visual(), Override, Parent);
	}

	TForm* TPopupAccess::Root(TControl& Control, const TControl* Override, TWinControl* Parent)
	{
		return ComponentCommandRoot(Control, Override, Parent);
	}

	void TPopupAccess::Validate(TContextMenu& Popup, TControl& Control)
	{
		Validate(Popup, Consumer(Control));
	}

	void TPopupAccess::Validate(TContextMenu& Popup, const TPopupConsumer& Consumer)
	{
		auto* Expected = Root(Consumer);
		if (Consumer.Get()->GetMode() == TCreationMode::Design)
		{
			const auto* Document = CommandDocument(*Consumer.Get());
			const auto* MenuOwner = CommandDocument(Popup);
			if (Document && MenuOwner && Document != MenuOwner && (!Expected || Expected != ComponentCommandRoot(*MenuOwner)))
				throw std::invalid_argument("Design popup consumers require the same document.");
		}
		if (Popup.State_->Consumers && !ModuleCommand(Popup))
			for (const auto& Ref : *Popup.State_->Consumers)
				if (Ref)
				{
					const auto* Existing = Root(Ref);
					if (Expected && Existing && Expected != Existing)
						throw std::invalid_argument("Popup consumers require one command root.");
				}
		if (Expected && !Expected->IsLoading())
			ValidatePopupItems(Popup, { Expected->GetActionList().Get(), &Popup, Expected });
	}

	void TPopupAccess::ValidateParent(TControl& Source, TWinControl* Parent)
	{
		auto* Window = Source.WindowControl();
		if (!Window)
			return;
		if (Window->Session_->ContextMenus.empty() || ComponentCommandRoot(Source) == ComponentCommandRoot(Source, &Source, Parent))
			return;
		for (const auto& Weak : Window->Session_->ContextMenus)
			if (auto State = Weak.lock(); State && State->Source)
			{
				TForm* Expected = nullptr;
				if (State->Consumers)
					for (const auto& Ref : *State->Consumers)
						if (Ref)
						{
							auto* Candidate = Root(Ref, &Source, Parent);
							if (Expected && Candidate && Candidate != Expected && !ModuleCommand(*State->Source.Get()))
								throw std::invalid_argument("Reparented popup consumers require one command root.");
							if (Candidate)
								Expected = Candidate;
						}
				if (Expected && !Expected->IsLoading())
					ValidatePopupItems(*State->Source.Get(), { Expected->GetActionList().Get(), State->Source.Get(), Expected, &Source, Parent });
			}
	}

	void TPopupAccess::ValidateRootConfiguration(TForm& Form, TForm* Owner, bool Delegated)
	{
		const auto Candidate = [&](const TPopupConsumer& Consumer)
		{
			if (Consumer.Get()->GetMode() == TCreationMode::Design)
				return Root(Consumer);
			auto* Control = Consumer.Visual();
			while (Control && !Control->GetClassIdentity().IsA(TForm::StaticIdentity()))
				Control = Control->GetParent();
			auto* Root = const_cast<TForm*>(static_cast<const TForm*>(Control));
			while (Root)
			{
				if (Root == &Form)
				{
					if (!Delegated)
						return Root;
					Root = Owner;
				}
				else
				{
					if (!Root->GetUseOwnerCommands())
						return Root;
					Root = Root->GetWindowOwnerReference().Get();
				}
			}
			return Root;
		};
		for (const auto& Weak : Form.Session_->ContextMenus)
			if (auto State = Weak.lock(); State && State->Source && State->Consumers)
			{
				TForm* Expected = nullptr;
				bool Affected = false;
				for (const auto& Ref : *State->Consumers)
					if (Ref)
					{
						auto* Next = Candidate(Ref);
						Affected = Affected || Next != Root(Ref);
						if (Expected && Next && Expected != Next && !ModuleCommand(*State->Source.Get()))
							throw std::invalid_argument("Owned popup consumers require one command root.");
						if (Next)
							Expected = Next;
					}
				if (Affected && Expected && !Expected->IsLoading())
					ValidatePopupItems(*State->Source.Get(), { Expected->GetActionList().Get(), State->Source.Get(), Expected });
			}
	}

	void TPopupAccess::ValidateActions(TForm& Form, TActionList* List)
	{
		for (const auto& Weak : Form.Session_->ContextMenus)
			if (auto State = Weak.lock(); State && State->Source)
			{
				bool Related = false;
				if (State->Consumers)
					for (const auto& Ref : *State->Consumers)
						if (Ref && Root(Ref) == &Form)
							Related = true;
				if (Related)
					ValidatePopupItems(*State->Source.Get(), { List, State->Source.Get(), &Form });
			}
	}

	void TPopupAccess::ValidateAction(TMenuItem& Item, TComponentRef<TAction> Action)
	{
		const auto State = TCommandAccess::MenuState(Item);
		if (!State || !State->Source)
			return;
		if (State->Consumers)
			for (const auto& Ref : *State->Consumers)
				if (Ref)
					if (auto* Form = Root(Ref); Form && !Form->IsLoading())
						ValidatePopupItems(*State->Source.Get(), { Form->GetActionList().Get(), State->Source.Get(), Form }, &Item, Action);
	}

	void TPopupAccess::ValidateAddition(const TMenuState& Menu, TMenuItem& Item)
	{
		if (Menu.Consumers)
			for (const auto& Ref : *Menu.Consumers)
				if (Ref)
					if (auto* Form = Root(Ref); Form && !Form->IsLoading())
					{
						ValidatePopupItem(Item, { Form->GetActionList().Get(), Menu.Source.Get(), Form });
					}
	}

	void TPopupAccess::Purge(TWinControl& Control)
	{
		const auto Self = TComponentRef<TWinControl>(Control);
		const auto Generation = Control.PopupGeneration_;
		const auto Window = Control.Handle_;
		if (!Window)
			return;
		const HWND Popup = Control.Widget_ ? Control.Widget_->Popup : nullptr;
		const auto RootWindow = GetAncestor(Window, GA_ROOT);

		struct TMessages
		{
			struct TValue
			{
				MSG Message{};
				bool Owned = false;
				std::unique_ptr<TValue> Next;
			};

			std::unique_ptr<TValue> First;
			TValue* Last = nullptr;
			bool Done = false, Quit = false;
			int QuitCode = 0;

			~TMessages() noexcept
			{
				while (First)
				{
					auto Value = std::move(First);
					First = std::move(Value->Next);
					if (Done && Value->Owned)
						continue;
					const auto& M = Value->Message;
					if (IsWindow(M.hwnd) && !PostMessageW(M.hwnd, M.message, M.wParam, M.lParam))
						FatalNativeCleanup();
				}
				if (Quit)
					PostQuitMessage(QuitCode);
			}
		} Messages;

		const auto Drain = [&](HWND Target)
		{
			MSG M{};
			while (PeekMessageW(&M, Target, WM_CONTEXTMENU, WM_CONTEXTMENU, PM_NOREMOVE))
			{
				auto Prepared = std::make_unique<TMessages::TValue>();
				if (!PeekMessageW(&M, Target, WM_CONTEXTMENU, WM_CONTEXTMENU, PM_REMOVE))
					continue;
				if (M.message == WM_QUIT)
				{
					Messages.Quit = true;
					Messages.QuitCode = static_cast<int>(M.wParam);
				}
				else
				{
					Prepared->Message = M;
					auto* Node = Prepared.get();
					if (Messages.Last)
						Messages.Last->Next = std::move(Prepared);
					else
						Messages.First = std::move(Prepared);
					Messages.Last = Node;
					Node->Owned = Source(reinterpret_cast<HWND>(M.wParam)) == Self.Get();
				}
				if (!Self || Self.Get()->Handle_ != Window || Self.Get()->PopupGeneration_ != Generation)
					throw std::logic_error("Context retirement preparation was superseded.");
			}
			if (!Self || Self.Get()->Handle_ != Window || Self.Get()->PopupGeneration_ != Generation)
				throw std::logic_error("Context retirement preparation was superseded.");
		};
		Drain(RootWindow);
		if (Popup && !IsChild(RootWindow, Popup))
			Drain(Popup);
		Messages.Done = true;
	}

	std::shared_ptr<const TPopupConsumers> TPopupAccess::PrepareMeaning(const std::shared_ptr<TMenuState>& State)
	{
		if (!State || !State->Consumers)
			return {};
		const auto Meaning = State->Meaning;
		const auto Consumers = State->Consumers;
		for (const auto& Ref : *Consumers)
			if (auto* Source = Ref.Get())
				Ref.Operations->PrepareMeaning(*Source);
		if (!State->Source || State->Meaning != Meaning || State->Consumers != Consumers)
			throw std::logic_error("Popup meaning preparation was superseded.");
		return Consumers;
	}

	void TPopupAccess::PublishMeaning(const std::shared_ptr<const TPopupConsumers>& Consumers) noexcept
	{
		if (!Consumers)
			return;
		for (const auto& Ref : *Consumers)
			if (auto* Source = Ref.Get())
				Ref.Operations->PublishMeaning(*Source);
	}

	namespace
	{
		std::shared_ptr<const TPopupConsumers> PrepareConsumers(
			const std::shared_ptr<const TPopupConsumers>& Current, const TPopupConsumer& Source, bool Add)
		{
			TPopupConsumers Prepared(0);
			if (Current)
				for (const auto& Ref : *Current)
					if (Ref && Ref.GetIdentity() != Source.GetIdentity())
						Prepared.push_back(Ref);
			if (Add)
				Prepared.emplace_back(Source);
			return Prepared.empty() ? nullptr : std::make_shared<const TPopupConsumers>(std::move(Prepared));
		}
	}

	void TPopupAccess::ValidateControl(TControl& Control, TComponentRef<TContextMenu> Value)
	{
		if (Value.GetIdentity())
		{
			auto* Menu = Value.Get();
			if (!Menu)
				throw std::invalid_argument("ContextMenu requires a live popup.");
			Control.CheckRelationship(*Menu);
			if (Control.GetMode() != Menu->GetMode())
				throw std::invalid_argument("ContextMenu requires matching creation mode.");
			Validate(*Menu, Control);
		}
	}

	void TPopupAccess::PublishControl(TControl& Control, TComponentRef<TContextMenu>& Slot, TComponentRef<TContextMenu> Value,
		const std::shared_ptr<const TPopupConsumers>& Removed, const std::shared_ptr<const TPopupConsumers>& Added) noexcept
	{
		if (Slot)
			Slot.Get()->State_->Consumers = Removed;
		if (Value)
			Value.Get()->State_->Consumers = Added;
		++Control.PopupGeneration_;
		Slot = Value;
	}

	void TPopupAccess::Set(TControl& Control, TComponentRef<TContextMenu> Value)
	{
		SetControlMenu(Control, Control.ContextMenu_, Value);
	}

	bool TPopupAccess::OtherSlotUses(TControl& Control, const TComponentRef<TContextMenu>& Slot)
	{
		if (!Slot)
			return false;
		if (&Slot != &Control.ContextMenu_ && Slot.Get() == Control.ContextMenu_.Get())
			return true;
		return std::ranges::any_of(Control.DropDownMenus(),
			[&](const auto& Ref)
			{
				return &Ref != &Slot && Ref.Get() == Slot.Get();
			});
	}

	void TPopupAccess::SetControlMenu(TControl& Control, TComponentRef<TContextMenu>& Slot, TComponentRef<TContextMenu> Value)
	{
		if (Slot.GetIdentity() == Value.GetIdentity())
			return;
		ValidateControl(Control, Value);
		const auto Old = Slot;
		const auto PreviousOld = Old ? Old.Get()->State_->Consumers : nullptr;
		const auto PreviousNew = Value ? Value.Get()->State_->Consumers : nullptr;
		const auto Removed = OtherSlotUses(Control, Slot) ? PreviousOld : Old ? PrepareConsumers(PreviousOld, Consumer(Control), false) : nullptr;
		const auto Added = Value ? PrepareConsumers(PreviousNew, Consumer(Control), true) : nullptr;
		const auto Self = TComponentRef<TControl>(Control);
		const auto Generation = Control.PopupGeneration_;
		if (Generation == UINT64_MAX)
			throw std::overflow_error("Context generation exhausted.");
		if (auto* Window = Control.WindowControl())
			Purge(*Window);
		if (!Self || Control.PopupGeneration_ != Generation || Slot.GetIdentity() != Old.GetIdentity() ||
			(Old && Old.Get()->State_->Consumers != PreviousOld) ||
			(Value.GetIdentity() && (!Value || Value.Get()->State_->Consumers != PreviousNew)))
			throw std::logic_error("ContextMenu preparation was superseded.");
		if (Value)
			Validate(*Value.Get(), Control);
		PublishControl(Control, Slot, Value, Removed, Added);
		if (auto* RootForm = Root(Control))
			if (auto Commands = TCommandAccess::State(*RootForm))
				TCommandAccess::EndTracking(Commands);
	}

#include "popup_property_writes.inc"

	void TPopupAccess::ConsumerDisposed(TControl& Source) noexcept
	{
		try
		{
			const auto Menu = Source.GetContextMenu();
			if (Menu ||
				std::ranges::any_of(Source.DropDownMenus(),
					[](const auto& Ref)
					{
						return bool(Ref);
					}))
			{
				if (auto* Form = Root(Source))
					if (auto Commands = TCommandAccess::State(*Form))
						TCommandAccess::EndTracking(Commands);
			}
		}
		catch (...)
		{
			FatalNativeCleanup();
		}
	}

	void TPopupAccess::PopupDisposed(TContextMenu& Menu)
	{
		if (!Menu.State_->Consumers)
			return;
		const auto Consumers = Menu.State_->Consumers;
		for (const auto& Ref : *Consumers)
			if (auto* Source = Ref.Get())
				Ref.Operations->PopupDisposed(*Source);
	}

	TPopupConsumer TPopupAccess::Consumer(TControl& Control)
	{
		static constexpr TPopupConsumerOperations Operations{ +[](TComponent& Source) -> const TControl*
			{
				return &static_cast<TControl&>(Source);
			},
			+[](TComponent& Source)
			{
				auto& C = static_cast<TControl&>(Source);
				if (C.PopupGeneration_ == UINT64_MAX)
					throw std::overflow_error("Context generation exhausted.");
				if (auto* Window = C.WindowControl())
					Purge(*Window);
			},
			+[](TComponent& Source) noexcept
			{
				auto& C = static_cast<TControl&>(Source);
				if (C.PopupGeneration_ == UINT64_MAX)
					std::terminate();
				++C.PopupGeneration_;
			},
			+[](TComponent& Source)
			{
				auto& C = static_cast<TControl&>(Source);
				TCommandAccess::Advance(C.PopupGeneration_);
				if (auto* Form = Root(C))
					if (auto Commands = TCommandAccess::State(*Form))
						TCommandAccess::EndTracking(Commands);
			} };
		return { TComponentRef<TComponent>(Control), &Operations };
	}

	TPopupMessageFrame::TPopupMessageFrame(TNativeSession& S, const TPopupStamp& Stamp, const MSG& M)
		: Session(S)
		, Previous(S.PendingPopup)
		, PreviousMessage(S.PendingPopupMessage)
	{
		S.PendingPopup = &Stamp;
		S.PendingPopupMessage = &M;
	}

	TPopupMessageFrame::~TPopupMessageFrame()
	{
		Session.PendingPopup = Previous;
		Session.PendingPopupMessage = PreviousMessage;
	}

	TWinControl* TPopupAccess::Source(HWND Window)
	{
		DWORD Process = 0;
		if (GetWindowThreadProcessId(Window, &Process) != GetCurrentThreadId() || Process != GetCurrentProcessId())
			return nullptr;
		DWORD_PTR Data = 0;
		TWinControl* Control = nullptr;
		if (GetWindowSubclass(Window, &TWinControl::SubclassProcedure, SubclassId, &Data))
			Control = reinterpret_cast<TWinControl*>(Data);
		else if (GetClassLongPtrW(Window, GCLP_WNDPROC) == reinterpret_cast<ULONG_PTR>(&TWinControl::WindowProcedure))
			Control = reinterpret_cast<TWinControl*>(GetWindowLongPtrW(Window, GWLP_USERDATA));
		if (Control && Control->Handle_ == Window)
			return LogicalSource(*Control);
		if (GetWindowSubclass(Window, &TModalPublicationCallback::Subclass<TCollectionAccess::ComboEditProcedure>, ComboEditSubclassId, &Data))
		{
			auto* Combo = reinterpret_cast<TComboBox*>(Data);
			const auto State = Combo->Widget_;
			if (State && State->Self.Get() == Combo && State->Editor == Window)
				return LogicalSource(*Combo);
		}
		if (GetWindowSubclass(Window, &TModalPublicationCallback::Subclass<TCollectionAccess::ListHeaderProcedure>, 0xDC70, &Data))
		{
			auto* List = reinterpret_cast<TListView*>(Data);
			const auto State = List->Widget_;
			if (State && State->Self.Get() == List && State->Header == Window)
				return LogicalSource(*List);
		}
		if (auto* Host = TFormAccess::InputControl(Window);
			Host && std::ranges::find(Host->Input_->InputWindows, Window) != Host->Input_->InputWindows.end())
			return LogicalSource(*Host);
		return nullptr;
	}

	TControl* TPopupAccess::Provider(TControl& Source)
	{
		for (auto* Control = &Source; Control; Control = Control->GetParent())
		{
			if (Control->ContextMenu_.GetIdentity())
				return Control;
			if (Control->GetClassIdentity().IsA(TForm::StaticIdentity()))
				break;
		}
		return nullptr;
	}

	TComponentRef<TControl> TPopupAccess::GraphicRegion(TWinControl& Control, LPARAM L)
	{
		POINT Point{ GET_X_LPARAM(L), GET_Y_LPARAM(L) };
		if ((Point.x == -1 && Point.y == -1) || !TGraphicAccess::HasChildren(Control))
			return {};
		if (!ScreenToClient(Control.Handle_, &Point))
			NativeError("Graphic context client mapping");
		const auto Hit = TGraphicAccess::HitTest(Control, { Point.x, Point.y }, false);
		return Hit ? TComponentRef<TControl>(*Hit.Get()) : TComponentRef<TControl>{};
	}

	TPopupStamp TPopupAccess::Capture(const MSG& M)
	{
		if (M.message != WM_CONTEXTMENU)
			return {};
		auto* Control = Source(reinterpret_cast<HWND>(M.wParam));
		if (!Control)
			return {};
		const auto Region = GraphicRegion(*Control, M.lParam);
		auto* Owner = Provider(Region ? *Region.Get() : *Control);
		const auto Menu = Owner && Owner->ContextMenu_ ? Owner->ContextMenu_.Get()->State_ : nullptr;
		return { TComponentRef<TWinControl>(*Control), Owner ? TComponentRef<TControl>(*Owner) : TComponentRef<TControl>{}, Control->Handle_,
			Control->NativeGeneration_, Control->PopupGeneration_, Owner ? Owner->PopupGeneration_ : 0, Menu ? Menu->Meaning : 0,
			InputGeneration(*Control), Menu, Region, Region ? Region.Get()->ParentRevision_ : 0, Region ? Region.Get()->Input_->Revision : 0,
			Region ? Region.Get()->PopupGeneration_ : 0 };
	}

	bool TPopupAccess::Stale(const TPopupStamp& Stamp)
	{
		if (!Stamp.Source.GetIdentity())
			return false;
		auto* Source = Stamp.Source.Get();
		auto* Region = Stamp.Region.Get();
		return !Source || Source->Handle_ != Stamp.Window || Source->NativeGeneration_ != Stamp.Native ||
			Source->PopupGeneration_ != Stamp.Generation || InputGeneration(*Source) != Stamp.Input ||
			(Stamp.Region.GetIdentity() &&
				(!Region || Region->Parent_ != Source || Region->ParentRevision_ != Stamp.RegionParent ||
					Region->Input_->Revision != Stamp.RegionInput || Region->PopupGeneration_ != Stamp.RegionPopup)) ||
			Provider(Region ? *Region : *Source) != Stamp.Provider.Get() ||
			(Stamp.Provider.GetIdentity() && (!Stamp.Provider || Stamp.Provider.Get()->PopupGeneration_ != Stamp.ProviderGeneration)) ||
			(Stamp.Menu && !Stamp.Menu->Source);
	}

	POINT TPopupAccess::Anchor(TWinControl& Control)
	{
		const auto Self = TComponentRef<TWinControl>(Control);
		const auto Window = Control.Handle_;
		const auto Native = Control.NativeGeneration_;
		const auto Current = [&]
		{
			return Self && Self.Get()->Handle_ == Window && Self.Get()->NativeGeneration_ == Native;
		};
		RECT Client{};
		if (!GetClientRect(Window, &Client))
			NativeError("Context anchor client bounds");
		POINT Point{ Client.left, Client.bottom };
		RECT Selection{};
		bool HasSelection = false;
		const auto Kind = Control.Kind_;
		if (Kind == TWinControl::TNativeKind::TextEdit ||
			(Kind == TWinControl::TNativeKind::ComboBox && static_cast<TComboBox&>(Control).GetStyle() == TComboBoxStyle::DropDown &&
				Control.Widget_->Editor))
		{
			const auto Editor = Kind == TWinControl::TNativeKind::TextEdit ? Window : Control.Widget_->Editor;
			DWORD First = 0, Last = 0;
			SendMessageW(Editor, EM_GETSEL, reinterpret_cast<WPARAM>(&First), reinterpret_cast<LPARAM>(&Last));
			if (!Current())
				return {};
			const auto Position = SendMessageW(Editor, EM_POSFROMCHAR, Last, 0);
			if (!Current())
				return {};
			if (Position != -1)
			{
				POINT P{ GET_X_LPARAM(Position), GET_Y_LPARAM(Position) };
				const auto Font = reinterpret_cast<HFONT>(SendMessageW(Editor, WM_GETFONT, 0, 0));
				if (!Current())
					return {};
				TWindowDc Dc(Editor);
				TNativeDcState Saved(Dc.Value);
				if (Font && !SelectObject(Dc.Value, Font))
					NativeError("Context anchor font");
				TEXTMETRICW Metrics{};
				if (!GetTextMetricsW(Dc.Value, &Metrics))
					NativeError("Context anchor text metrics");
				P.y += Metrics.tmHeight;
				SetLastError(0);
				if (!MapWindowPoints(Editor, Window, &P, 1) && GetLastError())
					NativeError("Context caret mapping");
				Selection = { P.x, P.y - 1, P.x + 1, P.y };
				HasSelection = true;
			}
		}
		else if (Kind == TWinControl::TNativeKind::ListBox)
		{
			const auto Index = SendMessageW(Window, LB_GETCURSEL, 0, 0);
			if (!Current())
				return {};
			if (Index != LB_ERR)
			{
				const auto Result = SendMessageW(Window, LB_GETITEMRECT, Index, reinterpret_cast<LPARAM>(&Selection));
				if (!Current())
					return {};
				HasSelection = Result != LB_ERR;
			}
		}
		else if (Kind == TWinControl::TNativeKind::TreeView)
		{
			const auto Item = TreeView_GetSelection(Window);
			if (!Current())
				return {};
			if (Item)
			{
				HasSelection = TreeView_GetItemRect(Window, Item, &Selection, TRUE) != FALSE;
				if (!Current())
					return {};
			}
		}
		else if (Kind == TWinControl::TNativeKind::ListView)
		{
			const auto Index = ListView_GetNextItem(Window, -1, LVNI_FOCUSED);
			if (!Current())
				return {};
			if (Index >= 0)
			{
				HasSelection = ListView_GetItemRect(Window, Index, &Selection, LVIR_BOUNDS) != FALSE;
				if (!Current())
					return {};
			}
		}
		else if (Control.NativeOwner_)
		{
			const auto Anchor = Control.NativeOwner_->PopupAnchor();
			if (!Current())
				return {};
			if (Anchor)
			{
				Selection = *Anchor;
				HasSelection = true;
			}
		}
		else if (const auto Anchor = Control.NativePopupAnchor())
		{
			Selection = *Anchor;
			HasSelection = true;
		}
		RECT Visible{};
		if (HasSelection && IntersectRect(&Visible, &Selection, &Client))
			Point = { Visible.left, Visible.bottom };
		if (Kind == TWinControl::TNativeKind::ComboBox && !HasSelection)
		{
			COMBOBOXINFO Info{ sizeof(Info) };
			if (!GetComboBoxInfo(Window, &Info))
				NativeError("Context combo geometry");
			if (!Current())
				return {};
			Point = { Info.rcItem.left, Info.rcItem.bottom };
		}
		if (!ClientToScreen(Window, &Point))
			NativeError("Context anchor screen mapping");
		return Point;
	}

	TPopupAccess::TRequest::~TRequest()
	{
		if (auto* C = Forwarding.Get())
			C->Input_->ForwardingContext = false;
	}

	bool TPopupAccess::TRequest::Message(TWinControl& Receiver, HWND Window, WPARAM W, LPARAM L)
	{
		auto* Control = Source(reinterpret_cast<HWND>(W));
		if (!Control)
			return false;
		if (&Control->GetContext() != &Receiver.GetContext())
			return false;
		auto* LogicalReceiver = LogicalSource(Receiver);
		if (Control != LogicalReceiver && !IsChild(LogicalReceiver->Handle_, Control->Handle_))
			return false;
		const MSG M{ Window, WM_CONTEXTMENU, W, L };
		const auto Stamp = Capture(M);
		auto* Owner = Stamp.Provider.Get();
		auto& Target = Stamp.Region ? *Stamp.Region.Get() : static_cast<TControl&>(*Control);
		if (Target.Input_->ForwardingContext || (!Owner && Target.GetOnContextPopup().GetBindingKind() == TEventBindingKind::Empty))
			return false;
		if (Stamp.Region && (!Stamp.Region.Get()->GetVisible() || !TControlInputAccess::Eligible(*Stamp.Region.Get())))
			return true;
		if (Control->GetMode() == TCreationMode::Design)
			return true;
		if ((Owner && !Owner->ContextMenu_) || Control->Suppressed_ || !Control->IsApplicationReady() || !Control->GetVisible() ||
			!Control->GetEnabled() || !TFormAccess::Input(*Control) || !TCollectionAccess::InputActive(*Control))
			return true;
		auto* Physical = TFormAccess::Physical(*Control);
		if (Physical->GetNativePopupActive())
			return true;
		if (GetAncestor(Control->Handle_, GA_ROOT) != Physical->GetHandle())
			return true;
		const auto PhysicalRef = TComponentRef<TForm>(*Physical);
		const auto Session = Control->Session_;
		if (Session->PendingPopup && Session->PendingPopupMessage && Session->PendingPopupMessage->message == WM_CONTEXTMENU &&
			Session->PendingPopupMessage->wParam == W && Session->PendingPopupMessage->lParam == L &&
			Session->PendingPopup->Source.GetIdentity() == Stamp.Source.GetIdentity() &&
			Session->PendingPopup->Region.GetIdentity() == Stamp.Region.GetIdentity() && Stale(*Session->PendingPopup))
			return true;
		POINT Point{ GET_X_LPARAM(L), GET_Y_LPARAM(L) };
		const bool Keyboard = Point.x == -1 && Point.y == -1;
		if (Keyboard)
		{
			if (Source(GetFocus()) != Control)
				return true;
			Point = Anchor(*Control);
		}
		if (!Control->PreparePopupPoint(Point, Keyboard))
			return false;
		if (Stale(Stamp) || !PhysicalRef)
			return true;
		if (Target.GetOnContextPopup().GetBindingKind() != TEventBindingKind::Empty)
		{
			POINT Local{ GET_X_LPARAM(L), GET_Y_LPARAM(L) };
			if (!Keyboard)
			{
				if (!ScreenToClient(Control->Handle_, &Local))
					NativeError("Context request client position");
				if (Stamp.Region)
				{
					Local.x -= Target.NativeBounds_.Left;
					Local.y -= Target.NativeBounds_.Top;
				}
			}
			const TContextPopupArgs Args{ { Local.x, Local.y }, Keyboard };
			bool Handled = false;
			ApplicationCallback(
				[&]
				{
					Target.GetOnContextPopup().Invoke(Args, Handled);
				});
			if (Handled || Stale(Stamp) || !PhysicalRef || !TControlInputAccess::Eligible(Target))
				return true;
		}
		if (!Owner)
		{
			// Default processing can forward the same request to an ancestor.
			Forwarding = TComponentRef<TControl>(Target);
			Target.Input_->ForwardingContext = true;
			return false;
		}
		const auto Ref = Owner->ContextMenu_;
		const auto RootRef = TComponentRef<TForm>(*TFormAccess::CommandRoot(*PhysicalRef.Get()));
		Ref.Get()->Track(*PhysicalRef.Get(), Target, Point,
			[Stamp, PhysicalRef, RootRef, Ref]
			{
				if (Stale(Stamp) || !PhysicalRef || !RootRef || !Ref)
					return false;
				auto* Source = Stamp.Source.Get();
				return Stamp.Provider.Get()->ContextMenu_.GetIdentity() == Ref.GetIdentity() && TFormAccess::Physical(*Source) == PhysicalRef.Get() &&
					TFormAccess::CommandRoot(*PhysicalRef.Get()) == RootRef.Get() && TFormAccess::Input(*Source);
			});
		return true;
	}
}

namespace Detail
{
	POINT TCommandTestAccess::ContextAnchor(TWinControl& C)
	{
		return TPopupAccess::Anchor(C);
	}

	TComponentRef<TWinControl> TCommandTestAccess::ContextSource(HWND W)
	{
		auto* C = TPopupAccess::Source(W);
		return C ? TComponentRef<TWinControl>(*C) : TComponentRef<TWinControl>{};
	}

	TComponentRef<TControl> TCommandTestAccess::ContextProvider(TControl& C)
	{
		auto* P = TPopupAccess::Provider(C);
		return P ? TComponentRef<TControl>(*P) : TComponentRef<TControl>{};
	}
}

TComponentRef<TContextMenu> TControl::GetContextMenu() const
{
	GetContext().CheckThread();
	return ContextMenu_;
}

void TControl::SetContextMenu(TComponentRef<TContextMenu> Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TPopupAccess::Set(*this, Value);
}
