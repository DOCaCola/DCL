int PresentationInteger(const TRaw& Object, std::string_view Key)
{
	return GeometryInteger(Object, Key);
}

int ReadFontSize(const TRaw& Raw)
{
	auto Digits = NumericToken(Raw);
	const auto Invalid = [&]
	{
		Fail(E::InvalidValue, Raw.Path, "Font size in exact 1/64 point increments from 1 point");
	};
	const auto Epos = Digits.find_first_of("eE");
	int Exponent = 0;
	if (Epos != Digits.npos)
	{
		auto Begin = Digits.data() + Epos + 1;
		if (*Begin == '+')
			++Begin;
		if (std::from_chars(Begin, Digits.data() + Digits.size(), Exponent).ec != std::errc{})
			Invalid();
		Digits.resize(Epos);
	}
	const auto Dot = Digits.find('.');
	std::int64_t Power = Exponent;
	if (Dot != Digits.npos)
	{
		Power -= static_cast<std::int64_t>(Digits.size() - Dot - 1);
		Digits.erase(Dot, 1);
	}
	Digits.erase(0, Digits.find_first_not_of('0'));
	while (!Digits.empty() && Digits.back() == '0')
	{
		Digits.pop_back();
		++Power;
	}
	if (Digits.empty() || Digits.front() == '-' || Digits.size() > 14 || Power < -6 || Power > 7 ||
		static_cast<std::int64_t>(Digits.size()) + Power > 8)
		Invalid();
	std::int64_t Units = 0;
	std::from_chars(Digits.data(), Digits.data() + Digits.size(), Units);
	Units *= 64;
	while (Power > 0)
	{
		Units *= 10;
		--Power;
	}
	while (Power < 0)
	{
		if (Units % 10)
			Invalid();
		Units /= 10;
		++Power;
	}
	if (Units < 64 || Units > INT_MAX)
		Invalid();
	return static_cast<int>(Units);
}

TFontValue RawFont(const TRaw& Raw, const TFontValue& Base)
{
	if (Raw.Kind == RKind::String)
	{
		if (Raw.String == "Parent")
			return TParentFont{};
		if (Raw.String == "SystemMessage")
			return TSystemMessageFont{};
		Fail(E::InvalidValue, Raw.Path, "Parent or SystemMessage", Raw.String);
	}
	Fields(Raw, { "family", "pointSize", "weight", "italic", "underline", "strikeOut" });
	const auto* Inherited = std::get_if<TExplicitFont>(&Base);
	TExplicitFont Font = Inherited ? *Inherited : TExplicitFont{ L"", 0, 400 };
	if (!Inherited || Find(Raw, "family"))
	{
		const auto& Family = Required(Raw, "family");
		Kind(Family, RKind::String);
		Font.Family = DecodeUtf8(Family.String, Family.Path);
	}
	if (!Inherited || Find(Raw, "pointSize"))
		Font.PointSize64 = ReadFontSize(Required(Raw, "pointSize"));
	if (Find(Raw, "weight"))
		Font.Weight = PresentationInteger(Raw, "weight");
	if (Find(Raw, "italic"))
		Font.Italic = GridRecordBool(Raw, "italic");
	if (Find(Raw, "underline"))
		Font.Underline = GridRecordBool(Raw, "underline");
	if (Find(Raw, "strikeOut"))
		Font.StrikeOut = GridRecordBool(Raw, "strikeOut");
	try
	{
		Detail::ValidateFontValue(Font);
	}
	catch (const std::logic_error&)
	{
		Fail(E::InvalidValue, Raw.Path, "Valid explicit font");
	}
	return Font;
}

