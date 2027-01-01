template<class Collection, class Item>
Collection ReadRecords(const TRaw& Raw, const TFormLimits& Limits, Item (*Read)(const TRaw&, const TFormLimits&), std::size_t Maximum = SIZE_MAX)
{
	Kind(Raw, RKind::Array);
	Bound(Raw.Children.size(), (std::min)(Limits.ContainerEntries, Maximum), Raw.Path);
	std::vector<Item> Items;
	Items.reserve(Raw.Children.size());
	for (const auto& Child : Raw.Children)
		Items.push_back(Read(*Child, Limits));
	try
	{
		return Collection(Items);
	}
	catch (const std::logic_error&)
	{
		Fail(E::InvalidValue, Raw.Path, "Valid collection members", {}, {}, std::current_exception());
	}
}

double ReadFiniteNumber(const TRaw& F)
{
	try
	{
		return Detail::ParseTrendNumber(NumericToken(F));
	}
	catch (const std::invalid_argument&)
	{
		Fail(E::InvalidValue, F.Path, "Finite number");
	}
}

TStringList ReadRecordStrings(const TRaw& F, const TFormLimits& Limits)
{
	Kind(F, RKind::Array);
	std::vector<std::wstring> Items;
	for (const auto& S : F.Children)
		Items.push_back(GridRecordString(*S, Limits));
	const std::vector<std::wstring_view> Views(Items.begin(), Items.end());
	return TStringList(Views);
}

TTrendSeriesStyle ReadTrendSeriesStyleRecord(const TRaw& R, const TFormLimits&)
{
	Fields(R, { "lineColor", "fillColor", "filled", "lineStyle", "lineWidth", "fillOpacity" });
	TTrendSeriesStyle V;
	if (const auto* F = Find(R, "lineColor"))
		V.LineColor = RawColor(*F);
	if (const auto* F = Find(R, "fillColor"))
		V.FillColor = RawColor(*F);
	if (Find(R, "filled"))
		V.Filled = GridRecordBool(R, "filled");
	ReadEnum(R, "lineStyle", V.LineStyle, std::array{ "Solid", "Dashed" });
	if (Find(R, "lineWidth"))
		V.LineWidth = GridRecordNumber(R, "lineWidth");
	if (Find(R, "fillOpacity"))
		V.FillOpacity = GridRecordNumber(R, "fillOpacity");
	return V;
}

TDataGridColumn ReadDataGridColumnRecord(const TRaw& R, const TFormLimits& Limits)
{
	Fields(R,
		{ "caption", "width", "minWidth", "alignment", "visible", "frozen", "field", "kind", "format", "wordWrap", "editor", "presentation", "footer",
			"footerText", "enabled", "selectable", "empty", "verticalHeader", "allowFilter", "imageField", "hint" });
	TDataGridColumn V;
	if (const auto* F = Find(R, "caption"))
		V.Caption = GridRecordString(*F, Limits);
	if (Find(R, "width"))
		V.Width = GridRecordNumber(R, "width");
	if (Find(R, "minWidth"))
		V.MinWidth = GridRecordNumber(R, "minWidth");
	if (Find(R, "alignment"))
	{
		THeaderAlignment A{};
		ReadEnum(R, "alignment", A, std::array{ "Left", "Right", "Center" });
		V.Alignment = A;
	}
	ReadEnum(R, "kind", V.Kind, std::array{ "Text", "Integer", "Float", "Currency", "Date", "Time", "DateTime" });
	if (const auto* F = Find(R, "format"))
		V.Format = GridRecordString(*F, Limits);
	ReadEnum(
		R, "presentation", V.Presentation, std::array{ "Text", "CheckBox", "Progress", "Rating", "Image", "Color", "Button", "Hyperlink", "Slider" });
	ReadEnum(R, "footer", V.Footer, std::array{ "None", "Sum", "Average", "Minimum", "Maximum", "Count", "Text" });
	if (const auto* F = Find(R, "footerText"))
		V.FooterText = GridRecordString(*F, Limits);
	ReadEnum(R, "editor", V.Editor,
		std::array{ "Automatic", "ReadOnly", "Text", "Mask", "Buttoned", "Combo", "ComboEx", "Color", "Number", "NumericUpDown", "Date", "Calendar",
			"Time", "CheckCombo", "Lookup", "PopupMemo" });
	if (Find(R, "enabled"))
		V.Enabled = GridRecordBool(R, "enabled");
	if (Find(R, "selectable"))
		V.Selectable = GridRecordBool(R, "selectable");
	if (Find(R, "empty"))
		V.Empty = GridRecordBool(R, "empty");
	if (Find(R, "allowFilter"))
		V.AllowFilter = GridRecordBool(R, "allowFilter");
	if (Find(R, "verticalHeader"))
		V.VerticalHeader = GridRecordBool(R, "verticalHeader");
	if (Find(R, "wordWrap"))
		V.WordWrap = GridRecordBool(R, "wordWrap");
	if (Find(R, "visible"))
		V.Visible = GridRecordBool(R, "visible");
	if (Find(R, "frozen"))
		V.Frozen = GridRecordBool(R, "frozen");
	if (Find(R, "field"))
		V.Field = GridRecordNumber(R, "field");
	if (Find(R, "imageField"))
		V.ImageField = GridRecordNumber(R, "imageField");
	if (const auto* F = Find(R, "hint"))
		V.Hint = GridRecordString(*F, Limits);
	return V;
}

