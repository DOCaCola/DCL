using ImageAccess = Detail::TImageTestAccess;

template<std::size_t N>
std::span<const std::byte> PngBytes(const std::array<std::uint8_t, N>& Bytes)
{
	return { reinterpret_cast<const std::byte*>(Bytes.data()), Bytes.size() };
}

#define PNG_CHECK(E)                                                                                                                                 \
	do                                                                                                                                               \
	{                                                                                                                                                \
		CHECK(E);                                                                                                                                    \
		if (Failures)                                                                                                                                \
			throw TScenarioFailure{};                                                                                                                \
	}                                                                                                                                                \
	while (false)

TImageCollection OnePng(std::span<const std::byte> Bytes, TPixelSize Size = { 16, 16 })
{
	const TPngImageView R{ Size.Width, Size.Height, Bytes };
	const TImageEntry E(R);
	return SingleVariantImages(std::span(&E, 1));
}

std::array<unsigned, 4> RawPngPixel(unsigned X, unsigned Y, bool Transparent = false)
{
	if (Transparent)
		return { 91, 53, 17, 0 };
	constexpr std::array<unsigned, 4> Alpha{ 0, 128, 255, 64 };
	return { (X * 37 + Y * 11 + 17) % 256, (X * 13 + Y * 43 + 91) % 256, (X * 61 + Y * 7 + 53) % 256, Alpha[(X + Y) % 4] };
}

void CheckDecoded(const Detail::TDecodedImageReceipt& Data, bool Transparent = false)
{
	PNG_CHECK(Data.Pixels.size() == static_cast<std::size_t>(Data.Size.Width) * Data.Size.Height * (Data.Depth / 8));
	for (unsigned Y = 0; Y < static_cast<unsigned>(Data.Size.Height); ++Y)
		for (unsigned X = 0; X < static_cast<unsigned>(Data.Size.Width); ++X)
		{
			const auto Raw = RawPngPixel(X, Y, Transparent);
			const auto Offset = (Y * Data.Size.Width + X) * (Data.Depth / 8);
			const std::array<unsigned, 4> Expected{ Raw[2], Raw[1], Raw[0], Raw[3] };
			for (unsigned C = 0; C < Data.Depth / 8; ++C)
			{
				const auto Actual = std::to_integer<unsigned>(Data.Pixels[Offset + C]);
				if (Actual != Expected[C])
					std::fprintf(
						stderr, "PNG_GATE_WIC_PIXEL x=%u y=%u channel=%u actual=%u expected=%u depth=%u\n", X, Y, C, Actual, Expected[C], Data.Depth);
				PNG_CHECK(Actual == Expected[C]);
			}
		}
}

#include "png_compressed_gate_tests.inc"

void ImageGateDecode()
{
	const auto Rgba = ImageAccess::Decode(PngBytes(PngFixtures::Rgba), { 16, 16 });
	CheckDecoded(Rgba);
	const auto Ancillary = ImageAccess::Decode(PngBytes(PngFixtures::Ancillary), { 16, 16 });
	CheckDecoded(Ancillary);
	PNG_CHECK(Rgba.Pixels == Ancillary.Pixels);
	const auto Rect = ImageAccess::Decode(PngBytes(PngFixtures::RgbRectangle), { 4, 3 });
	CheckDecoded(Rect);
	CheckDecoded(ImageAccess::Decode(PngBytes(PngFixtures::Transparent), { 16, 16 }), true);
	std::exception_ptr WorkerError;
	Detail::TDecodedImageReceipt Worker;
	std::thread Thread(
		[&]
		{
			try
			{
				Worker = ImageAccess::Decode(PngBytes(PngFixtures::Ancillary), { 16, 16 });
			}
			catch (...)
			{
				WorkerError = std::current_exception();
			}
		});
	Thread.join();
	if (WorkerError)
		std::rethrow_exception(WorkerError);
	CheckDecoded(Worker);
	std::printf("PNG_GATE_DECODE rgb=4x3/24 rgba=16x16/32 raw_exact=1 ancillary_gamma_iccp_ztxt_exact=1 worker_exact=1\n");
}

void ImageGateReject(TImageList& Images)
{
	const auto HandleView = Images.AcquireNativeView(TDpi(96));
	const auto Handle = HandleView.GetHandle();
	const auto Count = Images.GetCount();
	const auto Original = Images.GetImages();
	const auto Refuse = [&](std::span<const std::byte> Bytes, TImageErrorCode Code)
	{
		bool Exact = false;
		try
		{
			Images.AddPng(Bytes);
		}
		catch (const TImageError& E)
		{
			Exact = E.GetCode() == Code;
			std::printf("PNG_GATE_REFUSAL actual=%d expected=%d native=%ld message=%s\n", static_cast<int>(E.GetCode()), static_cast<int>(Code),
				static_cast<long>(E.GetNativeCode().value_or(0)), E.what());
		}
		PNG_CHECK(Exact);
		PNG_CHECK(Images.AcquireNativeView(TDpi(96)).GetHandle() == Handle && Images.GetCount() == Count && Images.GetImages() == Original);
	};
	std::vector<std::byte> Bad(PngBytes(PngFixtures::Rgba).begin(), PngBytes(PngFixtures::Rgba).end());
	Bad[0] = std::byte{ 0 };
	Refuse(Bad, TImageErrorCode::InvalidSignature);
	Bad[0] = std::byte{ 137 };
	Bad.back() ^= std::byte{ 1 };
	Refuse(Bad, TImageErrorCode::InvalidChecksum);
	Bad = std::vector<std::byte>(PngBytes(PngFixtures::Rgba).begin(), PngBytes(PngFixtures::Rgba).end());
	Bad.pop_back();
	Refuse(Bad, TImageErrorCode::InvalidStructure);
	Bad = std::vector<std::byte>(262145, std::byte{ 0 });
	Refuse(Bad, TImageErrorCode::InvalidSignature);
	Refuse(PngBytes(PngFixtures::RgbRectangle), TImageErrorCode::SizeMismatch);
	Refuse(PngBytes(PngFixtures::LargeDimensions), TImageErrorCode::SizeMismatch);
	Refuse(PngBytes(PngFixtures::Palette), TImageErrorCode::UnsupportedPngProfile);
	Refuse(PngBytes(PngFixtures::Gray), TImageErrorCode::UnsupportedPngProfile);
	Refuse(PngBytes(PngFixtures::Channels16), TImageErrorCode::UnsupportedPngProfile);
	Refuse(PngBytes(PngFixtures::Animated), TImageErrorCode::UnsupportedPngProfile);
	PNG_CHECK(ImageAccess::Decode(PngBytes(PngFixtures::Rgba), { 16, 16 }).Depth == 32);
	PNG_CHECK(Throws<TImageError>(
		[&]
		{
			Images.SetSourceSize({ 32, 32 });
		}));
	Images.SetColorDepth(TImageColorDepth::Color24);
	PNG_CHECK(Images.GetImages() == Original && Images.GetColorDepth() == TImageColorDepth::Color24);
	Images.SetColorDepth(TImageColorDepth::Color32);
	Images.ReplacePng(0, PngBytes(PngFixtures::Rgba));
	Images.SetImages(Original);
	Images.Move(0, 0);
	Images.SetSourceSize({ 16, 16 });
	Images.SetColorDepth(TImageColorDepth::Color32);
}

unsigned ImageGateDibsCreated = 0, ImageGateDibsReleased = 0, ImageGateDcsCreated = 0, ImageGateDcsReleased = 0;

struct TImageGateRender
{
	HBITMAP Bitmap = nullptr;
	HDC Dc = nullptr;
	HGDIOBJ Previous = nullptr;
	DWORD* Pixels = nullptr;

