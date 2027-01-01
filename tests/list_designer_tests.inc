#define LIST_CHECK(E)                                                                                                                                \
	do                                                                                                                                               \
	{                                                                                                                                                \
		const bool Passed = static_cast<bool>(E);                                                                                                    \
		CHECK(Passed);                                                                                                                               \
		if (!Passed)                                                                                                                                 \
			throw TScenarioFailure{};                                                                                                                \
	}                                                                                                                                                \
	while (false)

struct TListDesignerSeed
{
	std::string List, Small, Large;

	template<class TF>
	explicit TListDesignerSeed(TF& F, bool Distinct = false)
	{
		auto E = F.Session().BeginEdit("Seed List View");
		Small = E.Insert("TImageList", F.Root(), {}, "SmallImages", false, std::array{ TFormProperty("Images", ImageFixture::Collection()) });
		Large = Distinct
			? E.Insert("TImageList", F.Root(), {}, "LargeImages", false, std::array{ TFormProperty("Images", ImageFixture::Collection()) })
			: Small;
		const TFormListColumnCollection Columns(std::array{
			TFormListColumn{ "Primary", 100 }, TFormListColumn{ "First", 100 }, TFormListColumn{ "Second", 100 }, TFormListColumn{ "Fill", -1 } });
		const TFormListItemCollection Items(std::array{ TFormListItem{ "a", "Alpha", "one", 2, { "x", "", "z" } },
			TFormListItem{ "b", "Beta", "one", 1, { "b" } }, TFormListItem{ "c", "Gamma", "two", 0, {} } });
		const TFormListGroupCollection Groups(std::array{ TFormListGroup{ "one", "One", true, false }, TFormListGroup{ "two", "Two", true, false } });
		List = E.Insert("TListView", F.Root(), F.Root(), "List", true,
			std::array{ TFormProperty("Geometry", TControlGeometry(TChildGeometry{ { 0, 0 }, 320, 240 })), TFormProperty("Columns", Columns),
				TFormProperty("Items", Items), TFormProperty("Groups", Groups), TFormProperty("SmallImages", TDocumentReference(Small)),
				TFormProperty("LargeImages", TDocumentReference(Large)), TFormProperty("SelectedKey", std::string("a")),
				TFormProperty("FocusedKey", std::string("b")) });
		E.SetEventSymbol(List, "OnSelectionChange", "ListChanged");
		E.SetEventSymbol(List, "OnActivate", "ListActivated");
		E.SetEventSymbol(List, "OnBackgroundClick", "ListBackground");
		E.SetResultSelection(std::array<std::string_view, 1>{ List });
		LIST_CHECK(F.Session().Commit(std::move(E)));
		Access::Settle(*F.Shell);
	}
};

std::function<void(TListDataDialog&)> ListEditorActor;
bool ListEditorContinuation = false;
std::function<void(TForm&)> ListAcceptanceRefusal;
std::string ListEditorExpectedError;

template<class FFixture>
void ListEdit(FFixture& F, TListDataEditorKind Kind, const std::function<void(TListDataDialog&)>& Actor, bool Inspector = false)
{
	ListEditorActor = Actor;
	Access::ListEditorOpened(
		*F.Shell,
		+[](TListDataDialog& E)
		{
			TModalCompletion Completion(E);
			ListEditorContinuation = false;
			ListEditorActor(E);
			if (ListEditorContinuation)
				Completion.Dialog = {};
		});
	if (Inspector)
	{
		const auto Key = Kind == TListDataEditorKind::Columns ? "Columns"
			: Kind == TListDataEditorKind::Items              ? "Items"
			: Kind == TListDataEditorKind::Groups             ? "Groups"
															  : "IconSpacing";
		auto& G = F.Grid(Key);
		LIST_CHECK(G.SelectRow(std::string("property:") + Key) && G.BeginEdit());
	}
	else
		F.Click(Kind == TListDataEditorKind::Columns  ? K::ListColumns
				: Kind == TListDataEditorKind::Items  ? K::ListItems
				: Kind == TListDataEditorKind::Groups ? K::ListGroups
													  : K::ListSpacing);
	ListEditorActor = {};
	if (F.Shell)
	{
		const auto Expected = std::exchange(ListEditorExpectedError, {});
		Access::Settle(*F.Shell, Expected);
		if (!Expected.empty())
			DeferredDesignerPump(
				*F.Shell,
				[&]
				{
					return !Access::ModelError(*F.Shell) && !Access::DeferredOutputDirty(*F.Shell);
				},
				false);
	}
}

