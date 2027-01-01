namespace
{
	using TGridFace = TPropertyGridPresentation;
	using TGridPart = Detail::TPropertyGridState::TPart;

	std::optional<std::int64_t> GridInteger(const std::wstring& Text)
	{
		wchar_t* End{};
		errno = 0;
		const auto Value = std::wcstoll(Text.c_str(), &End, 10);
		if (errno == ERANGE || End == Text.c_str() || *End)
			return {};
		return Value;
	}

	bool ValidGridPosition(const TPropertyGridRow& R, const std::wstring& Text)
	{
		const auto Value = GridInteger(Text);
		if (!Value || *Value < R.Min || *Value > R.Max)
			return false;
		if (*Value == R.Max || (*Value - R.Min) % R.Step == 0)
			return true;
		// A numeric edit can start between tick marks. Its arrows increment from the current value.
		const auto Current = GridInteger(R.Value);
		return !R.Mixed && Current && *Current > R.Min && *Current < R.Max && (*Value - *Current) % R.Step == 0;
	}

	bool GridBoolean(const TPropertyGridRow& R)
	{
		for (const auto& C : R.Choices)
			if (C.Label == R.Value)
				return C.Token == L"true";
		return R.Value == L"true";
	}

	std::optional<std::int64_t> GridMask(const TPropertyGridRow& R)
	{
		for (const auto& C : R.Choices)
			if (C.Label == R.Value)
				return GridInteger(C.Token);
		return GridInteger(R.Value);
	}

	wchar_t GridButtonSymbol(TPropertyGridButtonGlyph Glyph)
	{
		using G = TPropertyGridButtonGlyph;
		switch (Glyph)
		{
			case G::None:
				return 0;
			case G::Bold:
				return L'\xE8DD';
			case G::Italic:
				return L'\xE8DB';
			case G::Underline:
				return L'\xE8DC';
			case G::Strikeout:
				return L'\xEDE0';
		}
		throw std::invalid_argument("Unknown property button glyph.");
	}

	void ValidateGridParts(const TPropertyGridRow& R)
	{
		GridText(R.CueText);
		if (R.Path != TPropertyGridPath::None &&
			(R.Editor != TPropertyEditorKind::Text || R.Presentation != TGridFace::Default ||
				(R.Path != TPropertyGridPath::File && R.Path != TPropertyGridPath::Folder)))
			throw std::invalid_argument("Path selection requires a text row.");
		if (R.CivilLimits &&
			(R.Editor != TPropertyEditorKind::Dialog || !std::holds_alternative<TCivilPropertyValue>(R.DialogValue) ||
				R.CivilLimits->Min > R.CivilLimits->Max))
			throw std::invalid_argument("Invalid date editor limits.");
		if (!R.ChoicePreviews.empty() && (R.ChoicePreviews.size() != R.Choices.size() || R.Preview == TPropertyPreview::None))
			throw std::invalid_argument("Provide a preview for every property choice.");
		if (R.Presentation == TGridFace::Slider &&
			(R.Editor != TPropertyEditorKind::Text || R.Min >= R.Max || R.Step <= 0 || (!R.Mixed && !ValidGridPosition(R, R.Value))))
			throw std::invalid_argument("Invalid property slider range or value.");
		if (R.Presentation == TGridFace::CheckBox)
		{
			if (R.Editor == TPropertyEditorKind::Choice)
			{
				if (R.Choices.size() != 2 ||
					!std::ranges::any_of(R.Choices,
						[](const auto& C)
						{
							return C.Token == L"true";
						}) ||
					!std::ranges::any_of(R.Choices,
						[](const auto& C)
						{
							return C.Token == L"false";
						}))
					throw std::invalid_argument("Check boxes require true and false choices.");
			}
			else if (R.Editor != TPropertyEditorKind::Text || (!R.Mixed && R.Value != L"true" && R.Value != L"false"))
				throw std::invalid_argument("Invalid property check box.");
		}
		if ((R.Presentation == TGridFace::Buttons) != !R.Buttons.empty())
			throw std::invalid_argument("Button rows require buttons.");
		std::int64_t Mask = 0;
		for (const auto& B : R.Buttons)
		{
			GridText(B.Caption);
			GridText(B.Hint);
			if (GridButtonSymbol(B.Glyph) && B.Image)
				throw std::invalid_argument("Choose either an image or a glyph for a property button.");
			if ((B.Caption.empty() && B.Hint.empty()) || B.Bit < 0 || (B.Bit && (B.Bit & (B.Bit - 1))) || (Mask & B.Bit))
				throw std::invalid_argument("Invalid property button name or bit.");
			Mask |= B.Bit;
		}
		if (const auto* V = std::get_if<TFontValue>(&R.DialogValue); V && Mask)
		{
			if (Mask > 15 || (!std::holds_alternative<TExplicitFont>(*V) && !R.FontBasis))
				throw std::invalid_argument("Style toggles require a resolved font and one of the four style bits.");
		}
		else if (Mask && !R.Mixed && !GridMask(R))
			throw std::invalid_argument("Toggle buttons require an integer value.");
	}

	std::int64_t GridBits(const TPropertyGridRow& R)
	{
		if (const auto* V = std::get_if<TFontValue>(&R.DialogValue))
		{
			const auto* F = std::get_if<TExplicitFont>(V);
			if (!F && R.FontBasis)
				F = &*R.FontBasis;
			return F ? (F->Weight >= FW_BOLD ? 1 : 0) | (F->Italic ? 2 : 0) | (F->Underline ? 4 : 0) | (F->StrikeOut ? 8 : 0) : 0;
		}
		return GridMask(R).value_or(0);
	}

	RECT GridPartRect(const TPropertyGridRow& R, RECT Cell, std::size_t Index, unsigned Dpi)
	{
		const auto H = Cell.bottom - Cell.top;
		Cell.left += MulDiv(3, Dpi, 96);
		if (R.Editor == TPropertyEditorKind::Dialog)
			Cell.right -= H;
		if (R.Presentation == TGridFace::CheckBox)
			Cell.right = std::min(Cell.right, Cell.left + H);
		else if (R.Presentation == TGridFace::Slider)
			Cell.right -= std::min<LONG>((Cell.right - Cell.left) / 2, MulDiv(52, Dpi, 96));
		else if (!R.Buttons.empty())
		{
			const bool Icons = std::ranges::all_of(R.Buttons,
				[](const auto& B)
				{
					return B.Glyph != TPropertyGridButtonGlyph::None;
				});
			const LONG Width = std::min<LONG>(Icons ? H + 1 : MulDiv(72, Dpi, 96), (Cell.right - Cell.left) / static_cast<LONG>(R.Buttons.size()));
			Cell.left += Width * static_cast<LONG>(Index);
			Cell.right = Cell.left + Width - 1;
		}
		return Cell;
	}

	int SliderPosition(const TPropertyGridRow& R, RECT Track, int X, unsigned Dpi)
	{
		const int Half = MulDiv(5, Dpi, 96);
		const double Fraction = std::clamp(double(X - Track.left - Half) / std::max<LONG>(1, Track.right - Track.left - 2 * Half), 0., 1.);
		const double Range = double(R.Max) - R.Min;
		const double Snapped = std::round(Fraction * Range / R.Step) * R.Step;
		return Fraction == 1. ? R.Max : static_cast<int>(R.Min + std::min(Range, Snapped));
	}
}

