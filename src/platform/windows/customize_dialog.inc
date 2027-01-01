namespace Detail
{
	class TCustomizeForm final : public TForm
	{
	public:
		using TForm::TForm;
		TComponentRef<TCustomizeDlg> Dialog;

		bool CloseCompanion() override
		{
			if (!Dialog)
				return false;
			Dialog.Get()->Close();
			return true;
		}
	};

	class TCustomizeActionList final : public TListBox
	{
	public:
		using TListBox::TListBox;
		std::weak_ptr<TCustomizeState> State;
		bool BeginItemDrag(TPixelPoint) override;
	};

	struct TCustomizeState : std::enable_shared_from_this<TCustomizeState>
	{
		TComponentRef<TCustomizeDlg> Dialog;
		TComponentRef<TActionManager> Manager;
		TComponentPtr<TCustomizeForm> Window;
		std::unique_ptr<TActionPopupLoop> Popups;
		std::vector<TComponentRef<TAction>> Actions;
		TCheckListBox* Bars = nullptr;
		TComboBox* Captions = nullptr;
		TListBox* Categories = nullptr;
		TCustomizeActionList* Palette = nullptr;

		explicit TCustomizeState(TCustomizeDlg& D)
			: Dialog(D)
			, Manager(D.GetActionManager())
			, Window(MakeComponent<TCustomizeForm>(D.GetConstructionContext()))
		{
			Window->Dialog = Dialog;
		}

		static std::shared_ptr<TCustomizeState> For(TActionManager& M)
		{
			return M.CustomizeWindow_.lock();
		}

		static std::shared_ptr<TCustomizeState> Active(TCustomActionBar& B)
		{
			auto* M = B.View_->Manager();
			return M ? For(*M) : nullptr;
		}

		struct TDrag final : TItemDrag
		{
			std::shared_ptr<TCustomizeState> State;
			TComponentRef<TActionClientItem> Item;
			TComponentRef<TAction> Action;

			bool Over(TControl& Target, POINT Point) override
			{
				return State->Over(Item.Get(), Target, Point);
			}

			void Drop(TDragSession& Drag) override
			{
				State->Drop(Drag, Item.Get(), Action);
			}
		};

		std::weak_ptr<TDrag> CurrentDrag;

		void CancelDrag()
		{
			auto Session = ExistingSession(Window->GetContext());
			if (Session && Session->Drag && Session->Drag->ItemDrag && Session->Drag->ItemDrag == CurrentDrag.lock() && Session->Drag->Source)
				TDockingAccess::End(*Session->Drag->Source.Get(), false);
		}

		bool Begin(TWinControl& Control, TPixelPoint Point, TComponentRef<TActionClientItem> Item, TComponentRef<TAction> Action)
		{
			auto Drag = std::make_shared<TDrag>();
			Drag->State = shared_from_this();
			Drag->Item = Item;
			Drag->Action = Action;
			POINT Screen{ Point.X, Point.Y };
			ClientToScreen(Control.GetHandle(), &Screen);
			TDockingAccess::Begin(Control, { Screen.x, Screen.y }, false, -1, false);
			ExistingSession(Control.GetContext())->Drag->ItemDrag = Drag;
			CurrentDrag = Drag;
			return true;
		}

		void OpenPopup(TForm& F, TActionClients& Items, POINT P)
		{
			Popups = std::make_unique<TActionPopupLoop>(F, nullptr);
			Popups->Editing = true;
			Popups->Open(Items, P, 0);
		}

		void Open(TCustomActionBar& Bar, TActionClientItem& I)
		{
			if (!I.GetComponentCount())
				return;
			if (!Bar.View_->Popup && (!Popups || Popups->Heading.Get() != &Bar))
				Popups = std::make_unique<TActionPopupLoop>(*ParentForm(Bar), &Bar);
			if (!Popups)
				return;
			Popups->Editing = true;
			auto& Levels = Popups->Levels;
			const auto At = std::ranges::find_if(Levels,
				[&](const auto& E)
				{
					return E.View.Get() == &Bar;
				});
			const auto Depth = At == Levels.end() ? 0 : static_cast<std::size_t>(At - Levels.begin() + 1);
			if (Depth < Levels.size() && Levels[Depth].View.Get()->View_->Items() == &I)
				return;
			auto R = Bar.GetItemRect(I);
			POINT P{ Bar.View_->Popup ? R.right : R.left, Bar.View_->Popup ? R.top : R.bottom };
			ClientToScreen(Bar.GetHandle(), &P);
			Popups->Open(I, P, Depth);
		}

		static TCustomActionBar* DropBar(TControl* Target)
		{
			return Target && Target->GetClassIdentity().IsA(TCustomActionBar::StaticIdentity()) ? static_cast<TCustomActionBar*>(Target) : nullptr;
		}

		bool Over(TActionClientItem* DraggedItem, TControl& C, POINT P)
		{
			auto* B = DropBar(&C);
			if (!Manager || !B || B->View_->Manager() != Manager.Get() || !B->IsBarShown())
				return false;
			for (auto* Parent = static_cast<TComponent*>(B->View_->Items()); Parent; Parent = Parent->GetOwner())
				if (Parent == DraggedItem)
					return false;
			auto* I = B->View_->Hit(P);
			B->View_->Choose(I);
			if (I && I != DraggedItem && I->GetComponentCount())
				Open(*B, *I);
			return true;
		}

		void Drop(TDragSession& D, TActionClientItem* Item, TComponentRef<TAction> Action)
		{
			if (!Dialog || !Manager || For(*Manager.Get()).get() != this)
				return;
			auto* Bar = DropBar(D.Target.Get());
			if (Bar && D.Accepted)
			{
				auto* Parent = Bar->View_->Items();
				POINT P{ D.Object.ScreenPosition.X, D.Object.ScreenPosition.Y };
				ScreenToClient(Bar->GetHandle(), &P);
				std::size_t Index = 0;
				for (; Index < Parent->GetComponentCount(); ++Index)
				{
					const auto& Other = Parent->GetItem(Index);
					const auto R = Bar->GetItemRect(Other);
					if (!IsRectEmpty(&R) && (Bar->View_->Popup ? P.y < (R.top + R.bottom) / 2 : P.x < (R.left + R.right) / 2))
						break;
				}
				if (Item && Item->GetOwner() == Parent)
				{
					for (std::size_t I = 0; I < Index; ++I)
						if (&Parent->GetItem(I) == Item)
						{
							--Index;
							break;
						}
				}
				if (!Item && Action)
				{
					Item = &Parent->AddItem();
					Item->Action = Action;
				}
				if (!Item)
					return;
				Parent->MoveItem(*Item, Index);
			}
			else if (!Bar && Item)
				Item->GetOwner()->Erase(*Item);
			else
				return;
			Popups.reset();
			TActionCustomization::Save(*Manager.Get());
		}

		void Context(TCustomActionBar& Bar, TActionClientItem& I, TPixelPoint Position)
		{
			auto Menu = MakeComponent<TPopupActionBar>(Dialog.Get()->GetConstructionContext());
			auto Commands = MakeComponent<TActionManager>(Dialog.Get()->GetConstructionContext());
			Commands->ColorMap = Manager.Get()->GetColorMap();
			auto& Root = Commands->AddActionBar();
			Menu->ActionBar = TComponentRef<TActionBarItem>(Root);
			TComponentRef<TActionClientItem> Item(I);
			auto Add = [&](std::wstring_view Text, bool Caption, bool Glyph)
			{
				auto& A = Commands->Add();
				A.Caption = Text;
				A.Checked = I.ShowCaption == Caption && I.ShowGlyph == Glyph;
				Root.AddItem().Action = TComponentRef<TAction>(A);
				A.GetOnExecute().BindRuntime(*Dialog.Get(),
					[this, Item, Caption, Glyph](TComponent&)
					{
						if (!Item || !Manager)
							return;
						Item.Get()->ShowCaption = Caption;
						Item.Get()->ShowGlyph = Glyph;
						TActionCustomization::Save(*Manager.Get());
					});
			};
			Add(L"Caption only", true, false);
			Add(L"Image only", false, true);
			Add(L"Caption and image", true, true);
			POINT P{ Position.X, Position.Y };
			ClientToScreen(Bar.GetHandle(), &P);
			Menu->Popup(*ParentForm(Bar), { P.x, P.y });
		}

		template<class C>
		C& Control(TWinControl& Parent, std::string_view Name, int X, int Y, int W, std::optional<int> H)
		{
			auto& Child = Window->Create<C>();
			Child.Name = Name;
			Child.SetGeometry(TChildGeometry{ { X, Y }, W, H });
			Child.SetParent(&Parent);
			return Child;
		}

		auto& Settings()
		{
			return TActionCustomization::Edit(*Manager.Get());
		}

		void CaptionSelection()
		{
			auto I = Bars->GetCurrentIndex();
			Captions->SetEnabled(I.has_value());
			if (I)
				Captions->SetSelectedIndex(static_cast<std::size_t>(TActionCustomization::Bar(Manager.Get()->GetActionBar(*I))->Captions));
		}

		void FillBars()
		{
			std::vector<std::wstring> Names;
			std::vector<std::size_t> Checked;
			auto& M = *Manager.Get();
			for (std::size_t I = 0; I < M.GetActionBarCount(); ++I)
			{
				auto& B = M.GetActionBar(I);
				auto Name = B.GetName();
				Names.emplace_back(Name.begin(), Name.end());
				if (Name.empty())
					Names.back() = L"Action bar " + std::to_wstring(I + 1);
				if (TActionCustomization::Bar(B)->Visible)
					Checked.push_back(I);
			}
			std::vector<std::wstring_view> Labels(Names.begin(), Names.end());
			Bars->SetItems(Labels, Labels.empty() ? TIndexSet{} : TIndexSet{ std::size_t{} }, TIndexSet(Checked), {}, {});
			CaptionSelection();
		}

		void FillActions()
		{
			Actions.clear();
			std::vector<std::wstring_view> Names;
			auto& List = Manager.Get()->EffectiveActions();
			auto Cat = Categories->GetCurrentIndex();
			for (std::size_t I = 0; I < List.GetActionCount(); ++I)
			{
				auto& A = List.GetAction(I);
				const auto Category = A.Category.empty() ? std::wstring_view(L"(Uncategorized)") : A.Category;
				if (Cat && *Cat && Category != Categories->GetItem(*Cat))
					continue;
				Actions.emplace_back(A);
				Names.push_back(A.GetCaption());
			}
			Palette->SetItems(Names);
		}

		void Build(TForm& Owner)
		{
			auto& M = *Manager.Get();
			Settings();
			Window->SetWindowOwner(TComponentRef<TForm>(Owner));
			Window->SetBorderStyle(TFormBorderStyle::Dialog);
			Window->SetPlacement(TFormPlacement::CenterOwner);
			Window->SetCaption(L"Customize");
			Window->SetGeometry(TFormGeometry{ { 0, 0 }, { 440, 324 } });
			Window->Visible = false;
			auto& Pages = Control<TPageControl>(*Window, "Pages", 8, 8, 424, 266);
			auto& Toolbars = Pages.AddPage(L"Toolbars");
			auto& Commands = Pages.AddPage(L"Actions");
			auto& Options = Pages.AddPage(L"Options");
			Control<TLabel>(Toolbars, "ToolbarLabel", 10, 8, 230, 20).Caption = L"Toolbars";
			Bars = &Control<TCheckListBox>(Toolbars, "Toolbars", 10, 32, 230, 172);
			auto& Reset = Control<TButton>(Toolbars, "Reset", 252, 10, 144, 28);
			Reset.Caption = L"Reset toolbar";
			Control<TLabel>(Toolbars, "CaptionLabel", 252, 54, 144, 20).Caption = L"Toolbar captions";
			Captions = &Control<TComboBox>(Toolbars, "CaptionOptions", 252, 78, 144, std::nullopt);
			const std::array<std::wstring_view, 3> Modes{ L"Item captions", L"Show all captions", L"Hide captions" };
			Captions->SetItems(Modes);
			FillBars();
			Bars->GetOnSelectionChange().BindRuntime(*Dialog.Get(),
				[this](TComponent&)
				{
					if (Manager)
						CaptionSelection();
				});
			Bars->GetOnClickCheck().BindRuntime(*Dialog.Get(),
				[this](TComponent&, int I)
				{
					if (!Manager)
						return;
					auto& B = Manager.Get()->GetActionBar(I);
					TActionCustomization::Bar(B)->Visible = Bars->GetCheckedIndices().Contains(I);
					TActionCustomization::Save(*Manager.Get());
				});
			Captions->GetOnSelectionChange().BindRuntime(*Dialog.Get(),
				[this](TComponent&)
				{
					auto I = Bars->GetCurrentIndex();
					auto Mode = Captions->GetCurrentIndex();
					if (!Manager || !I || !Mode)
						return;
					TActionCustomization::Bar(Manager.Get()->GetActionBar(*I))->Captions = static_cast<TBarCaptions>(*Mode);
					TActionCustomization::Save(*Manager.Get());
				});
			Reset.GetOnClick().BindRuntime(*Dialog.Get(),
				[this](TComponent&)
				{
					auto I = Bars->GetCurrentIndex();
					if (!Manager || !I)
						return;
					Popups.reset();
					Manager.Get()->ResetActionBar(*I);
					FillBars();
					Bars->SetSelectedIndex(I);
					CaptionSelection();
				});
			Control<TLabel>(Commands, "CategoryLabel", 10, 8, 154, 20).Caption = L"Categories";
			Control<TLabel>(Commands, "ActionLabel", 174, 8, 222, 20).Caption = L"Actions";
			Categories = &Control<TListBox>(Commands, "Categories", 10, 32, 154, 172);
			Palette = &Control<TCustomizeActionList>(Commands, "Actions", 174, 32, 222, 172);
			Palette->State = shared_from_this();
			std::vector<std::wstring_view> Names{ L"All actions" };
			auto& List = M.EffectiveActions();
			for (std::size_t I = 0; I < List.GetActionCount(); ++I)
			{
				auto Cat = List.GetAction(I).GetCategory();
				if (Cat.empty())
					Cat = L"(Uncategorized)";
				if (std::ranges::find(Names, Cat) == Names.end())
					Names.push_back(Cat);
			}
			Categories->SetItems(Names, std::size_t{});
			FillActions();
			Categories->GetOnSelectionChange().BindRuntime(*Dialog.Get(),
				[this](TComponent&)
				{
					if (Manager)
						FillActions();
				});
			auto Option = [&](std::string_view Name, std::wstring_view Label, int Y, bool TActionCustomization::* Field)
			{
				auto& Box = Control<TCheckBox>(Options, Name, 10, Y, 350, 26);
				Box.Caption = Label;
				Box.Checked = Settings().*Field;
				Box.GetOnClick().BindRuntime(*Dialog.Get(),
					[this, Field, &Box](TComponent&)
					{
						if (!Manager)
							return;
						Settings().*Field = Box.Checked;
						TActionCustomization::Save(*Manager.Get());
					});
			};
			Option("LargeIcons", L"Large icons", 10, &TActionCustomization::LargeIcons);
			Option("ShowHints", L"Show hints", 48, &TActionCustomization::ShowHints);
			Option("ShortcutHints", L"Show shortcut keys in hints", 86, &TActionCustomization::ShortcutHints);
			auto& Close = Control<TButton>(*Window, "CloseButton", 336, 284, 92, 28);
			Close.Caption = L"Close";
			Close.GetOnClick().BindRuntime(*Dialog.Get(),
				[this](TComponent&)
				{
					Dialog.Get()->Close();
				});
			Window->Realize();
			if (IsWindowVisible(Owner.GetHandle()))
				Window->Show(SW_SHOWNOACTIVATE);
		}
	};
} // namespace Detail

