void NativeFontResources()
{
	using namespace Detail;

	struct TCase
	{
		int Points64;
		unsigned Dpi;
		LONG Height;
	};

	constexpr std::array Cases{ TCase{ 64, 1, -1 }, TCase{ 528, 96, -11 }, TCase{ 576, 96, -12 }, TCase{ 576, 120, -15 }, TCase{ 576, 144, -18 },
		TCase{ 576, 192, -24 }, TCase{ 600, 96, -13 }, TCase{ 32768, 9600, -68267 } };
	for (const auto& C : Cases)
	{
		const TExplicitFont Requested{ L"字型", C.Points64, 713, true, true, true };
		const auto Font = ProjectNativeFont(Requested, TDpi(C.Dpi));
		CHECK(Font.lfHeight == C.Height && Font.lfWeight == 713);
		CHECK(Font.lfItalic && Font.lfUnderline && Font.lfStrikeOut);
		CHECK(std::wstring_view(Font.lfFaceName) == Requested.Family && Font.lfCharSet == DEFAULT_CHARSET);
	}
	CHECK(Throws<std::invalid_argument>(
		[]
		{
			ProjectNativeFont(TParentFont{}, TDpi(96));
		}));
	CHECK(Throws<std::invalid_argument>(
		[]
		{
			ProjectNativeFont(TExplicitFont{}, TDpi(96));
		}));
	for (const auto Dpi : { 96u, 120u, 144u, 192u })
	{
		NONCLIENTMETRICSW Metrics{};
		Metrics.cbSize = sizeof(Metrics);
		CHECK(SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(Metrics), &Metrics, 0, Dpi));
		TNativeFontPool Pool;
		const auto Menu = Pool.Prepare(TSystemMessageFont{}, TDpi(Dpi), true);
		const auto& Descriptor = Menu->GetDescriptor();
		CHECK(Menu != Pool.Prepare(TSystemMessageFont{}, TDpi(Dpi)) && std::wstring_view(Descriptor.lfFaceName) == Metrics.lfMenuFont.lfFaceName &&
			Descriptor.lfHeight == Metrics.lfMenuFont.lfHeight && Descriptor.lfWeight == Metrics.lfMenuFont.lfWeight);
		const auto Font = ProjectNativeFont(TSystemMessageFont{}, TDpi(Dpi));
		CHECK(std::wstring_view(Font.lfFaceName) == Metrics.lfMessageFont.lfFaceName);
		CHECK(Font.lfHeight == Metrics.lfMessageFont.lfHeight && Font.lfWeight == Metrics.lfMessageFont.lfWeight &&
			Font.lfItalic == Metrics.lfMessageFont.lfItalic);
	}
	const auto Before = NativeFontCounts();
	{
		TNativeFontPool Pool;
		const TExplicitFont Requested{ L"Segoe UI", 576, 400, false, false, false };
		auto First = Pool.Prepare(Requested, TDpi(96));
		auto Shared = Pool.Prepare(Requested, TDpi(96));
		CHECK(First == Shared && First->GetEpoch() == 1 && First->GetDpi() == TDpi(96));
		CHECK(First != Pool.Prepare(Requested, TDpi(144)));
		LOGFONTW Object{};
		CHECK(GetObjectW(First->GetHandle(), sizeof(Object), &Object) == sizeof(Object));
		CHECK(Object.lfHeight == -12 && Object.lfWeight == 400);
		const auto Alias = Pool.FindOwned(First->GetHandle());
		CHECK(Alias == First);
		TNativeFontPool OtherContext;
		CHECK(OtherContext.FindOwned(First->GetHandle()) == Alias);
		bool ThreadRefused = false;
		std::thread OtherThread(
			[&]
			{
				ThreadRefused = Throws<std::logic_error>(
					[&]
					{
						Pool.Prepare(Requested, TDpi(96));
					});
			});
		OtherThread.join();
		CHECK(ThreadRefused);
		Pool.InvalidateSystemSettings();
		CHECK(Pool.GetEpoch() == 2 && Pool.FindOwned(First->GetHandle()) == Alias);
		const auto Next = Pool.Prepare(Requested, TDpi(96));
		CHECK(Next != First && Next->GetEpoch() == 2 && Next->GetRequested() == First->GetRequested());
		First.reset();
		Shared.reset();
		CHECK(GetObjectW(Alias->GetHandle(), sizeof(Object), &Object) == sizeof(Object));
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				Pool.Prepare(TParentFont{}, TDpi(96));
			}));
		const auto External = CreateFontIndirectW(&Object);
		CHECK(External);
		CHECK(!Pool.FindOwned(External));
		CHECK(DeleteObject(External));
	}
	// A paint/native lease can outlive its pool, and survives until HDC restore.
	TNativeFontLease Lease;
	{
		TNativeFontPool Pool;
		Lease = Pool.Prepare(TExplicitFont{ L"DCL missing family 0123456789", 577, 537, false, true, false }, TDpi(144));
	}
	{
		TNativeFontPool LaterContext;
		CHECK(LaterContext.FindOwned(Lease->GetHandle()) == Lease);
	}
	const auto Dc = CreateCompatibleDC(nullptr);
	CHECK(Dc);
	const auto Previous = GetCurrentObject(Dc, OBJ_FONT);
	const auto Handle = Lease->GetHandle();
	{
		TNativeFontSelection Selection(Dc, Lease);
		Lease.reset();
		CHECK(GetCurrentObject(Dc, OBJ_FONT) == Handle);
		LOGFONTW Object{};
		CHECK(GetObjectW(Handle, sizeof(Object), &Object) == sizeof(Object));
		wchar_t Family[LF_FACESIZE]{};
		CHECK(GetTextFaceW(Dc, LF_FACESIZE, Family) > 0 && Family[0]);
	}
	CHECK(GetCurrentObject(Dc, OBJ_FONT) == Previous);
	CHECK(DeleteDC(Dc));
	const auto After = NativeFontCounts();
	CHECK(After.Created - Before.Created == After.Destroyed - Before.Destroyed);

	std::printf(
		"NATIVE_FONT_RESOURCES projection=8 system_dpis=4 shared=1 epochs=1 cross_context_alias=1 thread_refusal=1 paint_lease=1 balanced=1\n");
}

