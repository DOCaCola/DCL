RECT NativeRect(HWND Window, HWND Root)
{
	RECT R{};
	CHECK(GetWindowRect(Window, &R));
	MapWindowPoints(nullptr, Root, reinterpret_cast<POINT*>(&R), 2);
	return R;
}

void NativeChromeInvariant(TDesignerShell& Shell)
{
	auto& Toolbar = RequireComponent<TToolBar>(Shell, "Toolbar");
	CHECK(std::get<TChildGeometry>(Toolbar.GetGeometry()).Height == 0 && Toolbar.GetMinHeight() == 0);
	const auto Root = Shell.GetHandle();
	RECT Client{};
	CHECK(GetClientRect(Root, &Client));
	std::vector<RECT> Chrome;
	for (std::size_t I = 0; I < Shell.GetControlCount(); ++I)
	{
		auto& Control = dynamic_cast<TWinControl&>(Shell.GetControl(I));
		CHECK(Control.HandleAllocated());
		CHECK((GetWindowLongPtrW(Control.GetHandle(), GWL_STYLE) & (WS_CHILD | WS_CLIPSIBLINGS)) == (WS_CHILD | WS_CLIPSIBLINGS));
		if (!Control.GetVisible())
			continue;
		const auto R = NativeRect(Control.GetHandle(), Root);
		CHECK(R.left >= 0 && R.top >= 0 && R.right <= Client.right && R.bottom <= Client.bottom);
		for (const auto& Other : Chrome)
		{
			RECT Intersection{};
			CHECK(!IntersectRect(&Intersection, &R, &Other));
		}
		Chrome.push_back(R);
	}

	// The adornment plane intentionally overlays the canvas; chrome controls do not.
	struct TChildren
	{
		unsigned Count = 0;
	};

	TChildren Children{};
	EnumChildWindows(
		Root,
		[](HWND Child, LPARAM Data) -> BOOL
		{
			auto& State = *reinterpret_cast<TChildren*>(Data);
			++State.Count;
			const auto Style = GetWindowLongPtrW(Child, GWL_STYLE);
			const auto Parent = GetParent(Child);
			COMBOBOXINFO Info{ sizeof(Info) };
			wchar_t Class[64]{}, ParentClass[64]{};
			GetClassNameW(Child, Class, 64);
			GetClassNameW(Parent, ParentClass, 64);
			if (_wcsicmp(ParentClass, L"ComboBox") == 0 && GetComboBoxInfo(Parent, &Info) && Info.hwndItem == Child)
			{
				CHECK((GetWindowLongPtrW(Parent, GWL_STYLE) & 3) == CBS_DROPDOWN);
				CHECK(std::wstring_view(Class) == L"Edit" && (Style & WS_CHILD) && (Style & ES_AUTOHSCROLL));
			}
			else if (std::wstring_view(Class) == L"SysHeader32" && std::wstring_view(ParentClass) == L"SysListView32" &&
				reinterpret_cast<HWND>(NativeSendMessage(Parent, LVM_GETHEADER, 0, 0)) == Child)
			{
				RECT Header{};
				CHECK(GetWindowRect(Child, &Header));
				CHECK((Style & WS_CHILD) && (Style & WS_VISIBLE) && (Style & HDS_HIDDEN));
				CHECK(Header.top == Header.bottom && (GetWindowLongPtrW(Parent, GWL_STYLE) & LVS_NOCOLUMNHEADER));
			}
			else
			{
				if ((Style & (WS_CHILD | WS_CLIPSIBLINGS)) != (WS_CHILD | WS_CLIPSIBLINGS))
					std::fprintf(stderr, "NATIVE_CHILD_STYLE child=%p class=[%ls] parent=%p parent_class=[%ls] style=%llx\n", Child, Class, Parent,
						ParentClass, static_cast<unsigned long long>(Style));
				CHECK((Style & (WS_CHILD | WS_CLIPSIBLINGS)) == (WS_CHILD | WS_CLIPSIBLINGS));
			}
			return TRUE;
		},
		reinterpret_cast<LPARAM>(&Children));
	const auto Descendants = Children.Count;
	CHECK(Descendants > Chrome.size());
	const auto CheckChildren = [&](auto&& Recurse, TWinControl& Parent) -> void
	{
		RECT Area{};
		CHECK(GetClientRect(Parent.GetHandle(), &Area));
		std::vector<RECT> Siblings;
		for (std::size_t I = 0; I < Parent.GetControlCount(); ++I)
		{
			auto& Child = dynamic_cast<TWinControl&>(Parent.GetControl(I));
			if (!Child.GetVisible() || Child.GetAlign() == TAlign::None)
				continue;
			const auto Bounds = NativeRect(Child.GetHandle(), Parent.GetHandle());
			CHECK(Bounds.left >= 0 && Bounds.top >= 0 && Bounds.right <= Area.right && Bounds.bottom <= Area.bottom);
			for (const auto& Other : Siblings)
			{
				RECT Overlap{};
				CHECK(!IntersectRect(&Overlap, &Bounds, &Other));
			}
			Siblings.push_back(Bounds);
			Recurse(Recurse, Child);
		}
	};
	CheckChildren(CheckChildren, Shell);
	auto& Canvas = Access::Canvas(Shell);
	const auto Preview = Access::Preview(Shell).GetReference<TForm>(Access::Session(Shell).GetSnapshot().GetDocument().GetData().Root).Get();
	CHECK(Preview && GetAncestor(Preview->GetHandle(), GA_PARENT) == Canvas.GetHandle());
	RECT Viewport{};
	CHECK(GetClientRect(Canvas.GetHandle(), &Viewport));
	MapWindowPoints(Canvas.GetHandle(), Root, reinterpret_cast<POINT*>(&Viewport), 2);
	const auto Raw = NativeRect(Preview->GetHandle(), Root);
	RECT Effective{};
	CHECK(IntersectRect(&Effective, &Raw, &Viewport));
	CHECK(
		Effective.left >= Viewport.left && Effective.top >= Viewport.top && Effective.right <= Viewport.right && Effective.bottom <= Viewport.bottom);
	RECT InRoot{};
	CHECK(IntersectRect(&InRoot, &Effective, &Client) && EqualRect(&InRoot, &Effective));
	if (Client.right == 960)
		CHECK(Raw.right > Viewport.right && Effective.right == Viewport.right);
	std::printf("NATIVE_CHROME_INVARIANT client=%ldx%ld controls=%zu descendants=%u preview_raw=%ld,%ld,%ld,%ld effective=%ld,%ld,%ld,%ld\n",
		Client.right, Client.bottom, Chrome.size(), Descendants, Raw.left, Raw.top, Raw.right, Raw.bottom, Effective.left, Effective.top,
		Effective.right, Effective.bottom);
}

