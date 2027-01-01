struct TNativeThemeFixtureTag
{
};

void NativeThemeResources()
{
	using namespace Detail;
	TNativeFixtureLease<TNativeThemeFixtureTag> Fixture;
	auto& Form = *Fixture.Host();
	RealizeHost(Form, TDesktopPolicy::Hidden);
	const auto Window = Form.GetHandle();
	const TDpi Dpi(GetDpiForWindow(Window));
	const auto Environment = ReadNativeThemeEnvironment();
	HIGHCONTRASTW Contrast{};
	Contrast.cbSize = sizeof(Contrast);
	CHECK(SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(Contrast), &Contrast, 0));
	CHECK(Environment.Enabled == (!(Contrast.dwFlags & HCF_HIGHCONTRASTON) && IsThemeActive() && IsAppThemed()));
	const auto Before = NativeThemeCounts();
	{
		TNativeThemePool Classic(TNativeThemeEnvironment{ false });
		CHECK(!Classic.Prepare(Dpi, L"BUTTON"));
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				Classic.Prepare(Dpi, L"");
			}));
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				Classic.Prepare(Dpi, std::wstring_view(L"BUTTON\0BAD", 10));
			}));
		TNativeThemePool Pool(Environment);
		bool Refused = false;
		std::thread Other(
			[&]
			{
				Refused = Throws<std::logic_error>(
					[&]
					{
						Pool.Prepare(Dpi, L"BUTTON");
					});
			});
		Other.join();
		CHECK(Refused);
		const auto First = Pool.Prepare(Dpi, L"BUTTON");
		CHECK(static_cast<bool>(First) == Environment.Enabled);
		if (First)
		{
			CHECK(First->GetDpi() == Dpi && First->GetClass() == L"BUTTON" && First->GetEpoch() == 1 && First->IsCurrent());
			CHECK(First == Pool.Prepare(Dpi, L"BUTTON"));
			CHECK(IsThemePartDefined(First->GetHandle(), BP_PUSHBUTTON, 0));
			First->RequirePart(BP_PUSHBUTTON);
			CHECK(!First->DefinesPart(INT_MAX));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					First->RequirePart(INT_MAX);
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					First->RequirePart(0);
				}));
			Pool.UpdateEnvironment(Environment);
			CHECK(Pool.GetEpoch() == 2 && !First->IsCurrent());
			CHECK(First->GetHandle());
			CHECK(Throws<std::logic_error>(
				[&]
				{
					First->RequirePart(BP_PUSHBUTTON);
				}));
			const auto Next = Pool.Prepare(Dpi, L"BUTTON");
			CHECK(Next && Next != First && Next->IsCurrent() && Next->GetEpoch() == 2);
		}
	}
	TNativeThemeLease Retained;
	{
		TNativeThemePool Pool(Environment);
		Retained = Pool.Prepare(Dpi, L"BUTTON");
	}
	if (Retained)
		CHECK(Retained->IsCurrent() && Retained->GetHandle());
	Retained.reset();
	const auto After = NativeThemeCounts();
	CHECK(After.Opened - Before.Opened == After.Closed - Before.Closed);

	CHECK(!Fixture.App().GetLastException());
	std::printf("NATIVE_THEME_RESOURCES actual_dpi=%u actual_themed=%d classic_policy=1 themed_resource_cases=%s null_window=1 balanced=1\n",
		Dpi.GetValue(), Environment.Enabled, Environment.Enabled ? "exercised" : "unavailable");
}
