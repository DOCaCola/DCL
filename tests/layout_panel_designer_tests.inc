void DesignerRelativePlacement()
{
	TFixture F;
	F.Select(F.Root());
	DesignerToolboxInput(*F.Shell, "TRelativePanel");
	F.Pointer(F.Root(), 12, 12);
	Access::Settle(*F.Shell);
	const auto Panel = Access::Selected(*F.Shell);
	auto Add = F.Session().BeginEdit("Add related controls");
	const auto Target = Add.Insert("TActivityIndicator", F.Root(), Panel, "Busy", false);
	const auto Child = Add.Insert("TSearchBox", F.Root(), Panel, "Search", false);
	Add.SetProperties(Child, std::array{ TFormProperty{ "RightOf", TDocumentReference(Target) } });
	CHECK(F.Session().Commit(std::move(Add)));
	F.Select(Child);
	CHECK(!F.Row("RightOf").ReadOnly && F.Choices("RightOf").size() == 2);
	auto Move = F.Session().BeginEdit("Move target out of panel");
	Move.SetParent(Target, F.Root());
	CHECK(F.Session().Commit(std::move(Move)));
	CHECK(!std::get<TDocumentReference>(Value(Node(F.Snapshot().GetDocument(), Child), "RightOf")).Id);
	F.Click(K::Undo);
	CHECK(std::get<TDocumentReference>(Value(Node(F.Snapshot().GetDocument(), Child), "RightOf")).Id == Target);
}

void DesignerLayoutPanels()
{
	TFixture F;
	auto& Shell = *F.Shell;
	F.Select(F.Root());
	DesignerToolboxInput(Shell, "TGridPanel");
	F.Pointer(F.Root(), 12, 12);
	Access::Settle(Shell);
	const auto Grid = Access::Selected(Shell);
	CHECK(Node(F.Snapshot().GetDocument(), Grid).Class == "TGridPanel");
	DesignerToolboxInput(Shell, "TButton");
	const auto CellPoint = NativePoint(*Access::Preview(Shell).GetReference<TWinControl>(Grid).Get(), { 135, 65 });
	F.Pointer(Grid, CellPoint.x, CellPoint.y);
	Access::Settle(Shell);
	const auto Child = Access::Selected(Shell);
	const auto& Placed = Node(F.Snapshot().GetDocument(), Child);
	CHECK(Placed.Parent.Id == Grid && std::get<std::int64_t>(Value(Placed, "Column")) == 1 && std::get<std::int64_t>(Value(Placed, "Row")) == 1);
	F.Type("Column", L"0");
	F.Commit();
	F.Select(Grid);
	EditCheckedItems(F, "RowCollection",
		[&](TForm& Dialog)
		{
			CheckedEditorButton(Dialog, "Add");
			CheckedEditorButton(Dialog, "OK");
		});
	CHECK(std::get<TGridTracks>(Value(Node(F.Snapshot().GetDocument(), Grid), "RowCollection")).GetCount() == 3);
	EditCheckedItems(F, "ControlCollection",
		[&](TForm& Dialog)
		{
			const auto Edit = RequireComponent<TTextEdit>(Dialog, "Row").GetHandle();
			NativeSendMessage(Edit, EM_SETSEL, 0, -1);
			NativeSendMessage(Edit, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"2"));
			CheckedEditorButton(Dialog, "OK");
		});
	const auto Original = F.Snapshot();
	CHECK(std::get<std::int64_t>(Value(Node(Original.GetDocument(), Child), "Row")) == 2);
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() != Original.GetDocument());
	F.Click(K::Redo);
	const auto Path = Directory / L"layout-panels.dclForm";
	F.Path(Path);
	F.Click(K::SaveAs);
	F.Click(K::New);
	Open(F, Path);
	CHECK(F.Snapshot().GetDocument() == Original.GetDocument() && !F.App.GetLastException());
	F.Select(Child);
	const auto& Catalog = GetBuiltinFormComponents()->GetCatalog();
	const auto Copied = ReadFragment(WriteFragment(CopyComponents(F.Session()), Catalog), Catalog);
	CHECK(PasteComponents(F.Session(), Copied, Grid));
	const auto Pasted = F.Session().GetSelection().front();
	const auto& Duplicate = Node(F.Snapshot().GetDocument(), Pasted);
	CHECK(std::get<std::int64_t>(Value(Duplicate, "Row")) == 0);
	auto Move = F.Session().BeginEdit("Move child out of grid");
	Move.SetParent(Pasted, F.Root());
	CHECK(F.Session().Commit(std::move(Move)));
	const auto& Detached = Node(F.Snapshot().GetDocument(), Pasted);
	CHECK(std::ranges::none_of(Detached.Properties,
		[](const auto& P)
		{
			return P.Name == "Column";
		}));
	F.Select(F.Root());
	DesignerToolboxInput(Shell, "TFlowPanel");
	const auto Origin = NativePoint(Access::Preview(Shell).GetRoot(), { 260, 20 });
	F.Pointer(F.Root(), Origin.x, Origin.y);
	Access::Settle(Shell);
	const auto Flow = Access::Selected(Shell);
	const auto AddToFlow = [&]
	{
		DesignerToolboxInput(Shell, "TButton");
		F.Pointer(Flow, 1, 1);
		Access::Settle(Shell);
		return Access::Selected(Shell);
	};
	const std::string First = AddToFlow();
	const std::string Second = AddToFlow();
	const auto& Model = F.Snapshot().GetDocument().GetData();
	const auto Order = std::ranges::find(Model.ZOrder, Flow, &TFormZOrder::Container);
	CHECK(Order != Model.ZOrder.end() && Order->Children == (std::vector<std::string>{ Second, First }));
}