void ListSelect(TListDataDialog& E, std::size_t Index)
{
	auto& Rows = Access::ListEditorRows(E);
	const auto W = Rows.GetHandle();
	SetFocus(W);
	LIST_CHECK(GetFocus() == W);
	const auto Key = [&](unsigned K)
	{
		NativeSendMessage(W, WM_KEYDOWN, K, 0);
		NativeSendMessage(W, WM_KEYUP, K, 0);
	};
	Key(VK_HOME);
	for (std::size_t I = 0; I < Index; ++I)
		Key(VK_DOWN);
	LIST_CHECK(NativeSendMessage(W, LVM_GETNEXTITEM, static_cast<WPARAM>(-1), LVNI_FOCUSED) == static_cast<LRESULT>(Index));
	LIST_CHECK(Access::ListEditorSelection(E) == Index);
}

void ListTool(TListDataDialog& E, unsigned Index)
{
	auto& Tools = Access::ListEditorTools(E);
	const auto R = Dcl::Detail::PixelBoundsToRect(Tools.GetItemRect(Index).value());
	const auto Point = MAKELPARAM((R.left + R.right) / 2, (R.top + R.bottom) / 2);
	NativeSendMessage(Tools.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, Point);
	NativeSendMessage(Tools.GetHandle(), WM_LBUTTONUP, 0, Point);
}

void ListField(TListDataDialog& E, std::string_view Name, std::wstring_view Value)
{
	auto& C = RequireComponent<TTextEdit>(E, Name);
	C.SelectAll();
	const std::wstring Text(Value);
	NativeSendMessage(C.GetHandle(), EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(Text.c_str()));
}

void ListChoice(TListDataDialog& E, std::string_view Name, unsigned Index)
{
	auto& C = RequireComponent<TComboBox>(E, Name);
	NativeSendMessage(C.GetHandle(), CB_SETCURSEL, Index, 0);
	NativeSendMessage(E.GetHandle(), WM_COMMAND, MAKEWPARAM(C.GetControlId(), CBN_SELCHANGE), reinterpret_cast<LPARAM>(C.GetHandle()));
}

void ListButton(TListDataDialog& E, std::string_view Name)
{
	NativeSendMessage(RequireComponent<TButton>(E, Name).GetHandle(), BM_CLICK, 0, 0);
}

TFormListItemCollection ListDocumentItems(const TFormDocument& D, std::string_view Id)
{
	return std::get<TFormListItemCollection>(Value(Node(D, Id), "Items"));
}

TFormListGroupCollection ListDocumentGroups(const TFormDocument& D, std::string_view Id)
{
	return std::get<TFormListGroupCollection>(Value(Node(D, Id), "Groups"));
}

