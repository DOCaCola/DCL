void NativeColorProjection()
{
	using namespace Detail;
	constexpr std::array Roles{ TSystemColor::Window, TSystemColor::WindowText, TSystemColor::ControlFace, TSystemColor::ControlText,
		TSystemColor::Highlight, TSystemColor::HighlightText, TSystemColor::GrayText, TSystemColor::InfoBackground, TSystemColor::InfoText,
		TSystemColor::HotText, TSystemColor::Shadow, TSystemColor::Light };
	constexpr std::array Indices{ COLOR_WINDOW, COLOR_WINDOWTEXT, COLOR_BTNFACE, COLOR_BTNTEXT, COLOR_HIGHLIGHT, COLOR_HIGHLIGHTTEXT, COLOR_GRAYTEXT,
		COLOR_INFOBK, COLOR_INFOTEXT, COLOR_HOTLIGHT, COLOR_3DSHADOW, COLOR_3DHIGHLIGHT };
	const auto Actual = ReadNativeColorEnvironment();
	HIGHCONTRASTW Contrast{};
	Contrast.cbSize = sizeof(Contrast);
	CHECK(SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(Contrast), &Contrast, 0));
	CHECK(Actual.HighContrast == ((Contrast.dwFlags & HCF_HIGHCONTRASTON) != 0));
	TNativeColorEnvironment Ordinary;
	for (std::size_t I = 0; I < Roles.size(); ++I)
	{
		CHECK(NativeSystemColorIndex(Roles[I]) == Indices[I]);
		CHECK(Actual.Colors[I] == GetSysColor(Indices[I]));
		Ordinary.Colors[I] = RGB(11 + I, 61 + I, 121 + I);
	}
	for (std::size_t I = 0; I < Roles.size(); ++I)
	{
		const TColorValue Requested = Roles[I];
		const auto Projected = ProjectNativeColor(Requested, TSystemColor::WindowText, Ordinary);
		CHECK(Projected.Effective == Requested && Projected.Color == Ordinary.Colors[I] && !Projected.HighContrast);
	}
	const TColorValue Requested = TRgbColor{ 0x20, 0x40, 0x80 };
	const auto Rgb = ProjectNativeColor(Requested, TSystemColor::ControlFace, Ordinary);
	CHECK(Rgb.Effective == Requested && Rgb.Color == RGB(0x20, 0x40, 0x80));
	auto HighContrast = Ordinary;
	HighContrast.HighContrast = true;
	for (const auto Role : Roles)
		for (const auto& Value : std::array<TColorValue, 2>{ Requested, TSystemColor::HotText })
		{
			const auto Projected = ProjectNativeColor(Value, Role, HighContrast);
			CHECK(Projected.Effective == TColorValue{ Role } && Projected.Color == HighContrast.Colors[static_cast<unsigned>(Role)] &&
				Projected.HighContrast);
		}
	CHECK((Requested == TColorValue{ TRgbColor{ 0x20, 0x40, 0x80 } }));
	const auto SameBytes = Ordinary.Colors[static_cast<unsigned>(TSystemColor::ControlFace)];
	const TColorValue RgbToken = TRgbColor{ GetRValue(SameBytes), GetGValue(SameBytes), GetBValue(SameBytes) };
	CHECK(ProjectNativeColor(RgbToken, TSystemColor::ControlFace, Ordinary).Effective != TColorValue{ TSystemColor::ControlFace });
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			ProjectNativeColor(TParentColor{}, TSystemColor::Window, Ordinary);
		}));
	CHECK(Throws<std::invalid_argument>(
		[]
		{
			NativeSystemColorIndex(static_cast<TSystemColor>(999));
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			ProjectNativeColor(Requested, static_cast<TSystemColor>(999), Ordinary);
		}));
	const auto ActualProjection = ProjectNativeColor(Requested, TSystemColor::Window, Actual);
	CHECK(ActualProjection.Color == (Actual.HighContrast ? GetSysColor(COLOR_WINDOW) : RGB(0x20, 0x40, 0x80)));
	std::printf(
		"NATIVE_COLOR_PROJECTION roles=12 ordinary_tokens=1 rgb_order=1 high_contrast_semantics=12 authored_preserved=1 token_identity=1 actual_system=1\n");
}

