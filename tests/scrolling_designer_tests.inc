#define SCROLL_DESIGN_CHECK(E)                                                                                                                       \
	do                                                                                                                                               \
	{                                                                                                                                                \
		const bool Ok = static_cast<bool>(E);                                                                                                        \
		CHECK(Ok);                                                                                                                                   \
		if (!Ok)                                                                                                                                     \
			throw TScenarioFailure{};                                                                                                                \
	}                                                                                                                                                \
	while (false)

void ScrollingDesigner()
{
	TFixture F;
	auto& S = *F.Shell;
	F.Select(F.Root());
	DesignerToolboxInput(S, "TScrollBox");
	F.Pointer(F.Root(), 20, 20);
	Access::Settle(S);
	const auto ViewId = Access::Selected(S);
	SCROLL_DESIGN_CHECK(Node(F.Snapshot().GetDocument(), ViewId).Class == "TScrollBox");
	const auto Set = [&](std::string_view Id, std::string_view Field, std::wstring_view Text)
	{
		F.Select(Id);
		F.Type(Field, Text);
		F.Commit();
		Access::Settle(S);
	};
	Set(ViewId, "Geometry.width", L"240");
	Set(ViewId, "Geometry.height", L"160");
	F.Select(ViewId);
	SCROLL_DESIGN_CHECK(!F.Row("AutoScroll").ReadOnly && !F.Row("BorderStyle").ReadOnly && !F.Row("OnEnter").ReadOnly);
	DesignerToolboxInput(S, "TButton");
	F.Pointer(ViewId, 16, 16);
	Access::Settle(S);
	const auto ChildId = Access::Selected(S);
	SCROLL_DESIGN_CHECK(Node(F.Snapshot().GetDocument(), ChildId).Parent.Id == ViewId);
	Set(ChildId, "Geometry.x", L"600");
	Set(ChildId, "Geometry.y", L"700");
	const auto View = [&]() -> TScrollBox&
	{
		return *Access::Preview(S).GetReference<TScrollBox>(ViewId).Get();
	};
	const auto Child = [&]() -> TButton&
	{
		return *Access::Preview(S).GetReference<TButton>(ChildId).Get();
	};
	const auto Unscrolled = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	View().SetScrollOffset({ 0, 0 });
	SCROLL_DESIGN_CHECK(F.Snapshot().GetDocument() == Unscrolled.GetDocument() && F.Session().GetUndoCount() == History);
	F.Select(ChildId);
	F.Click(K::RevealSelection);
	Access::Settle(S);
	SCROLL_DESIGN_CHECK(View().GetScrollOffset().X > 0 && View().GetScrollOffset().Y > 0);
	const auto VisibleOrigin = View().GetScrollOffset();
	const auto Before = F.Snapshot();
	NativeSendMessage(View().GetHandle(), WM_VSCROLL, SB_TOP, 0);
	SCROLL_DESIGN_CHECK(View().GetScrollOffset().Y == 0);
	SCROLL_DESIGN_CHECK(F.Snapshot().GetDocument() == Before.GetDocument() && F.Session().GetUndoCount() == History);
	View().SetScrollOffset(VisibleOrigin);
	Set(ChildId, "Caption", L"Visible in a scrolling designer");
	const auto Accepted = F.Snapshot();
	SCROLL_DESIGN_CHECK(View().GetScrollOffset() == VisibleOrigin);
	F.Click(K::Undo);
	SCROLL_DESIGN_CHECK(F.Snapshot().GetDocument() == Before.GetDocument());
	F.Click(K::Redo);
	SCROLL_DESIGN_CHECK(F.Snapshot().GetDocument() == Accepted.GetDocument() && View().GetScrollOffset() == VisibleOrigin);
	F.Select(ChildId);
	Access::GridSettings(S, { false, false, 8 });
	const auto Geometry = std::get<TChildGeometry>(Child().GetGeometry());
	const auto OldFocus = GetFocus();
	SetFocus(Access::Canvas(S).GetHandle());
	SCROLL_DESIGN_CHECK(GetFocus() == Access::Canvas(S).GetHandle());
	TDesignInput Key;
	Key.Kind = TDesignInputKind::KeyDown;
	Key.Key = VK_RIGHT;
	Key.Control = true;
	Key.Generation = Access::Canvas(S).GetViewGeneration();
	Access::Typed(S, Key);
	Access::Settle(S);
	SCROLL_DESIGN_CHECK(std::get<TChildGeometry>(Child().GetGeometry()).Position.X == Geometry.Position.X + 1);
	F.Click(K::Undo);
	SCROLL_DESIGN_CHECK(F.Snapshot().GetDocument() == Accepted.GetDocument());
	SetFocus(OldFocus);
	F.Select(ViewId);
	View().SetScrollOffset({ 400, 600 });
	const auto Origin = View().GetScrollOffset();
	const auto Dpi = *View().GetWindowDpi();
	const auto PixelOffset = LogicalToPixels(Origin, Dpi);
	const auto Expected = PixelsToLogical(TPixelPoint{ PixelOffset.X + 10, PixelOffset.Y + 10 }, Dpi);
	DesignerToolboxInput(S, "TPaintBox");
	F.Pointer(ViewId, 10, 10);
	Access::Settle(S);
	const auto Paint = Access::Selected(S);
	const auto& Placed = Node(F.Snapshot().GetDocument(), Paint);
	SCROLL_DESIGN_CHECK(Placed.Class == "TPaintBox" && Placed.Parent.Id == ViewId);
	SCROLL_DESIGN_CHECK(std::get<TChildGeometry>(std::get<TControlGeometry>(Value(Placed, "Geometry"))).Position == Expected);
	const auto Path = Directory / L"scrolling-designer.dclForm";
	const auto Saved = F.Snapshot();
	F.Path(Path);
	F.Click(K::SaveAs);
	SCROLL_DESIGN_CHECK(ReadFormFile(Path, Access::Catalog(S).GetFormCatalog()) == Saved.GetDocument());
	F.Click(K::New);
	Open(F, Path);
	SCROLL_DESIGN_CHECK(F.Snapshot().GetDocument() == Saved.GetDocument());
	CustomClean(F);
	std::puts(
		"SCROLLING_DESIGNER toolbox=real inspector=real browser_reveal=1 view_state=nonpersistent origin_rebuild=retained keyboard=authored history=exact offset_placement=content_coordinates save_reopen=exact");
}

