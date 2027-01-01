void PagesCaptureOverlay(TDesignerShell& Shell)
{
	const auto Length = GetEnvironmentVariableW(L"DCL_7L_CAPTURE_ROOT", nullptr, 0);
	if (!Length)
		return;
	std::wstring Output(Length, L'\0');
	CHECK(GetEnvironmentVariableW(L"DCL_7L_CAPTURE_ROOT", Output.data(), Length) == Length - 1);
	Output.resize(Length - 1);
	const auto Folder = Fs::absolute(Fs::path(Output));
	Fs::create_directories(Folder);
	const auto Work = CaptureWorkArea(Shell.GetHandle());
	PlaceCaptureRoot(Shell, Work.left + 8, Work.top + 8, 1200, 840);
	Access::Settle(Shell);
	RequireCaptureContainment(Shell.GetHandle());
	auto& Session = Access::Session(Shell);
	const auto Root = Session.GetSnapshot().GetDocument().GetData().Root;
	auto Edit = Session.BeginEdit("7L capture configured and authoring pages");
	Edit.SetProperties(Root,
		std::array{ TFormProperty("Geometry",
			[&]
			{
				auto Geometry =
					std::get<Dcl::TFormGeometry>(std::get<Dcl::TControlGeometry>(Value(Node(Session.GetSnapshot().GetDocument(), Root), "Geometry")));
				Geometry.ClientSize.Width = 440;
				Geometry.ClientSize.Height = 340;
				return Dcl::TControlGeometry{ Geometry };
			}()) });
	const auto Pages = Edit.Insert("TPageControl", Root, Root, "OuterPages", false, std::array{ TFormProperty("Align", std::int64_t{ 5 }) });
	const auto A = Edit.Insert("TTabSheet", Pages, Pages, "ConfiguredPage", false, std::array{ TFormProperty("Caption", std::string("Configured")) });
	const auto B = Edit.Insert("TTabSheet", Pages, Pages, "AuthoringPage", false, std::array{ TFormProperty("Caption", std::string("Authoring")) });
	Edit.SetProperties(Pages, std::array{ TFormProperty("ActivePage", TDocumentReference(A)) });
	Edit.Insert("TLabel", A, A, "StartupLabel", false,
		std::array{ TFormProperty("Caption", std::string("Saved startup page")), TFormProperty("Align", std::int64_t{ 1 }),
			TFormProperty("Geometry",
				[&]
				{
					auto Geometry =
						std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(*Dcl::TLabel::StaticClass().FindDefault("Geometry")));
					Geometry.Height = 30;
					return Dcl::TControlGeometry{ Geometry };
				}()) });
	const auto Nested = Edit.Insert("TPageControl", B, B, "NestedPages", false, std::array{ TFormProperty("Align", std::int64_t{ 5 }) });
	const auto X = Edit.Insert("TTabSheet", Nested, Nested, "NestedFirst", false, std::array{ TFormProperty("Caption", std::string("First")) });
	const auto Y = Edit.Insert("TTabSheet", Nested, Nested, "NestedSecond", false, std::array{ TFormProperty("Caption", std::string("Second")) });
	Edit.SetProperties(Nested, std::array{ TFormProperty("ActivePage", TDocumentReference(X)) });
	const auto Child = Edit.Insert("TButton", Y, Y, "RevealedChild", false,
		std::array{ TFormProperty("Caption", std::string("Revealed inactive-page child")), TFormProperty("Align", std::int64_t{ 1 }),
			TFormProperty("Geometry",
				[&]
				{
					auto Geometry =
						std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(*Dcl::TButton::StaticClass().FindDefault("Geometry")));
					Geometry.Height = 42;
					return Dcl::TControlGeometry{ Geometry };
				}()) });
	Edit.Insert("TLabel", Y, Y, "NestedLabel", false,
		std::array{ TFormProperty("Caption", std::string("Nested authoring content")), TFormProperty("Align", std::int64_t{ 2 }),
			TFormProperty("Geometry",
				[&]
				{
					auto Geometry =
						std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(*Dcl::TLabel::StaticClass().FindDefault("Geometry")));
					Geometry.Height = 30;
					return Dcl::TControlGeometry{ Geometry };
				}()) });
	Edit.SetResultSelection(std::array<std::string_view, 1>{ Pages });
	CHECK(Session.Commit(std::move(Edit)));
	Access::Settle(Shell);
	Access::InspectorPage(Shell, false);
	auto& Grid = RequireComponent<TPropertyGrid>(Shell, "PropertiesGrid");
	CHECK(Grid.SelectRow("property:ActivePage"));
	Access::Settle(Shell);
	const auto Snapshot = Session.GetSnapshot();
	const auto History = Session.GetUndoCount();
	const TWindowImage Configured(Shell.GetHandle());
	const auto Bounds = Configured.GetBounds();
	const auto Width = Bounds.right - Bounds.left, Height = Bounds.bottom - Bounds.top;
	TImageBitmap Composite(Width * 2 + 16, Height);
	RECT CompositeArea{ 0, 0, Width * 2 + 16, Height };
	FillRect(Composite.Dc, &CompositeArea, GetSysColorBrush(COLOR_BTNFACE));
	CHECK(BitBlt(Composite.Dc, 0, 0, Width, Height, Configured.GetDc(), 0, 0, SRCCOPY));
	Access::Select(Shell, Child);
	Access::Settle(Shell);
	CHECK(Access::Preview(Shell).GetReference<TPageControl>(Pages).Get()->GetActivePage().Get() ==
		Access::Preview(Shell).GetReference<TTabSheet>(B).Get());
	CHECK(Access::Preview(Shell).GetReference<TPageControl>(Nested).Get()->GetActivePage().Get() ==
		Access::Preview(Shell).GetReference<TTabSheet>(Y).Get());
	const TWindowImage ChildImage(Shell.GetHandle());
	TImageBitmap ChildBitmap(Width, Height);
	CHECK(BitBlt(ChildBitmap.Dc, 0, 0, Width, Height, ChildImage.GetDc(), 0, 0, SRCCOPY));
	ChildBitmap.Save(Folder / L"revealed-nested-child.bmp");
	Access::Select(Shell, Pages);
	Access::Settle(Shell);
	CHECK(Grid.SelectRow("property:ActivePage"));
	Access::Settle(Shell);
	const TWindowImage Preview(Shell.GetHandle());
	CHECK(BitBlt(Composite.Dc, Width + 16, 0, Width, Height, Preview.GetDc(), 0, 0, SRCCOPY));
	Composite.Save(Folder / L"configured-and-preview-side-by-side.bmp");
	CHECK(Session.GetUndoCount() == History && Session.GetSnapshot().GetDocument() == Snapshot.GetDocument());
	const auto Menu = Access::ContextTemplate(Shell);
	auto& Commands = Menu.Get()->ActionBar.Get()->GetItem(2);
	CHECK(Commands.GetCaption() == L"Pages" && Commands.GetComponentCount() == 6);
	std::printf("7L_CAPTURE_COMMANDS context=OuterPages");
	for (std::size_t I = 0; I < Commands.GetComponentCount(); ++I)
	{
		auto& Item = Commands.GetItem(I);
		const auto Action = Item.GetAction();
		CHECK(Action);
		const std::wstring Caption(Item.GetCaption());
		std::printf(" [%ls]=%u", Caption.c_str(), static_cast<unsigned>(Action.Get()->GetEnabled()));
	}
	std::printf(
		"\n7L_CAPTURE images=2 extra_shows=0 extra_native_tracking=0 reused=designer_shell_presentation roots_inside_work=1 owned_memory=1 render_flags=0 side_by_side=1 expanded_native_pages_menu_deferred=1\n");
}
