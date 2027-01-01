struct TMenuAnnotationMutation
{
	using A = Detail::TCommandTestAccess;
	unsigned Mode;
	TForm& Form;
	TMainMenu& Menu;
	TComponentRef<TMenuItem> Item;
	bool Fired = false;
	std::exception_ptr Error;
	A::TAnnotationObserver Previous;
	inline static TMenuAnnotationMutation* Active = nullptr;

	TMenuAnnotationMutation(unsigned Value, TForm& F, TMainMenu& M, TMenuItem& I)
		: Mode(Value)
		, Form(F)
		, Menu(M)
		, Item(I)
		, Previous(A::ObserveAnnotations(Observe))
	{
		Active = this;
	}

	~TMenuAnnotationMutation()
	{
		A::ObserveAnnotations(Previous);
		Active = nullptr;
	}

	static void Observe(const A::TAnnotationObservation& E) noexcept
	{
		auto& S = *Active;
		if (S.Fired || E.Item != S.Item.GetIdentity() || std::string_view(E.Event) != "cache-published")
			return;
		S.Fired = true;
		try
		{
			if (S.Mode == 0)
				S.Item.Get()->SetAccessibleName(TExplicitAccessibleText{ L"Reentrant final" });
			else if (S.Mode == 1)
				S.Item.Get()->SetAccessibleName(TExplicitAccessibleText{ L"Initial authored" });
			else if (S.Mode == 2)
				S.Menu.Rebuild();
			else if (S.Mode == 4)
			{
				S.Item.Get()->SetAccessibleName(TExplicitAccessibleText{ L"Transient" });
				S.Item.Get()->SetAccessibleName(TAutomaticAccessibleText{});
			}
			else
			{
				S.Menu.Erase(*S.Item.Get());
				auto& Replacement = S.Menu.AddItem(TMenuItemKind::Command);
				Replacement.Caption = L"Replacement caption";
				Replacement.SetAccessibleName(TExplicitAccessibleText{ L"Replacement authored" });
				S.Menu.Rebuild();
			}
		}
		catch (...)
		{
			S.Error = std::current_exception();
		}
	}
};

void AccessibilityMenuAnnotationReentrancy()
{
	for (unsigned Mode = 0; Mode < 5; ++Mode)
	{
		struct TMenuReentrantTag
		{
		};

		TNativeFixtureLease<TMenuReentrantTag> F;
		auto& Form = *F.Host();
		auto& Menu = Form.Create<TMainMenu>();
		Form.SetMainMenu(TComponentRef<TMainMenu>(Menu));
		auto& Item = Menu.AddItem(TMenuItemKind::Command);
		Item.Caption = L"Initial caption";
		Item.SetAccessibleName(TExplicitAccessibleText{ L"Initial authored" });
		Form.Realize();
		const auto Native = Menu.GetHandle();
		const TComponentRef<TMenuItem> Weak(Item);
		TMenuAnnotationMutation Mutation(Mode, Form, Menu, Item);
		if (Mode == 4)
			Item.SetAccessibleName(TAutomaticAccessibleText{});
		else
			Item.SetAccessibleName(TExplicitAccessibleText{ L"Outer authored" });
		CHECK(Mutation.Fired && !Mutation.Error);
		if (Mutation.Error)
			std::rethrow_exception(Mutation.Error);
		const auto V = ReadAccessibleMenu(Form);
		CHECK(V.size() == 1);
		if (V.size() != 1)
			throw TScenarioFailure{};
		const auto Expected = Mode == 0 ? L"Reentrant final"
			: Mode == 1                 ? L"Initial authored"
			: Mode == 2                 ? L"Outer authored"
			: Mode == 4                 ? L"Initial caption"
										: L"Replacement authored";
		CHECK(MenuAnnotationReadback(V, 0,
			[&](const auto& Observed)
			{
				return Observed.Name == Expected && Observed.LegacyName == Expected && !F.App().GetLastException() &&
					!F.App().GetLastDeferredFailure();
			}));
		if (Mode < 2 || Mode == 4)
			CHECK(Menu.GetHandle() == Native && Weak);
		else
			CHECK(Menu.GetHandle() != Native && !IsMenu(Native));
		if (Mode == 3)
			CHECK(!Weak && Menu.GetItemCount() == 1);
		if (Mode == 4)
		{
			const auto Slots = Detail::TCommandTestAccess::MenuAnnotationSlots(Form);
			CHECK(Slots.size() == 1 && Slots[0].Mask == 0 && !Slots[0].Registered && !Slots[0].Server && Slots[0].SetCalls == 1 &&
				Slots[0].ClearCalls == 1);
			std::puts("ACCESSIBILITY_MENUS_REENTRY_CLEAR cache_already_empty=1 registration_retired=1 native_retained=1");
		}
		std::printf("ACCESSIBILITY_MENUS_REENTRANCY mode=%u current_tree_only=1 no_stale_overwrite=1 canonical_final=1\n", Mode);
		if (Failures)
			throw TScenarioFailure{};
	}
	{
		using A = Detail::TCommandTestAccess;

		struct TMenuFailureReentryTag
		{
		};

		TNativeFixtureLease<TMenuFailureReentryTag> F;
		auto& Form = *F.Host();
		auto& Menu = Form.Create<TMainMenu>();
		Form.SetMainMenu(TComponentRef<TMainMenu>(Menu));
		auto& Item = Menu.AddItem(TMenuItemKind::Command);
		Item.Caption = L"Caption";
		Form.Realize();
		const auto Old = Menu.GetHandle();
		HMENU Replacement = nullptr;
		unsigned Reports = 0;
		F.App().GetOnDeferredFailure().BindRuntime(Form,
			[&](std::exception_ptr, TDeferredFailureSource Source)
			{
				++Reports;
				CHECK(Source == TDeferredFailureSource::Menus && Menu.GetHandle() == Old && IsMenu(Old));
				Menu.Rebuild();
				Replacement = Menu.GetHandle();
				CHECK(Replacement && Replacement != Old);
			});
		A::Fail(Detail::TCommandFault::MenuAnnotationSet);
		Item.SetAccessibleName(TExplicitAccessibleText{ L"Recovered authored" });
		A::Fail(Detail::TCommandFault::None);
		CHECK(Reports == 1 && Replacement && Menu.GetHandle() == Replacement && IsMenu(Replacement) && !IsMenu(Old) && !F.App().GetLastException());
		const auto V = ReadAccessibleMenu(Form);
		CHECK(MenuAnnotationReadback(V, 0,
			[&](const auto& Observed)
			{
				return V.size() == 1 && Observed.Name == L"Recovered authored" && Menu.GetHandle() == Replacement && Reports == 1;
			}));
		F.App().GetOnDeferredFailure().Clear();
		std::puts("ACCESSIBILITY_MENUS_REPORT_REENTRANCY reports=1 replacement_survives=1 original_first=1");
	}
}
