struct TMenuRollbackObservation
{
	using A = Detail::TCommandTestAccess;
	TForm& Form;
	HMENU Original;
	Detail::TCommandFault Fault;
	A::TAnnotationObserver Previous;
	unsigned SetBefore = 0, SetAfter = 0, CleanupBefore = 0, CleanupAfter = 0;
	inline static TMenuRollbackObservation* Active = nullptr;

	TMenuRollbackObservation(TForm& F, HMENU Menu, Detail::TCommandFault Kind)
		: Form(F)
		, Original(Menu)
		, Fault(Kind)
		, Previous(A::ObserveAnnotations(Observe))
	{
		Active = this;
	}

	~TMenuRollbackObservation()
	{
		A::ObserveAnnotations(Previous);
		Active = nullptr;
	}

	void Print(const char* Stage, const A::TAnnotationObservation* E = nullptr) const noexcept
	{
		const auto Stamp = A::ObservePending(Form);
		SetLastError(0);
		const auto Count = E ? GetMenuItemCount(E->Menu) : -1;
		const auto NativeError = GetLastError();
		std::printf(
			"MENU_ROLLBACK_OBSERVATION stage=%s fault=%u event=%s target=%p child=%lu mask=%u hr=%08lx live=%d count=%d native_error=%lu original=%p attached=%p original_live=%d revision=%llu epoch=%llu pending=%d failed=%d\n",
			Stage, static_cast<unsigned>(Fault), E ? E->Event : "none", E ? E->Menu : nullptr, E ? E->Child : 0, E ? E->Mask : 0,
			E ? static_cast<unsigned long>(E->Result) : 0ul, E ? E->Live : false, Count, NativeError, Original, GetMenu(Form.GetHandle()),
			IsMenu(Original), static_cast<unsigned long long>(Stamp.Revision), static_cast<unsigned long long>(Stamp.Epoch), Stamp.Pending,
			Stamp.Failed);
		std::fflush(stdout);
	}

	static void Observe(const A::TAnnotationObservation& E) noexcept
	{
		auto& S = *Active;
		const std::string_view Event = E.Event;
		if (Event == "set-before")
			++S.SetBefore;
		if (Event == "set-after")
			++S.SetAfter;
		if (Event == "cleanup-clear-before")
			++S.CleanupBefore;
		if (Event == "cleanup-clear-after")
			++S.CleanupAfter;
		S.Print("annotation", &E);
	}
};