struct TPaintBitmap
{
	int Width_, Height_;
	HDC Dc = nullptr;
	HBITMAP Bitmap = nullptr;
	HGDIOBJ Previous = nullptr;
	std::uint32_t* Pixels = nullptr;

	TPaintBitmap(HDC Reference, int Width, int Height)
		: Width_(Width)
		, Height_(Height)
	{
		BITMAPINFO Info{};
		Info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
		Info.bmiHeader.biWidth = Width;
		Info.bmiHeader.biHeight = -Height;
		Info.bmiHeader.biPlanes = 1;
		Info.bmiHeader.biBitCount = 32;
		Dc = CreateCompatibleDC(Reference);
		CHECK(Dc);
		Bitmap = CreateDIBSection(Reference, &Info, DIB_RGB_COLORS, reinterpret_cast<void**>(&Pixels), nullptr, 0);
		CHECK(Bitmap);
		Previous = SelectObject(Dc, Bitmap);
		CHECK(Previous && Previous != HGDI_ERROR);
	}

	~TPaintBitmap()
	{
		SelectObject(Dc, Previous);
		DeleteObject(Bitmap);
		DeleteDC(Dc);
	}

	void Save(const Fs::path& Path) const
	{
		BITMAPFILEHEADER File{};
		File.bfType = 0x4d42;
		File.bfOffBits = sizeof(File) + sizeof(BITMAPINFOHEADER);
		const auto Bytes = static_cast<DWORD>(Width_ * Height_ * sizeof(std::uint32_t));
		File.bfSize = File.bfOffBits + Bytes;
		BITMAPINFOHEADER Info{};
		Info.biSize = sizeof(Info);
		Info.biWidth = Width_;
		Info.biHeight = -Height_;
		Info.biPlanes = 1;
		Info.biBitCount = 32;
		Info.biSizeImage = Bytes;
		std::ofstream Out(Path, std::ios::binary);
		Out.write(reinterpret_cast<const char*>(&File), sizeof(File));
		Out.write(reinterpret_cast<const char*>(&Info), sizeof(Info));
		Out.write(reinterpret_cast<const char*>(Pixels), Bytes);
		Out.close();
		CHECK(Out.good());
		std::printf("RELAYOUT_BITMAP path=[%ls]\n", Path.c_str());
	}
};