	explicit TImageGateRender(TPixelSize Size)
	{
		BITMAPINFO F{};
		F.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
		F.bmiHeader.biWidth = Size.Width;
		F.bmiHeader.biHeight = -Size.Height;
		F.bmiHeader.biPlanes = 1;
		F.bmiHeader.biBitCount = 32;
		void* Bits = nullptr;
		Bitmap = CreateDIBSection(nullptr, &F, DIB_RGB_COLORS, &Bits, nullptr, 0);
		if (!Bitmap)
			throw std::runtime_error("Gate render DIB failed.");
		++ImageGateDibsCreated;
		Pixels = static_cast<DWORD*>(Bits);
		Dc = CreateCompatibleDC(nullptr);
		if (!Dc)
		{
			CHECK(DeleteObject(Bitmap));
			++ImageGateDibsReleased;
			Bitmap = nullptr;
			throw std::runtime_error("Gate render DC failed.");
		}
		++ImageGateDcsCreated;
		Previous = SelectObject(Dc, Bitmap);
	}

	~TImageGateRender()
	{
		if (Dc)
		{
			SelectObject(Dc, Previous);
			CHECK(DeleteDC(Dc));
			++ImageGateDcsReleased;
		}
		if (Bitmap)
		{
			CHECK(DeleteObject(Bitmap));
			++ImageGateDibsReleased;
		}
	}
};

void ImageGateNativePixels(TImageList& Images, std::size_t Index, const char* Phase, bool Transparent = false)
{
	PNG_CHECK(Images.GetSourceSize() == (TPixelSize{ 16, 16 }));
	const auto View = Images.AcquireNativeView(TDpi(96));
	IMAGEINFO Info{};
	PNG_CHECK(ImageList_GetImageInfo(View.GetHandle(), static_cast<int>(Index), &Info));
	DIBSECTION Data{};
	const auto Read = GetObjectW(Info.hbmImage, sizeof(Data), &Data);
	std::printf("PNG_GATE_BITMAP phase=%s index=%zu count=%d object_bytes=%d native=%ldx%ld depth=%u bits=%p rect=%ld,%ld,%ld,%ld\n", Phase, Index,
		ImageList_GetImageCount(Images.AcquireNativeView(TDpi(96)).GetHandle()), Read, Data.dsBm.bmWidth, Data.dsBm.bmHeight, Data.dsBm.bmBitsPixel,
		Data.dsBm.bmBits, Info.rcImage.left, Info.rcImage.top, Info.rcImage.right, Info.rcImage.bottom);
	PNG_CHECK(Read == sizeof(DIBSECTION) && Data.dsBm.bmBitsPixel == 32 && Data.dsBm.bmBits);
	PNG_CHECK(Info.rcImage.right - Info.rcImage.left == 16 && Info.rcImage.bottom - Info.rcImage.top == 16);
	std::array<std::array<unsigned, 4>, 256> Stored{};
	unsigned NativeDown = 0, NativeUp = 0, NativeExact = 0;
	for (unsigned Y = 0; Y < 16; ++Y)
		for (unsigned X = 0; X < 16; ++X)
		{
			const auto Raw = RawPngPixel(X, Y, Transparent);
			const unsigned Row = Data.dsBmih.biHeight < 0 ? Info.rcImage.top + Y : Data.dsBm.bmHeight - 1 - Info.rcImage.top - Y;
			const auto* Pixel = static_cast<const BYTE*>(Data.dsBm.bmBits) + Row * Data.dsBm.bmWidthBytes + (Info.rcImage.left + X) * 4;
			const std::array<unsigned, 4> Lower{ Raw[2] * Raw[3] / 255, Raw[1] * Raw[3] / 255, Raw[0] * Raw[3] / 255, Raw[3] };
			const std::array<unsigned, 4> Upper{ (Raw[2] * Raw[3] + 254) / 255, (Raw[1] * Raw[3] + 254) / 255, (Raw[0] * Raw[3] + 254) / 255,
				Raw[3] };
			for (unsigned C = 0; C < 4; ++C)
			{
				Stored[Y * 16 + X][C] = Pixel[C];
				const int Difference = C < 3 ? static_cast<int>(255u * Pixel[C]) - static_cast<int>(Raw[2 - C] * Raw[3]) : 0;
				const bool Partial = C < 3 && Raw[3] > 0 && Raw[3] < 255;
				const bool Valid = C == 3 ? Pixel[C] == Raw[3]
					: Raw[3] == 0         ? Pixel[C] == 0
					: Raw[3] == 255       ? Pixel[C] == Raw[2 - C]
										  : std::abs(Difference) < 255;
				if (Partial && Valid)
				{
					if (Difference < 0)
						++NativeDown;
					else if (Difference > 0)
						++NativeUp;
					else
						++NativeExact;
				}
				if (!Valid)
				{
					std::fprintf(stderr,
						"PNG_GATE_NATIVE_PIXEL phase=%s index=%zu x=%u y=%u channel=%u actual=%u lower=%u upper=%u alpha=%u difference=%d\n", Phase,
						Index, X, Y, C, Pixel[C], Lower[C], Upper[C], Raw[3], Difference);
					std::fprintf(stderr, "PNG_GATE_NATIVE_BGRA actual=%u,%u,%u,%u lower=%u,%u,%u,%u upper=%u,%u,%u,%u raw_rgba=%u,%u,%u,%u\n",
						Pixel[0], Pixel[1], Pixel[2], Pixel[3], Lower[0], Lower[1], Lower[2], Lower[3], Upper[0], Upper[1], Upper[2], Upper[3],
						Raw[0], Raw[1], Raw[2], Raw[3]);
					std::fprintf(stderr, "PNG_GATE_READBACK_ROUNDING phase=%s partial_down=%u partial_up=%u partial_exact=%u incomplete=1\n", Phase,
						NativeDown, NativeUp, NativeExact);
				}
				PNG_CHECK(Valid);
			}
		}
	std::printf("PNG_GATE_READBACK_ROUNDING phase=%s partial_down=%u partial_up=%u partial_exact=%u incomplete=0\n", Phase, NativeDown, NativeUp,
		NativeExact);
	TImageGateRender Output({ 16, 16 });
	for (const auto Background : { std::array<unsigned, 3>{ 17, 31, 47 }, std::array<unsigned, 3>{ 211, 173, 139 } })
	{
		unsigned DrawDown = 0, DrawUp = 0, DrawExact = 0;
		const DWORD Fill = 0xff000000u | (Background[0] << 16) | (Background[1] << 8) | Background[2];
		std::fill_n(Output.Pixels, 256, Fill);
		PNG_CHECK(ImageList_DrawEx(
			Images.AcquireNativeView(TDpi(96)).GetHandle(), static_cast<int>(Index), Output.Dc, 0, 0, 16, 16, CLR_NONE, CLR_NONE, ILD_TRANSPARENT));
		PNG_CHECK(GdiFlush());
		for (unsigned Y = 0; Y < 16; ++Y)
			for (unsigned X = 0; X < 16; ++X)
			{
				const auto Raw = RawPngPixel(X, Y, Transparent);
				const auto Actual = Output.Pixels[Y * 16 + X];
				const auto& Native = Stored[Y * 16 + X];
				std::array<unsigned, 3> LowerRgb{}, UpperRgb{};
				for (unsigned C = 0; C < 3; ++C)
				{
					const auto Product = Background[C] * (255 - Raw[3]);
					LowerRgb[C] = Native[2 - C] + Product / 255;
					UpperRgb[C] = Native[2 - C] + (Product + 254) / 255;
				}
				for (unsigned C = 0; C < 3; ++C)
				{
					const auto Value = (Actual >> (16 - C * 8)) & 255;
					const int Contribution = static_cast<int>(Value) - static_cast<int>(Native[2 - C]);
					const auto Product = Background[C] * (255 - Raw[3]);
					const bool Partial = Raw[3] > 0 && Raw[3] < 255;
					const bool Valid = Raw[3] == 0 ? Value == Background[C]
						: Raw[3] == 255 ? Value == Native[2 - C]
										: Contribution == static_cast<int>(Product / 255) || Contribution == static_cast<int>((Product + 254) / 255);
					if (Partial && Valid)
					{
						const auto Difference = 255 * Contribution - static_cast<int>(Product);
						if (Difference < 0)
							++DrawDown;
						else if (Difference > 0)
							++DrawUp;
						else
							++DrawExact;
					}
					if (!Valid)
					{
						std::fprintf(stderr,
							"PNG_GATE_DRAW phase=%s bg=%u,%u,%u x=%u y=%u channel=%u actual=%u lower=%u upper=%u stored=%u contribution=%d alpha=%u\n",
							Phase, Background[0], Background[1], Background[2], X, Y, C, Value, LowerRgb[C], UpperRgb[C], Native[2 - C], Contribution,
							Raw[3]);
						std::fprintf(stderr,
							"PNG_GATE_DRAW_BGRA actual=%u,%u,%u,%u lower_bgr=%u,%u,%u upper_bgr=%u,%u,%u stored_bgra=%u,%u,%u,%u output_alpha_unchecked=1 raw_rgba=%u,%u,%u,%u\n",
							Actual & 255, (Actual >> 8) & 255, (Actual >> 16) & 255, Actual >> 24, LowerRgb[2], LowerRgb[1], LowerRgb[0], UpperRgb[2],
							UpperRgb[1], UpperRgb[0], Native[0], Native[1], Native[2], Native[3], Raw[0], Raw[1], Raw[2], Raw[3]);
						std::fprintf(stderr,
							"PNG_GATE_DRAW_ROUNDING phase=%s bg=%u,%u,%u partial_down=%u partial_up=%u partial_exact=%u incomplete=1\n", Phase,
							Background[0], Background[1], Background[2], DrawDown, DrawUp, DrawExact);
					}
					PNG_CHECK(Valid);
				}
			}
		std::printf("PNG_GATE_DRAW_ROUNDING phase=%s bg=%u,%u,%u partial_down=%u partial_up=%u partial_exact=%u incomplete=0\n", Phase, Background[0],
			Background[1], Background[2], DrawDown, DrawUp, DrawExact);
	}
	std::printf("PNG_GATE_ALPHA phase=%s index=%zu alpha_exact=1 endpoints_exact=1 partial_readback_bound=1 backgrounds_bound=2 transparent=%d\n",
		Phase, Index, Transparent);
}