void AccessibilityMenuAnnotationFailures()
{
	using A = Detail::TCommandTestAccess;
	using Fault = Detail::TCommandFault;
	for (const auto Inject : { Fault::MenuAnnotationCreate, Fault::MenuAnnotationSet })
	{
		TMenuAnnotationTrace Trace;

		struct TMenuFailureTag
		{
		};

		TNativeFixtureLease<TMenuFailureTag> F;
		auto& Form = *F.Host();
		auto& Menu = Form.Create<TMainMenu>();
		Form.SetMainMenu(TComponentRef<TMainMenu>(Menu));
		auto& Item = Menu.AddItem(TMenuItemKind::Command);
		Item.Caption = L"Installed caption";
		Form.Realize();
		const auto Native = Menu.GetHandle();
		Trace.Count = 0;
		unsigned Reports = 0;
		std::exception_ptr Original;
		F.App().GetOnDeferredFailure().BindRuntime(Form,
			[&](std::exception_ptr Error, TDeferredFailureSource Source)
			{
				++Reports;
				Original = Error;
				CHECK(Source == TDeferredFailureSource::Menus && Menu.GetHandle() == Native && IsMenu(Native) && GetMenu(Form.GetHandle()) == Native);
			});
		const auto BeforeFailure = A::AnnotationCounts();
		A::Fail(Inject);
		Item.SetAccessibleName(TExplicitAccessibleText{ L"Replacement authored" });
		A::Fail(Fault::None);
		const auto State = A::ObservePending(Form);
		CHECK(A::AnnotationCounts().LifetimeClears == BeforeFailure.LifetimeClears && A::AnnotationCounts().Sets == BeforeFailure.Sets);
		CHECK(Reports == 1 && Original && !Menu.GetHandle() && !GetMenu(Form.GetHandle()) && !IsMenu(Native) && State.Failed && !State.Pending &&
			!F.App().GetLastException());
		bool Typed = false;
		try
		{
			std::rethrow_exception(Original);
		}
		catch (const std::system_error& E)
		{
			Typed = E.code().value() == ERROR_NOT_ENOUGH_MEMORY;
		}
		CHECK(Typed);
		const auto Counts = A::AnnotationCounts();
		CHECK(!Menu.GetHandle() && A::AnnotationCounts().Sets == Counts.Sets);
		CHECK(Item.GetAccessibleName() == TAccessibleText{ TExplicitAccessibleText{ L"Replacement authored" } });
		Menu.Rebuild();
		const auto V = ReadAccessibleMenu(Form);
		CHECK(MenuAnnotationReadback(V, 0,
			[&](const auto& Observed)
			{
				return V.size() == 1 && Observed.Name == L"Replacement authored" && Reports == 1 && !F.App().GetLastException();
			}));
		F.App().GetOnDeferredFailure().Clear();
		std::printf("ACCESSIBILITY_MENUS_FAILURE fault=%u reports=1 original_first=1 canonical_retained=1 retired=1 explicit_rebuild=1\n",
			static_cast<unsigned>(Inject));
		if (Failures)
			throw TScenarioFailure{};
	}
	{
		const auto Inject = Fault::MenuAnnotationSet;

		struct TMenuCacheFaultTag
		{
		};

		TNativeFixtureLease<TMenuCacheFaultTag> F;
		auto& Form = *F.Host();
		auto& Menu = Form.Create<TMainMenu>();
		Form.SetMainMenu(TComponentRef<TMainMenu>(Menu));
		auto& Item = Menu.AddItem(TMenuItemKind::Command);
		Item.Caption = L"Installed caption";
		Item.SetAccessibleName(TExplicitAccessibleText{ L"Initial authored" });
		Form.Realize();
		const auto Native = Menu.GetHandle();
		const auto Before = A::AnnotationCounts();
		A::Fail(Inject);
		Item.SetAccessibleName(TExplicitAccessibleText{ L"Updated authored" });
		Item.SetAccessibleName(TAutomaticAccessibleText{});
		A::Fail(Fault::None);
		const auto Values = ReadAccessibleMenu(Form);
		CHECK(MenuAnnotationReadback(Values, 0,
			[&](const auto& Observed)
			{
				return Values.size() == 1 && Observed.Name == L"Installed caption" && Menu.GetHandle() == Native;
			}));
		const auto After = A::AnnotationCounts();
		CHECK(After.Sets == Before.Sets && After.LifetimeClears == Before.LifetimeClears + 1);
		CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
		std::printf("ACCESSIBILITY_MENUS_CACHE_FAULT fault=%u no_reregister=1 cleared=1 baseline_restored=1\n", static_cast<unsigned>(Inject));
	}
	for (const auto Inject : { Fault::MenuAnnotationCreate, Fault::MenuAnnotationSet })
	{
		struct TMenuThrowingTag
		{
		};

		TNativeFixtureLease<TMenuThrowingTag> F;
		auto& Form = *F.Host();
		auto& Menu = Form.Create<TMainMenu>();
		Form.SetMainMenu(TComponentRef<TMainMenu>(Menu));
		auto& Item = Menu.AddItem(TMenuItemKind::Command);
		Item.Caption = L"Installed caption";
		Item.SetAccessibleName(TExplicitAccessibleText{ L"Installed authored" });
		Form.Realize();
		const auto Native = Menu.GetHandle();
		const auto Id = Item.GetNativeCommandId();
		unsigned Reports = 0;
		F.App().GetOnDeferredFailure().BindRuntime(Form,
			[&](std::exception_ptr, TDeferredFailureSource)
			{
				++Reports;
			});
		const auto BeforeRollback = A::AnnotationCounts();
		TMenuRollbackObservation Observation(Form, Native, Inject);
		Observation.Print("before-rebuild");
		A::Fail(Inject);
		CHECK(Throws<std::system_error>(
			[&]
			{
				Menu.Rebuild();
			}));
		A::Fail(Fault::None);
		Observation.Print("after-return");
		CHECK(Observation.SetBefore == (Inject == Fault::MenuAnnotationSet ? 1u : 0u) && !Observation.SetAfter && !Observation.CleanupBefore &&
			!Observation.CleanupAfter);
		CHECK(A::AnnotationCounts().LifetimeClears == BeforeRollback.LifetimeClears && A::AnnotationCounts().Sets == BeforeRollback.Sets);
		CHECK(Menu.GetHandle() == Native && GetMenu(Form.GetHandle()) == Native && IsMenu(Native) && Item.GetNativeCommandId() == Id &&
			Reports == 0 && !F.App().GetLastException() && !F.App().GetLastDeferredFailure());
		const auto V = ReadAccessibleMenu(Form);
		CHECK(MenuAnnotationReadback(V, 0,
			[&](const auto& Observed)
			{
				return V.size() == 1 && Observed.Name == L"Installed authored";
			}));
		F.App().GetOnDeferredFailure().Clear();
		std::printf("ACCESSIBILITY_MENUS_THROWING fault=%u prior_view=1 unreported=1 original_error=1\n", static_cast<unsigned>(Inject));
		if (Failures)
			throw TScenarioFailure{};
	}
}
