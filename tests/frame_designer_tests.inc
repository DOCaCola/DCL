void DesignerFrame()
{
	TFixture F;
	F.Decide(TQuestionResult::DontSave);
	F.Click(K::NewFrame);
	CHECK(Node(F.Snapshot().GetDocument(), F.Root()).Class == "TFrame");
	DesignerToolboxInput(*F.Shell, "TButton");
	F.Pointer(F.Root(), 12, 12);
	Access::Settle(*F.Shell);
	const auto Child = Access::Selected(*F.Shell);
	CHECK(Node(F.Snapshot().GetDocument(), Child).Class == "TButton");
	F.Type("Caption", L"Inherited");
	F.Commit();
	const auto FrameFile = Fs::absolute(Directory / L"Address.dclForm");
	F.Path(FrameFile);
	F.Click(K::SaveAs);
	const auto Frame = F.Snapshot().GetDocument();
	F.Click(K::New);
	auto Place = F.Session().BeginEdit("Place address frame");
	const auto Instance = Place.Insert("TFrame", F.Root(), F.Root(), "Address", false);
	Place.SetFrameDefinition(Instance, FrameFile, "Address.dclForm", Frame, { 8, 8 });
	F.Session().Commit(std::move(Place));
	Access::Settle(*F.Shell);
	const auto Inner = Node(F.Snapshot().GetDocument(), Instance).Components.front();
	F.Select(Inner);
	CHECK(F.Row("Name").ReadOnly);
	F.Type("Caption", L"Override");
	F.Commit();
	CHECK(F.Row("Caption").Name.ends_with(L" *"));
	const auto HostFile = Directory / L"AddressHost.dclForm";
	F.Path(HostFile);
	F.Click(K::SaveAs);
	Open(F, HostFile);
	F.Select(Inner);
	CHECK(F.Row("Caption").Value == L"Override");
	F.Grid("Caption").SelectRow("property:Caption");
	F.Click(K::RevertFrame);
	CHECK(F.Row("Caption").Value == L"Inherited" && !F.Row("Caption").Name.ends_with(L" *"));
	F.Click(K::Save);
	F.Select(Instance);
	F.Click(K::EditFrame);
	CHECK(Node(F.Snapshot().GetDocument(), F.Root()).Class == "TFrame");
	F.Select(Child);
	F.Type("Caption", L"Updated");
	F.Commit();
	auto Define = F.Session().BeginEdit("Add a frame container");
	Define.Insert("TPanel", F.Root(), F.Root(), "Body", false);
	F.Session().Commit(std::move(Define));
	F.Click(K::Save);
	Open(F, HostFile);
	F.Select(Inner);
	CHECK(F.Row("Caption").Value == L"Updated");
	const auto Container = Node(F.Snapshot().GetDocument(), Instance).Components.back();
	F.Select(Container);
	DesignerToolboxInput(*F.Shell, "TButton");
	F.Pointer(Container, 8, 8);
	Access::Settle(*F.Shell);
	const auto Added = Access::Selected(*F.Shell);
	CHECK(Node(F.Snapshot().GetDocument(), Added).Parent.Id == Container);
	F.Click(K::Save);
	const auto Bytes = UnknownPackageBytes(HostFile);
	CHECK(Bytes.find("\"parent\": \"Address.Body\"") != Bytes.npos);
	auto Invalid = Bytes;
	Invalid.replace(Invalid.find("Address.Body"), 12, "Address.OldBody");
	const auto Lookup = [&](const Fs::path& Path)
	{
		return UnknownPackageBytes(Path);
	};
	try
	{
		ReadFormSources(Invalid, Fs::absolute(HostFile), Lookup, Access::Catalog(*F.Shell).GetFormCatalog());
		CHECK(false);
	}
	catch (const TFormError& Error)
	{
		const auto& Where = Error.GetDiagnostic().Path;
		CHECK(Where.find("AddressHost.dclForm") != Where.npos && Where.find("Address.dclForm") != Where.npos &&
			Where.find("Address.OldBody") != Where.npos);
	}
	Open(F, HostFile);
	F.Select(Inner);
	F.Type("Caption", L"Copied override");
	F.Commit();
	auto Plain = CopyComponents(F.Session());
	CHECK(Plain.Nodes.size() == 1 && !Plain.Nodes.front().Frame && Plain.Nodes.front().InheritedFrom.empty());
	CHECK(PasteComponents(F.Session(), Plain, Container, 400, 200));
	const auto Independent = F.Session().GetSelection().front();
	const auto& PlainChild = Node(F.Snapshot().GetDocument(), Independent);
	CHECK(PlainChild.Parent.Id == Container && PlainChild.InheritedFrom.empty() &&
		std::get<std::string>(Value(PlainChild, "Caption")) == "Copied override");
	F.Click(K::Undo);
	F.Select(Instance);
	const auto& Catalog = Access::Catalog(*F.Shell).GetFormCatalog();
	const auto Fragment = ReadFragment(WriteFragment(CopyComponents(F.Session()), Catalog), Catalog);
	CHECK(PasteComponents(F.Session(), Fragment, F.Root(), 1000, 1000));
	Access::Settle(*F.Shell);
	const auto Pasted = Access::Selected(*F.Shell);
	const auto Copy = Node(F.Snapshot().GetDocument(), Pasted);
	CHECK(Copy.Frame && Copy.Name != "Address" && Copy.Frame->SourcePath == FrameFile);
	CHECK(std::get<std::string>(Value(Node(F.Snapshot().GetDocument(), Copy.Components.front()), "Caption")) == "Copied override");
	const auto CopyContainer = Copy.Components.back();
	const auto& Nodes = F.Snapshot().GetDocument().GetData().Nodes;
	CHECK(std::ranges::any_of(Nodes,
		[&](const auto& N)
		{
			return N.Parent.Id == CopyContainer && N.InheritedFrom.empty();
		}));
	F.Click(K::Undo);
	CHECK(std::ranges::none_of(F.Snapshot().GetDocument().GetData().Nodes,
		[&](const auto& N)
		{
			return N.Id == Pasted;
		}));
	auto Delete = F.Session().BeginEdit("Delete linked frame");
	Delete.Delete(std::array<std::string_view, 1>{ Instance });
	F.Session().Commit(std::move(Delete));
	CHECK(std::ranges::none_of(F.Snapshot().GetDocument().GetData().Nodes,
		[&](const auto& N)
		{
			return N.Id == Added;
		}));
	F.Click(K::Undo);
}