class TScreenPaintBitmap
{
	HDC Screen_ = nullptr;
	HGDIOBJ Previous_ = nullptr;
	std::vector<std::uint32_t> Buffer_;

public:
	const int Width, Height;
	HDC Dc = nullptr;
	HBITMAP Bitmap = nullptr;
	std::uint32_t* Pixels = nullptr;

	TScreenPaintBitmap(int W, int H)
		: Buffer_(static_cast<std::size_t>(W) * H)
		, Width(W)
		, Height(H)
	{
		try
		{
			Screen_ = GetDC(nullptr);
			ImageRequire(Screen_ != nullptr, "Relayout screen DC");
			Dc = CreateCompatibleDC(Screen_);
			ImageRequire(Dc != nullptr, "Relayout compatible DC");
			Bitmap = CreateCompatibleBitmap(Screen_, W, H);
			ImageRequire(Bitmap != nullptr, "Relayout compatible bitmap");
			Previous_ = SelectObject(Dc, Bitmap);
			ImageRequire(Previous_ && Previous_ != HGDI_ERROR, "Relayout bitmap select");
			Pixels = Buffer_.data();
		}
		catch (...)
		{
			Clear();
			throw;
		}
	}

	~TScreenPaintBitmap()
	{
		Clear();
	}

	TScreenPaintBitmap(const TScreenPaintBitmap&) = delete;
	TScreenPaintBitmap& operator=(const TScreenPaintBitmap&) = delete;

	void ReadPixels()
	{
		ImageRequire(GdiFlush() != FALSE, "Relayout drawing synchronization");
		ImageRequire(SelectObject(Dc, Previous_) == Bitmap, "Relayout bitmap detach for readback");

		struct TSelect
		{
			HDC Dc;
			HBITMAP Bitmap;

			~TSelect()
			{
				SelectObject(Dc, Bitmap);
			}
		} Select{ Dc, Bitmap };

		BITMAPINFO Info{};
		Info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
		Info.bmiHeader.biWidth = Width;
		Info.bmiHeader.biHeight = -Height;
		Info.bmiHeader.biPlanes = 1;
		Info.bmiHeader.biBitCount = 32;
		ImageRequire(GetDIBits(Screen_, Bitmap, 0, Height, Pixels, &Info, DIB_RGB_COLORS) == Height, "Relayout 32-bit readback");
	}

	void Describe(const char* Role, const char* Control) const
	{
		DIBSECTION Object{};
		const auto Bytes = GetObjectW(Bitmap, sizeof(Object), &Object);
		std::fprintf(stderr,
			"RELAYOUT_DESTINATION control=%s role=%s dc_type=%lu bitmap_type=%lu object_bytes=%d dib_section=%d planes=%u bpp=%u size=%ld,%ld bits=%p\n",
			Control, Role, GetObjectType(Dc), GetObjectType(Bitmap), Bytes, Bytes == sizeof(DIBSECTION), Object.dsBm.bmPlanes,
			Object.dsBm.bmBitsPixel, Object.dsBm.bmWidth, Object.dsBm.bmHeight, Object.dsBm.bmBits);
	}