struct TImageGateInventory
{
	struct TWindow
	{
		HWND Window, Parent, Owner;
		std::wstring Class;
		bool Visible;
		bool operator==(const TWindow&) const = default;
	};

	DWORD Gdi = 0, User = 0;
	std::vector<TWindow> Windows = std::vector<TWindow>(0);

	static BOOL CALLBACK Record(HWND W, LPARAM P)
	{
		auto& S = *reinterpret_cast<TImageGateInventory*>(P);
		DWORD Process = 0;
		if (GetWindowThreadProcessId(W, &Process) != GetCurrentThreadId() || Process != GetCurrentProcessId())
			return TRUE;
		if (std::any_of(S.Windows.begin(), S.Windows.end(),
				[&](const auto& X)
				{
					return X.Window == W;
				}))
			return TRUE;
		wchar_t Name[256]{};
		GetClassNameW(W, Name, 256);
		S.Windows.push_back({ W, GetParent(W), GetWindow(W, GW_OWNER), Name, IsWindowVisible(W) != FALSE });
		return TRUE;
	}

	static BOOL CALLBACK Top(HWND W, LPARAM P)
	{
		Record(W, P);
		EnumChildWindows(W, Record, P);
		return TRUE;
	}

	static TImageGateInventory Take(const char* Phase)
	{
		TImageGateInventory S;
		S.Gdi = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
		S.User = GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS);
		CHECK(EnumThreadWindows(GetCurrentThreadId(), Top, reinterpret_cast<LPARAM>(&S)));
		for (HWND W = FindWindowExW(HWND_MESSAGE, nullptr, nullptr, nullptr); W; W = FindWindowExW(HWND_MESSAGE, W, nullptr, nullptr))
			Record(W, reinterpret_cast<LPARAM>(&S));
		std::sort(S.Windows.begin(), S.Windows.end(),
			[](const auto& A, const auto& B)
			{
				return std::less<HWND>{}(A.Window, B.Window);
			});
		std::printf("PNG_GATE_INVENTORY phase=%s gdi=%lu user=%lu windows=%zu\n", Phase, S.Gdi, S.User, S.Windows.size());
		for (const auto& W : S.Windows)
			std::printf("PNG_GATE_WINDOW phase=%s hwnd=%p parent=%p owner=%p visible=%d\n", Phase, W.Window, W.Parent, W.Owner, W.Visible);
		return S;
	}
};

unsigned ImageGateObserversAttached = 0, ImageGateObserversDetached = 0;

struct TImageGateActor
{
	enum class TMode
	{
		None,
		Nested,
		ConsumeNested,
		Failure,
		EraseClient
	};
	TMode Mode = TMode::None;
	TComponentRef<TImageList> Images;
	TComponentRef<TForm> Owner;
	TComponentRef<TListView> Client;
	unsigned Calls = 0, ImageSends = 0, ImageForwards = 0;
	HWND Window = nullptr;
	std::exception_ptr Error;

	static LRESULT CALLBACK Message(HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR Id, DWORD_PTR P)
	{
		auto& S = *reinterpret_cast<TImageGateActor*>(P);
		if (M == WM_NCDESTROY)
		{
			CHECK(RemoveWindowSubclass(W, Message, Id));
			++ImageGateObserversDetached;
			S.Window = nullptr;
			return DefSubclassProc(W, M, A, B);
		}
		if (M == TVM_SETIMAGELIST)
			++S.ImageSends;
		try
		{
			if (M == TVM_SETIMAGELIST && (S.Mode == TMode::Nested || S.Mode == TMode::ConsumeNested))
			{
				const bool Consume = S.Mode == TMode::ConsumeNested;
				S.Mode = TMode::None;
				++S.Calls;
				S.Images.Get()->ReplacePng(0, PngBytes(PngFixtures::Transparent));
				if (Consume)
					return reinterpret_cast<LRESULT>(reinterpret_cast<HIMAGELIST>(B));
			}
			if (M == TVM_GETIMAGELIST && S.Mode == TMode::Failure)
			{
				S.Mode = TMode::None;
				++S.Calls;
				return 0;
			}
			if (M == TVM_SETIMAGELIST && S.Mode == TMode::EraseClient)
			{
				S.Mode = TMode::None;
				++S.Calls;
				S.Owner.Get()->Erase(*S.Client.Get());
			}
		}
		catch (...)
		{
			S.Error = std::current_exception();
			return 0;
		}
		if (M == TVM_SETIMAGELIST)
			++S.ImageForwards;
		return DefSubclassProc(W, M, A, B);
	}

	~TImageGateActor()
	{
		if (Window)
		{
			DWORD_PTR P = 0;
			if (GetWindowSubclass(Window, Message, 0x7D1, &P) && P == reinterpret_cast<DWORD_PTR>(this))
			{
				CHECK(RemoveWindowSubclass(Window, Message, 0x7D1));
				++ImageGateObserversDetached;
			}
		}
	}

	void Attach(TTreeView& Tree)
	{
		Window = Tree.GetHandle();
		PNG_CHECK(SetWindowSubclass(Window, Message, 0x7D1, reinterpret_cast<DWORD_PTR>(this)));
		++ImageGateObserversAttached;
	}
};

struct TImageRemapAudit final : TPreparedPropertyWrite
{
	TComponentRef<TImageList> Images;
	TComponentRef<TAction> Action;
	TComponentRef<TTreeNode> Node;
	TComponentRef<TListView> List;
	int& Value;
	bool& Coherent;
	bool& Throw;
	unsigned& Completions;
	int Before, After;
	std::size_t Count;

	TImageRemapAudit(TImageList& I, TAction& A, TTreeNode& N, TListView& L, int& V, bool& C, bool& T, unsigned& Done, int Next, std::size_t Size)
		: Images(I)
		, Action(A)
		, Node(N)
		, List(L)
		, Value(V)
		, Coherent(C)
		, Throw(T)
		, Completions(Done)
		, Before(V)
		, After(Next)
		, Count(Size)
	{
	}