void CheckModuleTreeSelection(TTreeView& Tree)
{
	const auto W = Tree.GetHandle();
	const auto Marks = Tree.GetViewMarks();
	CHECK(GetFocus() != W && !Marks.empty());
	RECT Label{};
	CHECK(TreeView_GetItemRect(W, TreeView_GetSelection(W), &Label, TRUE));
	RECT Client{};
	GetClientRect(W, &Client);
	TImageBitmap Marked(Client.right, Client.bottom), Native(Client.right, Client.bottom);
	const auto Paint = [&](TImageBitmap& To)
	{
		NativeSendMessage(W, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(To.Dc), PRF_CLIENT | PRF_ERASEBKGND);
		GdiFlush();
	};
	Paint(Marked);
	Tree.SetViewMarks({});
	Paint(Native);
	Tree.SetViewMarks(Marks);
	int Different = 0;
	for (LONG Y = Label.top; Y < Label.bottom; ++Y)
		for (LONG X = Label.left; X < Label.right; ++X)
			Different += Native.Pixel(X, Y) != Marked.Pixel(X, Y);
	std::printf("MODULE_SELECTION different=%d\n", Different);
	CHECK(!Different);
}

void DesignerDataModule()
{
	TFixture F;
	auto& Shell = *F.Shell;
	F.Decide(TQuestionResult::DontSave);
	F.Click(K::NewModule);
	CHECK(!Access::Tool(Shell, 3).GetVisible() && !Access::RemoveModules(Shell).CanExecute());
	CHECK(Node(F.Snapshot().GetDocument(), F.Root()).Class == "TDataModule");
	auto& Toolbox = F.Control<TListView>("Toolbox");
	for (const auto* Name : { "TButton", "TActionManager", "TPopupActionBar", "TApplicationProperties", "TTaskbar" })
		CHECK(!Toolbox.FindItem(Name) || !Toolbox.FindItem(Name)->Enabled);
	for (const auto* Name : { "TImageList", "TActionList", "TMainMenu", "TContextMenu" })
		CHECK(Toolbox.FindItem(Name) && Toolbox.FindItem(Name)->Enabled);
	for (const auto& Group : Toolbox.GetGroups().GetValues())
		CHECK(std::ranges::any_of(Toolbox.GetItems().GetValues(),
			[&](const auto& Item)
			{
				return Item.GroupKey == Group.Key && Item.Enabled && Item.Key != "#pointer";
			}));
	DesignerToolboxInput(Shell, "TImageList");
	DesignerTrayBackgroundInput(Shell);
	Access::Settle(Shell);
	const auto Images = Access::Selected(Shell);
	CHECK(Node(F.Snapshot().GetDocument(), Images).Class == "TImageList");
	CHECK(F.Control<TListView>("ComponentTray").FindItem(Images));
	CheckModuleTreeSelection(F.Control<TTreeView>("Components"));
	auto Pictures = F.Session().BeginEdit("Shared pictures");
	const auto Original = ImageFixture::Collection();
	Pictures.SetProperties(Images, std::array{ TFormProperty("Images", Original) });
	CHECK(F.Session().Commit(std::move(Pictures)));
	Access::Settle(Shell);
	F.Select(Images);
	ImageEdit(F, "Images",
		[](TImageListDialog& Dialog)
		{
			ImageSelect(Dialog, 0,
				[](TImageListDialog& D)
				{
					auto& Confirm = RequireComponent<TCheckBox>(D, "ConfirmSharedIndexes");
					auto& OK = ImageDialogAccess::Ok(D);
					CHECK(!Confirm.GetVisible() && OK.GetEnabled());
					ImageDialogAccess::Move(D, 1);
					CHECK(Confirm.GetVisible() && !Confirm.GetChecked() && !OK.GetEnabled());
					CHECK(ImageDialogAccess::Help(D).GetCaption().find(L"Only this module") != std::wstring_view::npos);
					ImageDialogAccess::History(D);
					CHECK(!Confirm.GetVisible() && OK.GetEnabled());
					ImageDialogAccess::Remove(D);
					CHECK(Confirm.GetVisible() && !OK.GetEnabled());
					NativeSendMessage(Confirm.GetHandle(), BM_CLICK, 0, 0);
					CHECK(Confirm.GetChecked() && OK.GetEnabled());
					ImageButton(OK);
				});
		});
	const auto Edited = std::get<TImageCollection>(Value(Node(F.Snapshot().GetDocument(), Images), "Images"));
	CHECK(Edited.GetCount() + 1 == Original.GetCount() && Edited.GetAsset(0) == Original.GetAsset(1));
	auto Seed = F.Session().BeginEdit("Module commands");
	const auto List = Seed.Insert("TActionList", F.Root(), {}, "Commands");
	const auto Menu = Seed.Insert("TMainMenu", F.Root(), {}, "Menu");
	const auto Popup = Seed.Insert("TContextMenu", F.Root(), {}, "Popup");
	CHECK(F.Session().Commit(std::move(Seed)));
	Access::Settle(Shell);
	F.Select(List);
	F.Click(K::AddAction);
	CHECK(Node(F.Snapshot().GetDocument(), Access::Selected(Shell)).Class == "TAction");
	for (const auto& Owner : { Menu, Popup })
	{
		F.Select(Owner);
		F.Click(K::MenuEditor);
		CHECK(Access::MenuEditor(Shell, Owner));
		Access::CloseMenuEditors(Shell);
	}
	const auto Created = Directory / L"Library.dclForm";
	F.Path(Created);
	F.Click(K::SaveAs);
	F.Click(K::New);
	CHECK(Toolbox.FindItem("TButton")->Enabled && Access::Tool(Shell, 3).GetVisible());
	Open(F, Created);
	CHECK(Access::Preview(Shell).GetModuleRoot().FindComponent("ImageList1"));
	F.Click(K::New);
	const auto Shared = Fs::absolute(Directory / L"Shared.dclForm");
	Fs::copy_file(Fs::path(__FILE__).parent_path() / "fixtures/modules/Shared.dclForm", Shared, Fs::copy_options::overwrite_existing);
	Access::FramePathDecision(Shell,
		[&]
		{
			return Shared;
		});
	F.Click(K::AddModule);
	CHECK(F.Snapshot().GetDocument().GetData().Modules.contains("Shared"));
	auto& Linked = Access::OpenModules(Shell);
	auto& Remove = Access::RemoveModules(Shell);
	CHECK(Remove.CanExecute() && Remove.GetComponentCount() == 1 && Remove.GetItem(0).GetAction().Get()->GetCaption() == L"Shared");
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument().GetData().Modules.empty());
	F.Click(K::Redo);
	const auto HasChoice = [&](const char* Field, std::wstring_view Label)
	{
		const auto Values = F.Choices(Field);
		return std::ranges::any_of(Values,
			[&](const auto& Entry)
			{
				return Entry.Label == Label;
			});
	};
	F.Select(F.Root());
	CHECK(HasChoice("ActionList", L"Shared.Commands") && HasChoice("MainMenu", L"Shared.Menu") && HasChoice("ContextMenu", L"Shared.Popup"));
	auto AddButton = F.Session().BeginEdit("Linked button");
	const auto Button = AddButton.Insert("TButton", F.Root(), F.Root(), "UseShared");
	CHECK(F.Session().Commit(std::move(AddButton)));
	Access::Settle(Shell);
	F.Select(Button);
	CHECK(HasChoice("Action", L"Shared.Commands.Apply"));
	F.Click(K::Undo);
	DesignerToolboxInput(Shell, "TTreeView");
	F.Pointer(F.Root(), 12, 12);
	Access::Settle(Shell);
	const auto Tree = Access::Selected(Shell);
	const auto Choices = F.Choices("Images");
	CHECK(Choices.size() == 2 && Choices[1].Label == L"Shared.Icons");
	auto& Grid = F.Grid("Images");
	CHECK(Grid.SelectRow("property:Images") && Grid.BeginEdit());
	auto& Combo = dynamic_cast<Dcl::Detail::TGridPickEdit&>(*Grid.GetEditControl());
	Combo.SetSelectedIndex(1);
	NativeSendMessage(Combo.GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
	Access::Settle(Shell);
	CHECK(Grid.GetError().empty() && F.Row("Images").Value == L"Shared.Icons");
	const auto Check = [&](const std::string& Id)
	{
		const auto Icons = Access::Preview(Shell).GetReference<TTreeView>(Id).Get()->GetImages();
		CHECK(Icons && Icons.Get()->GetName() == "Icons");
	};
	Check(Tree);
	F.Type("Name", L"People");
	F.Commit();
	Check(Tree);
	F.Click(K::Undo);
	Check(Tree);
	const auto Folder = Directory / L"Subfolder";
	Fs::create_directories(Folder);
	const auto Path = Folder / L"UsesIcons.dclForm";
	F.Path(Path);
	F.Click(K::SaveAs);
	Open(F, Path);
	CHECK(F.Snapshot().GetDocument().GetData().Modules.at("Shared") == "../Shared.dclForm");
	const auto Id = Node(F.Snapshot().GetDocument(), F.Root()).Components.front();
	Check(Id);
	CHECK(Linked.CanExecute() && Linked.GetComponentCount() == 1 && Linked.GetItem(0).GetAction().Get()->GetCaption() == L"Shared");
	Linked.GetItem(0).Execute();
	Access::Settle(Shell);
	CHECK(Node(F.Snapshot().GetDocument(), F.Root()).Name == "Shared" && !Linked.CanExecute());
	Open(F, Path);
	Check(Id);
	Remove.GetItem(0).Execute();
	Access::Settle(Shell);
	CHECK(F.Status().find(L"TreeView1.Images") != std::wstring::npos && Remove.CanExecute());
	F.Select(Id);
	const auto& Catalog = Access::Catalog(Shell).GetFormCatalog();
	const auto Fragment = ReadFragment(WriteFragment(CopyComponents(F.Session()), Catalog), Catalog);
	F.Click(K::New);
	const auto Plain = PasteComponents(F.Session(), Fragment, F.Root(), 400, 300);
	CHECK(Plain.ClearedReferences.size() == 1);
	Access::Settle(Shell);
	CHECK(!Access::Preview(Shell).GetReference<TTreeView>(Access::Selected(Shell)).Get()->GetImages());
	F.Click(K::AddModule);
	CHECK(PasteComponents(F.Session(), Fragment, F.Root(), 400, 300).ClearedReferences.empty());
	Access::Settle(Shell);
	Check(Access::Selected(Shell));
	F.Decide(TQuestionResult::DontSave);
	Open(F, Fs::path(__FILE__).parent_path() / "fixtures/modules/Directory.dclForm");
	for (const auto& Item : F.Snapshot().GetDocument().GetData().Nodes)
		if (Item.Class == "TTreeView")
			Check(Item.Id);
	const auto& Components = Node(F.Snapshot().GetDocument(), F.Root()).Components;
	const auto Inside = Node(F.Snapshot().GetDocument(), Components.back()).Components.front();
	auto Edit = F.Session().BeginEdit("Clear form reference");
	Edit.SetProperties(Components.front(), std::array{ TFormProperty("Images", TDocumentReference{}) });
	F.Session().Commit(std::move(Edit));
	Access::Settle(Shell);
	Remove.GetItem(0).Execute();
	Access::Settle(Shell);
	CHECK(!Remove.CanExecute() && F.Snapshot().GetDocument().GetData().Modules.empty());
	Check(Inside);
	F.Click(K::Undo);
	CHECK(Remove.CanExecute());
	F.Click(K::Redo);
	CHECK(!Remove.CanExecute());

	const auto Layout = std::make_shared<TMemoryDesignerLayoutStore>();
	Layout->Value = Access::DefaultLayout(Shell);
	TDesignerHostOptions Options;
	Options.LayoutSettings = Layout;
	Options.GridSettings = std::make_shared<TMemoryDesignerGridSettings>();
	const auto Start = [&](const Fs::path& File)
	{
		auto Window = MakeComponent<TDesignerShell>(TConstructionContext(F.Ui), Options);
		Window->Start(SW_HIDE, false, nullptr, Fs::relative(File));
		Access::Settle(*Window);
		CHECK(Access::Path(*Window).is_absolute());
		return Window;
	};
	{
		auto Window = Start(Shared);
		CHECK(!Access::Tool(*Window, 3).GetVisible());
		DesignerCommandInput(*Window, K::Exit);
		CHECK(!Window->HandleAllocated());
	}
	{
		auto Window = Start(Path);
		CHECK(Access::Tool(*Window, 3).GetVisible());
		auto& Session = Access::Session(*Window);
		auto Rename = Session.BeginEdit("Rename form");
		Rename.Rename(Session.GetSnapshot().GetDocument().GetData().Root, "Renamed");
		Session.Commit(std::move(Rename));
		Access::Settle(*Window);
		DesignerCommandInput(*Window, K::Save);
		Access::Settle(*Window);
		CHECK(!Session.IsContentModified() && ReadFormFile(Path, Catalog).GetData().Nodes.front().Name == "Renamed");
	}
	{
		auto Window = Start(Shared);
		Access::OpenDocument(*Window, Path);
		Access::Settle(*Window);
		CHECK(Access::Tool(*Window, 3).GetVisible());
	}
}

