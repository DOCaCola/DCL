struct TAccessibleDialogKeyFixtureTag
{
};

struct TAccessibleDialogKeyCounts
{
	using N = Detail::TNativeAccessibilityTestAccess;
	inline static TAccessibleDialogKeyCounts* Active = nullptr;
	N::TObserver Previous = nullptr;
	HWND Window;
	TComponentId Owner;
	unsigned Reads = 0, Comparisons = 0, Providers = 0, Raises = 0, Keys = 0;

	explicit TAccessibleDialogKeyCounts(TWinControl& C)
		: Window(C.GetHandle())
		, Owner(C.GetIdentity())
	{
		Active = this;
		Previous = N::Observe(Observe);
	}

	~TAccessibleDialogKeyCounts()
	{
		N::Observe(Previous);
		Active = nullptr;
	}

	void Clear()
	{
		Reads = Comparisons = Providers = Raises = Keys = 0;
	}

	static void Observe(const N::TObservation& O) noexcept
	{
		auto& C = *Active;
		if (O.Window == C.Window || O.OwnerIdentity == C.Owner)
		{
			const std::string_view Event = O.Event;
			if (Event == "source-read")
				++C.Reads;
			else if (Event == "comparison-begin")
				++C.Comparisons;
			else if (Event == "provider-created")
				++C.Providers;
			else if (Event == "property-raise" || Event == "structure-raise" || Event == "automation-raise")
			{
				++C.Raises;
				if (Event == "property-raise" && O.Result == UIA_AccessKeyPropertyId && O.Part == 0)
					++C.Keys;
			}
		}
		if (C.Previous)
			C.Previous(O);
	}
};