	bool IsCurrent() const override
	{
		return Images && Action && Node && List && Value == Before;
	}

	void Publish() noexcept override
	{
		const auto Index = After < 0 ? std::optional<std::size_t>{} : static_cast<std::size_t>(After);
		Coherent = Images.Get()->GetCount() == Count && Action.Get()->GetImageIndex() == After && Node.Get()->GetImageIndex() == Index &&
			List.Get()->GetItems().Get(0).ImageIndex == Index;
		Value = After;
	}

	void Complete() override
	{
		++Completions;
		if (Throw)
			throw std::runtime_error("Image remap participant completion");
	}
};

void ImageGateBorrowers()
{
	TFixture F;
	F.Item();
	auto& Images = F.Form->Create<TImageList>();
	Images.AddPng(PngBytes(PngFixtures::Rgba));
	Images.AddPng(PngBytes(PngFixtures::Ancillary));
	Images.AddIconResource(GetModuleHandleW(nullptr), L"BAR_TEST_ICON");
	PNG_CHECK(Images.GetImages().GetCount() == 3 && Images.GetImages().GetAsset(2).GetVariant(0).GetKind() == TImageKind::ColorIcon);
	auto& Tree = F.Form->Create<TTreeView>();
	Tree.Parent = F.Form.get();
	Tree.ControlId = 0x403;
	Tree.SetGeometry(Dcl::TChildGeometry{ { 0, 50 }, 240, 140 });
	auto& Node = Tree.AddNode({}, L"Image");
	Tree.SetImages(TComponentRef<TImageList>(Images));
	Node.SetImageIndex(0);
	Node.SetSelectedImageIndex(1);
	Tree.SetSelectedNode(TComponentRef<TTreeNode>(Node));
	auto& List = F.Form->Create<TListView>();
	List.Parent = F.Form.get();
	List.ControlId = 0x404;
	List.SetGeometry(Dcl::TChildGeometry{ { 260, 50 }, 240, 140 });
	List.SetSmallImages(TComponentRef<TImageList>(Images));
	List.SetLargeImages(TComponentRef<TImageList>(Images));
	List.SetData(List.GetColumns(), TListItemCollection(std::array{ TListViewItem{ "row", L"Image", "", 0 } }), TListGroupCollection{});
	List.SetSelectedKey("row");
	F.Action.ImageIndex = 0;
	F.Toolbar.SetImages(TComponentRef<TImageList>(Images));
	F.Realize();
	const auto TreeWindow = Tree.GetHandle(), ListWindow = List.GetHandle(), BarWindow = F.Toolbar.GetHandle();
	unsigned BindingCheck = 0;
	const auto Bindings = [&]
	{
		++BindingCheck;
		const auto Expected = Images.AcquireNativeView(TDpi(96));
		const auto NativeTree = reinterpret_cast<HIMAGELIST>(NativeSendMessage(TreeWindow, TVM_GETIMAGELIST, TVSIL_NORMAL, 0));
		const auto NativeSmall = reinterpret_cast<HIMAGELIST>(NativeSendMessage(ListWindow, LVM_GETIMAGELIST, LVSIL_SMALL, 0));
		const auto NativeLarge = reinterpret_cast<HIMAGELIST>(NativeSendMessage(ListWindow, LVM_GETIMAGELIST, LVSIL_NORMAL, 0));
		const auto NativeBar = reinterpret_cast<HIMAGELIST>(NativeSendMessage(BarWindow, TB_GETIMAGELIST, 0, 0));
		const auto TreeOwners = ImageAccess::InstalledOwnership(Tree), ListOwners = ImageAccess::InstalledOwnership(List);
		const auto Display = Images.GetDisplaySize();
		std::printf(
			"PNG_BORROWER_BINDINGS check=%u count=%zu display=%d,%d expected=%p native_tree=%p native_small=%p native_large=%p native_toolbar=%p tree_owners=%p,%p,%p,%p list_small_owners=%p,%p,%p,%p windows=%p/%p,%p/%p,%p/%p live=%d,%d,%d app_error=%d deferred_error=%d\n",
			BindingCheck, static_cast<std::size_t>(Images.GetCount()), Display.Width, Display.Height, Expected.GetHandle(), NativeTree, NativeSmall,
			NativeLarge, NativeBar, TreeOwners[0], TreeOwners[1], TreeOwners[2], TreeOwners[3], ListOwners[0], ListOwners[1], ListOwners[2],
			ListOwners[3], TreeWindow, Tree.GetHandle(), ListWindow, List.GetHandle(), BarWindow, F.Toolbar.GetHandle(),
			IsWindow(TreeWindow) != FALSE, IsWindow(ListWindow) != FALSE, IsWindow(BarWindow) != FALSE, static_cast<bool>(F.App.GetLastException()),
			F.App.GetLastDeferredFailure().has_value());
		PNG_CHECK(Tree.GetHandle() == TreeWindow && List.GetHandle() == ListWindow && F.Toolbar.GetHandle() == BarWindow);
		PNG_CHECK(reinterpret_cast<HIMAGELIST>(NativeSendMessage(TreeWindow, TVM_GETIMAGELIST, TVSIL_NORMAL, 0)) ==
			Images.AcquireNativeView(TDpi(96)).GetHandle());
		PNG_CHECK(reinterpret_cast<HIMAGELIST>(NativeSendMessage(ListWindow, LVM_GETIMAGELIST, LVSIL_SMALL, 0)) ==
			Images.AcquireNativeView(TDpi(96)).GetHandle());
		PNG_CHECK(reinterpret_cast<HIMAGELIST>(NativeSendMessage(ListWindow, LVM_GETIMAGELIST, LVSIL_NORMAL, 0)) ==
			Images.AcquireNativeView(TDpi(96)).GetHandle());
		PNG_CHECK(
			reinterpret_cast<HIMAGELIST>(NativeSendMessage(BarWindow, TB_GETIMAGELIST, 0, 0)) == Images.AcquireNativeView(TDpi(96)).GetHandle());
		PNG_CHECK(Tree.GetSelectedNode().Get() == &Node && List.GetSelectedKey() == "row" && F.Calls == 0);
		PNG_CHECK((ImageAccess::Clients(Images) == std::array<std::size_t, 3>{ 1, 1, 1 }));
	};
	Bindings();
	{
		const auto Original = Images.GetImages();
		const auto NativeView = Images.AcquireNativeView(TDpi(96));
		const auto Native = NativeView.GetHandle();
		F.Toolbar.GetItem(0).SetLocalImageIndex(1);
		const std::array Entries{ Original.GetAsset(2), Original.GetAsset(0), Original.GetAsset(1) };
		const TImageListEditRequest Request{ TComponentRef<TImageList>(Images),
			{ Images.GetSourceSize(), Images.GetDisplaySize(), Images.GetColorDepth(), TImageCollection(Entries), { 1, 2, 0 } } };
		bool Completed = false;
		{
			auto Edit = PrepareImageListEdit(std::span(&Request, 1));
			PNG_CHECK(Images.AcquireNativeView(TDpi(96)).GetHandle() == Native && Images.GetImages() == Original && F.Action.GetImageIndex() == 0 &&
				Node.GetImageIndex() == 0 && Node.GetSelectedImageIndex() == 1 && List.GetItems().Get(0).ImageIndex == 0);
			Edit.Apply();
			PNG_CHECK(Edit.WasPublished());
			Completed = true;
		}
		PNG_CHECK(Completed);
		PNG_CHECK(Images.GetImages() == Request.Value.Images && F.Action.GetImageIndex() == 1 && F.Toolbar.GetItem(0).GetLocalImageIndex() == 2 &&
			Node.GetImageIndex() == 1 && Node.GetSelectedImageIndex() == 2 && List.GetItems().Get(0).ImageIndex == 1);
		Bindings();
		PNG_CHECK(F.Button(0).iBitmap == 1);
		LVITEMW Row{};
		Row.mask = LVIF_IMAGE;
		Row.iItem = 0;
		PNG_CHECK(NativeSendMessage(ListWindow, LVM_GETITEMW, 0, reinterpret_cast<LPARAM>(&Row)) && Row.iImage == 1);
		const auto NodeHandle = reinterpret_cast<HTREEITEM>(NativeSendMessage(TreeWindow, TVM_GETNEXTITEM, TVGN_ROOT, 0));
		TVITEMW Item{};
		Item.hItem = NodeHandle;
		Item.mask = TVIF_IMAGE | TVIF_SELECTEDIMAGE;
		PNG_CHECK(NativeSendMessage(TreeWindow, TVM_GETITEMW, 0, reinterpret_cast<LPARAM>(&Item)) && Item.iImage == 1 && Item.iSelectedImage == 2);
		auto Restore = PrepareImageListEdit(std::array{ TImageListEditRequest{ TComponentRef<TImageList>(Images),
			{ Images.GetSourceSize(), Images.GetDisplaySize(), Images.GetColorDepth(), Original, { 2, 0, 1 } } } });
		Restore.Apply();
		PNG_CHECK(Restore.WasPublished());
		Bindings();
		PNG_CHECK(F.Action.GetImageIndex() == 0 && Node.GetImageIndex() == 0 && Node.GetSelectedImageIndex() == 1 &&
			List.GetItems().Get(0).ImageIndex == 0 && F.Toolbar.GetItem(0).GetLocalImageIndex() == 1);
		auto Stale = PrepareImageListEdit(std::span(&Request, 1));
		List.SetItems(TListItemCollection(std::array{ TListViewItem{ "row", L"Updated row", "", 0 } }));
		PNG_CHECK(!Stale.IsCurrent() &&
			Throws<std::logic_error>(
				[&]
				{
					Stale.Apply();
				}) &&
			!Stale.WasPublished() && Images.GetImages() == Original && F.Action.GetImageIndex() == 0);
		auto& Other = F.Form->Create<TImageList>();
		Other.SetImages(Original);
		auto Late = PrepareImageListEdit(std::span(&Request, 1));
		List.SetLargeImages(TComponentRef<TImageList>(Other));
		PNG_CHECK(!Late.IsCurrent() &&
			Throws<std::logic_error>(
				[&]
				{
					Late.Apply();
				}) &&
			!Late.WasPublished());
		PNG_CHECK(Throws<std::invalid_argument>(
			[&]
			{
				PrepareImageListEdit(std::span(&Request, 1));
			}));
		auto Together = PrepareImageListEdit(std::array{ Request, TImageListEditRequest{ TComponentRef<TImageList>(Other), Request.Value } });
		Together.Apply();
		PNG_CHECK(Together.WasPublished() && List.GetItems().Get(0).ImageIndex == 1 && Other.GetImages() == Request.Value.Images);
		auto RestoreBoth =
			PrepareImageListEdit(std::array{ TImageListEditRequest{ TComponentRef<TImageList>(Images),
												 { Images.GetSourceSize(), Images.GetDisplaySize(), Images.GetColorDepth(), Original, { 2, 0, 1 } } },
				TImageListEditRequest{ TComponentRef<TImageList>(Other),
					{ Other.GetSourceSize(), Other.GetDisplaySize(), Other.GetColorDepth(), Original, { 2, 0, 1 } } } });
		RestoreBoth.Apply();
		PNG_CHECK(RestoreBoth.WasPublished() && List.GetItems().Get(0).ImageIndex == 0);
		List.SetLargeImages(TComponentRef<TImageList>(Images));
		F.Form->Erase(Other);
		auto Noop = PrepareImageListEdit(std::array{ TImageListEditRequest{ TComponentRef<TImageList>(Images),
			{ Images.GetSourceSize(), Images.GetDisplaySize(), Images.GetColorDepth(), Original, { 0, 1, 2 } } } });
		PNG_CHECK(!Noop.HasChanges());
		Noop.Apply();
		PNG_CHECK(!Noop.WasPublished());
		{
			int ExtraIndex = 0;
			bool Coherent = false, Throw = true;
			unsigned Completions = 0;
			const TImageRemapParticipant Participant{ TComponentRef<TComponent>(*F.Form),
				[&](std::span<const TImageListEditRequest> R) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					const auto& Edit = R.front();
					const auto Next =
						ExtraIndex < 0 ? std::optional<std::size_t>{} : Edit.Value.OriginalToFinal.at(static_cast<std::size_t>(ExtraIndex));
					return std::make_unique<TImageRemapAudit>(Images, F.Action, Node, List, ExtraIndex, Coherent, Throw, Completions,
						Next ? static_cast<int>(*Next) : -1, Edit.Value.Images.GetCount());
				} };
			const TImageRemapParticipant Refusing{ TComponentRef<TComponent>(*F.Form),
				[](std::span<const TImageListEditRequest>) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					throw std::runtime_error("Image remap participant preparation");
				} };
			PNG_CHECK(Throws<std::runtime_error>(
						  [&]
						  {
							  PrepareImageListEdit(std::span(&Request, 1), std::span(&Refusing, 1));
						  }) &&
				Images.GetImages() == Original && F.Action.GetImageIndex() == 0 && ExtraIndex == 0);
			auto Outdated = PrepareImageListEdit(std::span(&Request, 1), std::span(&Participant, 1));
			ExtraIndex = 9;
			PNG_CHECK(!Outdated.IsCurrent() &&
				Throws<std::logic_error>(
					[&]
					{
						Outdated.Apply();
					}) &&
				!Outdated.WasPublished());
			ExtraIndex = 0;
			auto Edit = PrepareImageListEdit(std::span(&Request, 1), std::span(&Participant, 1));
			PNG_CHECK(Throws<std::runtime_error>(
						  [&]
						  {
							  Edit.Apply();
						  }) &&
				Edit.WasPublished() && Coherent && ExtraIndex == 1 && Completions == 1);
			PNG_CHECK(Throws<std::logic_error>(
						  [&]
						  {
							  Edit.Apply();
						  }) &&
				Completions == 1 && Images.GetImages() == Request.Value.Images);
			Throw = false;
			Coherent = false;
			const TImageListEditRequest Back{ TComponentRef<TImageList>(Images),
				{ Images.GetSourceSize(), Images.GetDisplaySize(), Images.GetColorDepth(), Original, { 2, 0, 1 } } };
			auto Again = PrepareImageListEdit(std::span(&Back, 1), std::span(&Participant, 1));
			Again.Apply();
			PNG_CHECK(Again.WasPublished() && Coherent && ExtraIndex == 0 && Completions == 2 && Images.GetImages() == Original);
			std::printf(
				"PREPARED_IMAGE_REMAP_PARTICIPANT atomic_model_observed=1 prepublication_refusal=1 stale=1 published_failure=1 single_use=1\n");
		}
		for (const auto& Mapping : { std::vector<std::optional<std::size_t>>{ 0, 0, 1 }, std::vector<std::optional<std::size_t>>{ 0, 1, 3 },
				 std::vector<std::optional<std::size_t>>{ 0, 1 } })
		{
			const TImageListEditRequest Invalid{ TComponentRef<TImageList>(Images),
				{ Images.GetSourceSize(), Images.GetDisplaySize(), Images.GetColorDepth(), Original, Mapping } };
			PNG_CHECK(Throws<std::invalid_argument>(
						  [&]
						  {
							  PrepareImageListEdit(std::span(&Invalid, 1));
						  }) &&
				Images.GetImages() == Original);
		}
		{
			auto Clear = PrepareImageListEdit(std::array{ TImageListEditRequest{ TComponentRef<TImageList>(Images),
				{ Images.GetSourceSize(), Images.GetDisplaySize(), Images.GetColorDepth(), TImageCollection{},
					{ std::nullopt, std::nullopt, std::nullopt } } } });
			Clear.Apply();
			PNG_CHECK(Clear.WasPublished() && Images.GetCount() == 0 && F.Action.GetImageIndex() == -1 &&
				F.Toolbar.GetItem(0).GetLocalImageIndex() == -1 && !Node.GetImageIndex() && !Node.GetSelectedImageIndex() &&
				!List.GetItems().Get(0).ImageIndex);
			Bindings();
			PNG_CHECK(F.Button(0).iBitmap == I_IMAGENONE);
			LVITEMW Cleared{};
			Cleared.mask = LVIF_IMAGE;
			Cleared.iItem = 0;
			PNG_CHECK(NativeSendMessage(ListWindow, LVM_GETITEMW, 0, reinterpret_cast<LPARAM>(&Cleared)) && Cleared.iImage == I_IMAGENONE);
			auto Refill = PrepareImageListEdit(std::array{ TImageListEditRequest{
				TComponentRef<TImageList>(Images), { Images.GetSourceSize(), Images.GetDisplaySize(), Images.GetColorDepth(), Original, {} } } });
			Refill.Apply();
			PNG_CHECK(Refill.WasPublished() && F.Action.GetImageIndex() == -1 && !Node.GetImageIndex() && !List.GetItems().Get(0).ImageIndex);
			F.Action.SetImageIndex(0);
			Node.SetImageIndex(0);
			Node.SetSelectedImageIndex(1);
			std::printf("PREPARED_IMAGE_REMAP_REMOVAL configured_indices_none=1 native_indices_none=1 added_entries_do_not_restore_indices=1\n");
		}
		List.SetItems(TListItemCollection(std::array{ TListViewItem{ "row", L"Image", "", 0 } }));
		F.Toolbar.GetItem(0).SetLocalImageIndex(-1);
	}
	const auto FirstView = Images.AcquireNativeView(TDpi(96));
	const auto First = FirstView.GetHandle();
	Images.Move(0, 2);
	PNG_CHECK(Images.GetCount() == 3 && Images.AcquireNativeView(TDpi(96)).GetHandle() != First);
	Bindings();
	ImageGateNativePixels(Images, 2, "mixed-duplicate-swap");
	ImageGateNativePixels(Images, 0, "mixed-other-png");
	Images.ReplacePng(1, PngBytes(PngFixtures::Rgba));
	Bindings();
	ImageGateNativePixels(Images, 1, "mixed-duplicate-replace");
	Images.Remove(2);
	PNG_CHECK(Images.GetCount() == 2);
	Bindings();
	ImageGateNativePixels(Images, 0, "duplicate-remove");
	Node.SetSelectedImageIndex(1);
	PNG_CHECK(Throws<std::out_of_range>(
		[&]
		{
			Images.Remove(1);
		}));
	Node.SetSelectedImageIndex(0);
	List.SetData(List.GetColumns(), TListItemCollection(std::array{ TListViewItem{ "row", L"Image", "", 1 } }), TListGroupCollection{});
	PNG_CHECK(Throws<std::out_of_range>(
		[&]
		{
			Images.Remove(1);
		}));
	List.SetData(List.GetColumns(), TListItemCollection(std::array{ TListViewItem{ "row", L"Image", "", 0 } }), TListGroupCollection{});
	F.Action.ImageIndex = 1;
	PNG_CHECK(Throws<std::out_of_range>(
		[&]
		{
			Images.Remove(1);
		}));
	F.Action.ImageIndex = 0;
	Images.Remove(1);
	Bindings();
	const auto StableView = Images.AcquireNativeView(TDpi(96));
	const auto Stable = StableView.GetHandle();
	const auto Saved = Images.GetImages();
	Access::Fail(Detail::TBarFault::ImageCreate);
	PNG_CHECK(NativeImageRefused(
		[&]
		{
			Images.ReplacePng(0, PngBytes(PngFixtures::Transparent));
		}));
	PNG_CHECK(Images.AcquireNativeView(TDpi(96)).GetHandle() == Stable && Images.GetImages() == Saved);
	Bindings();
	TImageGateActor Actor;
	Actor.Images = TComponentRef<TImageList>(Images);
	Actor.Owner = TComponentRef<TForm>(*F.Form);
	Actor.Attach(Tree);
	{
		const auto Prior = ImageAccess::InstalledOwnership(Tree);
		const auto BeforeSends = Actor.ImageSends, BeforeForwards = Actor.ImageForwards;
		Actor.Mode = TImageGateActor::TMode::ConsumeNested;
		Images.ReplacePng(0, PngBytes(PngFixtures::Rgba));
		if (Actor.Error)
			std::rethrow_exception(Actor.Error);
		const auto Consumed = ImageAccess::InstalledOwnership(Tree);
		const auto Current = Images.AcquireNativeView(TDpi(96));
		PNG_CHECK(Actor.Calls == 1 && Actor.ImageSends == BeforeSends + 1 && Actor.ImageForwards == BeforeForwards);
		PNG_CHECK(Consumed[0] != Consumed[1] && Consumed[1] == Prior[1] && Consumed[2] == Prior[2] && Consumed[3] == Current.GetHandle() &&
			reinterpret_cast<HIMAGELIST>(NativeSendMessage(TreeWindow, TVM_GETIMAGELIST, TVSIL_NORMAL, 0)) == Prior[2]);
		PNG_CHECK(Images.GetImages() == OnePng(PngBytes(PngFixtures::Transparent)) && !F.App.GetLastException() && !F.App.GetLastDeferredFailure());
		Images.ReplacePng(0, PngBytes(PngFixtures::Ancillary));
		const auto Installed = ImageAccess::InstalledOwnership(Tree);
		PNG_CHECK(Actor.ImageSends == BeforeSends + 2 && Actor.ImageForwards == BeforeForwards + 1 && Installed[0] == Installed[1] &&
			Installed[2] == Installed[3] && Images.GetImages() == Saved);
		Bindings();
		Actor.Calls = 0;
		std::printf(
			"PNG_MANAGED_MESSAGE_CONSUMED prior_installed=1 current_latest=1 errors=0 nested_sends=0 return_repair_sends=0 next_authored_sends=1 next_installed_current=1 cleanup_gate=PNG_GATE_L1\n");
	}
	{
		Actor.Mode = TImageGateActor::TMode::Nested;
		const auto BeforeSends = Actor.ImageSends, BeforeForwards = Actor.ImageForwards;
		auto Edit = PrepareImageListEdit(std::array{ TImageListEditRequest{ TComponentRef<TImageList>(Images),
			{ Images.GetSourceSize(), Images.GetDisplaySize(), Images.GetColorDepth(), OnePng(PngBytes(PngFixtures::Rgba)), { 0 } } } });
		Edit.Apply();
		if (Actor.Error)
			std::rethrow_exception(Actor.Error);
		PNG_CHECK(Edit.WasPublished() && Actor.Calls == 1 && Images.GetImages() == OnePng(PngBytes(PngFixtures::Transparent)));
		PNG_CHECK(Actor.ImageSends == BeforeSends + 1 && Actor.ImageForwards == BeforeForwards + 1);
		Bindings();
		Images.SetImages(Saved);
		Actor.Calls = 0;
		std::printf("PREPARED_IMAGE_REMAP_REENTRY published=1 newer_source_preserved=1 native_bindings_current=1\n");
	}
	Actor.Mode = TImageGateActor::TMode::Nested;
	Images.ReplacePng(0, PngBytes(PngFixtures::Rgba));
	// The previous retained slot has ancillary bytes, so the outer replacement is real.
	if (Actor.Error)
		std::rethrow_exception(Actor.Error);
	PNG_CHECK(Actor.Calls == 1 && !F.App.GetLastException());
	Bindings();
	ImageGateNativePixels(Images, 0, "newer-nested", true);
	const auto ListTooltip = reinterpret_cast<HWND>(NativeSendMessage(ListWindow, LVM_GETTOOLTIPS, 0, 0));
	PNG_CHECK(ListTooltip && IsWindow(ListTooltip));
	Actor.Mode = TImageGateActor::TMode::EraseClient;
	Actor.Client = TComponentRef<TListView>(List);
	Images.ReplacePng(0, PngBytes(PngFixtures::Ancillary));
	if (Actor.Error)
		std::rethrow_exception(Actor.Error);
	PNG_CHECK(Actor.Calls == 2 && !Actor.Client && !IsWindow(ListWindow) && !IsWindow(ListTooltip));
	Actor.Mode = TImageGateActor::TMode::Failure;
	bool ExactFailure = false;
	Tree.BeginUpdate();
	Images.ReplacePng(0, PngBytes(PngFixtures::Rgba));
	PNG_CHECK(!Tree.HandleAllocated() && !F.App.GetLastException());
	try
	{
		Tree.EndUpdate();
	}
	catch (const std::runtime_error& E)
	{
		ExactFailure = std::string_view(E.what()) == "Native tree image owner differs.";
		std::printf("PNG_GATE_FIRST_FAILURE %s\n", E.what());
	}
	PNG_CHECK(ExactFailure &&
		Throws<std::logic_error>(
			[&]
			{
				Tree.EndUpdate();
			}) &&
		Actor.Calls == 3 && !Tree.HandleAllocated() && !F.App.GetLastException());
	PNG_CHECK(Images.GetImages() == OnePng(PngBytes(PngFixtures::Rgba)));
	PNG_CHECK(reinterpret_cast<HIMAGELIST>(NativeSendMessage(BarWindow, TB_GETIMAGELIST, 0, 0)) == Images.AcquireNativeView(TDpi(96)).GetHandle());
	Tree.Realize();
	PNG_CHECK(Tree.HandleAllocated());
	PNG_CHECK(reinterpret_cast<HIMAGELIST>(NativeSendMessage(Tree.GetHandle(), TVM_GETIMAGELIST, TVSIL_NORMAL, 0)) ==
		Images.AcquireNativeView(TDpi(96)).GetHandle());
	{
		Actor.Attach(Tree);
		Actor.Mode = TImageGateActor::TMode::Failure;
		Tree.BeginUpdate();
		auto Edit = PrepareImageListEdit(std::array{ TImageListEditRequest{ TComponentRef<TImageList>(Images),
			{ Images.GetSourceSize(), Images.GetDisplaySize(), Images.GetColorDepth(), OnePng(PngBytes(PngFixtures::Transparent)), { 0 } } } });
		Edit.Apply();
		bool Deferred = false;
		try
		{
			Tree.EndUpdate();
		}
		catch (const std::runtime_error& E)
		{
			Deferred = std::string_view(E.what()) == "Native tree image owner differs.";
		}
		PNG_CHECK(Edit.WasPublished() && Deferred && !Tree.HandleAllocated() && Actor.Calls == 4 && !F.App.GetLastException() &&
			Images.GetImages() == OnePng(PngBytes(PngFixtures::Transparent)) && F.Action.GetImageIndex() == 0 && Node.GetImageIndex() == 0);
		Tree.Realize();
		PNG_CHECK(Tree.HandleAllocated());
		PNG_CHECK(reinterpret_cast<HIMAGELIST>(NativeSendMessage(Tree.GetHandle(), TVM_GETIMAGELIST, TVSIL_NORMAL, 0)) ==
			Images.AcquireNativeView(TDpi(96)).GetHandle());
		std::printf("PREPARED_IMAGE_REMAP_NATIVE_FAILURE published=1 model_preserved=1 first_error=1 retired=1 explicit_refresh=1\n");
	}
	const TComponentRef<TImageList> Retired(Images);
	F.Form->Erase(Images);
	PNG_CHECK(!Retired && !Tree.GetImages() && !F.Toolbar.GetImages());
	PNG_CHECK(
		NativeSendMessage(Tree.GetHandle(), TVM_GETIMAGELIST, TVSIL_NORMAL, 0) == 0 && NativeSendMessage(BarWindow, TB_GETIMAGELIST, 0, 0) == 0);
	F.Form->ReleaseHandle();
	const auto Endpoints = Detail::TFormTestAccess::Counts(*F.Form);
	PNG_CHECK(Endpoints.Endpoints == 0 && Endpoints.ModalFrames == 0 && Endpoints.EnableLeases == 0);
	std::printf(
		"PNG_GATE_BORROWERS slots=small+normal tree=ordinary+selected toolbar=1 range_refusals=3 newer_nested=1 disposed_client=1 first_failure_retired=1 explicit_refresh=1 disposed_source=1\n");
}