void Detail::DrawPropertyGridButtonGlyph(HDC Dc, const RECT& Bounds, TDpi Dpi, TPropertyGridButtonGlyph Glyph, UINT State)
{
	const bool Disabled = State & CDIS_DISABLED;
	if (const auto Face = FlatButtonFace(Disabled ? State & CDIS_CHECKED : State))
		FillFramed(Dc, Bounds, Face->Background, Disabled ? ::Dcl::SystemColor(COLOR_INACTIVEBORDER) : Face->Border);
	const auto Room = std::min(Bounds.right - Bounds.left, Bounds.bottom - Bounds.top) - GridLengthPixels(4, Dpi);
	const auto Em = std::min<LONG>(GridLengthPixels(14, Dpi), Room);
	if (Em > 0)
		DrawSymbolGlyph(Dc, Bounds, GridButtonSymbol(Glyph), Em, ::Dcl::SystemColor(Disabled ? COLOR_GRAYTEXT : COLOR_BTNTEXT));
}

bool Detail::TPropertyGridAccessibilityAccess::Checked(const TPropertyGridRow& Row, std::size_t Index)
{
	return Row.Presentation == TGridFace::CheckBox ? GridBoolean(Row) : (GridBits(Row) & Row.Buttons[Index].Bit) != 0;
}

