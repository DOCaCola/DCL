TFileDialogFilterCollection FileFiltersMetadata(const TFormFileDialogFilterCollection& Data, std::string_view Path)
{
	std::vector<TFileDialogFilter> Values;
	Values.reserve(Data.GetCount());
	for (std::size_t I = 0; I < Data.GetCount(); ++I)
	{
		const auto& F = Data.Get(I);
		const auto At = PathIndex(Path, I);
		Values.push_back({ DecodeUtf8(F.Caption, PathKey(At, "caption")), DecodeUtf8(F.Pattern, PathKey(At, "pattern")) });
	}
	return TFileDialogFilterCollection(Values);
}

void ValidateFileFiltersDocument(const TFormFileDialogFilterCollection& Data, std::string_view Path, const TFormLimits& Limits)
{
	Bound(Data.GetCount(), Limits.ContainerEntries, Path);
	for (std::size_t I = 0; I < Data.GetCount(); ++I)
	{
		const auto& F = Data.Get(I);
		const auto At = PathIndex(Path, I);
		for (const auto& Field : std::array{ std::pair{ std::string_view("caption"), std::string_view(F.Caption) },
				 std::pair{ std::string_view("pattern"), std::string_view(F.Pattern) } })
		{
			const auto Location = PathKey(At, Field.first);
			Text(Field.second, Location, Limits);
			const auto Wide = DecodeUtf8(Field.second, Location);
			Bound(Wide.size(), FileDialogDocumentBounds::TextUnits, Location);
			try
			{
				if (Field.first == "caption")
					Detail::ValidateFileDialogFilterCaption(Wide, true);
				else
					Detail::ValidateFileDialogPattern(Wide, true);
			}
			catch (const std::bad_alloc&)
			{
				throw;
			}
			catch (...)
			{
				Fail(E::InvalidValue, Location, "Valid file dialog filter text", {}, {}, std::current_exception());
			}
		}
	}
}

TFormFileDialogFilterCollection RawFileFilters(const TRaw& Raw, const TFormLimits& Limits)
{
	Kind(Raw, RKind::Array);
	Bound(Raw.Children.size(), Limits.ContainerEntries, Raw.Path);
	std::vector<TFormFileDialogFilter> Values;
	Values.reserve(Raw.Children.size());
	for (const auto& Entry : Raw.Children)
	{
		Fields(*Entry, { "caption", "pattern" });
		const auto& Caption = Required(*Entry, "caption");
		const auto& Pattern = Required(*Entry, "pattern");
		for (const auto* Field : { &Caption, &Pattern })
		{
			Kind(*Field, RKind::String);
			Text(Field->String, Field->Path, Limits);
			const auto Wide = DecodeUtf8(Field->String, Field->Path);
			Bound(Wide.size(), FileDialogDocumentBounds::TextUnits, Field->Path);
		}
		Values.push_back({ Caption.String, Pattern.String });
	}
	TFormFileDialogFilterCollection Result(Values);
	ValidateFileFiltersDocument(Result, Raw.Path, Limits);
	return Result;
}

TFormFileDialogFilterCollection FileFiltersDocument(const TFileDialogFilterCollection& Data, std::string_view Path)
{
	std::vector<TFormFileDialogFilter> Values;
	Values.reserve(Data.GetCount());
	for (std::size_t I = 0; I < Data.GetCount(); ++I)
	{
		const auto& F = Data.Get(I);
		const auto At = PathIndex(Path, I);
		Values.push_back({ EncodeUtf8(F.Caption, PathKey(At, "caption")), EncodeUtf8(F.Pattern, PathKey(At, "pattern")) });
	}
	return TFormFileDialogFilterCollection(Values);
}
