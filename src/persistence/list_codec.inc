TRaw DefaultField(const TRaw& Record, std::string_view Name, RKind Kind, int Value = 0)
{
	TRaw Field(Kind, Name, PathKey(Record.Path, Name));
	Field.Integer = Value;
	Field.Boolean = Value != 0;
	return Field;
}

const TRaw& FieldOr(const TRaw& Record, const TRaw& Fallback)
{
	const auto* Field = Find(Record, Fallback.Key);
	return Field ? *Field : Fallback;
}

void ListRecordLabel(const TRaw& Raw, const TFormLimits& Limits)
{
	Kind(Raw, RKind::String);
	Text(Raw.String, Raw.Path, Limits);
	const auto Wide = DecodeUtf8(Raw.String, Raw.Path);
	if (Wide.find_first_of(L"\0\r\n", 0, 3) != Wide.npos)
		Fail(E::InvalidValue, Raw.Path, "Single-line list text without NUL");
}

void ListRecordKey(const TRaw& Raw, const TFormLimits& Limits, bool Empty = false)
{
	Kind(Raw, RKind::String);
	Text(Raw.String, Raw.Path, Limits);
	Bound(Raw.String.size(), ListDocumentBounds::KeyBytes, Raw.Path);
	if ((!Empty && Raw.String.empty()) || Raw.String.find_first_of("\0\r\n", 0, 3) != Raw.String.npos)
		Fail(E::InvalidValue, Raw.Path, "Nonempty single-line list key");
}

TFormListColumnCollection RawListColumns(const TRaw& Raw, const TFormLimits& Limits)
{
	Kind(Raw, RKind::Array);
	Bound(Raw.Children.size(), Limits.ContainerEntries, Raw.Path);
	std::vector<TFormListColumn> Values(0);
	Values.reserve(Raw.Children.size());
	for (const auto& Entry : Raw.Children)
	{
		Fields(*Entry, { "text", "width", "alignment", "sortIndicator" });
		const auto TextDefault = DefaultField(*Entry, "text", RKind::String, 0);
		const auto& Label = FieldOr(*Entry, TextDefault);
		ListRecordLabel(Label, Limits);
		const auto WidthDefault = DefaultField(*Entry, "width", RKind::Integer, -1);
		const auto& Width = FieldOr(*Entry, WidthDefault);
		Kind(Width, RKind::Integer);
		if (Width.Integer < -1 || Width.Integer > INT_MAX)
			Fail(E::InvalidValue, Width.Path, "List column width within native range");
		TFormListColumn Column{ Label.String, static_cast<int>(Width.Integer) };
		if (const auto* A = Find(*Entry, "alignment"))
		{
			Kind(*A, RKind::String);
			if (A->String == "Right")
				Column.Alignment = THeaderAlignment::Right;
			else if (A->String == "Center")
				Column.Alignment = THeaderAlignment::Center;
			else if (A->String != "Left")
				Fail(E::InvalidValue, A->Path, "Unknown column alignment");
		}
		if (const auto* S = Find(*Entry, "sortIndicator"))
		{
			Kind(*S, RKind::String);
			if (S->String == "Ascending")
				Column.SortIndicator = TListSortIndicator::Ascending;
			else if (S->String == "Descending")
				Column.SortIndicator = TListSortIndicator::Descending;
			else if (S->String != "None")
				Fail(E::InvalidValue, S->Path, "Unknown column sort indicator");
		}
		Values.push_back(std::move(Column));
	}
	return TFormListColumnCollection(Values);
}