RECT Detail::TPropertyGridAccessibilityAccess::PartRect(const TPropertyGrid& Grid, const TPropertyGridRow& Row, std::size_t Index)
{
	const auto Cell = Grid.GetRowRect(Row.Key);
	if (!Cell)
		return {};
	auto R = PixelBoundsToRect(*Cell);
	++R.top;
	const auto Dpi = Grid.GetWindowDpi().value();
	R.left = GridLengthPixels(Grid.Grid_->Divider, Dpi) + 1;
	return GridPartRect(Row, R, Index, Dpi.GetValue());
}

void TPropertyGrid::ActivatePart(std::size_t Index, std::optional<int> Value)
{
	const auto* Row = GetSelectedRow();
	if (!Row || Row->ReadOnly || Grid_->Accepting || HasPendingEdit())
		return;
	TPropertyGridEdit Edit;
	Edit.Key = Row->Key;
	switch (Row->Presentation)
	{
		case TGridFace::CheckBox:
			Edit.Text = Row->Mixed || !GridBoolean(*Row) ? L"true" : L"false";
			for (std::size_t I = 0; I < Row->Choices.size(); ++I)
				if (Row->Choices[I].Token == Edit.Text)
					Edit.Choice = I;
			break;
		case TGridFace::Slider:
			if (!Value || (!Row->Mixed && GridInteger(Row->Value) == *Value))
				return;
			Edit.Text = std::to_wstring(*Value);
			break;
		case TGridFace::Buttons:
		{
			if (Index >= Row->Buttons.size())
				return;
			const auto Bit = Row->Buttons[Index].Bit;
			if (!Bit)
			{
				const TPropertyGridButtonClick Click{ Row->Key, Index };
				Detail::ApplicationCallback(
					[&]
					{
						OnButtonClick_.Invoke(Click);
					});
				return;
			}
			if (const auto* V = std::get_if<TFontValue>(&Row->DialogValue))
			{
				const auto* Current = std::get_if<TExplicitFont>(V);
				auto Style = Current ? *Current : Row->FontBasis.value();
				if (Bit == 1)
					Style.Weight = Style.Weight >= FW_BOLD ? FW_NORMAL : FW_BOLD;
				if (Bit == 2)
					Style.Italic = !Style.Italic;
				if (Bit == 4)
					Style.Underline = !Style.Underline;
				if (Bit == 8)
					Style.StrikeOut = !Style.StrikeOut;
				Edit.DialogValue = TFontValue{ std::move(Style) };
			}
			else
				Edit.Text = std::to_wstring((Row->Mixed ? 0 : GridBits(*Row)) ^ Bit);
			if (Row->Editor == TPropertyEditorKind::Choice)
				for (std::size_t I = 0; I < Row->Choices.size(); ++I)
					if (Row->Choices[I].Token == Edit.Text)
						Edit.Choice = I;
			break;
		}
		default:
			return;
	}
	ApplyEdit(TPropertyAcceptCause::Choice, &Edit);
}
