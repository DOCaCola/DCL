std::wstring SerializeStringListLines(const TStringList& Items)
{
	Detail::ValidateListItems(Items.GetValues());
	std::size_t Length = 2 * Items.GetCount();
	for (const auto& Item : Items.GetValues())
		Length += Item.size();
	std::wstring Text;
	Text.reserve(Length);
	for (const auto& Item : Items.GetValues())
	{
		Text.append(Item);
		Text.append(L"\r\n");
	}
	return Text;
}

TStringList ParseStringListLines(std::wstring_view Text)
{
	if (!Detail::ValidWidgetText(Text, true))
		throw std::invalid_argument("String-list lines require valid non-NUL UTF-16.");
	std::vector<std::wstring> Items(0);
	std::size_t Start = 0;
	const auto Append = [&](std::size_t End)
	{
		const auto Item = Text.substr(Start, End - Start);
		Items.emplace_back(Item);
	};
	for (std::size_t I = 0; I < Text.size(); ++I)
		if (Text[I] == L'\r' || Text[I] == L'\n')
		{
			Append(I);
			if (Text[I] == L'\r' && I + 1 < Text.size() && Text[I + 1] == L'\n')
				++I;
			Start = I + 1;
		}
	if (Start < Text.size())
		Append(Text.size());
	std::vector<std::wstring_view> Views(0);
	Views.reserve(Items.size());
	for (const auto& Item : Items)
		Views.emplace_back(Item);
	return TStringList(Views);
}
