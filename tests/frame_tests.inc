class TAddressFrame final : public TFrame
{
public:
	using TFrame::TFrame;
	unsigned Calls = 0;
	TComponentRef<TButton> Button;

	void Choose(TComponent&)
	{
		++Calls;
	}
};

class TFrameHost final : public TForm
{
public:
	using TForm::TForm;
	unsigned Calls = 0;

	void Choose(TComponent&)
	{
		++Calls;
	}
};

void InlineFrames()
{
	const auto Classes = CreateFullFormComponentSet();
	const auto& Catalog = Classes->GetCatalog();
	const auto Document = [](std::string_view Class, std::string_view ChildClass, std::string_view Name)
	{
		TFormDocument Result;
		auto& Data = Result.GetData();
		Data.Root = RootId;
		auto& Root = Data.Nodes.emplace_back();
		Root.Id = RootId;
		Root.Class = Class;
		Root.Name = "Root";
		Root.HasParent = true;
		Root.Components.emplace_back(ButtonId);
		auto& Child = Data.Nodes.emplace_back();
		Child.Id = ButtonId;
		Child.Class = ChildClass;
		Child.HasParent = true;
		Child.Parent = TDocumentReference(RootId);
		Child.Name = Name;
		Data.ZOrder.emplace_back(RootId).Children.emplace_back(ButtonId);
		return Result;
	};
	auto Leaf = Document("TFrame", "TButton", "Edit1");
	Leaf.GetData().Nodes.back().Events.emplace_back("OnClick", "Choose");
	Leaf.GetData().Nodes.back().Events.emplace_back("OnEnter", "Choose");
	Leaf.GetData().Nodes.back().Properties.emplace_back("Anchors", static_cast<std::int64_t>(TAnchors::Right));
	Leaf.GetData().Nodes.back().Properties.emplace_back("Padding", TInsets{ 9, 6, 0, 0 });
	Leaf = NormalizeForm(Leaf, Catalog);
	auto Outer = Document("TFrame", "TFrame", "Shipping");
	ApplyFrameDefinition(Outer, ButtonId, "Address.dclForm", Leaf);
	Outer = NormalizeForm(Outer, Catalog);
	auto Host = Document("TForm", "TFrame", "Contact");
	ApplyFrameDefinition(Host, ButtonId, "frames/Contact.dclForm", Outer);
	auto& Edit = Host.GetData().Nodes.back();
	const auto Click = std::ranges::find(Edit.Events, "OnClick", &TFormEvent::Name);
	Click->ReceiverId.clear();
	std::ranges::find(Edit.Properties, "Caption", &TFormProperty::Name)->Value = std::string("Ship");
	const auto DefaultAnchors = TAnchors::Left | TAnchors::Top;
	std::ranges::find(Edit.Properties, "Anchors", &TFormProperty::Name)->Value = static_cast<std::int64_t>(DefaultAnchors);
	std::ranges::find(Edit.Properties, "Padding", &TFormProperty::Name)->Value = TInsets{ 0, 6, 0, 0 };
	const auto Text = WriteForm(Host, Catalog);
	CHECK(Text.find("Shipping.Edit1") != Text.npos && Text.find("\"class\": \"TButton\"") == Text.npos);
	const auto Read = [&](const std::filesystem::path& File)
	{
		if (File == L"frames/Address.dclForm")
			return WriteForm(Leaf, Catalog);
		if (File == L"frames/Contact.dclForm")
			return WriteForm(Outer, Catalog);
		throw std::runtime_error("Unknown frame source");
	};
	auto LoadedDocument = ReadFormSources(Text, "Host.dclForm", Read, Catalog);
	CHECK(WriteForm(LoadedDocument, Catalog) == Text);
	auto& Insets = std::get<TInsets>(std::ranges::find(Leaf.GetData().Nodes.back().Properties, "Padding", &TFormProperty::Name)->Value);
	Insets.Top = 12;
	LoadedDocument = ReadFormSources(Text, "Host.dclForm", Read, Catalog);
	const TTypedFormRuntimeAdapter<TAddressFrame> Address(
		[](auto&, auto& Handlers)
		{
			Handlers.template Register<&TAddressFrame::Choose>("Choose");
		},
		[](auto& Frame, const TFormLookup& Lookup)
		{
			CHECK(&Lookup.Get<TFrame>(RootId) == &Frame);
			Frame.Button = GetFormComponent<TButton>(Frame, "Edit1");
		});
	const TTypedFormRuntimeAdapter<TFrameHost> HostAdapter(
		[](auto&, auto& Handlers)
		{
			Handlers.template Register<&TFrameHost::Choose>("Choose");
		});
	TUiContext Context;
	TFormLoadOptions Options;
	Options.Components = Classes;
	Options.RuntimeAdapter = &HostAdapter;
	Options.FrameAdapter = [&](const auto& File) -> const TFormRuntimeAdapter*
	{
		return File == L"frames/Address.dclForm" ? &Address : nullptr;
	};
	auto Compiled = DclForm_NestedFrames::Load(Context, { .RuntimeAdapter = &HostAdapter, .FrameAdapter = Options.FrameAdapter });
	auto& CompiledButton = *GetFormComponent<TButton>(Compiled.GetRoot(), "Contact.Shipping.Edit1").Get();
	auto& CompiledFrame = dynamic_cast<TAddressFrame&>(*CompiledButton.GetOwner());
	CHECK(CompiledFrame.Button.Get() == &CompiledButton && CompiledButton.GetCaption() == L"Ship");
	CompiledButton.GetOnClick().Invoke();
	CompiledButton.GetOnEnter().Invoke();
	CHECK(CompiledFrame.Calls == 1 && dynamic_cast<TFrameHost&>(Compiled.GetRoot()).Calls == 1);
	const auto Source = ReadForm(DclForm_NestedFrames::GetSource(), Catalog);
	CHECK(WriteForm(CaptureForm(Compiled).GetDocument(), Catalog) == WriteForm(Source, Catalog));
	Compiled.GetRoot().Realize();
	RECT Bounds{};
	CHECK(GetWindowRect(CompiledButton.GetHandle(), &Bounds));
	CHECK(std::abs(MulDiv(Bounds.right - Bounds.left, 96, GetDpiForWindow(CompiledButton.GetHandle())) - 300) <= 1);
	auto Graph = LoadForm(Context, LoadedDocument, Options);
	auto& Button = *GetFormComponent<TButton>(Graph.GetRoot(), "Contact.Shipping.Edit1").Get();
	auto& Frame = dynamic_cast<TAddressFrame&>(*Button.GetOwner());
	CHECK(Button.GetAnchors() == DefaultAnchors);
	CHECK((Button.GetPadding() == TInsets{ 0, 12, 0, 0 }));
	CHECK(Frame.Button.Get() == &Button && Button.GetCaption() == L"Ship");
	Button.GetOnClick().Invoke();
	Button.GetOnEnter().Invoke();
	CHECK(Frame.Calls == 1 && dynamic_cast<TFrameHost&>(Graph.GetRoot()).Calls == 1);
	CHECK(WriteForm(CaptureForm(Graph).GetDocument(), Catalog) == Text);
	const auto ErrorPath = [&](const std::string& Input, const TFrameSourceReader& Sources)
	{
		try
		{
			(void)ReadFormSources(Input, "Host.dclForm", Sources, Catalog);
		}
		catch (const TFormError& Error)
		{
			return Error.GetDiagnostic().Path;
		}
		return std::string{};
	};
	auto Missing = Text;
	Missing.replace(Missing.find("Shipping.Edit1"), 14, "Shipping.Missing");
	const auto Item = ErrorPath(Missing, Read);
	CHECK(Item.find("Host.dclForm") != Item.npos && Item.find("Contact.dclForm") != Item.npos && Item.find("Missing") != Item.npos);
	auto Unknown = Text;
	Unknown.replace(Unknown.find("Caption", Unknown.find("Shipping.Edit1")), 7, "MissingProperty");
	CHECK(ErrorPath(Unknown, Read).find("MissingProperty") != std::string::npos);
	auto Cycle = Text;
	constexpr std::string_view ContactPath = "frames/Contact.dclForm";
	Cycle.replace(Cycle.find(ContactPath), ContactPath.size(), "Host.dclForm");
	CHECK(!ErrorPath(Cycle, Read).empty());
	CHECK(ErrorPath(Text, {}).find("frames/Contact.dclForm") != std::string::npos);
}