void ListDesignerWorkflow()
{
	TFixture F;
	TListDesignerSeed Seed(F);
	auto& S = *F.Shell;
	const auto StyleBefore = F.Snapshot();
	const auto StyleHistory = F.Session().GetUndoCount();
	auto Style = F.Session().BeginEdit("List view style");
	Style.SetProperties(Seed.List, std::array{ TFormProperty("Style", std::int64_t{ 1 }) });
	LIST_CHECK(F.Session().Commit(std::move(Style)));
	Access::Settle(S);
	LIST_CHECK(F.Session().GetUndoCount() == StyleHistory + 1 &&
		Access::Preview(S).GetReference<TListView>(Seed.List).Get()->GetStyle() == TListViewStyle::Icon);
	for (const auto Kind : { TListDataEditorKind::Columns, TListDataEditorKind::Items, TListDataEditorKind::Groups })
		ListEdit(
			F, Kind,
			[&](auto& E)
			{
				LIST_CHECK(Access::ListEditorReady(E) && Access::ListEditorTools(E).GetItem(0).GetEnabled());
				if (Kind == TListDataEditorKind::Items)
				{
					auto& Rows = Access::ListEditorRows(E);
					LIST_CHECK(GetWindowLongPtrW(Rows.GetHandle(), GWL_STYLE) & LVS_OWNERDATA);
					std::vector<TListViewItem> Records;
					for (int I = 0; I < 2048; ++I)
						Records.push_back({ std::to_string(I), std::to_wstring(I), "", {} });
					const auto Original = Rows.GetItems();
					Rows.SetItems(TListItemCollection(Records));
					wchar_t Text[32]{};
					LVITEMW Item{};
					Item.pszText = Text;
					Item.cchTextMax = static_cast<int>(std::size(Text));
					Item.mask = LVIF_TEXT;
					Item.iItem = 2047;
					LIST_CHECK(NativeSendMessage(Rows.GetHandle(), LVM_GETITEMW, 0, reinterpret_cast<LPARAM>(&Item)));
					LIST_CHECK(std::wstring_view(Item.pszText) == L"2047");
					LVFINDINFOW Find{};
					Find.flags = LVFI_STRING;
					Find.psz = L"2047";
					LIST_CHECK(NativeSendMessage(Rows.GetHandle(), LVM_FINDITEMW, static_cast<WPARAM>(-1), reinterpret_cast<LPARAM>(&Find)) == 2047);
					Rows.SetItems(Original);
					ListSelect(E, 0);
					LIST_CHECK(RequireComponent<TButton>(E, "ItemSubItems").GetEnabled());
					ListChoice(E, "ItemEnabled", 0);
					LIST_CHECK(!ListDocumentItems(Access::ListDraft(E), Seed.List).Get(0).Enabled);
					LIST_CHECK(!RequireComponent<TComboBox>(E, "ConfiguredSelected").GetCurrentIndex().value());
				}
				ListButton(E, "ListCancel");
			},
			true);
	F.Click(K::Undo);
	LIST_CHECK(F.Snapshot().GetDocument() == StyleBefore.GetDocument() && F.Session().GetUndoCount() == StyleHistory);
	F.Click(K::Redo);
	LIST_CHECK(Access::Preview(S).GetReference<TListView>(Seed.List).Get()->GetStyle() == TListViewStyle::Icon);
	F.Click(K::Undo);
	LIST_CHECK(F.Snapshot().GetDocument() == StyleBefore.GetDocument());
	std::puts("LIST_VIEW_PROFILE_DESIGNER style_one_undo=1 redo=1 dormant_editors=1 icon_subitems_editable=1");
	LIST_CHECK(Access::Catalog(S).Find("TListView").IsPlaceable() && !Access::Catalog(S).Find("TListView").TrayItem);
	LIST_CHECK(!F.Control<TPropertyGrid>("PropertiesGrid").FindRow("property:Caption") &&
		!F.Control<TPropertyGrid>("PropertiesGrid").FindRow("property:IconSpacingWidth"));
	for (const auto Key : { "Style", "ShowColumnHeaders", "Columns", "Items", "Groups", "SmallImages", "LargeImages", "SelectedKey", "FocusedKey",
			 "IconSpacing", "OnSelectionChange", "OnActivate", "OnBackgroundClick" })
		LIST_CHECK(!F.Row(Key).ReadOnly);
	const auto CheckTools = [&](TListDataDialog& E, unsigned Count)
	{
		LIST_CHECK(Access::ListEditorReady(E) && E.GetDialogActive() && !IsWindowVisible(E.GetHandle()) &&
			GetWindow(E.GetHandle(), GW_OWNER) == S.GetHandle());
		auto& Bar = Access::ListEditorTools(E);
		LIST_CHECK(Bar.GetItemCount() == Count && Bar.GetImages() && Bar.GetImages().Get()->GetCount() == Count);
		if (Count == 7)
			CommandGlyphOracle::CheckToolbar(Bar,
				{ { 0, 0, "menu-add-item.ico" }, { 1, 1, "delete.ico" }, { 2, 2, "menu-move-up.ico" }, { 3, 3, "menu-move-down.ico" },
					{ 4, 4, "class-image-list.ico" }, { 5, 5, "class-image-list.ico" }, { 6, 6, "command-retry.ico" } });
		else
			CommandGlyphOracle::CheckToolbar(Bar,
				{ { 0, 0, Access::ListEditorKind(E) == TListDataEditorKind::Groups ? "command-add-group.ico" : "menu-add-item.ico" },
					{ 1, 1, "delete.ico" }, { 2, 2, "menu-move-up.ico" }, { 3, 3, "menu-move-down.ico" }, { 4, 4, "command-retry.ico" } });
		RECT Client{};
		LIST_CHECK(GetClientRect(Bar.GetHandle(), &Client));
		for (unsigned I = 0; I < Count; ++I)
		{
			const auto R = Dcl::Detail::PixelBoundsToRect(Bar.GetItemRect(I).value());
			LIST_CHECK(R.left >= 0 && R.top >= 0 && R.right <= Client.right && R.bottom <= Client.bottom);
		}
	};
	auto Before = F.Snapshot();
	auto History = F.Session().GetUndoCount();
	ListEdit(
		F, TListDataEditorKind::Columns,
		[&](auto& E)
		{
			CheckTools(E, 5);
			ListSelect(E, 0);
			LIST_CHECK(!Access::ListEditorTools(E).GetItem(1).GetEnabled() && !Access::ListEditorTools(E).GetItem(2).GetEnabled() &&
				!Access::ListEditorTools(E).GetItem(3).GetEnabled());
			ListSelect(E, 1);
			ListTool(E, 3);
			auto Items = ListDocumentItems(Access::ListDraft(E), Seed.List);
			LIST_CHECK(Items.Get(0).SubItems == std::vector<std::string>({ "", "x", "z" }) &&
				Items.Get(1).SubItems == std::vector<std::string>({ "", "b" }));
			ListTool(E, 1);
			Items = ListDocumentItems(Access::ListDraft(E), Seed.List);
			LIST_CHECK(Items.Get(0).SubItems == std::vector<std::string>({ "", "z" }) && Items.Get(1).SubItems.empty());
			ListTool(E, 0);
			LIST_CHECK(ListDocumentItems(Access::ListDraft(E), Seed.List).Get(0).SubItems.size() == 2);
			ListButton(E, "ListOK");
		},
		true);
	LIST_CHECK(F.Session().GetUndoCount() == History + 1 && ListDocumentItems(F.Snapshot().GetDocument(), Seed.List).Get(1).SubItems.empty());
	F.Click(K::Undo);
	LIST_CHECK(F.Snapshot().GetDocument() == Before.GetDocument());
	F.Click(K::Redo);
	Before = F.Snapshot();
	History = F.Session().GetUndoCount();
	ListEdit(
		F, TListDataEditorKind::Items,
		[&](auto& E)
		{
			CheckTools(E, 7);
			ListSelect(E, 0);
			const auto Draft = Access::ListDraft(E);
			ListSelect(E, 1);
			LIST_CHECK(Access::ListDraft(E) == Draft && F.Snapshot().GetDocument() == Before.GetDocument());
			ListSelect(E, 0);
			ListField(E, "ItemKey", L"renamed");
			LIST_CHECK(Access::ListEditorFieldsValid(E));
			LIST_CHECK(std::get<std::string>(Value(Node(Access::ListDraft(E), Seed.List), "SelectedKey")) == "renamed");
			ListChoice(E, "ConfiguredFocused", 1);
			ListButton(E, "ListOK");
		},
		true);
	LIST_CHECK(F.Session().GetUndoCount() == History + 1 &&
		std::get<std::string>(Value(Node(F.Snapshot().GetDocument(), Seed.List), "SelectedKey")) == "renamed" &&
		std::get<std::string>(Value(Node(F.Snapshot().GetDocument(), Seed.List), "FocusedKey")) == "renamed");
	Before = F.Snapshot();
	History = F.Session().GetUndoCount();
	ListEdit(
		F, TListDataEditorKind::Groups,
		[&](auto& E)
		{
			CheckTools(E, 5);
			ListSelect(E, 0);
			ListField(E, "GroupKey", L"newgroup");
			LIST_CHECK(Access::ListEditorFieldsValid(E) && ListDocumentItems(Access::ListDraft(E), Seed.List).Get(0).GroupKey == "newgroup");
			ListChoice(E, "AffectedItems", 1);
			ListTool(E, 1);
			LIST_CHECK(ListDocumentGroups(Access::ListDraft(E), Seed.List).GetCount() == 1 &&
				ListDocumentItems(Access::ListDraft(E), Seed.List).Get(0).GroupKey == "two");
			ListButton(E, "ListOK");
		},
		true);
	LIST_CHECK(F.Session().GetUndoCount() == History + 1);
	History = F.Session().GetUndoCount();
	ListEdit(
		F, TListDataEditorKind::Spacing,
		[&](auto& E)
		{
			LIST_CHECK(!IsWindowVisible(E.GetHandle()) && Access::ListEditorReady(E));
			ListChoice(E, "AutomaticSpacing", 1);
			ListField(E, "SpacingWidth", L"80");
			ListField(E, "SpacingHeight", L"90");
			LIST_CHECK(Access::ListEditorFieldsValid(E));
			ListButton(E, "ListOK");
		},
		true);
	LIST_CHECK(F.Session().GetUndoCount() == History + 1 &&
		std::get<std::int64_t>(Value(Node(F.Snapshot().GetDocument(), Seed.List), "IconSpacingWidth")) == 80 &&
		std::get<std::int64_t>(Value(Node(F.Snapshot().GetDocument(), Seed.List), "IconSpacingHeight")) == 90);
	History = F.Session().GetUndoCount();
	Before = F.Snapshot();
	ListEdit(
		F, TListDataEditorKind::Items,
		[](auto& E)
		{
			ListButton(E, "ListOK");
		},
		true);
	LIST_CHECK(F.Session().GetUndoCount() == History && F.Snapshot().GetDocument() == Before.GetDocument());
	LIST_CHECK(!F.App.GetLastException());
}

