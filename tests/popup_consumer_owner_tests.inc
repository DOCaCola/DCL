void PopupLifecycle()
{
	TFixture F(TDesktopPolicy::Visible);
	auto& Form = *F.Form;
	auto& Menu = Form.Create<TContextMenu>();
	auto& Run = Menu.AddItem(TMenuItemKind::Command);
	Run.Caption = L"Run";
	Form.SetContextMenu(TComponentRef<TContextMenu>(Menu));
	auto& A = Form.Create<TButton>();
	auto& B = Form.Create<TButton>();
	A.Parent = &Form;
	B.Parent = &Form;
	A.Realize();
	B.Realize();
	TComponent* Source = &A;
	TPixelPoint Point{ 37, 43 };
	bool Veto = false;
	unsigned Openings = 0, Clicks = 0;
	std::vector<TPopupCloseReason> Closings;
	Menu.GetOnOpening().BindRuntime(Form,
		[&](TComponent& Sender)
		{
			CHECK(&Sender == &Menu && Menu.GetPopupComponent().Get() == Source && Menu.PopupPoint == Point);
			++Openings;
			if (Veto)
				Menu.CancelOpening();
		});
	Menu.GetOnClose().BindRuntime(Form,
		[&](TComponent& Sender, TPopupCloseReason Reason)
		{
			CHECK(&Sender == &Menu && Menu.GetPopupComponent().Get() == Source && Menu.PopupPoint == Point);
			Closings.push_back(Reason);
		});
	Run.GetOnClick().BindRuntime(Form,
		[&](TComponent&)
		{
			CHECK(Menu.GetPopupComponent().Get() == Source && Menu.PopupPoint == Point);
			CHECK(Closings == std::vector{ TPopupCloseReason::Selection });
			++Clicks;
		});
	const auto Shared = [&]() -> TContextMenu&
	{
		return Menu;
	};
	{
		TNativeMenuInput Native(Form.GetHandle(), Shared);
		Native.Choose = L"Run";
		NativeSendMessage(A.GetHandle(), WM_CONTEXTMENU, reinterpret_cast<WPARAM>(A.GetHandle()), MAKELPARAM(Point.X, Point.Y));
		Native.Check();
		CHECK((Openings == 1 && Clicks == 1 && Closings.size() == 1 && !Menu.GetPopupComponent() && Menu.PopupPoint == TPixelPoint{ -1, -1 }));
	}
	{
		Source = &B;
		SetFocus(B.GetHandle());
		const auto Anchor = Detail::TCommandTestAccess::ContextAnchor(B);
		Point = { Anchor.x, Anchor.y };
		TNativeMenuInput Native(Form.GetHandle(), Shared);
		Native.DismissWithEscape = true;
		NativeSendMessage(B.GetHandle(), WM_CONTEXTMENU, reinterpret_cast<WPARAM>(B.GetHandle()), -1);
		Native.Check();
		CHECK(Openings == 2 && Clicks == 1 && Closings.size() == 2 && Closings.back() == TPopupCloseReason::Cancelled && !Menu.GetPopupComponent());
	}
	Source = &Form;
	Veto = true;
	{
		TNativeMenuInput Native(Form.GetHandle(), Shared);
		CHECK(!Menu.Popup(Form, Point) && Native.Opened == 0 && !Menu.GetPopupComponent());
		CHECK(Openings == 3 && Clicks == 1 && Closings.size() == 2);
	}
	Veto = false;
	{
		TNativeMenuInput Native(Form.GetHandle(), Shared);
		Native.CloseFromInspection = true;
		Native.Inspect = [&](HMENU)
		{
			EndMenu();
			Form.ReleaseHandle();
		};
		CHECK(!Menu.Popup(Form, Point));
		Native.Check();
		CHECK(Openings == 4 && Clicks == 1 && Closings.size() == 3 && Closings.back() == TPopupCloseReason::OwnerDestroyed &&
			!Menu.GetPopupComponent());
	}
	CHECK(!F.App.GetLastException());
}

void PopupConsumerOwnership()
{
	TUiContext Ui;
	TApplication App(Ui);
	auto First = MakeComponent<TForm>(TConstructionContext(Ui));
	auto Second = MakeComponent<TForm>(TConstructionContext(Ui));
	auto& Menu = First->Create<TContextMenu>();
	auto& Row = Menu.AddItem(TMenuItemKind::Command);
	Row.Caption = L"Original";
	auto& Next = First->Create<TContextMenu>();
	Next.AddItem(TMenuItemKind::Command).Caption = L"Next";
	auto& Button = First->Create<TButton>();
	Button.Parent = First.get();
	Button.SetContextMenu(TComponentRef<TContextMenu>(Menu));
	auto& A = First->Create<TToolBar>();
	A.Parent = First.get();
	auto& B = First->Create<TToolBar>();
	B.Parent = First.get();
	auto& Item = A.AddItem(TToolBarButtonStyle::DropDown);
	Item.SetDropDownMenu(TComponentRef<TContextMenu>(Menu));
	const TComponentRef<TToolBarButton> Held(Item);
	CHECK(Detail::TCommandTestAccess::PopupConsumerCount(Menu) == 2);
	const std::array Patch{ TPropertyAssignment{ "Caption", std::wstring(L"Prepared") } };
	auto Detached = Row.StaticClass().PrepareEdit(Row, Patch);
	auto Taken = A.Extract(Item);
	CHECK(Held && !Item.GetOwner() && !Detached.IsCurrent());
	CHECK(Throws<std::logic_error>(
			  [&]
			  {
				  Detached.Apply();
			  }) &&
		!Detached.WasPublished() && Row.GetCaption() == L"Original");
	B.Adopt(std::move(Taken));
	auto Current = Row.StaticClass().PrepareEdit(Row, Patch);
	A.Parent = Second.get();
	CHECK(Current.IsCurrent() && Item.GetOwner() == &B);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			B.Parent = Second.get();
		}));
	CHECK(B.GetParent() == First.get() && Current.IsCurrent());
	Current.Apply();
	CHECK(Current.WasPublished() && Row.GetCaption() == L"Prepared");
	Item.SetDropDownMenu(TComponentRef<TContextMenu>(Next));
	CHECK(Detail::TCommandTestAccess::PopupConsumerCount(Menu) == 1 && Detail::TCommandTestAccess::PopupConsumerCount(Next) == 1);
	B.Parent = Second.get();
	CHECK(B.GetParent() == Second.get());
	B.Erase(Item);
	CHECK(!Held && Detail::TCommandTestAccess::PopupConsumerCount(Next) == 0);
	Next.AddItem(TMenuItemKind::Command).Caption = L"After consumer disposal";
	First->Erase(Button);
	CHECK(Detail::TCommandTestAccess::PopupConsumerCount(Menu) == 0);
	Row.Caption = L"After consumers";
	CHECK(!First->GetHandle() && !Second->GetHandle() && !App.GetLastException());
	std::printf("POPUP_CONSUMER_OWNER detached_stale=1 readopted_live=1 old_owner_independent=1 root_refused=1 rebind=1 disposal=1 windows=0\n");
}