void DesignerKeepsModuleReference()
{
	const auto Before = Directory / L"UsesShared.dclForm";
	const auto After = Directory / L"UsesSharedCopy.dclForm";
	const auto Types = GetBuiltinFormComponents();
	const auto& Classes = Types->GetCatalog();
	const auto Source = ReadForm(R"({"version":10,"modules":{"Shared":"Missing.dclForm"},"root":{"class":"TForm","name":"Root","components":[
        {"class":"TTreeView","name":"Items","parent":"Root","properties":{"Images":{"$ref":"Icons","module":"Shared"}}}]}})",
		Classes);
	SaveFormFile(Before, Source, Classes);
	TFixture F;
	Open(F, Before);
	CHECK(F.Status().find(L"Missing.dclForm") != std::wstring::npos);
	F.Path(After);
	F.Click(K::SaveAs);
	const auto Saved = ReadFormFile(After, Classes);
	CHECK(Saved.GetData().Modules == Source.GetData().Modules);
	CHECK(std::get<TDocumentReference>(Value(Saved.GetData().Nodes.at(1), "Images")) == TDocumentReference("Shared", "Icons"));
	const auto Shared = Fs::absolute(Directory / L"Fixed.dclForm");
	Fs::copy_file(Fs::path(__FILE__).parent_path() / "fixtures/modules/Shared.dclForm", Shared, Fs::copy_options::overwrite_existing);
	Access::FramePathDecision(*F.Shell,
		[&]
		{
			return Shared;
		});
	F.Click(K::AddModule);
	const auto Tree = F.Snapshot().GetDocument().GetData().Nodes.at(1).Id;
	const auto Linked = [&]
	{
		return bool(Access::Preview(*F.Shell).GetReference<TTreeView>(Tree).Get()->GetImages());
	};
	CHECK(Linked() && F.Snapshot().GetDocument().GetData().Modules.at("Shared") == "Fixed.dclForm");
	F.Click(K::Undo);
	CHECK(!Linked());
	F.Click(K::Redo);
	CHECK(Linked());
	F.Click(K::Undo);
	auto Edit = F.Session().BeginEdit("Clear missing link");
	Edit.SetProperties(Tree, std::array{ TFormProperty("Images", TDocumentReference{}) });
	F.Session().Commit(std::move(Edit));
	Access::Settle(*F.Shell);
	Access::RemoveModules(*F.Shell).GetItem(0).Execute();
	Access::Settle(*F.Shell);
	CHECK(F.Snapshot().GetDocument().GetData().Modules.empty() && F.Status().find(L"Missing.dclForm") == std::wstring::npos);

	const auto Unavailable = Directory / L"UnknownUsesShared.dclForm";
	const auto Policy = TFormDocumentPolicy::DesignerPreserveUnknown;
	const auto Unknown = ReadForm(R"({"version":10,"modules":{"Shared":"Fixed.dclForm"},"root":{"class":"TForm","name":"Root","components":[
		{"class":"TUnavailableWidget","name":"Widget","parent":"Root","properties":{"Icons":{"$ref":"Icons","module":"Shared"}}}]}})",
		Classes, {}, Policy);
	SaveFormFile(Unavailable, Unknown, Classes, {}, Policy);
	F.Decide(TQuestionResult::DontSave);
	Open(F, Unavailable);
	Access::RemoveModules(*F.Shell).GetItem(0).Execute();
	Access::Settle(*F.Shell);
	CHECK(F.Status().find(L"Widget.Icons") != std::wstring::npos && F.Snapshot().GetDocument().GetData().Modules.contains("Shared"));
}