void ImageGateData()
{
	TUiContext Ui;
	auto Images = MakeComponent<TImageList>(TConstructionContext(Ui));
	PNG_CHECK(Images->AddPng(PngBytes(PngFixtures::Rgba)) == 0);
	PNG_CHECK(Images->GetImages() == OnePng(PngBytes(PngFixtures::Rgba)));
	ImageGateReject(*Images);
	ImageGateNativePixels(*Images, 0, "initial-png");
	Images->SetImages(OnePng(PngBytes(PngFixtures::Transparent)));
	ImageGateNativePixels(*Images, 0, "all-transparent", true);
	Images->SetImages({});
	TImageList::StaticClass()
		.PrepareEdit(*Images,
			std::array{ TPropertyAssignment{ "SourceWidth", std::int64_t{ 4 } }, TPropertyAssignment{ "SourceHeight", std::int64_t{ 3 } },
				TPropertyAssignment{ "DisplayWidth", std::int64_t{ 4 } }, TPropertyAssignment{ "DisplayHeight", std::int64_t{ 3 } },
				TPropertyAssignment{ "ColorDepth", std::int64_t{ 24 } } })
		.Apply();
	PNG_CHECK(Images->AddPng(PngBytes(PngFixtures::RgbRectangle)) == 0);
	const auto View = Images->AcquireNativeView(TDpi(96));
	IMAGEINFO Info{};
	PNG_CHECK(ImageList_GetImageInfo(View.GetHandle(), 0, &Info));
	BITMAP B{};
	PNG_CHECK(GetObjectW(Info.hbmImage, sizeof(B), &B) == sizeof(B));
	PNG_CHECK(B.bmBitsPixel == 24);
	TImageGateRender Output({ 4, 3 });
	std::fill_n(Output.Pixels, 12, 0xff000000);
	PNG_CHECK(ImageList_DrawEx(Images->AcquireNativeView(TDpi(96)).GetHandle(), 0, Output.Dc, 0, 0, 4, 3, CLR_NONE, CLR_NONE, ILD_TRANSPARENT));
	PNG_CHECK(GdiFlush());
	for (unsigned Y = 0; Y < 3; ++Y)
		for (unsigned X = 0; X < 4; ++X)
		{
			const auto Raw = RawPngPixel(X, Y);
			PNG_CHECK((Output.Pixels[Y * 4 + X] & 0xffffff) == ((Raw[0] << 16) | (Raw[1] << 8) | Raw[2]));
		}
	PNG_CHECK(Images->GetImages() == OnePng(PngBytes(PngFixtures::RgbRectangle), { 4, 3 }));
	Images->Remove(0);
	TImageList::StaticClass()
		.PrepareEdit(*Images,
			std::array{ TPropertyAssignment{ "SourceWidth", std::int64_t{ 16 } }, TPropertyAssignment{ "SourceHeight", std::int64_t{ 16 } },
				TPropertyAssignment{ "DisplayWidth", std::int64_t{ 16 } }, TPropertyAssignment{ "DisplayHeight", std::int64_t{ 16 } },
				TPropertyAssignment{ "ColorDepth", std::int64_t{ 16 } } })
		.Apply();
	PNG_CHECK(Images->AddPng(PngBytes(PngFixtures::Rgba)) == 0);
	PNG_CHECK(Images->GetImages() == OnePng(PngBytes(PngFixtures::Rgba)));
	std::printf("PNG_GATE_PROFILE empty_mutation=1 rgb24_native_exact=1 color16_source_retained=1\n");
}