// A frame laid out larger than it was designed stretches its anchored children at once, both
// as a document of its own and as a linked instance whose host stores a larger size.
void FrameDesignAnchors()
{
	const auto Classes = CreateFullFormComponentSet();
	const auto& Catalog = Classes->GetCatalog();
	const auto SetGeometry = [](TFormNode& Node, TControlGeometry Value)
	{
		const auto Stored = std::ranges::find(Node.Properties, "Geometry", &TFormProperty::Name);
		if (Stored == Node.Properties.end())
			Node.Properties.emplace_back("Geometry", Value);
		else
			Stored->Value = Value;
	};
	TFormDocument Frame;
	{
		constexpr auto NestedId = "00000000000000000000000000000004";
		auto& Data = Frame.GetData();
		Data.Root = RootId;
		auto& Root = Data.Nodes.emplace_back();
		Root.Id = RootId;
		Root.Class = "TFrame";
		Root.Name = "Page";
		Root.HasParent = true;
		Root.Components.emplace_back(ButtonId);
		Root.Components.emplace_back(PanelId);
		Root.Components.emplace_back(NestedId);
		SetGeometry(Root, TChildGeometry{ { 0, 0 }, 400, 200 });
		auto& Child = Data.Nodes.emplace_back();
		Child.Id = ButtonId;
		Child.Class = "TButton";
		Child.Name = "Stretch";
		Child.HasParent = true;
		Child.Parent = TDocumentReference(RootId);
		SetGeometry(Child, TChildGeometry{ { 10, 10 }, 380, 24 });
		Child.Properties.emplace_back("Anchors", static_cast<std::int64_t>(TAnchors::Left | TAnchors::Top | TAnchors::Right));
		auto& Panel = Data.Nodes.emplace_back();
		Panel.Id = PanelId;
		Panel.Class = "TPanel";
		Panel.Name = "ClientPanel";
		Panel.HasParent = true;
		Panel.Parent = TDocumentReference(RootId);
		Panel.Properties.emplace_back("Align", static_cast<std::int64_t>(TAlign::Client));
		auto Nested = Data.Nodes[1];
		Nested.Id = NestedId;
		Nested.Name = "InsidePanel";
		Nested.Parent = TDocumentReference(PanelId);
		Data.Nodes.push_back(std::move(Nested));
		Data.ZOrder.emplace_back(RootId).Children.emplace_back(ButtonId);
		Data.ZOrder.back().Children.emplace_back(PanelId);
		Data.ZOrder.emplace_back(PanelId).Children.emplace_back(NestedId);
	}
	Frame = NormalizeForm(Frame, Catalog);
	TFormDocument HostDocument;
	{
		auto& Data = HostDocument.GetData();
		Data.Root = RootId;
		auto& Root = Data.Nodes.emplace_back();
		Root.Id = RootId;
		Root.Class = "TForm";
		Root.Name = "Host";
		Root.HasParent = true;
		Root.Components.emplace_back(PanelId);
		SetGeometry(Root, TFormGeometry{ { 0, 0 }, { 600, 300 } });
		auto& Instance = Data.Nodes.emplace_back();
		Instance.Id = PanelId;
		Instance.Class = "TFrame";
		Instance.Name = "Page";
		Instance.HasParent = true;
		Instance.Parent = TDocumentReference(RootId);
		Data.ZOrder.emplace_back(RootId).Children.emplace_back(PanelId);
	}
	ApplyFrameDefinition(HostDocument, PanelId, "Page.dclForm", Frame);
	SetGeometry(*std::ranges::find(HostDocument.GetData().Nodes, PanelId, &TFormNode::Id), TChildGeometry{ { 0, 0 }, 600, 200 });
	const auto Read = [&](const std::filesystem::path& File)
	{
		if (File == L"Page.dclForm")
			return WriteForm(Frame, Catalog);
		throw std::runtime_error("Unknown frame source");
	};
	// Left and right distance of a child inside its parent's client, in logical units.
	const auto Gaps = [](TWinControl& Child)
	{
		const auto Parent = Child.GetParent()->GetHandle();
		RECT Client{}, Bounds{};
		GetClientRect(Parent, &Client);
		GetWindowRect(Child.GetHandle(), &Bounds);
		MapWindowPoints(nullptr, Parent, reinterpret_cast<POINT*>(&Bounds), 2);
		const auto Dpi = static_cast<int>(GetDpiForWindow(Parent));
		return std::pair{ MulDiv(Bounds.left, 96, Dpi), MulDiv(Client.right - Bounds.right, 96, Dpi) };
	};
	const auto Anchored = [&](TWinControl& Child)
	{
		const auto [Left, Right] = Gaps(Child);
		return std::abs(Left - 10) <= 1 && std::abs(Right - 10) <= 1;
	};
	TUiContext Context;
	TFormLoadOptions Options;
	Options.Components = Classes;
	{
		auto Host = MakeComponent<TForm>(TConstructionContext(Context));
		Host->Visible = false;
		Host->SetGeometry(TFormGeometry{ { 0, 0 }, { 600, 300 } });
		auto Loaded = LoadForm(Context, Frame, Options);
		auto& Page = Loaded.GetFrameRoot();
		Page.SetAlign(TAlign::Client);
		Page.Parent = Host.get();
		Host->Realize();
		auto& Button = *GetFormComponent<TButton>(Page, "Stretch").Get();
		auto& Nested = *GetFormComponent<TButton>(Page, "InsidePanel").Get();
		CHECK(Anchored(Button));
		CHECK(Anchored(Nested));
		Host->SetGeometry(TFormGeometry{ { 0, 0 }, { 700, 300 } });
		CHECK(Anchored(Button));
		CHECK(Anchored(Nested));
	}
	{
		auto Loaded = LoadForm(Context, ReadFormSources(WriteForm(HostDocument, Catalog), "Host.dclForm", Read, Catalog), Options);
		auto& Root = Loaded.GetRoot();
		Root.Visible = false;
		Root.Realize();
		auto& Button = *GetFormComponent<TButton>(Root, "Page.Stretch").Get();
		CHECK(Anchored(Button));
		CHECK(Anchored(*GetFormComponent<TButton>(Root, "Page.InsidePanel").Get()));
	}
	// The sheet has no authored geometry. The defining frame supplies its page control's
	// client size, including when its first host is smaller than the frame on one axis.
	const auto CheckPage = [&](TLoadedForm Loaded)
	{
		auto Host = MakeComponent<TForm>(TConstructionContext(Context));
		Host->Visible = false;
		Host->SetGeometry(TFormGeometry{ { 0, 0 }, { 738, 458 } });
		auto& Page = Loaded.GetFrameRoot();
		Page.SetAlign(TAlign::Client);
		Page.Parent = Host.get();
		Host->Realize();
		auto& Stretch = *GetFormComponent<TPanel>(Page, "Views.Example.Demo.Stretch").Get();
		const auto CheckSize = [&](int Width, int Height)
		{
			RECT Bounds{};
			CHECK(GetWindowRect(Stretch.GetHandle(), &Bounds));
			const auto Dpi = GetDpiForWindow(Stretch.GetHandle());
			CHECK(std::abs(MulDiv(Bounds.right - Bounds.left, 96, Dpi) - Width) <= 1);
			CHECK(std::abs(MulDiv(Bounds.bottom - Bounds.top, 96, Dpi) - Height) <= 1);
		};
		CheckSize(547, 230);
		Host->SetGeometry(TFormGeometry{ { 0, 0 }, { 800, 500 } });
		CheckSize(609, 272);
		Host->SetGeometry(TFormGeometry{ { 0, 0 }, { 760, 430 } });
		CheckSize(569, 202);
	};
	CheckPage(LoadForm(Context, DclForm_PageFrame::GetSource(), Options));
	CheckPage(DclForm_PageFrame::Load(Context));
}