void TActionManager::PrepareDisposal() noexcept
{
	if (auto S = CustomizeWindow_.lock(); S && S->Dialog)
	{
		try
		{
			S->Dialog.Get()->Close();
		}
		catch (...)
		{
			Detail::TNativeSession::Acquire(GetContext())->Report(std::current_exception());
		}
	}
	TActionList::PrepareDisposal();
}

TCustomizeDlg::TCustomizeDlg(TConstructionKey K)
	: TComponent(K)
	, OnShow_(*this)
	, OnClose_(*this)
{
}

TComponentRef<TActionManager> TCustomizeDlg::GetActionManager() const
{
	GetContext().CheckThread();
	return Manager_;
}

void TCustomizeDlg::SetActionManager(TComponentRef<TActionManager> M)
{
	Detail::TActionBandAccess::Set<TCustomizeDlg, &TCustomizeDlg::Manager_>(*this, M);
}

TEvent<>& TCustomizeDlg::GetOnShow() noexcept
{
	return OnShow_;
}

TEvent<>& TCustomizeDlg::GetOnClose() noexcept
{
	return OnClose_;
}

TForm* TCustomizeDlg::GetWindow() const
{
	GetContext().CheckThread();
	return State_ ? State_->Window.get() : nullptr;
}

void TCustomizeDlg::Show()
{
	CheckMutable();
	if (!IsApplicationReady() || !Manager_)
		throw std::logic_error("Customize requires a runtime action manager.");
	if (State_)
		return;
	if (Detail::TCustomizeState::For(*Manager_.Get()))
		throw std::logic_error("This manager already has a Customize window.");
	auto* Ancestor = GetOwner();
	while (Ancestor && !Ancestor->GetClassIdentity().IsA(TForm::StaticIdentity()))
		Ancestor = Ancestor->GetOwner();
	auto* Form = static_cast<TForm*>(Ancestor);
	if (!Form || !Form->GetHandle())
		throw std::logic_error("Customize requires a realized owner form.");
	auto S = std::make_shared<Detail::TCustomizeState>(*this);
	S->Build(*Form);
	State_ = S;
	Manager_.Get()->CustomizeWindow_ = S;
	OnShow_.Invoke();
}