void ImageGateLowerDepth()
{
	TUiContext Ui;
	for (const auto Depth : { TImageColorDepth::Color16, TImageColorDepth::Color24 })
	{
		auto Images = MakeComponent<TImageList>(TConstructionContext(Ui), (TPixelSize{ 16, 16 }), Depth);
		PNG_CHECK(Images->AddPng(PngBytes(PngFixtures::Rgba)) == 0);
		PNG_CHECK(Images->GetImages() == OnePng(PngBytes(PngFixtures::Rgba)));
		const auto View = Images->AcquireNativeView(TDpi(96));
		IMAGEINFO Info{};
		PNG_CHECK(ImageList_GetImageInfo(View.GetHandle(), 0, &Info));
		BITMAP Object{};
		PNG_CHECK(GetObjectW(Info.hbmImage, sizeof(Object), &Object) == sizeof(Object));
		PNG_CHECK(Object.bmBitsPixel == (Depth == TImageColorDepth::Color16 ? 16u : 24u));
		TImageGateRender Output({ 16, 16 });
		for (const auto Background : { 0x00173b65u, 0x00d19f47u })
		{
			std::fill_n(Output.Pixels, 256, Background);
			PNG_CHECK(ImageList_Draw(Images->AcquireNativeView(TDpi(96)).GetHandle(), 0, Output.Dc, 0, 0, ILD_NORMAL));
			PNG_CHECK(GdiFlush());
			for (unsigned Y = 0; Y < 16; ++Y)
				for (unsigned X = 0; X < 16; ++X)
				{
					const auto Raw = RawPngPixel(X, Y);
					unsigned Expected = Background;
					if (Raw[3] >= 128)
					{
						Expected = 0;
						for (unsigned C = 0; C < 3; ++C)
						{
							auto Value = Raw[2 - C];
							if (Depth == TImageColorDepth::Color16)
							{
								Value >>= 3;
								Value = (Value << 3) | (Value >> 2);
							}
							Expected |= Value << (C * 8);
						}
					}
					const auto Actual = Output.Pixels[Y * 16 + X] & 0xffffffu;
					if (Actual != Expected)
						std::fprintf(stderr, "PNG_LOWER_DEPTH_PIXEL depth=%u x=%u y=%u alpha=%u background=%06x actual=%06lx expected=%06x\n",
							Object.bmBitsPixel, X, Y, Raw[3], Background, Actual, Expected);
					PNG_CHECK(Actual == Expected);
				}
		}
	}
	std::printf("7T_PNG_LOWER_DEPTH threshold=128 depths=16,24 source_bytes=exact native_pixels=exact\n");
}

