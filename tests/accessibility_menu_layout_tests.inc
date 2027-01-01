class TMenuLayoutForm final : public TForm
{
public:
	explicit TMenuLayoutForm(TConstructionKey Key)
		: TForm(Key)
	{
	}

	unsigned Resizes = 0;

protected:
	void Resize(TPixelSize) override
	{
		++Resizes;
	}
};

void AccessibilityMenuLayoutCompletion()
{
	using A = Detail::TLayoutTestAccess;

	struct TMenuLayoutTag
	{
	};

	TNativeFixtureLease<TMenuLayoutTag> F;
	auto Root = MakeComponent<TMenuLayoutForm>(TConstructionContext(F.Ui()));
	Root->Visible = false;
	Root->SetGeometry(TFormGeometry{ { 30, 30 }, { 800, 240 } });
	auto& Actions = Root->Create<TActionList>();
	Root->SetActionList(TComponentRef<TActionList>(Actions));
	auto& Action = Actions.Add();
	const std::wstring Long(42, L'W');
	Action.SetCaption(Long);
	auto& Menu = Root->Create<TMainMenu>();
	Root->SetMainMenu(TComponentRef<TMainMenu>(Menu));
	Menu.AddItem(TMenuItemKind::Command).SetAction(TComponentRef<TAction>(Action));
	for (const auto Text : { L"Two", L"Three", L"Four" })
		Menu.AddItem(TMenuItemKind::Command).Caption = Text;
	Root->Realize();
	const auto Rectangles = [&]
	{
		std::array<RECT, 4> Rects{};
		for (UINT I = 0; I < Rects.size(); ++I)
			CHECK(GetMenuItemRect(Root->GetHandle(), Menu.GetHandle(), I, &Rects[I]));
		return Rects;
	};
	const auto Rows = [](const auto& Rects)
	{
		std::set<LONG> Tops;
		for (const auto& R : Rects)
			Tops.insert(R.top);
		return Tops.size();
	};
	const auto DrainLayout = [&]
	{
		MSG M{};
		unsigned Count = 0;
		constexpr UINT Message = WM_APP + 0x4D2;
		while (PeekMessageW(&M, Root->GetHandle(), Message, Message, PM_REMOVE))
		{
			if (++Count > 16)
				throw std::runtime_error("Menu layout message bound.");
			DispatchMessageW(&M);
		}
		CHECK(!Root->GetLayoutPending());
		return Count;
	};
	const auto Wide = Rectangles();
	CHECK(Rows(Wide) == 1);
	const auto LongWidth = Wide[0].right - Wide[0].left;
	int OtherWidths = 0;
	for (std::size_t I = 1; I < Wide.size(); ++I)
		OtherWidths += Wide[I].right - Wide[I].left;
	Action.SetCaption(L"One");
	Actions.Update();
	const auto Short = Rectangles();
	int ShortSum = 0;
	for (const auto& R : Short)
		ShortSum += R.right - R.left;
	const int Narrow = (std::max<int>(LongWidth, ShortSum) + LongWidth + OtherWidths) / 2;
	CHECK(LongWidth < Narrow && ShortSum < Narrow && LongWidth + OtherWidths > Narrow);
	const auto Logical = PixelsToLogical(TPixelSize{ Narrow, 0 }, *Root->GetWindowDpi());
	Root->SetGeometry(TFormGeometry{ { 30, 30 }, { Logical.Width, 240 } });
	Root->Realign();
	DrainLayout();
	CHECK(Rows(Rectangles()) == 1);
	auto BeforeRevision = A::Observe(*Root).Revision;
	auto BeforeResizes = Root->Resizes;
	const auto Geometry = Root->GetGeometry();
	Action.SetEnabled(false);
	Actions.Update();
	CHECK(A::Observe(*Root).Revision == BeforeRevision && Root->Resizes == BeforeResizes && !Root->GetLayoutPending() &&
		Root->GetGeometry() == Geometry);
	Action.SetEnabled(true);
	Actions.Update();
	CHECK(A::Observe(*Root).Revision == BeforeRevision && Root->Resizes == BeforeResizes && !Root->GetLayoutPending());
	std::puts("ACCESSIBILITY_MENUS_STABLE_LAYOUT action_updates=2 resize=0 projection=0 restorations=0");
	RECT InitialOuter{};
	CHECK(GetWindowRect(Root->GetHandle(), &InitialOuter));
	LONG RowHeight = 0;
	for (unsigned Phase = 0; Phase < 2; ++Phase)
	{
		BeforeRevision = A::Observe(*Root).Revision;
		BeforeResizes = Root->Resizes;
		RECT ClientBefore{}, OuterBefore{}, ClientAfter{}, OuterAfter{};
		CHECK(GetClientRect(Root->GetHandle(), &ClientBefore) && GetWindowRect(Root->GetHandle(), &OuterBefore));
		Action.SetCaption(Phase ? L"One" : Long);
		Actions.Update();
		CHECK(GetClientRect(Root->GetHandle(), &ClientAfter) && GetWindowRect(Root->GetHandle(), &OuterAfter));
		const auto NativeRects = Rectangles();
		const auto NativeRows = Rows(NativeRects);
		const auto AfterRevision = A::Observe(*Root).Revision;
		if (!Phase)
		{
			for (const auto& R : NativeRects)
				if (R.top != NativeRects[0].top)
				{
					RowHeight = R.top - NativeRects[0].top;
					break;
				}
			CHECK(RowHeight > 0);
		}
		std::printf(
			"MENU_LAYOUT_COMPLETION phase=%u long_width=%ld other_widths=%d short_sum=%d narrow=%d rows=%zu resize_before=%u resize_after=%u revision_before=%llu revision_after=%llu pending=%d client_before=%ld,%ld client_after=%ld,%ld outer_before=%ld,%ld outer_after=%ld,%ld\n",
			Phase, LongWidth, OtherWidths, ShortSum, Narrow, NativeRows, BeforeResizes, Root->Resizes,
			static_cast<unsigned long long>(BeforeRevision), static_cast<unsigned long long>(AfterRevision), Root->GetLayoutPending(),
			ClientBefore.right, ClientBefore.bottom, ClientAfter.right, ClientAfter.bottom, OuterBefore.right - OuterBefore.left,
			OuterBefore.bottom - OuterBefore.top, OuterAfter.right - OuterAfter.left, OuterAfter.bottom - OuterAfter.top);
		CHECK(NativeRows == (Phase ? 1u : 2u) && Root->Resizes == BeforeResizes && AfterRevision == BeforeRevision && !Root->GetLayoutPending());
		CHECK(Root->GetGeometry() == Geometry && EqualRect(&ClientBefore, &ClientAfter));
		CHECK(OuterAfter.right - OuterAfter.left == OuterBefore.right - OuterBefore.left);
		CHECK(OuterAfter.bottom - OuterAfter.top == OuterBefore.bottom - OuterBefore.top + (Phase ? -RowHeight : RowHeight));
		if (Phase)
			CHECK(EqualRect(&InitialOuter, &OuterAfter));
		if (Failures)
			throw TScenarioFailure{};
		CHECK(DrainLayout() == 0 && A::Observe(*Root).Revision == AfterRevision && Root->Resizes == BeforeResizes);
	}
	CHECK(!F.App().GetLastException());
	std::puts(
		"ACCESSIBILITY_MENUS_FRAME_LAYOUT wrap=1 unwrap=1 resize_each=0 projection_each=0 pending=0 canonical_client_preserved=1 outer_restored=1");
}