class TListDialogProbe final : public TPropertyGrid
{
public:
	explicit TListDialogProbe(TConstructionKey K)
		: TPropertyGrid(K)
	{
	}

	unsigned Accepts = 0;
	bool WrongCompletion = false, Change = false;

protected:
	TPropertyDialogResult EditDialog(const TPropertyDialogRequest& R) override
	{
		LIST_CHECK(!R.TryAccept(TPropertyDialogValue(std::int64_t{ 1 })).Accepted);
		auto V = std::get<TListDataEditValue>(*R.DialogValue);
		if (Change)
			V.ShowColumnHeaders = false;
		if (WrongCompletion)
			return { TModalResult::Accepted, TPropertyDialogValue(V) };
		LIST_CHECK(R.TryAccept(TPropertyDialogValue(V)).Accepted);
		return { TModalResult::Accepted, TPropertyDialogValue(V) };
	}

	TPropertyAcceptResult AcceptValue(const TPropertyGridEdit& E) override
	{
		++Accepts;
		return TPropertyGrid::AcceptValue(E);
	}
};

struct TListDraftCallbackFailure : std::invalid_argument
{
	std::shared_ptr<const unsigned> Token;

	explicit TListDraftCallbackFailure(std::shared_ptr<const unsigned> V)
		: std::invalid_argument("Draft callback failure")
		, Token(std::move(V))
	{
	}
};