void TCustomizeDlg::Close()
{
	CheckMutable();
	if (!State_)
		return;
	if (Manager_)
		Detail::TActionCustomization::Save(*Manager_.Get());
	if (Manager_)
		Manager_.Get()->CustomizeWindow_.reset();
	State_->CancelDrag();
	State_.reset();
	OnClose_.Invoke();
}

void TCustomizeDlg::PrepareDisposal() noexcept
{
	if (State_)
		State_->CancelDrag();
	if (State_ && Manager_)
		Manager_.Get()->CustomizeWindow_.reset();
	State_.reset();
	TComponent::PrepareDisposal();
}

const TClassIdentity& TCustomizeDlg::StaticIdentity()
{
	static const TClassIdentity Id("TCustomizeDlg", &TComponent::StaticIdentity());
	return Id;
}

const TClassIdentity& TCustomizeDlg::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TCustomizeDlg::StaticClass()
{
	using C = TCustomizeDlg;
	static const TClassDescriptor Type(StaticIdentity(), &TComponent::StaticClass(),
		{ TPropertyDescriptor(
			"ActionManager", TValueKind::ComponentReference,
			[](const TComponent& O) -> TPropertyValue
			{
				return TComponentRef<TComponent>(Detail::DescriptorReceiver<C>(O).GetActionManager());
			},
			[](TComponent& O, const TPropertyValue& V)
			{
				Detail::DescriptorReceiver<C>(O).SetActionManager(Detail::StoredReferenceValue<TActionManager>(V));
			},
			&TActionManager::StaticIdentity(), TPropertyRole::PersistentValue, nullptr, nullptr,
			[](TComponent& O)
			{
				(void)Detail::DescriptorReceiver<C>(O);
			},
			L"Action bars to customize.", {}, TReferenceLoadPhase::Attachments, nullptr, Detail::TActionBandAccess::TWrite<C, &C::Manager_>::Prepare)
				.WithCategory(TPropertyCategory::Action) },
		{ MakeEvent<C, &C::GetOnShow>("OnShow", L"After the Customize window opens.").WithCategory(TPropertyCategory::Behavior),
			MakeEvent<C, &C::GetOnClose>("OnClose", L"After the Customize window closes.").WithCategory(TPropertyCategory::Behavior) },
		TClassConstruction::Concrete, { { "ActionManager", TComponentRef<TComponent>{} } });
	return Type;
}

bool TCustomActionBar::BeginItemDrag(TPixelPoint Point)
{
	auto State = Detail::TCustomizeState::Active(*this);
	if (!State)
		return false;
	auto* Item = View_->Hit({ Point.X, Point.Y });
	if (!Item)
		return false;
	const TComponentRef<TActionClientItem> Selected(*Item);
	View_->Choose(Item);
	View_->Pressed = Selected;
	return State->Begin(*this, Point, Selected, {});
}

bool Detail::TCustomizeActionList::BeginItemDrag(TPixelPoint Point)
{
	auto Current = State.lock();
	if (!Current || !Current->Manager)
		return false;
	const auto Row = SendMessageW(GetHandle(), LB_ITEMFROMPOINT, 0, MAKELPARAM(Point.X, Point.Y));
	if (HIWORD(Row) || LOWORD(Row) >= Current->Actions.size())
		return false;
	SetSelectedIndex(LOWORD(Row));
	return Current->Begin(*this, Point, {}, Current->Actions[LOWORD(Row)]);
}