void NativeColorResources()
{
	using namespace Detail;
	const auto Before = NativeColorCounts();
	TNativeColorEnvironment Environment;
	Environment.Colors.fill(RGB(13, 17, 19));
	{
		TNativeColorPool Pool(Environment);
		auto First = Pool.Prepare(TSystemColor::Window, TSystemColor::Window);
		CHECK(First == Pool.Prepare(TSystemColor::Window, TSystemColor::Window) && First->GetEpoch() == 1);
		LOGBRUSH Brush{};
		CHECK(GetObjectW(First->GetHandle(), sizeof(Brush), &Brush) == sizeof(Brush));
		CHECK(Brush.lbStyle == BS_SOLID && Brush.lbColor == RGB(13, 17, 19));
		bool Refused = false;
		std::thread Other(
			[&]
			{
				Refused = Throws<std::logic_error>(
					[&]
					{
						Pool.Prepare(TRgbColor{ 1, 2, 3 }, TSystemColor::Window);
					});
			});
		Other.join();
		CHECK(Refused);
		auto Updated = Environment;
		Updated.Colors.fill(RGB(23, 29, 31));
		Pool.UpdateEnvironment(Updated);
		const auto Next = Pool.Prepare(TSystemColor::Window, TSystemColor::Window);
		CHECK(Pool.GetEpoch() == 2 && Next != First && Next->GetEpoch() == 2 && First->GetProjection().Color == RGB(13, 17, 19) &&
			Next->GetProjection().Color == RGB(23, 29, 31));
		Updated.HighContrast = true;
		Pool.UpdateEnvironment(Updated);
		const auto Contrast = Pool.Prepare(TRgbColor{ 1, 2, 3 }, TSystemColor::WindowText);
		CHECK(Contrast->GetProjection().HighContrast && Contrast->GetProjection().Effective == TColorValue{ TSystemColor::WindowText });
	}
	TNativeColorLease Text, Background;
	{
		TNativeColorPool Pool(Environment);
		Text = Pool.Prepare(TRgbColor{ 37, 41, 43 }, TSystemColor::ControlText);
		Background = Pool.Prepare(TRgbColor{ 47, 53, 59 }, TSystemColor::ControlFace);
	}
	const auto Dc = CreateCompatibleDC(nullptr);
	CHECK(Dc);
	const auto OldText = GetTextColor(Dc), OldBackground = GetBkColor(Dc);
	const auto OldBrush = GetCurrentObject(Dc, OBJ_BRUSH), Handle = static_cast<HGDIOBJ>(Background->GetHandle());
	{
		TNativeColorDcState Selected(Dc, std::move(Text), std::move(Background));
		CHECK(!Text && !Background && GetTextColor(Dc) == RGB(37, 41, 43) && GetBkColor(Dc) == RGB(47, 53, 59));
		CHECK(SelectObject(Dc, Handle) != HGDI_ERROR);
		LOGBRUSH Brush{};
		CHECK(GetObjectW(Handle, sizeof(Brush), &Brush) == sizeof(Brush));
	}
	CHECK(GetTextColor(Dc) == OldText && GetBkColor(Dc) == OldBackground && GetCurrentObject(Dc, OBJ_BRUSH) == OldBrush);
	CHECK(DeleteDC(Dc));
	const auto After = NativeColorCounts();
	CHECK(After.Created - Before.Created == After.Destroyed - Before.Destroyed);

	std::printf("NATIVE_COLOR_RESOURCES shared=1 epochs=1 thread_refusal=1 lease_outlives_pool=1 hdc_restore=1 balanced=1\n");
}