THeaderSection ReadHeaderSectionRecord(const TRaw& R, const TFormLimits& Limits)
{
	Fields(R, { "text", "width", "minWidth", "maxWidth", "alignment", "imageIndex", "allowClick" });
	THeaderSection V;
	if (const auto* F = Find(R, "text"))
		V.Text = GridRecordString(*F, Limits);
	if (Find(R, "width"))
		V.Width = GridRecordNumber(R, "width");
	if (Find(R, "minWidth"))
		V.MinWidth = GridRecordNumber(R, "minWidth");
	if (Find(R, "maxWidth"))
		V.MaxWidth = GridRecordNumber(R, "maxWidth");
	ReadEnum(R, "alignment", V.Alignment, std::array{ "Left", "Right", "Center" });
	if (Find(R, "imageIndex"))
		V.ImageIndex = GridRecordNumber(R, "imageIndex");
	if (Find(R, "allowClick"))
		V.AllowClick = GridRecordBool(R, "allowClick");
	return V;
}

TValueItemProp ReadValueItemPropRecord(const TRaw& R, const TFormLimits& Limits)
{
	Fields(R, { "key", "editMask", "editStyle", "pickList", "readOnly" });
	TValueItemProp V;
	V.Key = GridRecordString(Required(R, "key"), Limits);
	if (const auto* F = Find(R, "editMask"))
		V.EditMask = GridRecordString(*F, Limits);
	ReadEnum(R, "editStyle", V.EditStyle, std::array{ "Simple", "PickList", "Ellipsis" });
	if (const auto* F = Find(R, "pickList"))
		V.PickList = ReadRecordStrings(*F, Limits);
	if (Find(R, "readOnly"))
		V.ReadOnly = GridRecordBool(R, "readOnly");
	return V;
}

TGridTrack ReadGridTrackRecord(const TRaw& R, const TFormLimits&)
{
	Fields(R, { "sizeStyle", "value" });
	TGridTrack V;
	ReadEnum(R, "sizeStyle", V.SizeStyle, std::array{ "Absolute", "Percent", "Auto" });
	if (const auto* F = Find(R, "value"))
		V.Value = ReadFiniteNumber(*F);
	return V;
}

TComboExItem ReadComboExItemRecord(const TRaw& R, const TFormLimits& Limits)
{
	Fields(R, { "caption", "imageIndex", "selectedImageIndex", "overlayImageIndex", "indent" });
	TComboExItem V;
	if (const auto* F = Find(R, "caption"))
		V.Caption = GridRecordString(*F, Limits);
	if (Find(R, "imageIndex"))
		V.ImageIndex = GridRecordNumber(R, "imageIndex");
	if (Find(R, "selectedImageIndex"))
		V.SelectedImageIndex = GridRecordNumber(R, "selectedImageIndex");
	if (Find(R, "overlayImageIndex"))
		V.OverlayImageIndex = GridRecordNumber(R, "overlayImageIndex");
	if (Find(R, "indent"))
		V.Indent = GridRecordNumber(R, "indent");
	return V;
}

TTrendScale ReadTrendScaleRecord(const TRaw& R, TTrendScale V)
{
	Fields(R, { "mode", "minimum", "maximum" });
	ReadEnum(R, "mode", V.Mode, std::array{ "Fixed", "Automatic" });
	if (const auto* F = Find(R, "minimum"))
		V.Minimum = ReadFiniteNumber(*F);
	if (const auto* F = Find(R, "maximum"))
		V.Maximum = ReadFiniteNumber(*F);
	return V;
}

TTrendReferenceLine ReadTrendReferenceLineRecord(const TRaw& R, const TFormLimits& Limits, TTrendReferenceLine V)
{
	Fields(R, { "percent", "lineColor", "label", "labelColor" });
	if (const auto* F = Find(R, "percent"))
		V.Percent = ReadFiniteNumber(*F);
	if (const auto* F = Find(R, "lineColor"))
		V.LineColor = RawColor(*F);
	if (const auto* F = Find(R, "label"))
		V.Label = GridRecordString(*F, Limits);
	if (const auto* F = Find(R, "labelColor"))
		V.LabelColor = RawColor(*F);
	return V;
}

TFormStatusBarPanel ReadFormStatusBarPanelRecord(const TRaw& R, const TFormLimits&)
{
	Fields(R, { "text", "width", "kind", "bevel", "control" });
	TFormStatusBarPanel V;
	if (const auto* F = Find(R, "control"))
	{
		Fields(*F, { "$ref" });
		const auto& Ref = Required(*F, "$ref");
		Kind(Ref, RKind::String);
		V.Control = Ref.String;
	}
	ReadEnum(R, "bevel", V.Bevel, std::array{ "Lowered", "None", "Raised" });
	if (const auto* F = Find(R, "text"))
		V.Text = (Kind(*F, RKind::String), F->String);
	if (Find(R, "width"))
		V.Width = GridRecordNumber(R, "width");
	ReadEnum(R, "kind", V.Kind, std::array{ "Normal", "Information", "Warning", "Error" });
	return V;
}