class TNativeFontProbe final : public TCustomControl
{
public:
	explicit TNativeFontProbe(TConstructionKey Key)
		: TCustomControl(Key, TConstructionModes::RuntimeAndDesign)
	{
	}

	std::function<void()> OnFont;
	unsigned Changes = 0;

protected:
	bool NativeMessage(UINT Message, WPARAM, LPARAM, LRESULT&) override
	{
		if (Message == WM_SETFONT)
			if (auto Call = std::exchange(OnFont, {}))
				Call();
		return false;
	}

	void PresentationChanged(const TPresentationChange& Change) override
	{
		if ((Change.Flags & TPresentationChangeFlags::Font) != TPresentationChangeFlags::None)
			++Changes;
	}
};

struct TNativeFontFixtureTag
{
};

void NativeControlFonts()
{
	TNativeFixtureLease<TNativeFontFixtureTag> Fixture;
	auto& Form = *Fixture.Host();
	auto& Panel = Form.Create<TPanel>();
	Panel.Parent = &Form;
	auto& Child = Panel.Create<TNativeFontProbe>();
	Child.Parent = &Panel;
	CHECK(std::holds_alternative<TSystemMessageFont>(Form.GetFont()));
	CHECK(std::holds_alternative<TParentFont>(Panel.GetFont()) && std::holds_alternative<TParentFont>(Child.GetFont()));
	CHECK(!Child.HandleAllocated());
	Child.ClearNativeFontOverride();
	CHECK(!Child.HandleAllocated());
	const TFontValue First = TExplicitFont{ L"Segoe UI", 576, 400, false, false, false };
	const TFontValue Second = TExplicitFont{ L"Segoe UI", 768, 700, true, false, false };
	Form.SetFont(First);
	RealizeHost(Form, TDesktopPolicy::Hidden);
	const auto Native = [](TWinControl& C)
	{
		return reinterpret_cast<HFONT>(NativeSendMessage(C.GetHandle(), WM_GETFONT, 0, 0));
	};
	CHECK(Native(Form) == Native(Panel) && Native(Panel) == Native(Child));
	const auto Geometry = Form.GetGeometry(), ChildGeometry = Child.GetGeometry();
	const auto Position = Form.GetNativeBounds();
	std::array<unsigned, 5> NotificationCounts{};
	NotificationCounts[0] = Child.Changes;
	LOGFONTW ExternalDescription{};
	ExternalDescription.lfHeight = -23;
	ExternalDescription.lfWeight = 537;
	const auto External = CreateFontIndirectW(&ExternalDescription);
	CHECK(External);
	NativeSendMessage(Child.GetHandle(), WM_SETFONT, reinterpret_cast<WPARAM>(External), FALSE);
	CHECK(Native(Child) == External && std::holds_alternative<TParentFont>(Child.GetFont()));
	Form.SetFont(Second);
	CHECK(Native(Child) == External && Native(Panel) == Native(Form));
	NotificationCounts[1] = Child.Changes;
	Child.SetFont(TParentFont{});
	CHECK(Native(Child) == Native(Panel));
	NotificationCounts[2] = Child.Changes;
	Child.OnFont = [&]
	{
		NativeSendMessage(Child.GetHandle(), WM_SETFONT, reinterpret_cast<WPARAM>(External), FALSE);
	};
	Form.SetFont(First);
	CHECK(Native(Child) == External);
	NotificationCounts[3] = Child.Changes;
	Child.ClearNativeFontOverride();
	CHECK(Native(Child) == Native(Panel));
	NotificationCounts[4] = Child.Changes;
	CHECK(Form.GetGeometry() == Geometry && Child.GetGeometry() == ChildGeometry);
	const auto CurrentPosition = Form.GetNativeBounds();
	const auto BeforeRect = Position.value_or(TPixelBounds{}), AfterRect = CurrentPosition.value_or(TPixelBounds{});
	std::printf(
		"NATIVE_FONT_NOTIFICATION_BOUNDARY bounds_equal=%d before_present=%d before=%d,%d,%d,%d after_present=%d after=%d,%d,%d,%d changes=%u steps=%u,%u,%u,%u,%u\n",
		CurrentPosition == Position, Position.has_value(), BeforeRect.Left, BeforeRect.Top, BeforeRect.Width, BeforeRect.Height,
		CurrentPosition.has_value(), AfterRect.Left, AfterRect.Top, AfterRect.Width, AfterRect.Height, Child.Changes, NotificationCounts[0],
		NotificationCounts[1], NotificationCounts[2], NotificationCounts[3], NotificationCounts[4]);
	CHECK(Form.GetNativeBounds() == Position && Child.Changes >= 4);
	CHECK(NotificationCounts[3] == NotificationCounts[2] + 1);
	const auto Aliased = Native(Panel);
	NativeSendMessage(Child.GetHandle(), WM_SETFONT, reinterpret_cast<WPARAM>(Aliased), FALSE);
	Form.SetFont(Second);
	LOGFONTW StillAlive{};
	CHECK(Native(Child) == Aliased && GetObjectW(Aliased, sizeof(StillAlive), &StillAlive) == sizeof(StillAlive));
	Child.ClearNativeFontOverride();
	CHECK(Native(Child) == Native(Panel));
	NativeSendMessage(Child.GetHandle(), WM_SETFONT, reinterpret_cast<WPARAM>(External), FALSE);
	const auto BeforeSettings = Child.Changes;
	NativeSendMessage(Form.GetHandle(), WM_SETTINGCHANGE, SPI_SETNONCLIENTMETRICS, 0);

	struct TExpected
	{
		unsigned* Calls;
		unsigned Count;
	} Expected{ &Child.Changes, BeforeSettings + 1 };

	Detail::TFormTestAccess::WithPump(
		Form,
		+[](TForm& F, Detail::TPumpFrame& Pump, void* Data)
		{
			auto& State = *static_cast<TExpected*>(Data);
			int Quit = 0;
			unsigned Messages = 0;
			while (*State.Calls < State.Count)
			{
				if (++Messages == 1000)
					throw std::runtime_error("Font settings completion exceeded its message bound.");
				CHECK(Detail::TFormTestAccess::PumpStep(F, Pump, Quit));
			}
		},
		&Expected);
	CHECK(Child.Changes == BeforeSettings + 1 && Native(Child) == External);
	CHECK(Form.GetGeometry() == Geometry && Form.GetNativeBounds() == Position);
	Child.ReleaseHandle();
	Child.Realize();
	CHECK(Native(Child) != External && Child.GetFont() == TFontValue{ TParentFont{} });
	CHECK(GetObjectW(External, sizeof(StillAlive), &StillAlive) == sizeof(StillAlive));
	CHECK(DeleteObject(External));
	CHECK(!Fixture.App().GetLastException());
	std::printf("NATIVE_CONTROL_FONTS inheritance=1 borrowed=1 nested_external=1 alias=1 clear=1 settings=1 canonical_preserved=1\n");
}