TFormListItemCollection RawListItems(const TRaw& Raw, const TFormLimits& Limits)
{
	Kind(Raw, RKind::Array);
	Bound(Raw.Children.size(), Limits.ContainerEntries, Raw.Path);
	std::vector<TFormListItem> Values(0);
	Values.reserve(Raw.Children.size());
	for (const auto& Entry : Raw.Children)
	{
		Fields(*Entry, { "key", "text", "groupKey", "imageIndex", "subItems", "enabled" });
		const auto& Key = Required(*Entry, "key");
		ListRecordKey(Key, Limits);
		const auto TextDefault = DefaultField(*Entry, "text", RKind::String, 0);
		const auto& Label = FieldOr(*Entry, TextDefault);
		ListRecordLabel(Label, Limits);
		const auto GroupDefault = DefaultField(*Entry, "groupKey", RKind::String, 0);
		const auto& Group = FieldOr(*Entry, GroupDefault);
		ListRecordKey(Group, Limits, true);
		const auto ImageDefault = DefaultField(*Entry, "imageIndex", RKind::Integer, -1);
		const auto& Image = FieldOr(*Entry, ImageDefault);
		Kind(Image, RKind::Integer);
		if (Image.Integer < -1 || Image.Integer > INT_MAX)
			Fail(E::InvalidValue, Image.Path, "Optional native image index");
		TFormListItem Row{ Key.String, Label.String, Group.String, {} };
		const auto EnabledDefault = DefaultField(*Entry, "enabled", RKind::Boolean, 1);
		const auto& Enabled = FieldOr(*Entry, EnabledDefault);
		Kind(Enabled, RKind::Boolean);
		Row.Enabled = Enabled.Boolean;
		if (Image.Integer >= 0)
			Row.ImageIndex = static_cast<std::size_t>(Image.Integer);
		const auto SubItemsDefault = DefaultField(*Entry, "subItems", RKind::Array, 0);
		const auto& SubItems = FieldOr(*Entry, SubItemsDefault);
		Kind(SubItems, RKind::Array);
		Bound(SubItems.Children.size(), Limits.ContainerEntries, SubItems.Path);
		Row.SubItems.reserve(SubItems.Children.size());
		for (const auto& Cell : SubItems.Children)
		{
			ListRecordLabel(*Cell, Limits);
			Row.SubItems.push_back(Cell->String);
		}
		Values.push_back(std::move(Row));
	}
	return TFormListItemCollection(Values);
}

TFormListGroupCollection RawListGroups(const TRaw& Raw, const TFormLimits& Limits)
{
	Kind(Raw, RKind::Array);
	Bound(Raw.Children.size(), Limits.ContainerEntries, Raw.Path);
	std::vector<TFormListGroup> Values(0);
	Values.reserve(Raw.Children.size());
	for (const auto& Entry : Raw.Children)
	{
		Fields(*Entry, { "key", "text", "collapsible", "collapsed" });
		const auto& Key = Required(*Entry, "key");
		ListRecordKey(Key, Limits);
		const auto TextDefault = DefaultField(*Entry, "text", RKind::String, 0);
		const auto& Label = FieldOr(*Entry, TextDefault);
		ListRecordLabel(Label, Limits);
		const auto CollapsibleDefault = DefaultField(*Entry, "collapsible", RKind::Boolean, 1);
		const auto& Collapsible = FieldOr(*Entry, CollapsibleDefault);
		Kind(Collapsible, RKind::Boolean);
		const auto CollapsedDefault = DefaultField(*Entry, "collapsed", RKind::Boolean, 0);
		const auto& Collapsed = FieldOr(*Entry, CollapsedDefault);
		Kind(Collapsed, RKind::Boolean);
		if (Collapsed.Boolean && !Collapsible.Boolean)
			Fail(E::InvalidValue, Collapsed.Path, "Collapsed group must be collapsible");
		Values.push_back({ Key.String, Label.String, Collapsible.Boolean, Collapsed.Boolean });
	}
	return TFormListGroupCollection(Values);
}

TListColumnCollection ListMetadata(const TFormListColumnCollection& Data, std::string_view Path)
{
	std::vector<TListViewColumn> Values(0);
	Values.reserve(Data.GetCount());
	for (std::size_t I = 0; I < Data.GetCount(); ++I)
	{
		const auto& V = Data.Get(I);
		Values.push_back({ DecodeUtf8(V.Text, PathKey(PathIndex(Path, I), "text")), V.Width, V.Alignment, V.SortIndicator });
	}
	return TListColumnCollection(Values);
}

TListItemCollection ListMetadata(const TFormListItemCollection& Data, std::string_view Path)
{
	std::vector<TListViewItem> Values(0);
	Values.reserve(Data.GetCount());
	for (std::size_t I = 0; I < Data.GetCount(); ++I)
	{
		const auto& V = Data.Get(I);
		const auto ItemPath = PathIndex(Path, I);
		TListViewItem Row{ V.Key, DecodeUtf8(V.Text, PathKey(ItemPath, "text")), V.GroupKey, V.ImageIndex };
		Row.Enabled = V.Enabled;
		Row.SubItems.reserve(V.SubItems.size());
		for (std::size_t C = 0; C < V.SubItems.size(); ++C)
			Row.SubItems.push_back(DecodeUtf8(V.SubItems[C], PathIndex(PathKey(ItemPath, "subItems"), C)));
		Values.push_back(std::move(Row));
	}
	return TListItemCollection(Values);
}