void MovedFrameAnchors()
{
	OnPrivateDesktop(
		[]
		{
			TUiContext Ui;
			TApplication App(Ui);
			TFormLoadOptions Options;
			Options.Components = CreateFullFormComponentSet();
			enum class TMove
			{
				Pending,
				BeforeHandles,
				SiblingsFirst
			};
			for (bool Compiled : { false, true })
				for (auto Move : { TMove::Pending, TMove::BeforeHandles, TMove::SiblingsFirst })
				{
					auto Host = MakeComponent<TForm>(TConstructionContext(Ui));
					Host->SetGeometry(TFormGeometry{ { 0, 0 }, { 760, 430 } });
					Host->Show();
					App.ProcessMessages();
					if (Move == TMove::Pending)
						App.ColorMode = App.ColorMode == TColorMode::Dark ? TColorMode::Light : TColorMode::Dark;
					auto Loaded = Compiled ? DclForm_PageFrame::Load(Ui) : LoadForm(Ui, DclForm_PageFrame::GetSource(), Options);
					auto& Frame = Loaded.GetFrameRoot();
					auto& Tabs = *GetFormComponent<TPageControl>(Frame, "Views").Get();
					auto& Sheet = *GetFormComponent<TTabSheet>(Frame, "Views.Example").Get();
					auto& Demo = *GetFormComponent<TPanel>(Frame, "Views.Example.Demo").Get();
					auto& Right = *GetFormComponent<TPanel>(Frame, "Views.Example.Options").Get();
					auto& Tools = *GetFormComponent<TPanel>(Frame, "Views.Example.Tools").Get();
					auto& Corner = *GetFormComponent<TPanel>(Frame, "Views.Example.Demo.Corner").Get();
					auto& Stretch = *GetFormComponent<TPanel>(Frame, "Views.Example.Demo.Stretch").Get();
					if (Move == TMove::Pending)
					{
						Frame.Parent = Host.get();
						Demo.Realize();
					}
					else
						CHECK(!Tabs.HandleAllocated());
					auto& Box = Sheet.Create<TScrollBox>();
					Box.Align = TAlign::Client;
					Box.BorderStyle = TBorderStyle::None;
					Box.AutoScroll = false;
					if (Move != TMove::BeforeHandles)
					{
						Right.Parent = nullptr;
						Tools.Align = TAlign::None;
					}
					Demo.Parent = &Box;
					Box.Parent = &Sheet;
					Frame.Align = TAlign::Client;
					if (Move != TMove::Pending)
						Frame.Parent = Host.get();
					App.ProcessMessages();
					const auto Check = [&](int DX, int DY)
					{
						RECT R{}, Client{};
						CHECK(GetClientRect(Demo.GetHandle(), &Client));
						CHECK(GetWindowRect(Corner.GetHandle(), &R));
						MapWindowPoints(nullptr, Demo.GetHandle(), reinterpret_cast<POINT*>(&R), 2);
						const auto Dpi = *Demo.GetWindowDpi();
						const auto Origin = PixelsToLogical(TPixelPoint{ R.left, R.top }, Dpi);
						CHECK(std::abs(Origin.X - (626 + DX)) <= 1 && std::abs(Origin.Y - (310 + DY)) <= 1);
						const auto Size = PixelsToLogical(TPixelSize{ Client.right, Client.bottom }, Dpi);
						for (const auto Scale : { TDpi(96), TDpi(144) })
						{
							const auto Area = LogicalToPixels(Size, Scale);
							const auto Position = Detail::TFormTestAccess::ProjectAnchors(Corner, Area, Scale);
							const auto Extent = Detail::TFormTestAccess::ProjectAnchors(Stretch, Area, Scale);
							const auto P = LogicalToPixels(TLogicalPoint{ 626 + DX, 310 + DY }, Scale);
							const auto B = LogicalToPixels(TLogicalSize{ 569 + DX, 202 + DY }, Scale);
							CHECK(std::abs(Position.Left - P.X) <= 1 && std::abs(Position.Top - P.Y) <= 1);
							CHECK(std::abs(Extent.Width - B.Width) <= 1 && std::abs(Extent.Height - B.Height) <= 1);
						}
					};
					const int X = Move == TMove::BeforeHandles ? 0 : 64;
					const int Y = Move == TMove::BeforeHandles ? 0 : 36;
					Check(X, Y);
					Host->SetGeometry(TFormGeometry{ { 0, 0 }, { 810, 490 } });
					Check(X + 50, Y + 60);
				}
			return 0;
		});
}