void ScrollingMemberRowsDesigner()
{
	TFixture F;
	auto& S = *F.Shell;
	using V = TControlScrollBarValue;
	F.Decide(TQuestionResult::DontSave);
	F.Click(K::New);
	const auto Root = F.Root();
	auto Setup = F.Session().BeginEdit("Scroll bar member fixture");
	const auto A = Setup.Insert("TScrollBox", Root, Root, "BarsFirst", false);
	const auto B =
		Setup.Insert("TScrollBox", Root, Root, "BarsSecond", false, std::array{ TFormProperty{ "HorzScrollBar", V{ 12, 5, 0, false, true } } });
	Setup.SetResultSelection(std::array<std::string_view, 2>{ A, B });
	SCROLL_DESIGN_CHECK(F.Session().Commit(std::move(Setup)));
	Access::Settle(S);
	const auto Bar = [&](std::string_view Id, std::string_view Name)
	{
		return std::get<V>(Value(Node(F.Snapshot().GetDocument(), Id), Name));
	};
	const auto Auto = [&](std::string_view Id)
	{
		return std::get<bool>(Value(Node(F.Snapshot().GetDocument(), Id), "AutoScroll"));
	};
	const auto Choose = [&](std::string_view Name, std::wstring_view Token)
	{
		auto& G = F.Grid(Name);
		const auto Key = F.RowKey(Name);
		Access::InspectorPage(S, false);
		SCROLL_DESIGN_CHECK(G.SelectRow(Key) && G.BeginEdit());
		auto& Editor = dynamic_cast<Dcl::Detail::TGridPickEdit&>(*G.GetEditControl());
		const auto Choices = G.ResolveChoices(Key);
		const auto I = std::find_if(Choices.begin(), Choices.end(),
			[&](const auto& C)
			{
				return C.Token == Token;
			});
		SCROLL_DESIGN_CHECK(I != Choices.end());
		Editor.SetSelectedIndex(static_cast<std::size_t>(I - Choices.begin()));
		NativeSendMessage(Editor.GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
		if (G.HasPendingEdit())
			NativeSendMessage(Editor.GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
		Access::Settle(S);
	};
	SCROLL_DESIGN_CHECK(F.Row("HorzScrollBar").ReadOnly && F.Row("HorzScrollBar").Editor == TPropertyEditorKind::Parent);
	SCROLL_DESIGN_CHECK(F.Row("HorzScrollBar.increment").Mixed && F.Row("HorzScrollBar.margin").Mixed && !F.Row("HorzScrollBar.visible").Mixed);
	SCROLL_DESIGN_CHECK(!F.Row("VertScrollBar.increment").Mixed && F.Row("VertScrollBar.increment").Value == L"8");
	SCROLL_DESIGN_CHECK(F.Row("HorzScrollBar.tracking").Mixed && F.Row("VertScrollBar.tracking").Value == L"true");
	const auto History = F.Session().GetUndoCount();
	const auto Initial = F.Snapshot();
	F.Type("HorzScrollBar.increment", L"20");
	F.Commit();
	Access::Settle(S);
	SCROLL_DESIGN_CHECK(Bar(A, "HorzScrollBar") == (V{ 20, 0, 0, true, true }) && Bar(B, "HorzScrollBar") == (V{ 20, 5, 0, false, true }));
	SCROLL_DESIGN_CHECK(F.Session().GetUndoCount() == History + 1 && !F.Row("HorzScrollBar.increment").Mixed && F.Row("HorzScrollBar.margin").Mixed);
	SCROLL_DESIGN_CHECK(Access::Preview(S).GetReference<TScrollBox>(B).Get()->GetHorzScrollBar() == (V{ 20, 5, 0, false, true }));
	F.Type("VertScrollBar.range", L"300");
	F.Commit();
	Access::Settle(S);
	SCROLL_DESIGN_CHECK(!Auto(A) && !Auto(B) && Bar(A, "VertScrollBar").Range == 300 && Bar(B, "VertScrollBar").Range == 300);
	SCROLL_DESIGN_CHECK(F.Session().GetUndoCount() == History + 2);
	const auto Ranged = F.Snapshot();
	F.Click(K::Undo);
	SCROLL_DESIGN_CHECK(Auto(A) && Auto(B) && Bar(A, "VertScrollBar") == V{});
	F.Click(K::Redo);
	SCROLL_DESIGN_CHECK(F.Snapshot().GetDocument() == Ranged.GetDocument());
	Choose("HorzScrollBar.visible", L"false");
	SCROLL_DESIGN_CHECK(!Bar(A, "HorzScrollBar").Visible && !Bar(B, "HorzScrollBar").Visible && Bar(B, "HorzScrollBar").Margin == 5 &&
		F.Session().GetUndoCount() == History + 3);
	Choose("AutoScroll", L"true");
	SCROLL_DESIGN_CHECK(
		Auto(A) && Auto(B) && !Bar(A, "VertScrollBar").Range && !Bar(B, "VertScrollBar").Range && F.Session().GetUndoCount() == History + 4);
	const auto Accepted = F.Snapshot();
	const auto Count = F.Session().GetUndoCount();
	F.Type("HorzScrollBar.increment", L"0");
	F.Commit();
	SCROLL_DESIGN_CHECK(F.Grid("HorzScrollBar.increment").HasPendingEdit() && !F.Grid("HorzScrollBar.increment").GetError().empty());
	SCROLL_DESIGN_CHECK(F.Snapshot().GetDocument() == Accepted.GetDocument() && F.Session().GetUndoCount() == Count);
	F.Cancel();
	for (unsigned I = 0; I < 4; ++I)
		F.Click(K::Undo);
	SCROLL_DESIGN_CHECK(F.Snapshot().GetDocument() == Initial.GetDocument());
	F.Select(Root);
	SCROLL_DESIGN_CHECK(F.Row("AutoScroll").Value == L"false" && !F.Row("HorzScrollBar.range").ReadOnly);
	Choose("AutoScroll", L"true");
	SCROLL_DESIGN_CHECK(Auto(Root) && Access::Preview(S).GetReference<TForm>(Root).Get()->GetAutoScroll());
	CustomClean(F);
	std::puts(
		"SCROLLING_MEMBER_ROWS inspector=member_rows mixed=per_member write=whole_record history=one_per_edit coupling=document refusal=pending form_autoscroll=design");
}

struct TScrollingPackageDesignerTag
{
	static const TComponentPackages& Profile()
	{
		static const auto P = LoadComponentPackages(std::array{ ::PackageFixturePaths::dcl_pkg_scrolling });
		return P;
	}

	static TDesignerHostOptions HostOptions()
	{
		TDesignerHostOptions O;
		O.Components = Profile().GetComponents();
		O.AdditionalPresentation = Profile().GetPresentation();
		return O;
	}
};

#undef SCROLL_DESIGN_CHECK