class TFailingListDraft final : public TListDataDraft
{
public:
	TListDataEditValue Value;
	std::shared_ptr<const unsigned> Token = std::make_shared<const unsigned>(71);
	bool InvalidResult = false;

	const TListDataEditValue& GetValue() const noexcept override
	{
		return Value;
	}

private:
	TListDataDraftPreparation DoPrepare(const TListDataEditValue&) const override
	{
		if (InvalidResult)
			return {};
		throw TListDraftCallbackFailure(Token);
	}
};

void ListImageRemapWorkflow()
{
	for (const bool Distinct : { false, true })
	{
		TFixture F;
		TListDesignerSeed Seed(F, Distinct);
		F.Select(Seed.Small);
		const auto Before = F.Snapshot();
		const auto History = F.Session().GetUndoCount();
		std::function<void(TImageListDialog&, unsigned)> Step;
		Step = [&](TImageListDialog& D, unsigned Phase)
		{
			const auto Next = [&, Phase](auto& Current)
			{
				Step(Current, Phase + 1);
			};
			if (Phase == 0)
			{
				ImageSelect(D, 2, Next);
				return;
			}
			if (Phase == 1 || Phase == 2)
			{
				ImageTool(D, 5, Next);
				return;
			}
			LIST_CHECK(ImageDialogAccess::Draft(D).OriginalToFinal == std::vector<std::optional<std::size_t>>({ 1, 2, 0 }));
			ImageButton(ImageDialogAccess::Ok(D));
			if (Distinct)
			{
				LIST_CHECK(D.GetDialogActive() && ImageDialogAccess::Status(D).find(L"SmallImages") != std::wstring_view::npos &&
					F.Snapshot().GetDocument() == Before.GetDocument());
				ImageButton(ImageDialogAccess::Cancel(D));
			}
		};
		ImageEdit(F, "Images",
			[&](auto& D)
			{
				Step(D, 0);
			});
		if (Distinct)
			LIST_CHECK(F.Session().GetUndoCount() == History && F.Snapshot().GetDocument() == Before.GetDocument());
		else
		{
			const auto Items = ListDocumentItems(F.Snapshot().GetDocument(), Seed.List);
			LIST_CHECK(Items.Get(0).ImageIndex == 0 && Items.Get(1).ImageIndex == 2 && Items.Get(2).ImageIndex == 1 &&
				F.Session().GetUndoCount() == History + 1);
			F.Click(K::Undo);
			LIST_CHECK(F.Snapshot().GetDocument() == Before.GetDocument());
		}
		LIST_CHECK(!F.App.GetLastException());
	}
	{
		TFixture F;
		TListDesignerSeed Seed(F, true);
		F.Select(Seed.List);
		auto Edit = F.Session().BeginEdit("Shorten large source coherently");
		auto Rows = ListDocumentItems(F.Snapshot().GetDocument(), Seed.List);
		auto Values = std::vector<TFormListItem>(Rows.GetValues().begin(), Rows.GetValues().end());
		Values[0].ImageIndex = 1;
		Edit.SetProperties(Seed.List, std::array{ TFormProperty("Items", TFormListItemCollection(Values)) });
		const auto Images = std::get<TImageCollection>(Value(Node(F.Snapshot().GetDocument(), Seed.Large), "Images"));
		Edit.SetProperties(Seed.Large, std::array{ TFormProperty("Images", TImageCollection(std::array{ Images.GetAsset(0), Images.GetAsset(1) })) });
		LIST_CHECK(F.Session().Commit(std::move(Edit)));
		Access::Settle(*F.Shell);
		const auto Before = F.Snapshot();
		const auto History = F.Session().GetUndoCount();
		ListEdit(F, TListDataEditorKind::Items,
			[&](auto& E)
			{
				ListSelect(E, 0);
				const auto Draft = Access::ListDraft(E);
				ImageDialogAccess::Opened(+[](TImageListDialog& D)
					{
						TModalCompletion Completion(D);
						auto& Grid = ImageDialogAccess::Grid(D);
						SetFocus(Grid.GetHandle());
						NativeSendMessage(Grid.GetHandle(), WM_KEYDOWN, VK_END, 0);
						NativeSendMessage(Grid.GetHandle(), WM_KEYUP, VK_END, 0);
						LIST_CHECK(NativeSendMessage(Grid.GetHandle(), LVM_GETNEXTITEM, static_cast<WPARAM>(-1), LVNI_FOCUSED) == 2);
						ImageButton(ImageDialogAccess::Ok(D));
						LIST_CHECK(D.GetDialogActive() && ImageDialogAccess::Status(D).find(L"LargeImages") != std::wstring_view::npos);
						ImageButton(ImageDialogAccess::Cancel(D));
					});
				ListTool(E, 4);
				ImageDialogAccess::Opened(nullptr);
				LIST_CHECK(Access::ListDraft(E) == Draft);
				ListButton(E, "ListCancel");
			});
		LIST_CHECK(F.Snapshot().GetDocument() == Before.GetDocument() && F.Session().GetUndoCount() == History && !F.App.GetLastException());
	}
}