void FrameActions()
{
	TUiContext Context;
	TFormLoadOptions Options;
	Options.Components = CreateFullFormComponentSet();
	const auto& Catalog = Options.Components->GetCatalog();
	const auto Read = [](const auto&)
	{
		return std::string(R"({"version":10,"root":{"class":"TFrame","name":"Page","components":[
{"class":"TActionList","name":"Actions","components":[{"class":"TAction","name":"Run","properties":{"Caption":"Run"},"events":{"OnExecute":"Choose"}}]},
{"class":"TButton","name":"Start","parent":"Page","properties":{"Action":{"$ref":"Actions.Run"}}},
{"class":"TSpeedButton","name":"Quick","parent":"Page","properties":{"Action":{"$ref":"Actions.Run"}}},
{"class":"TButtonGroup","name":"Group","parent":"Page","components":[{"class":"TButtonItem","name":"Item","properties":{"Action":{"$ref":"Actions.Run"}}}]},
{"class":"TToolBar","name":"Tools","parent":"Page","components":[{"class":"TToolBarButton","name":"Start","properties":{"Action":{"$ref":"Actions.Run"}}}]}
]}})");
	};
	const auto Source = ReadFormSources(R"({"version":10,"root":{"class":"TForm","name":"Host","components":[
{"class":"TActionList","name":"HostActions"},
{"class":"TFrame","name":"First","frame":"Page.dclForm","parent":"Host"},
{"class":"TFrame","name":"Second","frame":"Page.dclForm","parent":"Host"}
]}})",
		"Host.dclForm", Read, Catalog);
	const TTypedFormRuntimeAdapter<TAddressFrame> Adapter(
		[](auto&, auto& Handlers)
		{
			Handlers.template Register<&TAddressFrame::Choose>("Choose");
		});
	Options.FrameAdapter = [&](const auto&)
	{
		return &Adapter;
	};
	auto Loaded = LoadForm(Context, Source, Options);
	auto& Form = Loaded.GetRoot();
	Form.Realize();
	auto& First = *GetFormComponent<TAddressFrame>(Form, "First").Get();
	auto& Second = *GetFormComponent<TAddressFrame>(Form, "Second").Get();
	const auto Click = [&](std::string Name)
	{
		auto& Button = *GetFormComponent<TButton>(Form, Name + ".Start").Get();
		CHECK(Button.GetEnabled() && IsWindowEnabled(Button.GetHandle()));
		SendMessageW(Button.GetHandle(), BM_CLICK, 0, 0);
	};
	auto& FirstBar = *GetFormComponent<TToolBar>(Form, "First.Tools").Get();
	const auto ToolEnabled = [](TToolBar& Bar)
	{
		return SendMessageW(Bar.GetHandle(), TB_ISBUTTONENABLED, Bar.GetItem(0).GetNativeCommandId(), 0) != 0;
	};
	CHECK(ToolEnabled(FirstBar));
	Click("First");
	CHECK(First.Calls == 1 && Second.Calls == 0);
	Form.SetActionList(GetFormComponent<TActionList>(Form, "HostActions"));
	Click("Second");
	CHECK(First.Calls == 1 && Second.Calls == 1);
	auto& Bar = *GetFormComponent<TToolBar>(Form, "Second.Tools").Get();
	auto& Tool = Bar.GetItem(0);
	CHECK(ToolEnabled(Bar));
	SendMessageW(Bar.GetParent()->GetHandle(), WM_COMMAND, MAKEWPARAM(Tool.GetNativeCommandId(), 0), reinterpret_cast<LPARAM>(Bar.GetHandle()));
	CHECK(First.Calls == 1 && Second.Calls == 2);
	GetFormComponent<TAction>(Form, "First.Actions.Run").Get()->SetEnabled(false);
	CHECK(!ToolEnabled(FirstBar) && ToolEnabled(Bar));
	CHECK(!IsWindowEnabled(GetFormComponent<TButton>(Form, "First.Start").Get()->GetHandle()));
	CHECK(!GetFormComponent<TSpeedButton>(Form, "First.Quick").Get()->GetEnabled());
	CHECK(!GetFormComponent<TButtonItem>(Form, "First.Group.Item").Get()->CanExecute());
	CHECK(GetFormComponent<TSpeedButton>(Form, "Second.Quick").Get()->GetEnabled());
	CHECK(GetFormComponent<TButtonItem>(Form, "Second.Group.Item").Get()->CanExecute());
	Click("Second");
	CHECK(First.Calls == 1 && Second.Calls == 3);
	TFormLoadOptions Design;
	Design.Mode = TConstructionMode::Design();
	Design.Components = Options.Components;
	auto Preview = LoadForm(Context, Source, Design);
	CHECK(GetFormComponent<TButton>(Preview.GetRoot(), "First.Start").Get()->GetAction().Get() ==
		GetFormComponent<TAction>(Preview.GetRoot(), "First.Actions.Run").Get());
}