	void Save(const Fs::path& Path) const
	{
		BITMAPFILEHEADER File{};
		File.bfType = 0x4d42;
		File.bfOffBits = sizeof(File) + sizeof(BITMAPINFOHEADER);
		const auto Bytes = static_cast<DWORD>(Buffer_.size() * sizeof(std::uint32_t));
		File.bfSize = File.bfOffBits + Bytes;
		BITMAPINFOHEADER Info{};
		Info.biSize = sizeof(Info);
		Info.biWidth = Width;
		Info.biHeight = -Height;
		Info.biPlanes = 1;
		Info.biBitCount = 32;
		Info.biSizeImage = Bytes;
		std::ofstream Out(Path, std::ios::binary);
		Out.write(reinterpret_cast<const char*>(&File), sizeof(File));
		Out.write(reinterpret_cast<const char*>(&Info), sizeof(Info));
		Out.write(reinterpret_cast<const char*>(Pixels), Bytes);
		Out.close();
		ImageRequire(Out.good(), "Relayout bitmap save");
		std::printf("RELAYOUT_BITMAP path=[%ls]\n", Path.c_str());
	}

private:
	void Clear() noexcept
	{
		if (Previous_ && Previous_ != HGDI_ERROR)
			SelectObject(Dc, Previous_);
		if (Bitmap)
			DeleteObject(Bitmap);
		if (Dc)
			DeleteDC(Dc);
		if (Screen_)
			ReleaseDC(nullptr, Screen_);
	}
};

#include "pages_capture.inc"
#include "splitter_capture.inc"

void LayoutCaptureOverlay(TDesignerShell& Shell)
{
	const auto Length = GetEnvironmentVariableW(L"DCL_7K_CAPTURE_ROOT", nullptr, 0);
	if (!Length)
		return;
	std::wstring Output(Length, L'\0');
	CHECK(GetEnvironmentVariableW(L"DCL_7K_CAPTURE_ROOT", Output.data(), Length) == Length - 1);
	Output.resize(Length - 1);
	const auto Folder = Fs::absolute(Fs::path(Output));
	Fs::create_directories(Folder);
	const auto Work = CaptureWorkArea(Shell.GetHandle());
	PlaceCaptureRoot(Shell, Work.left + 8, Work.top + 8, 1200, 840);
	Access::Settle(Shell);
	RECT Outer{};
	CHECK(GetWindowRect(Shell.GetHandle(), &Outer));
	CHECK(Outer.left >= Work.left && Outer.top >= Work.top && Outer.right <= Work.right && Outer.bottom <= Work.bottom);
	auto& Session = Access::Session(Shell);
	const auto Root = Session.GetSnapshot().GetDocument().GetData().Root;
	auto Edit = Session.BeginEdit("7K capture nested aligned layout");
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
	const auto Pane = Edit.Insert("TPanel", Root, Root, "LayoutPanel", true, std::array{ TFormProperty("Align", std::int64_t{ 5 }) });
	const auto Top = Edit.Insert("TButton", Root, Pane, "TopCommand", true,
		std::array{ TFormProperty("Caption", std::string("Top aligned command")), TFormProperty("Align", std::int64_t{ 1 }),
			TFormProperty("Geometry",
				[&]
				{
					auto Geometry =
						std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(*Dcl::TButton::StaticClass().FindDefault("Geometry")));
					Geometry.Height = 46;
					Geometry.Position.X = 17;
					Geometry.Position.Y = 19;
					Geometry.Width = 140;
					return Dcl::TControlGeometry{ Geometry };
				}()) });
	Edit.Insert("TComboBox", Root, Pane, "BottomChoices", true, std::array{ TFormProperty("Align", std::int64_t{ 2 }) });
	const auto Client = Edit.Insert("TPanel", Root, Pane, "ClientArea", true,
		std::array{ TFormProperty("Align", std::int64_t{ 5 }), TFormProperty("MinWidth", std::int64_t{ 80 }),
			TFormProperty("MinHeight", std::int64_t{ 80 }) });
	Edit.Insert("TLabel", Root, Client, "ContentLabel", true,
		std::array{ TFormProperty("Caption", std::string("Client area with nested layout")), TFormProperty("Align", std::int64_t{ 1 }),
			TFormProperty("Geometry",
				[&]
				{
					auto Geometry =
						std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(*Dcl::TLabel::StaticClass().FindDefault("Geometry")));
					Geometry.Height = 28;
					return Dcl::TControlGeometry{ Geometry };
				}()) });
	Edit.SetResultSelection(std::array<std::string_view, 1>{ Top });
	CHECK(Session.Commit(std::move(Edit)));
	Access::Settle(Shell);
	Access::Refresh(Shell);
	Access::Settle(Shell);
	Access::InspectorPage(Shell, false);
	auto& Grid = RequireComponent<TPropertyGrid>(Shell, "PropertiesGrid");
	CHECK(Grid.SelectRow("property:Geometry.height"));
	Access::Settle(Shell);
	CHECK(Grid.FindRow("property:Geometry.height")->Value == L"28");
	const TWindowImage Nested(Shell.GetHandle());
	TImageBitmap First(Outer.right - Outer.left, Outer.bottom - Outer.top);
	CHECK(BitBlt(First.Dc, 0, 0, First.Width, First.Height, Nested.GetDc(), 0, 0, SRCCOPY));
	First.Save(Folder / L"nested-layout-inspector.bmp");
	CHECK(Access::Scene(Shell).Shape.GripCount == 1 && Access::Scene(Shell).Shape.Grips[0].second == TGrip::S);
	const TWindowImage Thickness(Shell.GetHandle());
	TImageBitmap Composite(First.Width * 2, First.Height);
	CHECK(BitBlt(Composite.Dc, 0, 0, First.Width, First.Height, Thickness.GetDc(), 0, 0, SRCCOPY));
	Access::Select(Shell, Client);
	Access::Settle(Shell);
	CHECK(Access::Scene(Shell).Fixed && Access::Scene(Shell).Shape.GripCount == 0);
	const TWindowImage Fixed(Shell.GetHandle());
	CHECK(BitBlt(Composite.Dc, First.Width, 0, First.Width, First.Height, Fixed.GetDc(), 0, 0, SRCCOPY));
	Composite.Save(Folder / L"thickness-and-client-side-by-side.bmp");
	std::printf(
		"7K_CAPTURE images=2 extra_shows=0 reused=designer_shell_presentation roots_inside_work=1 owned_memory=1 render_flags=0 side_by_side=1\n");
}