TListGroupCollection ListMetadata(const TFormListGroupCollection& Data, std::string_view Path)
{
	std::vector<TListViewGroup> Values(0);
	Values.reserve(Data.GetCount());
	for (std::size_t I = 0; I < Data.GetCount(); ++I)
	{
		const auto& V = Data.Get(I);
		Values.push_back({ V.Key, DecodeUtf8(V.Text, PathKey(PathIndex(Path, I), "text")), V.Collapsible, V.Collapsed });
	}
	return TListGroupCollection(Values);
}

TFormListColumnCollection ListDocument(const TListColumnCollection& Data, std::string_view Path)
{
	std::vector<TFormListColumn> Values(0);
	Values.reserve(Data.GetCount());
	for (std::size_t I = 0; I < Data.GetCount(); ++I)
	{
		const auto& V = Data.Get(I);
		Values.push_back({ EncodeUtf8(V.Text, PathKey(PathIndex(Path, I), "text")), V.Width, V.Alignment, V.SortIndicator });
	}
	return TFormListColumnCollection(Values);
}

TFormListItemCollection ListDocument(const TListItemCollection& Data, std::string_view Path)
{
	std::vector<TFormListItem> Values(0);
	Values.reserve(Data.GetCount());
	for (std::size_t I = 0; I < Data.GetCount(); ++I)
	{
		const auto& V = Data.Get(I);
		const auto ItemPath = PathIndex(Path, I);
		TFormListItem Row{ V.Key, EncodeUtf8(V.Text, PathKey(ItemPath, "text")), V.GroupKey, V.ImageIndex };
		Row.Enabled = V.Enabled;
		Row.SubItems.reserve(V.SubItems.size());
		for (std::size_t C = 0; C < V.SubItems.size(); ++C)
			Row.SubItems.push_back(EncodeUtf8(V.SubItems[C], PathIndex(PathKey(ItemPath, "subItems"), C)));
		Values.push_back(std::move(Row));
	}
	return TFormListItemCollection(Values);
}

TFormListGroupCollection ListDocument(const TListGroupCollection& Data, std::string_view Path)
{
	std::vector<TFormListGroup> Values(0);
	Values.reserve(Data.GetCount());
	for (std::size_t I = 0; I < Data.GetCount(); ++I)
	{
		const auto& V = Data.Get(I);
		Values.push_back({ V.Key, EncodeUtf8(V.Text, PathKey(PathIndex(Path, I), "text")), V.Collapsible, V.Collapsed });
	}
	return TFormListGroupCollection(Values);
}

template<class Collection>
void ValidateListDocument(const Collection& Data, std::string_view Path, const TFormLimits& Limits)
{
	Bound(Data.GetCount(), Limits.ContainerEntries, Path);
	for (std::size_t I = 0; I < Data.GetCount(); ++I)
	{
		const auto& V = Data.Get(I);
		const auto ItemPath = PathIndex(Path, I);
		Text(V.Text, PathKey(ItemPath, "text"), Limits);
		if constexpr (requires { V.Alignment; })
		{
			if (V.Alignment < THeaderAlignment::Left || V.Alignment > THeaderAlignment::Center)
				Fail(E::InvalidValue, PathKey(ItemPath, "alignment"), "Unknown column alignment");
			if (V.SortIndicator < TListSortIndicator::None || V.SortIndicator > TListSortIndicator::Descending)
				Fail(E::InvalidValue, PathKey(ItemPath, "sortIndicator"), "Unknown column sort indicator");
		}
		if constexpr (requires { V.Key; })
		{
			Text(V.Key, PathKey(ItemPath, "key"), Limits);
			Bound(V.Key.size(), ListDocumentBounds::KeyBytes, PathKey(ItemPath, "key"));
		}
		if constexpr (requires { V.GroupKey; })
		{
			Text(V.GroupKey, PathKey(ItemPath, "groupKey"), Limits);
			Bound(V.GroupKey.size(), ListDocumentBounds::KeyBytes, PathKey(ItemPath, "groupKey"));
			Bound(V.SubItems.size(), Limits.ContainerEntries, PathKey(ItemPath, "subItems"));
			for (std::size_t C = 0; C < V.SubItems.size(); ++C)
			{
				const auto Location = PathIndex(PathKey(ItemPath, "subItems"), C);
				Text(V.SubItems[C], Location, Limits);
			}
		}
	}
}