class TGridFontLifecycleProbe final : public TPropertyGrid
{
public:
	explicit TGridFontLifecycleProbe(TConstructionKey Key)
		: TPropertyGrid(Key)
	{
	}

	bool SawAbsentEditors = false;

protected:
	bool NativeMessage(UINT M, WPARAM W, LPARAM L, LRESULT& R) override
	{
		if (M == WM_SETFONT && GetControlCount() == 3)
		{
			bool Absent = true;
			for (std::size_t I = 0; I < GetControlCount(); ++I)
				Absent = Absent && !static_cast<TWinControl&>(GetControl(I)).HandleAllocated();
			SawAbsentEditors = SawAbsentEditors || Absent;
		}
		return TPropertyGrid::NativeMessage(M, W, L, R);
	}
};

struct TGridFontLifecycleFixtureTag
{
};

void GridFontRecreation()
{
	TNativeFixtureLease<TGridFontLifecycleFixtureTag> Fixture;
	auto& Form = *Fixture.Host();
	auto& Reference = Form.Create<TPropertyGrid>();
	Reference.Parent = &Form;
	Reference.SetPropertySort(TPropertySort::Unsorted);
	auto& Recreated = Form.Create<TGridFontLifecycleProbe>();
	Recreated.Parent = &Form;
	Recreated.SetPropertySort(TPropertySort::Unsorted);
	Reference.SetGeometry(TChildGeometry{ { 0, 0 }, 300, 180 });
	Recreated.SetGeometry(TChildGeometry{ { 310, 0 }, 300, 180 });
	TPropertyGridRow Row;
	Row.Key = "choice";
	Row.Name = L"Choice";
	Row.Value = L"Alpha";
	Row.Editor = TPropertyEditorKind::Choice;
	Row.ChoiceToken = L"a";
	Row.Choices = { TMetadataChoice{ L"Alpha", L"a" }, TMetadataChoice{ L"Beta", L"b" } };
	Reference.SetRows(std::array{ Row });
	Recreated.SetRows(std::array{ Row });
	RealizeHost(Form, TDesktopPolicy::Hidden);
	CHECK(Reference.SelectRow("choice") && Reference.BeginEdit());
	CHECK(Recreated.SelectRow("choice") && Recreated.BeginEdit());
	Reference.CancelEdit();
	Recreated.CancelEdit();
	CHECK(Reference.GetControlCount() == 3 && Recreated.GetControlCount() == 3);
	Form.SetFont(TExplicitFont{ L"Segoe UI", 768, 400, false, false, false });
	std::array<HWND, 3> Old{};
	for (std::size_t I = 0; I < Old.size(); ++I)
		Old[I] = static_cast<TWinControl&>(Recreated.GetControl(I)).GetHandle();
	Recreated.ReleaseHandle();
	for (const auto Window : Old)
		CHECK(!IsWindow(Window));
	Recreated.Realize();
	CHECK(Recreated.SawAbsentEditors);
	CHECK(Reference.GetWindowDpi() == Recreated.GetWindowDpi());
	CHECK(Reference.GetRowHeightPixels() == Recreated.GetRowHeightPixels());
	const auto Native = [](TWinControl& C)
	{
		return reinterpret_cast<HFONT>(NativeSendMessage(C.GetHandle(), WM_GETFONT, 0, 0));
	};
	for (std::size_t I = 0; I < Old.size(); ++I)
	{
		auto& A = static_cast<TWinControl&>(Reference.GetControl(I));
		auto& B = static_cast<TWinControl&>(Recreated.GetControl(I));
		CHECK(B.HandleAllocated() && IsWindow(B.GetHandle()) && ::GetParent(B.GetHandle()) == Recreated.GetHandle());
		CHECK(Native(A) == Native(B) && Native(B) == Native(Recreated));
		CHECK(!(GetWindowLongPtrW(A.GetHandle(), GWL_STYLE) & WS_VISIBLE) && !(GetWindowLongPtrW(B.GetHandle(), GWL_STYLE) & WS_VISIBLE));
	}
	auto& A = static_cast<TWinControl&>(Reference.GetControl(1));
	auto& B = static_cast<TWinControl&>(Recreated.GetControl(1));
	const auto PrintFields = [](const char* Phase, TWinControl& First, TWinControl& Second)
	{
		const auto A = First.GetNativeBounds().value(), B = Second.GetNativeBounds().value();
		std::printf("GRID_FONT_FIELDS phase=%s reference=%d,%d,%d,%d recreated=%d,%d,%d,%d\n", Phase, A.Left, A.Top, A.Width, A.Height, B.Left, B.Top,
			B.Width, B.Height);
	};
	PrintFields("hidden", A, B);
	CHECK(Reference.BeginEdit() && Recreated.BeginEdit());
	PrintFields("active", *Reference.GetEditControl(), *Recreated.GetEditControl());
	CHECK(Reference.GetEditControl()->GetNativeBounds() == Recreated.GetEditControl()->GetNativeBounds());
	CHECK(Recreated.FindRow("choice") && Recreated.GetSelectedKey() == "choice");
	Reference.CancelEdit();
	Recreated.CancelEdit();
	CHECK(!Fixture.App().GetLastException());
	std::printf("GRID_FONT_RECREATION absent_editor_views=1 same_route_field=1 same_fonts=1 rows_usable=1\n");
}