void AccessibilityDialogKeyInvalidation()
{
	using N = Detail::TNativeAccessibilityTestAccess;
	using A = Detail::TAccessibilityAccess;
	TNativeFixtureLease<TAccessibleDialogKeyFixtureTag> F;
	auto& Root = *F.Host();
	auto& Label = Root.Create<TLabel>();
	Label.Parent = &Root;
	Label.Caption = L"Plain label";
	auto& List = Root.Create<TListView>();
	List.Parent = &Root;
	List.SetData(TListColumnCollection(std::array{ TListViewColumn{ L"Name", 120 } }),
		TListItemCollection(std::array{ TListViewItem{ "a", L"Alpha" } }), TListGroupCollection{});
	auto& Edit = Root.Create<TTextEdit>();
	Edit.Parent = &Root;
	Edit.Caption = L"Configured";
	auto& Button = Root.Create<TButton>();
	Button.Parent = &Root;
	Button.Caption = L"&Push";
	auto& Actions = Root.Create<TActionList>();
	Root.SetActionList(TComponentRef<TActionList>(Actions));
	auto& Action = Actions.Add();
	Action.Caption = L"&Push";
	Button.SetAction(TComponentRef<TAction>(Action));
	auto& Images = Root.Create<TImageList>();
	std::array<std::byte, 16 * 16 * 3> Pixels{};
	Images.AddImage(TImageEntry(TBitmapImageView{ 16, 16, TBitmapAlphaMode::Opaque, Pixels, {} }));
	Actions.SetImages(TComponentRef<TImageList>(Images));
	Root.ReorderControls(
		std::array{ TComponentRef<TControl>(List), TComponentRef<TControl>(Label), TComponentRef<TControl>(Button), TComponentRef<TControl>(Edit) });
	RealizeHost(Root, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(List);
	auto Row = AccessibleListViewRow(*Raw.Get(), 0);
	auto ButtonRaw = NativeAccessibleRaw(Button);
	CHECK(N::DomainCount(List) >= 3 && A::Peer(List)->Read(0).AccessKey.empty());
	TAccessibleDialogKeyCounts Counts(List);
	const auto Quiet = [&](const char* Operation, const auto& Change)
	{
		Counts.Clear();
		const auto Providers = N::ProviderResidue()[0];
		const auto Domains = N::DomainCount(List);
		Change();
		std::printf("ACCESSIBILITY_DIALOG_KEY_QUIET operation=%s reads=%u comparisons=%u providers=%u raises=%u\n", Operation, Counts.Reads,
			Counts.Comparisons, Counts.Providers, Counts.Raises);
		CHECK(Counts.Reads == 0 && Counts.Comparisons == 0 && Counts.Providers == 0 && Counts.Raises == 0 && N::DomainCount(List) == Domains &&
			N::ProviderResidue()[0] == Providers);
	};
	Quiet("caption-equal",
		[&]
		{
			Label.SetCaption(Label.GetCaption());
		});
	Quiet("caption-no-key",
		[&]
		{
			Label.SetCaption(L"Other plain label");
		});
	Quiet("prepared-caption-equal",
		[&]
		{
			auto W = TLabel::StaticClass().PrepareEdit(Label, std::array{ TPropertyAssignment{ "Caption", std::wstring(Label.GetCaption()) } });
			W.Apply();
		});
	Quiet("prepared-caption-no-key",
		[&]
		{
			auto W = TLabel::StaticClass().PrepareEdit(Label, std::array{ TPropertyAssignment{ "Caption", std::wstring(L"Prepared plain label") } });
			W.Apply();
		});
	Quiet("prepared-enabled-equal",
		[&]
		{
			auto W = TLabel::StaticClass().PrepareEdit(Label, std::array{ TPropertyAssignment{ "Enabled", true } });
			W.Apply();
		});
	Quiet("prepared-visible-equal",
		[&]
		{
			auto W = TLabel::StaticClass().PrepareEdit(Label, std::array{ TPropertyAssignment{ "Visible", true } });
			W.Apply();
		});
	Quiet("native-same-caption-projection",
		[&]
		{
			CHECK(SetWindowTextW(Edit.GetHandle(), L"Edited"));
			Edit.SetCaption(L"Configured");
			std::array<wchar_t, 32> Text{};
			GetWindowTextW(Edit.GetHandle(), Text.data(), static_cast<int>(Text.size()));
			CHECK(std::wstring_view(Text.data()) == L"Configured");
		});
	Quiet("button-action-hint",
		[&]
		{
			Action.SetHint(L"New hint");
		});
	Quiet("button-action-image",
		[&]
		{
			Action.SetImageIndex(0);
		});
	Quiet("button-action-same-key",
		[&]
		{
			Action.SetCaption(L"&Proceed");
		});
	Quiet("button-action-key-case",
		[&]
		{
			Action.SetCaption(L"&proceed");
		});
	Counts.Clear();
	Label.SetCaption(L"&Name");
	CHECK(Counts.Keys == 1 && A::Peer(List)->Read(0).AccessKey == L"Alt+N");
	Quiet("caption-same-key",
		[&]
		{
			Label.SetCaption(L"&Next");
		});
	Quiet("caption-key-case",
		[&]
		{
			Label.SetCaption(L"&next");
		});
	Counts.Clear();
	Label.SetCaption(L"&More");
	CHECK(Counts.Keys == 1 && A::Peer(List)->Read(0).AccessKey == L"Alt+M");
	Counts.Clear();
	auto W = TLabel::StaticClass().PrepareEdit(Label, std::array{ TPropertyAssignment{ "Caption", std::wstring(L"&Other") } });
	W.Apply();
	CHECK(Counts.Keys == 1 && A::Peer(List)->Read(0).AccessKey == L"Alt+O");
	Quiet("prepared-key-case",
		[&]
		{
			auto P = TLabel::StaticClass().PrepareEdit(Label, std::array{ TPropertyAssignment{ "Caption", std::wstring(L"&other") } });
			P.Apply();
		});
	Counts.Clear();
	auto Disable = TLabel::StaticClass().PrepareEdit(Label, std::array{ TPropertyAssignment{ "Enabled", false } });
	Disable.Apply();
	CHECK(Counts.Keys == 1 && A::Peer(List)->Read(0).AccessKey.empty());
	Counts.Clear();
	Label.SetEnabled(true);
	CHECK(Counts.Keys == 1 && A::Peer(List)->Read(0).AccessKey == L"Alt+O");
	Counts.Clear();
	auto Hide = TLabel::StaticClass().PrepareEdit(Label, std::array{ TPropertyAssignment{ "Visible", false } });
	Hide.Apply();
	CHECK(Counts.Keys == 1 && A::Peer(List)->Read(0).AccessKey.empty());
	Counts.Clear();
	Label.SetVisible(true);
	CHECK(Counts.Keys == 1 && A::Peer(List)->Read(0).AccessKey == L"Alt+O");
	auto& DormantButton = Root.Create<TButton>();
	DormantButton.Parent = &Root;
	auto& RetiredAction = Actions.Add();
	RetiredAction.SetCaption(L"&Retired");
	DormantButton.SetAction(TComponentRef<TAction>(RetiredAction));
	DormantButton.ReleaseHandle();
	Actions.Erase(RetiredAction);
	CHECK(DormantButton.GetAction().GetIdentity() != 0 && !DormantButton.GetAction());
	auto Dormant =
		TButton::StaticClass().PrepareEdit(DormantButton, std::array{ TPropertyAssignment{ "Caption", std::wstring(L"Stored while unavailable") } });
	Dormant.Apply();
	CHECK(DormantButton.GetLocalCaption() == L"Stored while unavailable");
	CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
	std::puts(
		"ACCESSIBILITY_DIALOG_KEY_INVALIDATION unrelated_list_work=0 held_members=1 actual_key_once=1 case_only_quiet=1 prepared_eligibility=1 native_caption_projection=1 action_projection=1");
}
