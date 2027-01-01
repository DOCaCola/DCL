bool ChooseTextFlag(TFixture& F, std::string_view Name, bool Value)
{
	auto& Grid = F.Grid(Name);
	Access::InspectorPage(*F.Shell, false);
	CHECK(Grid.SelectRow(F.RowKey(Name)) && Grid.BeginEdit());
	auto& Combo = dynamic_cast<Dcl::Detail::TGridPickEdit&>(*Grid.GetEditControl());
	const auto& Choices = F.Choices(Name);
	std::optional<std::size_t> Index;
	for (std::size_t I = 0; I < Choices.size(); ++I)
		if (Choices[I].Token == (Value ? L"true" : L"false"))
			Index = I;
	CHECK(Index);
	Combo.SetSelectedIndex(Index);
	return Grid.AcceptEdit(TPropertyAcceptCause::Enter);
}

void TextEditWorkflow()
{
	TFixture F;
	DesignerToolboxInput(*F.Shell, "TTextEdit");
	F.Pointer(F.Root(), 35, 55);
	const auto Id = Access::Selected(*F.Shell);
	const auto Placed = F.Snapshot();
	const auto& Initial = Node(Placed.GetDocument(), Id);
	CHECK(Initial.Class == "TTextEdit" && Initial.Name == "TextEdit1" && Initial.Parent.Id == F.Root());
	CHECK(std::get<std::string>(Value(Initial, "Caption")) == "Text Edit");
	for (const auto Name : { "Multiline", "ReadOnly", "VerticalScroll", "Border" })
		CHECK(F.Row(Name).Editor == TPropertyEditorKind::Choice && !F.Row(Name).ReadOnly);
	CHECK(!F.Row("BackgroundColor").ReadOnly && !F.Row("MaxLength").ReadOnly);
	CHECK(F.Row("Align").Editor == TPropertyEditorKind::Choice && F.Choices("Align").size() == 6 && !F.Row("Align").ReadOnly);
	for (const auto Name : { "OnEditChange", "OnAccept", "OnCancel" })
		CHECK(!F.Row(Name).ReadOnly);
	F.Type("Caption", L"Committed caption");
	F.Commit();
	const auto Single = F.Snapshot();
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Placed.GetDocument());
	F.Click(K::Redo);
	CHECK(F.Snapshot().GetDocument() == Single.GetDocument());
	const auto Before = F.Session().GetUndoCount();
	CHECK(!ChooseTextFlag(F, "VerticalScroll", true));
	CHECK(F.Grid("VerticalScroll").HasPendingEdit() && F.Snapshot().GetDocument() == Single.GetDocument() && F.Session().GetUndoCount() == Before);
	F.Select(F.Root());
	CHECK(Access::Selected(*F.Shell) == Id);
	F.Cancel();
	CHECK(ChooseTextFlag(F, "Multiline", true) && ChooseTextFlag(F, "VerticalScroll", true));
	CHECK(F.Session().GetUndoCount() == Before + 2);
	auto Multi = F.Session().BeginEdit("Multiline text tuple");
	Multi.SetProperties(Id,
		std::array{ TFormProperty{ "Caption", std::string("First line\r\nSecond line") }, TFormProperty{ "ReadOnly", true },
			TFormProperty{ "Border", false } });
	CHECK(F.Session().Commit(std::move(Multi)));
	CHECK(!F.Row("Caption").ReadOnly && F.Row("Caption").Editor == TPropertyEditorKind::Dialog);
	F.Type("MaxLength", L"128");
	F.Commit();
	ChooseContentSystemColor(F, "BackgroundColor", TSystemColor::ControlFace);
	for (const auto Name : { "OnEditChange", "OnAccept", "OnCancel" })
	{
		F.Type(Name, std::wstring(L"Handle") + std::wstring(Name, Name + std::char_traits<char>::length(Name)));
		F.Commit();
	}
	const auto Edited = F.Snapshot();
	CHECK(Node(Edited.GetDocument(), Id).Events.size() == 3);
	auto Preview = Access::Preview(*F.Shell).GetReference<TTextEdit>(Id);
	CHECK(Preview && Preview.Get()->GetMultiline() && Preview.Get()->GetVerticalScroll() && Preview.Get()->GetReadOnly() &&
		!Preview.Get()->GetBorder() && Preview.Get()->GetMaxLength() == 128 &&
		Preview.Get()->GetBackgroundColor() == TColorValue{ TSystemColor::ControlFace });
	for (auto* Event : { &Preview.Get()->GetOnEditChange(), &Preview.Get()->GetOnAccept(), &Preview.Get()->GetOnCancel() })
		CHECK(Event->GetBindingKind() == TEventBindingKind::Empty);
	const auto NoopUndo = F.Session().GetUndoCount();
	const auto Selected = F.Session().GetSelection();
	const std::vector<std::string> Selection(Selected.begin(), Selected.end());
	auto Noop = F.Session().BeginEdit("Unchanged text style");
	Noop.SetProperties(Id, Node(Edited.GetDocument(), Id).Properties);
	CHECK(
		!F.Session().Commit(std::move(Noop)) && F.Session().GetUndoCount() == NoopUndo && std::ranges::equal(F.Session().GetSelection(), Selection));
	F.Click(K::Copy);
	F.Click(K::Paste);
	const auto Copy = Access::Selected(*F.Shell);
	CHECK(Copy != Id && Node(F.Snapshot().GetDocument(), Copy).Name == "TextEdit2");
	CHECK(Node(F.Snapshot().GetDocument(), Copy).Events == Node(Edited.GetDocument(), Id).Events);
	for (const auto Name : { "Caption", "Multiline", "VerticalScroll", "ReadOnly", "Border", "MaxLength", "BackgroundColor", "TextColor" })
		CHECK(Value(Node(F.Snapshot().GetDocument(), Copy), Name) == Value(Node(Edited.GetDocument(), Id), Name));
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Edited.GetDocument());
	F.Click(K::Redo);
	const auto Pasted = F.Snapshot();
	const auto Path = Directory / L"text-edit-workflow.dclForm";
	F.Path(Path);
	F.Click(K::Save);
	CHECK(!F.Session().IsContentModified());
	CHECK(ReadFormFile(Path, Catalog()) == Pasted.GetDocument());
	auto SingleCopy = F.Session().BeginEdit("Second edit single line");
	SingleCopy.SetProperties(Copy,
		std::array{
			TFormProperty{ "Caption", std::string("Single copy") }, TFormProperty{ "Multiline", false }, TFormProperty{ "VerticalScroll", false } });
	CHECK(F.Session().Commit(std::move(SingleCopy)));
	F.Session().Select(std::array<std::string_view, 2>{ Id, Copy });
	const auto Mixed = F.Snapshot();
	const auto MixedUndo = F.Session().GetUndoCount();
	CHECK(F.Row("Multiline").Mixed && !ChooseTextFlag(F, "VerticalScroll", true));
	CHECK(F.Snapshot().GetDocument() == Mixed.GetDocument() && F.Session().GetUndoCount() == MixedUndo &&
		std::ranges::equal(F.Session().GetSelection(), std::array<std::string_view, 2>{ Id, Copy }));
	F.Cancel();
	CHECK(ChooseTextFlag(F, "ReadOnly", false));
	CHECK(F.Session().GetUndoCount() == MixedUndo + 1);
	for (const auto& Target : { Id, Copy })
		CHECK(!std::get<bool>(Value(Node(F.Snapshot().GetDocument(), Target), "ReadOnly")));
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Mixed.GetDocument());
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Pasted.GetDocument() && !F.Session().IsContentModified());
	auto SavedNoop = F.Session().BeginEdit("Saved tuple no-op");
	SavedNoop.SetProperties(Id, Node(Pasted.GetDocument(), Id).Properties);
	const auto SavedUndo = F.Session().GetUndoCount(), SavedRedo = F.Session().GetRedoCount();
	CHECK(!F.Session().Commit(std::move(SavedNoop)) && !F.Session().IsContentModified() && F.Session().GetUndoCount() == SavedUndo &&
		F.Session().GetRedoCount() == SavedRedo);
	F.Click(K::New);
	Open(F, Path);
	CHECK(F.Snapshot().GetDocument() == Pasted.GetDocument());
	F.Select(Id);
	Access::FailPreview(*F.Shell);
	CHECK(ChooseTextFlag(F, "Border", true));
	CHECK(std::get<bool>(Value(Node(F.Snapshot().GetDocument(), Id), "Border")) && !Access::Preview(*F.Shell) &&
		!Access::Canvas(*F.Shell).IsViewActive());
	F.Click(K::RetryPreview);
	CHECK(Access::Preview(*F.Shell).GetReference<TTextEdit>(Id).Get()->GetBorder() && Access::Canvas(*F.Shell).IsViewActive() &&
		!F.App.GetLastException());
	CHECK(ChooseTextFlag(F, "VerticalScroll", false) && ChooseTextFlag(F, "Multiline", false));
	CHECK(F.Row("Caption").Editor == TPropertyEditorKind::Dialog);
	auto Plain = F.Session().BeginEdit("Representable inspector text");
	Plain.SetProperties(Id, std::array{ TFormProperty{ "Caption", std::string("Single-line baseline") } });
	CHECK(F.Session().Commit(std::move(Plain)) && !F.Row("Caption").ReadOnly);
	F.Type("MaxLength", L"3");
	F.Commit();
	F.Type("Caption", L"Inspector text beyond the entry limit");
	F.Commit();
	const auto OverLimit = F.Snapshot();
	CHECK(std::get<std::string>(Value(Node(OverLimit.GetDocument(), Id), "Caption")) == "Inspector text beyond the entry limit");
	CHECK(Access::Preview(*F.Shell).GetReference<TTextEdit>(Id).Get()->GetEditText() == L"Inspector text beyond the entry limit");
	F.Click(K::Undo);
	F.Click(K::Redo);
	CHECK(F.Snapshot().GetDocument() == OverLimit.GetDocument());
	auto Lines = F.Session().BeginEdit("Single-line authored line breaks");
	Lines.SetProperties(Id, std::array{ TFormProperty{ "Caption", std::string("single\r\nline\nvalue") } });
	CHECK(F.Session().Commit(std::move(Lines)));
	const auto FullText = F.Snapshot();
	F.Click(K::Undo);
	F.Click(K::Redo);
	CHECK(F.Snapshot().GetDocument() == FullText.GetDocument());
	F.Path(Path);
	F.Click(K::Save);
	F.Click(K::New);
	Open(F, Path);
	CHECK(F.Snapshot().GetDocument() == FullText.GetDocument());
	CHECK(Access::Preview(*F.Shell).GetReference<TTextEdit>(Id).Get()->GetEditText() == L"single\r\nline\nvalue");
}