#include "shell_presentation_polish.inc"

void RelayoutPaint()
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	const auto Profile = LoadComponentPackages(std::array{ ::PackageFixturePaths::dcl_meter_package_test });
	TDesignerHostOptions Options;
	Options.Components = Profile.GetComponents();
	Options.AdditionalPresentation = Profile.GetPresentation();
	Options.GridSettings = std::make_shared<TMemoryDesignerGridSettings>();
	Options.LayoutSettings = std::make_shared<TMemoryDesignerLayoutStore>();
	Options.PackageConfigurationPath =
		Directory / ("presentation-packages-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".json");
	WriteComponentPackageConfiguration(
		Options.PackageConfigurationPath, { { { "dcl.example.meter", ::PackageFixturePaths::dcl_meter_package_test, true } } });
	auto Shell = MakeComponent<TDesignerShell>(TConstructionContext(Ui), Options);
	Shell->InstallDeferredFailureHandler(App);
	Shell->Start(SW_SHOWNOACTIVATE, false);
	RealizeHost(*Shell, TDesktopPolicy::VisibleNoActivate);
	const auto TreeTip =
		reinterpret_cast<HWND>(NativeSendMessage(RequireComponent<TTreeView>(*Shell, "Components").GetHandle(), TVM_GETTOOLTIPS, 0, 0));
	const auto BarTip = reinterpret_cast<HWND>(NativeSendMessage(RequireComponent<TToolBar>(*Shell, "Toolbar").GetHandle(), TB_GETTOOLTIPS, 0, 0));
	const auto TabTip = reinterpret_cast<HWND>(NativeSendMessage(Access::InspectorToolbar(*Shell).GetHandle(), TB_GETTOOLTIPS, 0, 0));
	std::printf("NATIVE_TOOLTIP_BINDINGS root=%p Components=%p Toolbar=%p InspectorToolbar=%p", Shell->GetHandle(), TreeTip, BarTip, TabTip);
	std::fputc(10, stdout);
	const auto Root = Shell->GetHandle();
	const auto Drain = [&]
	{
		MSG M{};
		while (PeekMessageW(&M, Root, RestoreAdornmentMessage, RestoreAdornmentMessage, PM_REMOVE))
			DispatchMessageW(&M);
		CHECK(NativeSendMessage(Root, QueryCommandReady, 0, 0));
	};
	Drain();
	CHECK(RedrawWindow(Root, nullptr, nullptr, RDW_UPDATENOW | RDW_ALLCHILDREN));
	const auto FreshGeometry = std::get<TFormGeometry>(Shell->GetGeometry());
	const auto FreshDpi = Shell->GetWindowDpi().value();
	auto& Session = Access::Session(*Shell);
	const auto OriginalDocument = Session.GetSnapshot();
	const std::vector<std::string> OriginalSelection(Session.GetSelection().begin(), Session.GetSelection().end());
	auto Edit = Session.BeginEdit("Empty Events presentation");
	const auto Data = Edit.Insert("TComponent", OriginalDocument.GetDocument().GetData().Root, {}, "DataEvents", false);
	CHECK(Session.Commit(std::move(Edit)));
	Drain();
	CHECK(Session.GetSelection().size() == 1 && Session.GetSelection().front() == Data);
	const auto Document = Access::Session(*Shell).GetSnapshot();
	const std::vector<std::string> Selection(Access::Session(*Shell).GetSelection().begin(), Access::Session(*Shell).GetSelection().end());
	constexpr std::array Names{ "Toolbox", "PropertiesGrid", "EventsGrid", "DescriptionText", "ComponentTray", "ComponentSelector",
		"BrowserProjection", "Components" };

	struct TRowState
	{
		std::string Key, Parent;
		std::wstring Name, Value;
		bool Expanded;
		bool operator==(const TRowState&) const = default;
	};

	struct TGridState
	{
		std::string Selected;
		int Divider, Scroll;
		std::vector<TRowState> Rows;
		bool operator==(const TGridState&) const = default;
	};

	struct TControlState
	{
		HWND Window;
		TControlGeometry Geometry;
		TPixelBounds Assigned;
		TPixelSize Client;
		TDpi Dpi;
		HFONT Font;
		std::optional<TGridState> Grid;
		bool operator==(const TControlState&) const = default;
	};

	const auto State = [&](TWinControl& C)
	{
		RECT Client{};
		CHECK(GetClientRect(C.GetHandle(), &Client));
		TControlState Result{ C.GetHandle(), C.GetGeometry(), C.GetNativeBounds().value(),
			{ static_cast<int>(Client.right), static_cast<int>(Client.bottom) }, C.GetWindowDpi().value(),
			reinterpret_cast<HFONT>(NativeSendMessage(C.GetHandle(), WM_GETFONT, 0, 0)), {} };
		if (auto* Grid = dynamic_cast<TPropertyGrid*>(&C))
		{
			TGridState View{ std::string(Grid->GetSelectedKey()), Grid->GetDivider(), Grid->GetScrollOffset(), {} };
			for (std::size_t I = 0; I < Grid->GetRowCount(); ++I)
			{
				const auto& Row = Grid->GetRow(I);
				View.Rows.push_back({ Row.Key, Row.Parent, Row.Name, Row.Value, Row.Expanded });
			}
			Result.Grid = std::move(View);
		}
		return Result;
	};

	struct TControlImage
	{
		const char* Name;
		TControlState State;
		std::vector<std::uint32_t> Root, Direct;
	};

	struct TImages
	{
		std::vector<TControlImage> Controls;
		std::array<std::unique_ptr<TWindowImage>, 2> Roots;
	};

	// Window-DC and memory-DC ClearType blending can differ. Compare each route
	// with itself; evidence: artifacts/7w1-presentation-memory-render-stop/.
	const auto Capture = [&](bool RootImages)
	{
		TImages Result;
		for (unsigned Page = 0; Page < 2; ++Page)
		{
			Access::InspectorPage(*Shell, Page != 0);
			Drain();
			if (RootImages)
				Result.Roots[Page] = std::make_unique<TWindowImage>(Root);
			for (const auto Name : Names)
				if ((std::string_view(Name) == "EventsGrid") == static_cast<bool>(Page))
				{
					auto& C = RequireComponent<TWinControl>(*Shell, Name);
					auto View = State(C);
					CHECK(IsWindowVisible(C.GetHandle()));
					TScreenPaintBitmap Direct(View.Client.Width, View.Client.Height);
					const RECT Client{ 0, 0, View.Client.Width, View.Client.Height };
					CHECK(FillRect(Direct.Dc, &Client, GetSysColorBrush(COLOR_BTNFACE)));
					NativeSendMessage(C.GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Direct.Dc), PRF_CLIENT | PRF_ERASEBKGND);
					Direct.ReadPixels();
					TControlImage Image{ Name, std::move(View), {},
						{ Direct.Pixels, Direct.Pixels + static_cast<std::size_t>(Direct.Width) * Direct.Height } };
					if (RootImages)
					{
						const auto& Frame = *Result.Roots[Page];
						const auto Bounds = Frame.GetBounds();
						POINT Origin{};
						CHECK(ClientToScreen(C.GetHandle(), &Origin));
						TScreenPaintBitmap Crop(Direct.Width, Direct.Height);
						CHECK(BitBlt(Crop.Dc, 0, 0, Crop.Width, Crop.Height, Frame.GetDc(), Origin.x - Bounds.left, Origin.y - Bounds.top, SRCCOPY));
						Crop.ReadPixels();
						Image.Root.assign(Crop.Pixels, Crop.Pixels + static_cast<std::size_t>(Crop.Width) * Crop.Height);
					}
					Result.Controls.push_back(std::move(Image));
				}
		}
		Access::InspectorPage(*Shell, false);
		Drain();
		return Result;
	};
	const auto Folder = Fs::absolute(Fs::path(DCL_TEST_WORK_ROOT) / L"relayout-paint");
	const auto Compare = [&](const TImages& Expected, const TImages& Actual, const char* Stage, bool RootImages)
	{
		CHECK(Expected.Controls.size() == Names.size() && Actual.Controls.size() == Names.size());
		for (std::size_t I = 0; I < Names.size(); ++I)
		{
			const auto& E = Expected.Controls[I];
			const auto& A = Actual.Controls[I];
			const bool Same = std::string_view(E.Name) == A.Name && E.State == A.State;
			if (!Same)
				std::fprintf(stderr, "RELAYOUT_STATE stage=%s control=%s hwnd=%p/%p client=%d,%d/%d,%d dpi=%u/%u font=%p/%p\n", Stage, E.Name,
					E.State.Window, A.State.Window, E.State.Client.Width, E.State.Client.Height, A.State.Client.Width, A.State.Client.Height,
					E.State.Dpi.Value, A.State.Dpi.Value, E.State.Font, A.State.Font);
			CHECK(Same);
			if (!Same)
				throw TScenarioFailure{};
			const auto Pixels = [&](const char* Route, const auto& First, const auto& Second, int W, int H)
			{
				CHECK(First.size() == Second.size());
				if (First.size() != Second.size())
					throw TScenarioFailure{};
				unsigned Different = 0;
				for (std::size_t P = 0; P < First.size(); ++P)
					if ((First[P] & 0xffffff) != (Second[P] & 0xffffff))
						++Different;
				std::printf(
					"RELAYOUT_PIXELS stage=%s route=%s control=%s compared=%zu different=%u\n", Stage, Route, E.Name, First.size(), Different);
				if (Different)
				{
					Fs::create_directories(Folder);
					TScreenPaintBitmap Before(W, H), After(W, H);
					std::copy(First.begin(), First.end(), Before.Pixels);
					std::copy(Second.begin(), Second.end(), After.Pixels);
					Before.Describe("reference-readback", E.Name);
					After.Describe("actual-readback", E.Name);
					const auto Stem = std::to_string(GetCurrentProcessId()) + "-" + Stage + "-" + Route + "-" + E.Name;
					Before.Save(Folder / (Stem + "-expected.bmp"));
					After.Save(Folder / (Stem + "-actual.bmp"));
				}
				CHECK(Different == 0);
				if (Different)
					throw TScenarioFailure{};
			};
			if (RootImages)
				Pixels("root-print", E.Root, A.Root, E.State.Client.Width, E.State.Client.Height);
			Pixels("direct-print-client", E.Direct, A.Direct, E.State.Client.Width, E.State.Client.Height);
		}
	};
	Access::InspectorPage(*Shell, true);
	Drain();
	auto& EmptyEvents = RequireComponent<TPropertyGrid>(*Shell, "EventsGrid");
	CHECK(EmptyEvents.GetRowCount() == 0 && EmptyEvents.GetCaption() == L"No events declared by the selected class.");
	const auto Dc = GetDC(EmptyEvents.GetHandle());
	CHECK(Dc);
	const auto Font = reinterpret_cast<HFONT>(NativeSendMessage(EmptyEvents.GetHandle(), WM_GETFONT, 0, 0));
	const auto Previous = SelectObject(Dc, Font);
	SIZE MessagePrefix{}, Space{};
	TEXTMETRICW Metrics{};
	CHECK(GetTextExtentPoint32W(Dc, L"No events", 9, &MessagePrefix) && GetTextExtentPoint32W(Dc, L" ", 1, &Space) && GetTextMetricsW(Dc, &Metrics));
	SelectObject(Dc, Previous);
	ReleaseDC(EmptyEvents.GetHandle(), Dc);
	const auto EmptyDpi = EmptyEvents.GetWindowDpi().value();
	const auto Pad = LogicalToPixels(TLogicalPoint{ 4, 0 }, EmptyDpi).X;

	const auto EmptyDivider = PixelsToLogical(TPixelPoint{ Pad + MessagePrefix.cx + Space.cx / 2, 0 }, EmptyDpi).X;
	EmptyEvents.SetDivider(EmptyDivider);
	CHECK(EmptyEvents.GetDivider() == EmptyDivider);
	Access::InspectorPage(*Shell, false);
	Drain();
	NativeChromeInvariant(*Shell);
	const auto Fresh = Capture(true);
	for (const auto Size : std::array<POINT, 2>{ { { 960, 600 }, { 1120, 700 } } })
	{
		Shell->SetGeometry(
			TFormGeometry{ { 0, 0 }, PixelsToLogical(TPixelSize{ static_cast<int>(Size.x), static_cast<int>(Size.y) }, *Shell->GetWindowDpi()) });
		Drain();
		NativeChromeInvariant(*Shell);
		const auto Before = Capture(false);
		PaintPendingScene(Root);
		Drain();
		const auto After = Capture(false);
		Compare(Before, After, Size.x == 960 ? "960" : "1120", false);
	}
	Shell->SetGeometry(FreshGeometry);
	Drain();
	NativeChromeInvariant(*Shell);
	CHECK(Shell->GetHandle() == Root && Shell->GetGeometry() == TControlGeometry(FreshGeometry) && Shell->GetWindowDpi() == FreshDpi);
	CHECK(Access::Session(*Shell).GetSnapshot().GetDocument() == Document.GetDocument() &&
		std::vector<std::string>(Access::Session(*Shell).GetSelection().begin(), Access::Session(*Shell).GetSelection().end()) == Selection);
	const auto Restored = Capture(true);
	Compare(Fresh, Restored, "restored-1280", true);
	std::puts("RELAYOUT_ROUTES root_crops=8 direct_sizes=3 same_hwnd=1 exact_rgb=1");
	const auto DividerPixels = LogicalToPixels(TLogicalPoint{ EmptyDivider, 0 }, EmptyDpi).X;
	for (const auto P :
		std::array<POINT, 3>{ { { DividerPixels, Pad + Metrics.tmHeight / 2 }, { DividerPixels, EmptyEvents.GetRowHeightPixels().value() * 3 },
			{ DividerPixels + 20, EmptyEvents.GetRowHeightPixels().value() * 3 - 1 } } })
	{
		auto Point = P;
		CHECK(ClientToScreen(EmptyEvents.GetHandle(), &Point));
		CHECK(Restored.Roots[1]->CheckedPixel(Point, EmptyEvents.GetHandle(), GetSysColor(COLOR_WINDOW),
				  "Empty events message has no divider or row lines") == GetSysColor(COLOR_WINDOW));
	}
	CHECK(Session.Undo());
	Drain();
	CHECK(Session.GetSnapshot().GetDocument() == OriginalDocument.GetDocument() &&
		std::vector<std::string>(Session.GetSelection().begin(), Session.GetSelection().end()) == OriginalSelection);
	PolishChromePresentation(*Shell);
	LayoutCaptureOverlay(*Shell);
	PagesCaptureOverlay(*Shell);
	SplitterCaptureOverlay(*Shell);
	TreePresentation(*Shell);
	ListPresentation(*Shell);
	FileDialogPresentation(*Shell);
	PropertyGridPresentation(*Shell);
	CustomControlPresentation(*Shell);
	UnknownClassPresentation(*Shell);
	Shell.reset();
	CHECK(!TreeTip || !IsWindow(TreeTip));
	CHECK(!BarTip || !IsWindow(BarTip));
	CHECK(!TabTip || !IsWindow(TabTip));
	CHECK(!App.GetLastException());
}