#include "native_image_capability.inc"

void ImageGateResourceReport(unsigned Cycle, const Detail::TImageResourceCounts& Before, const Detail::TBarCounts& BarsBefore,
	const Detail::TDesignMenuCounts& GraphicsBefore, const Detail::TCommandCounts& CommandsBefore, bool RequireBalanced)
{
	const auto After = ImageAccess::Counts();
	const auto BarsAfter = Access::Counts();
	bool Balanced = true;
	constexpr std::array<const char*, 11> Names{ "com", "factory", "stream", "decoder", "frame", "dib", "mask", "registry", "dc", "icon",
		"source_bitmap" };
	for (unsigned I = 0; I < Before.Resources.size(); ++I)
	{
		const auto Made = After.Resources[I].Created - Before.Resources[I].Created;
		const auto Released = After.Resources[I].Released - Before.Resources[I].Released;
		Balanced = Balanced && Made == Released;
		std::printf("PNG_GATE_RESOURCE cycle=%u name=%s created=%llu released=%llu\n", Cycle, Names[I], static_cast<unsigned long long>(Made),
			static_cast<unsigned long long>(Released));
	}
	const auto Made = BarsAfter.ImagesCreated - BarsBefore.ImagesCreated, Released = BarsAfter.ImagesDestroyed - BarsBefore.ImagesDestroyed;
	const auto Graphics = Detail::TDesignTestAccess::MenuCounts();
	const auto Commands = Detail::TCommandTestAccess::Counts();
	const auto Fonts = Graphics.FontsCreated - GraphicsBefore.FontsCreated, FontReleases = Graphics.FontsDestroyed - GraphicsBefore.FontsDestroyed;
	const auto Themes = Graphics.ThemesOpened - GraphicsBefore.ThemesOpened, ThemeReleases = Graphics.ThemesClosed - GraphicsBefore.ThemesClosed;
	const auto Menus = Commands.MenusCreated - CommandsBefore.MenusCreated, MenuReleases = Commands.MenusDestroyed - CommandsBefore.MenusDestroyed;
	const auto Tables = Commands.TablesCreated - CommandsBefore.TablesCreated,
			   TableReleases = Commands.TablesDestroyed - CommandsBefore.TablesDestroyed;
	Balanced = Balanced && Made == Released && ImageGateDibsCreated == ImageGateDibsReleased && ImageGateDcsCreated == ImageGateDcsReleased &&
		Fonts == FontReleases && Themes == ThemeReleases && Menus == MenuReleases && Tables == TableReleases &&
		ImageGateObserversAttached == ImageGateObserversDetached;
	std::printf("PNG_GATE_L1 cycle=%u images=%llu/%llu gate_dibs=%u/%u gate_dcs=%u/%u observers=%u/%u balanced=%d\n", Cycle,
		static_cast<unsigned long long>(Made), static_cast<unsigned long long>(Released), ImageGateDibsCreated, ImageGateDibsReleased,
		ImageGateDcsCreated, ImageGateDcsReleased, ImageGateObserversAttached, ImageGateObserversDetached, Balanced);
	std::printf("PNG_GATE_EXISTING_RESOURCES cycle=%u fonts=%llu/%llu themes=%llu/%llu menus=%llu/%llu tables=%llu/%llu\n", Cycle,
		static_cast<unsigned long long>(Fonts), static_cast<unsigned long long>(FontReleases), static_cast<unsigned long long>(Themes),
		static_cast<unsigned long long>(ThemeReleases), static_cast<unsigned long long>(Menus), static_cast<unsigned long long>(MenuReleases),
		static_cast<unsigned long long>(Tables), static_cast<unsigned long long>(TableReleases));
	if (RequireBalanced)
		PNG_CHECK(Balanced);
}

