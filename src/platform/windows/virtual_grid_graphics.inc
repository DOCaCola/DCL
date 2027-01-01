namespace
{
	bool DirectInput(TFace Face)
	{
		return Face == TFace::CheckBox || Face == TFace::Slider || Face == TFace::Rating;
	}

	bool CommandFace(TFace Face)
	{
		return Face == TFace::Button || Face == TFace::Hyperlink;
	}

	int CellMaximum(TFace Face)
	{
		return Face == TFace::Rating ? 5 : Face == TFace::CheckBox ? 1 : 100;
	}

	int GraphicValue(TFace Face, const TDataGridValue& V)
	{
		return V.IsEmpty() ? 0 : static_cast<int>(std::clamp<std::int64_t>(V.GetInteger(), 0, CellMaximum(Face)));
	}

	RECT CenterGraphic(RECT R, int Width, int Height)
	{
		const int X = R.left + (R.right - R.left - Width) / 2, Y = R.top + (R.bottom - R.top - Height) / 2;
		return { X, Y, X + Width, Y + Height };
	}

	RECT GraphicBounds(TFace Face, RECT R, UINT Dpi)
	{
		const int Width = R.right - R.left, Height = R.bottom - R.top;
		const int Square = std::min({ Width, Height, MulDiv(13, Dpi, 96) });
		switch (Face)
		{
			case TFace::CheckBox:
				return CenterGraphic(R, Square, Square);
			case TFace::Rating:
				return CenterGraphic(R, 5 * std::min(Width / 5, MulDiv(17, Dpi, 96)), Height);
			case TFace::Progress:
			case TFace::Color:
				return CenterGraphic(R, Width, std::min(Height, MulDiv(12, Dpi, 96)));
			case TFace::Button:
				InflateRect(&R, 0, -1);
				return R;
			default:
				return R;
		}
	}

	int ThumbWidth(RECT R, UINT Dpi)
	{
		return std::min<int>((R.right - R.left) / 2, MulDiv(9, Dpi, 96));
	}

	int GraphicPosition(TFace Face, RECT R, UINT Dpi, int X)
	{
		const int Width = R.right - R.left;
		if (Face == TFace::Rating)
			return std::clamp<int>(1 + (X - R.left) / std::max(1, Width / 5), 1, 5);
		const auto Thumb = ThumbWidth(R, Dpi);
		const int Span = std::max(1, Width - Thumb);
		// Keep half-pixel thumb centers until the final rounding to a value.
		return MulDiv(std::clamp<int>(2 * (X - R.left) - Thumb, 0, 2 * Span), 100, 2 * Span);
	}
}

RECT TDataGrid::ContentBounds(TGridCoord P) const
{
	const auto Bounds = CellRect(P);
	auto R = Bounds;
	const auto Dpi = GridScale(GetHandle());
	InflateRect(&R, -MulDiv(6, Dpi, 96), 0);
	if (Data_->Tree && P.Col == Data_->TreeColumn)
		R.left = Data_->TreeLayout(Dpi).ContentLeft(Bounds.left, Data_->Tree->At(P.Row).Level);
	const auto& Column = Data_->Column(P.Col);
	if (Column.Presentation != TFace::Hyperlink || IsRectEmpty(&R))
		return GraphicBounds(Column.Presentation, R, Dpi);

	// Only the caption is a link. Match the single-line alignment and clipping used by the painter.
	const auto Alignment = Column.GetAlignment();
	const auto Self = Data_->Owner;
	const auto Revision = Data_->Revision;
	const auto Label = GetDisplayText(P);
	if (!Self || Data_->Revision != Revision || Label.empty())
		return {};
	const auto W = GetHandle();
	TGridDC Lease{ W, GetDC(W) };
	if (!Lease.Dc)
		throw std::system_error(GetLastError(), std::system_category(), "Data grid link DC");
	auto SelectedFont = Detail::TNativeFontAccess::Select(*this, Lease.Dc);
	RECT Extent{};
	DrawTextW(Lease.Dc, Label.data(), static_cast<int>(Label.size()), &Extent, DT_SINGLELINE | DT_NOPREFIX | DT_CALCRECT);
	const auto Width = std::min(Extent.right, R.right - R.left);
	const auto Height = std::min(Extent.bottom, R.bottom - R.top);
	auto Box = CenterGraphic(R, Width, Height);
	if (Alignment == THeaderAlignment::Left)
		OffsetRect(&Box, R.left - Box.left, 0);
	else if (Alignment == THeaderAlignment::Right)
		OffsetRect(&Box, R.right - Box.right, 0);
	return Box;
}

bool TDataGrid::ActivateGraphic(TGridCoord P, std::optional<int> Value, int Step)
{
	TDispatchScope Scope(GetContext());
	const TComponentRef<TDataGrid> Self(*this);
	auto& S = *Data_;
	if (!Selectable(P) || S.Activating || !GetEnabled() || !IsApplicationReady() || GetMode() == TCreationMode::Design)
		return false;
	TEditing::TAction Guard(S.Activating);
	const auto Revision = S.Revision;
	const auto Current = [&]
	{
		return Self && S.Revision == Revision;
	};
	if (!CommitEdit() || !Current())
		return false;
	const auto Face = S.Column(P.Col).Presentation;
	const TDataGridEditCell Target{ P, GetSourceRow(P.Row), S.Fields[P.Col].first, GetRowId(P.Row) };
	if (CommandFace(Face))
	{
		S.CellClick.Invoke(Target);
		return true;
	}
	if (!DirectInput(Face) || !CanEdit(P) || !Current())
		return false;
	TDataGridValue Original;
	ReadValue(P, Original);
	if (!Current())
		return false;
	const int Old = GraphicValue(Face, Original), Maximum = CellMaximum(Face);
	const int N = Value.value_or(Face == TFace::CheckBox ? 1 - Old : std::clamp(Old + Step, 0, Maximum));
	if (N == Old && !Original.IsEmpty())
		return true;
	TDataGridValidateEdit Test{ Target, Original, {} };
	Test.Value.SetInteger(N);
	S.ValidateEdit.Invoke(Test);
	if (!Current() || !Test.Accept || Test.Value.GetKind() != TGridValueKind::Integer || Test.Value.GetInteger() < 0 ||
		Test.Value.GetInteger() > Maximum)
		return false;
	const auto Source = S.Source;
	if (!CanEdit(P) || !Current() || GetRowId(P.Row) != Target.RowId || !Current())
		return false;
	const bool Changed = Test.Value.Compare(Original) != 0;
	if (Changed && !Source->GetWriter()->SetValue(Target.SourceRow, Target.Field, Test.Value))
		return false;
	if (Current())
		PublishEdit({ Target, false, Changed });
	return true;
}