struct TListEditorNativeFault
{
	HWND Window = nullptr;
	bool Armed = true;

	static LRESULT CALLBACK Message(HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR Id, DWORD_PTR P)
	{
		auto& F = *reinterpret_cast<TListEditorNativeFault*>(P);
		if (M == LVM_SETITEMW && F.Armed)
		{
			F.Armed = false;
			return FALSE;
		}
		if (M == WM_NCDESTROY)
		{
			RemoveWindowSubclass(W, Message, Id);
			F.Window = nullptr;
		}
		return DefSubclassProc(W, M, A, B);
	}

	void Install(TListDataDialog& E)
	{
		Window = Access::ListEditorRows(E).GetHandle();
		LIST_CHECK(SetWindowSubclass(Window, Message, 0x7E21, reinterpret_cast<DWORD_PTR>(this)));
	}

	~TListEditorNativeFault()
	{
		if (Window)
			CHECK(RemoveWindowSubclass(Window, Message, 0x7E21));
	}
};

void ListAcceptanceKeys(TFixture& F, const TListDesignerSeed& Seed)
{
	auto Values = ListDocumentItems(F.Snapshot().GetDocument(), Seed.List);
	auto Rows = std::vector<TFormListItem>(Values.GetValues().begin(), Values.GetValues().end());
	Rows[0].Key = "configured-selected-key-long-for-acceptance";
	Rows[1].Key = "configured-focused-key-long-for-acceptance";
	auto E = F.Session().BeginEdit("Long configured keys");
	E.SetProperties(Seed.List,
		std::array{ TFormProperty("Items", TFormListItemCollection(Rows)), TFormProperty("SelectedKey", Rows[0].Key),
			TFormProperty("FocusedKey", Rows[1].Key) });
	LIST_CHECK(F.Session().Commit(std::move(E)));
	Access::Settle(*F.Shell);
}