TColorValue RawColor(const TRaw& Raw)
{
	Kind(Raw, RKind::String);
	if (Raw.String == "Parent")
		return TParentColor{};
	for (unsigned I = 0; I <= static_cast<unsigned>(TSystemColor::Light); ++I)
	{
		const auto Color = static_cast<TSystemColor>(I);
		if (Raw.String == Detail::SystemColorName(Color))
			return Color;
	}
	unsigned Rgb = 0;
	if (Raw.String.size() == 7 && Raw.String.front() == '#')
	{
		const auto End = Raw.String.data() + 7;
		const auto Result = std::from_chars(Raw.String.data() + 1, End, Rgb, 16);
		if (Result.ec == std::errc{} && Result.ptr == End)
			return TRgbColor{ static_cast<std::uint8_t>(Rgb >> 16), static_cast<std::uint8_t>(Rgb >> 8), static_cast<std::uint8_t>(Rgb) };
	}
	Fail(E::InvalidValue, Raw.Path, "#RRGGBB, Parent or a system color name", Raw.String);
}

constexpr std::array PenStyles{ "Solid", "Dash", "Dot", "DashDot", "DashDotDot", "Clear", "InsideFrame" };
constexpr std::array PenModes{ "Black", "NotMerge", "MaskNotPen", "NotCopy", "MaskPenNot", "Not", "ExclusiveOr", "NotMask", "Mask", "NotExclusiveOr",
	"Nop", "MergeNotPen", "Copy", "MergePenNot", "Merge", "White" };
constexpr std::array BrushStyles{ "Solid", "Clear", "Horizontal", "Vertical", "FDiagonal", "BDiagonal", "Cross", "DiagCross" };

template<class T, std::size_t N>
void ReadEnum(const TRaw& Raw, std::string_view Key, T& Value, const std::array<const char*, N>& Names)
{
	if (const auto* Field = Find(Raw, Key))
	{
		Kind(*Field, RKind::String);
		const auto It = std::ranges::find(Names, Field->String);
		if (It == Names.end())
			Fail(E::InvalidValue, Field->Path, "Declared enumeration name", Field->String);
		Value = static_cast<T>(It - Names.begin());
	}
}

TPenValue RawPen(const TRaw& Raw, TPenValue V)
{
	Fields(Raw, { "color", "width", "style", "mode" });
	if (const auto* Color = Find(Raw, "color"))
		V.Color = RawColor(*Color);
	if (Find(Raw, "width"))
		V.Width = PresentationInteger(Raw, "width");
	ReadEnum(Raw, "style", V.Style, PenStyles);
	ReadEnum(Raw, "mode", V.Mode, PenModes);
	return V;
}

TBrushValue RawBrush(const TRaw& Raw, TBrushValue V)
{
	Fields(Raw, { "color", "style" });
	if (const auto* Color = Find(Raw, "color"))
		V.Color = RawColor(*Color);
	ReadEnum(Raw, "style", V.Style, BrushStyles);
	return V;
}

TInsets RawInsets(const TRaw& Raw, TInsets Value)
{
	Fields(Raw, { "left", "top", "right", "bottom" });
	if (Find(Raw, "left"))
		Value.Left = PresentationInteger(Raw, "left");
	if (Find(Raw, "top"))
		Value.Top = PresentationInteger(Raw, "top");
	if (Find(Raw, "right"))
		Value.Right = PresentationInteger(Raw, "right");
	if (Find(Raw, "bottom"))
		Value.Bottom = PresentationInteger(Raw, "bottom");
	return Value;
}

TControlScrollBarValue RawScrollBar(const TRaw& Raw, TControlScrollBarValue V)
{
	Fields(Raw, { "increment", "margin", "range", "tracking", "visible" });
	if (Find(Raw, "increment"))
		V.Increment = PresentationInteger(Raw, "increment");
	if (Find(Raw, "margin"))
		V.Margin = PresentationInteger(Raw, "margin");
	if (Find(Raw, "range"))
		V.Range = PresentationInteger(Raw, "range");
	if (Find(Raw, "tracking"))
		V.Tracking = GridRecordBool(Raw, "tracking");
	if (Find(Raw, "visible"))
		V.Visible = GridRecordBool(Raw, "visible");
	return V;
}