void ImagePngGate()
{
	TFixtureGroups::ReleaseAll();
	for (unsigned Cycle = 1; Cycle <= 2; ++Cycle)
	{
		const auto Before = TImageGateInventory::Take("before-complete-fixture");
		const auto Resources = ImageAccess::Counts();
		const auto Bars = Access::Counts();
		const auto Graphics = Detail::TDesignTestAccess::MenuCounts();
		const auto Commands = Detail::TCommandTestAccess::Counts();
		try
		{
			Run("native AND/XOR image capability",
				[]
				{
					NativeImageCapability();
				});
			Run("strict PNG compressed streams and Adam7 pixels",
				[]
				{
					ImageGateCompressed();
				});
			Run("PNG WIC and exact ancillary decode",
				[]
				{
					ImageGateDecode();
				});
			Run("PNG validation profile and native pixels",
				[]
				{
					ImageGateData();
					ImageGateLowerDepth();
				});
			Run("PNG leased borrowers mixed structure and reentrancy",
				[]
				{
					ImageGateBorrowers();
				});
		}
		catch (...)
		{
			TFixtureGroups::ReleaseAll();
			ImageGateResourceReport(Cycle, Resources, Bars, Graphics, Commands, false);
			TImageGateInventory::Take("first-failure-cleanup");
			throw;
		}
		TFixtureGroups::ReleaseAll();
		const auto After = TImageGateInventory::Take("after-complete-fixture");
		ImageGateResourceReport(Cycle, Resources, Bars, Graphics, Commands, true);
		const bool Equal = Before.Gdi == After.Gdi && Before.User == After.User && Before.Windows == After.Windows;
		std::printf("PNG_GATE_L2 cycle=%u gdi=%lu/%lu user=%lu/%lu windows=%zu/%zu inventory_equal=%d\n", Cycle, Before.Gdi, After.Gdi, Before.User,
			After.User, Before.Windows.size(), After.Windows.size(), Equal);
		if (Cycle == 2)
			PNG_CHECK(Equal);
	}
}

#undef PNG_CHECK