void ListNestedInvalidation()
{
	TModalInvalidationFailureBoundary Boundary;
	for (unsigned Route = 0; Route < 3; ++Route)
	{
		TFixture F;
		TListDesignerSeed Seed(F, true);
		const auto Before = F.Snapshot();
		const auto History = F.Session().GetUndoCount();
		ListEdit(F, TListDataEditorKind::Items,
			[&](TListDataDialog& Parent)
			{
				ListSelect(Parent, 0);
				const auto Draft = Access::ListDraft(Parent);
				const auto Invalidate = [&]
				{
					F.Session().Select(std::array<std::string_view, 1>{ F.Root() });
				};
				if (Route < 2)
				{
					ImageDialogActor = [&](TImageListDialog& Child)
					{
						Invalidate();
						ImageButton(ImageDialogAccess::Ok(Child));
						LIST_CHECK(Detail::TFormTestAccess::ModalResult(Child) == TModalResult::Aborted);
					};
					ImageDialogAccess::Opened(ImageOpened);
					ListTool(Parent, Route + 4);
					ImageDialogAccess::Opened(nullptr);
					ImageDialogActor = {};
				}
				else
				{
					TStringListDialog* Child = nullptr;
					TFixture::ItemsActor = [&](TStringListDialog& Dialog)
					{
						Child = &Dialog;
						Invalidate();
						NativeSendMessage(Detail::TStringListDialogAccess::Ok(Dialog).GetHandle(), BM_CLICK, 0, 0);
						LIST_CHECK(Detail::TFormTestAccess::ModalResult(Dialog) == TModalResult::Aborted);
					};
					Detail::TStringListDialogAccess::Opened(+[](TStringListDialog& Dialog)
						{
							TModalCompletion Completion(Dialog);
							TFixture::ItemsActor(Dialog);
						});
					ListButton(Parent, "ItemSubItems");
					Detail::TStringListDialogAccess::Opened(nullptr);
					TFixture::ItemsActor = {};
					LIST_CHECK(Child);
				}
				LIST_CHECK(Access::ListDraft(Parent) == Draft && Detail::TFormTestAccess::ModalResult(Parent) == TModalResult::Aborted);
			});
		LIST_CHECK(F.Snapshot().GetDocument() == Before.GetDocument() && F.Session().GetUndoCount() == History && !F.App.GetLastException());
		std::printf("LIST_NESTED_INVALIDATION route=%u model_changed=1 ordered_abort=1 draft_history_unchanged=1 application_error=0\n", Route);
	}
}

struct TListOpeningFixture
{
	TUiContext Ui;
	TApplication App{ Ui };
	TNativeCallbackScope Callbacks;
	TComponentPtr<TDesignerShell> Shell;

	TListOpeningFixture()
	{
		Callbacks.Enter(App);
		Shell = MakeComponent<TDesignerShell>(TConstructionContext(Ui));
		Shell->InstallDeferredFailureHandler(App);
		Shell->Start(SW_SHOWNOACTIVATE, false);
		Access::ListEditorVisibility(*Shell, SW_HIDE);
	}

	~TListOpeningFixture()
	{
		CHECK(!Access::DeferredPreparationArmed(*Shell));
	}

	TEditingSession& Session()
	{
		return Access::Session(*Shell);
	}

	TDocumentSnapshot Snapshot()
	{
		return Session().GetSnapshot();
	}

	std::string Root()
	{
		return Snapshot().GetDocument().GetData().Root;
	}
};

bool ListOpeningReady = false;
long ListOpeningRemaining = -1;
std::wstring ListOpeningError;

unsigned ListOtherModalOpened = 0;
