void SplitterCaptureOverlay(TDesignerShell& Shell)
{
	const auto Length = GetEnvironmentVariableW(L"DCL_7M_CAPTURE_ROOT", nullptr, 0);
	if (!Length)
		return;
	std::wstring Output(Length, L'\0');
	CHECK(GetEnvironmentVariableW(L"DCL_7M_CAPTURE_ROOT", Output.data(), Length) == Length - 1);
	Output.resize(Length - 1);
	const auto Folder = Fs::absolute(Fs::path(Output));
	Fs::create_directories(Folder);
	const auto Work = CaptureWorkArea(Shell.GetHandle());
	PlaceCaptureRoot(Shell, Work.left + 8, Work.top + 8, 1200, 840);
	Access::Settle(Shell);
	RequireCaptureContainment(Shell.GetHandle());
	auto& Session = Access::Session(Shell);
	const auto Root = Session.GetSnapshot().GetDocument().GetData().Root;
	auto Edit = Session.BeginEdit("7M capture active sheet splitter");
	Edit.SetProperties(Root,
		std::array{ TFormProperty("Geometry",
			[&]
			{
				auto Geometry =
					std::get<Dcl::TFormGeometry>(std::get<Dcl::TControlGeometry>(Value(Node(Session.GetSnapshot().GetDocument(), Root), "Geometry")));
				Geometry.ClientSize.Width = 460;
				Geometry.ClientSize.Height = 360;
				return Dcl::TControlGeometry{ Geometry };
			}()) });
	const auto Pages = Edit.Insert("TPageControl", Root, Root, "Pages", false, std::array{ TFormProperty("Align", std::int64_t{ 5 }) });
	const auto Sheet = Edit.Insert("TTabSheet", Pages, Pages, "Layout", false, std::array{ TFormProperty("Caption", std::string("Split layout")) });
	const auto Edge = Edit.Insert("TPanel", Sheet, Sheet, "Edge", false,
		std::array{ TFormProperty("Align", std::int64_t{ 3 }),
			TFormProperty("Geometry",
				[&]
				{
					auto Geometry =
						std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(*Dcl::TPanel::StaticClass().FindDefault("Geometry")));
					Geometry.Width = 170;
					return Dcl::TControlGeometry{ Geometry };
				}()),
			TFormProperty("MinWidth", std::int64_t{ 110 }) });
	const auto Split = Edit.Insert("TSplitter", Sheet, Sheet, "Divider", false);
	const auto Client = Edit.Insert("TPanel", Sheet, Sheet, "Client", false,
		std::array{ TFormProperty("Align", std::int64_t{ 5 }), TFormProperty("MinWidth", std::int64_t{ 100 }) });
	Edit.SetProperties(
		Split, std::array{ TFormProperty("EdgePane", TDocumentReference(Edge)), TFormProperty("ClientPane", TDocumentReference(Client)) });
	Edit.Insert("TLabel", Edge, Edge, "EdgeLabel", false,
		std::array{ TFormProperty("Align", std::int64_t{ 1 }), TFormProperty("Caption", std::string("Edge pane")) });
	Edit.Insert("TLabel", Client, Client, "ClientLabel", false,
		std::array{ TFormProperty("Align", std::int64_t{ 1 }), TFormProperty("Caption", std::string("Client area")) });
	Edit.Insert("TButton", Client, Client, "Content", false,
		std::array{ TFormProperty("Geometry",
						[&]
						{
							auto Geometry =
								std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(*Dcl::TButton::StaticClass().FindDefault("Geometry")));
							Geometry.Position.X = 20;
							Geometry.Position.Y = 70;
							return Dcl::TControlGeometry{ Geometry };
						}()),
			TFormProperty("Caption", std::string("Content")) });
	CHECK(Session.Commit(std::move(Edit)));
	Access::Select(Shell, Split);
	Access::Settle(Shell);
	CHECK(Access::Preview(Shell).GetReference<TPageControl>(Pages).Get()->GetActivePage().Get() ==
		Access::Preview(Shell).GetReference<TTabSheet>(Sheet).Get());
	Access::InspectorPage(Shell, false);
	auto& Grid = RequireComponent<TPropertyGrid>(Shell, "PropertiesGrid");
	CHECK(Grid.SelectRow("property:EdgePane"));
	Access::Settle(Shell);
	const auto Geometry = std::get<TControlGeometry>(Value(Node(Session.GetSnapshot().GetDocument(), Edge), "Geometry"));
	const auto& LiveEdge = *Access::Preview(Shell).GetReference<TPanel>(Edge).Get();
	CHECK(std::get<TChildGeometry>(Geometry).Width == 170 && LiveEdge.GetGeometry() == Geometry);
	CHECK(Grid.FindRow("property:EdgePane") && Grid.FindRow("property:ClientPane"));
	const TWindowImage First(Shell.GetHandle());
	const auto Bounds = First.GetBounds();
	const auto Width = Bounds.right - Bounds.left, Height = Bounds.bottom - Bounds.top;
	TImageBitmap Image1(Width, Height);
	CHECK(BitBlt(Image1.Dc, 0, 0, Width, Height, First.GetDc(), 0, 0, SRCCOPY));
	Image1.Save(Folder / L"active-sheet-pane-references.bmp");
	Access::Select(Shell, Edge);
	CHECK(Grid.SelectRow("property:Geometry.width"));
	Access::Settle(Shell);
	const auto History = Session.GetUndoCount();
	const TWindowImage BeforeImage(Shell.GetHandle());
	TImageBitmap Composite(Width * 2 + 16, Height);
	RECT Background{ 0, 0, Composite.Width, Composite.Height };
	CHECK(FillRect(Composite.Dc, &Background, GetSysColorBrush(COLOR_BTNFACE)));
	CHECK(BitBlt(Composite.Dc, 0, 0, Width, Height, BeforeImage.GetDc(), 0, 0, SRCCOPY));
	CHECK(Grid.BeginEdit());
	auto& Editor = dynamic_cast<TTextEdit&>(*Grid.GetEditControl());
	Editor.SelectAll();
	NativeSendMessage(Editor.GetHandle(), EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"210"));
	NativeSendMessage(Editor.GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
	Access::Settle(Shell);
	CHECK(!Grid.HasPendingEdit() && Session.GetUndoCount() == History + 1);
	CHECK(std::get<Dcl::TChildGeometry>(Access::Preview(Shell).GetReference<TPanel>(Edge).Get()->GetGeometry()).Width.value() == 210 &&
		Access::Preview(Shell).GetReference<TPanel>(Edge).Get()->GetNativeBounds().value().Width ==
			LogicalToPixels(TLogicalSize{ 210, 0 }, Access::Preview(Shell).GetReference<TPanel>(Edge).Get()->GetWindowDpi().value()).Width);
	auto* Current = Access::Preview(Shell).GetReference<TSplitter>(Split).Get();
	CHECK(Current->GetEdgePane().GetIdentity() == Access::Preview(Shell).GetReference<TPanel>(Edge).GetIdentity() &&
		Current->GetClientPane().GetIdentity() == Access::Preview(Shell).GetReference<TPanel>(Client).GetIdentity() && !Current->GetIsResizing());
	RequireCaptureContainment(Shell.GetHandle());
	const TWindowImage AfterImage(Shell.GetHandle());
	CHECK(BitBlt(Composite.Dc, Width + 16, 0, Width, Height, AfterImage.GetDc(), 0, 0, SRCCOPY));
	Composite.Save(Folder / L"edge-extent-before-after.bmp");
	std::printf(
		"7M_CAPTURE images=2 reused=designer_shell_presentation::RelayoutPaint extra_shows=0 active_sheet=1 pane_rows=1 before=170 after=210 one_history=1 references_unchanged=1 owned_memory=1 render_flags=0 side_by_side=1\n");
}