void FrameMenus()
{
	TUiContext Context;
	TFormLoadOptions Options;
	Options.Components = CreateFullFormComponentSet();
	const auto& Catalog = Options.Components->GetCatalog();
	const auto Source = ReadForm(R"({"version":10,"root":{"class":"TFrame","name":"Page","components":[
		{"class":"TButton","name":"Split","parent":"Page","properties":{"Style":"SplitButton","ContextMenu":{"$ref":"Commands"},"DropDownMenu":{"$ref":"Commands"}}},
		{"class":"TToolBar","name":"Tools","parent":"Page","components":[{"class":"TToolBarButton","name":"Choices","properties":{"Style":"DropDown","DropDownMenu":{"$ref":"Commands"}}}]},
		{"class":"TContextMenu","name":"Commands","components":[{"class":"TMenuItem","name":"Run","properties":{"Action":{"$ref":"Actions.Run"}}}]},
		{"class":"TActionList","name":"Actions","components":[{"class":"TAction","name":"Run","properties":{"Caption":"Run"}}]}
	]}})",
		Catalog);
	for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
	{
		Options.Mode = Mode;
		auto Loaded = LoadForm(Context, Source, Options);
		auto& Page = Loaded.GetFrameRoot();
		const auto Menu = GetFormComponent<TContextMenu>(Page, "Commands");
		const auto Split = GetFormComponent<TButton>(Page, "Split");
		CHECK(Split.Get()->GetContextMenu().Get() == Menu.Get() && Split.Get()->GetDropDownMenu().Get() == Menu.Get());
		CHECK(GetFormComponent<TToolBarButton>(Page, "Tools.Choices").Get()->GetDropDownMenu().Get() == Menu.Get());
		CHECK(Menu.Get()->GetItem(0).GetAction().Get() == GetFormComponent<TAction>(Page, "Actions.Run").Get());
		if (Mode.GetCreationMode() == TCreationMode::Runtime)
			CHECK(WriteForm(CaptureForm(Loaded).GetDocument(), Catalog) == WriteForm(Source, Catalog));
	}
}
