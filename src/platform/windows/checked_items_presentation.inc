class TCheckedItemsProvider final : public TMetadataPropertyProvider
{
public:
	explicit TCheckedItemsProvider(bool Expand = false)
		: ExpandChecks(Expand)
	{
	}

private:
	bool ExpandChecks;

	TMetadataEditorContext DoPrepare(const TMetadataPresentationSource& Source, const TPropertyDescriptor& Property) const override
	{
		return Detail::FrameworkCallback(
			[&]() -> TMetadataEditorContext
			{
				const auto& Type = Source.GetType();
				const bool List = Type.FindProperty("GrayedIndices") != nullptr;
				if (!Type.FindProperty("CheckedIndices"))
				{
					if (Property.GetKind() == TValueKind::Utf16StringList)
					{
						TMetadataEditorContext Context;
						Context.Editor = TPropertyEditorKind::Dialog;
						Context.DialogValue = std::get<TStringList>(ReadValue(Source, Property.GetName()));
						return Context;
					}
					return {};
				}
				const auto Indices = [&](std::string_view Name)
				{
					return std::get<TIndexSet>(ReadValue(Source, Name));
				};
				TCheckedItemsEditValue Candidate;
				Candidate.Items = std::get<TStringList>(ReadValue(Source, "Items"));
				Candidate.CheckedIndices = Indices("CheckedIndices");
				Candidate.DisabledIndices = Indices("DisabledIndices");
				if (List)
				{
					Candidate.SelectedIndices = Indices("SelectedIndices");
					Candidate.GrayedIndices = Indices("GrayedIndices");
					Candidate.AllowGrayed = std::get<bool>(ReadValue(Source, "AllowGrayed"));
				}
				TMetadataEditorContext Context;
				if (ExpandChecks)
				{
					Context.DisplayValue = MetadataDisplayText(Detail::CheckedSummary(Candidate.Items, Candidate.CheckedIndices));
					for (std::size_t I = 0; I < Candidate.Items.GetCount(); ++I)
					{
						const auto Label = MetadataDisplayText(Candidate.Items.GetItem(I));
						Context.Members.push_back(
							{ std::to_string(I), Label, L"Include this item in the checked selection.", Candidate.CheckedIndices.Contains(I) });
					}
				}
				Context.Editor = TPropertyEditorKind::Dialog;
				Context.SingleSelection = true;
				Context.DialogValue = std::move(Candidate);
				return Context;
			});
	}

	TMetadataTextResult DoWithMember(
		const TPropertyDescriptor&, const TMetadataValue& Record, std::string_view Member, const TMetadataValue& Value) const override
	{
		return Detail::FrameworkCallback(
			[&]() -> TMetadataTextResult
			{
				std::size_t Index;
				const auto End = std::from_chars(Member.data(), Member.data() + Member.size(), Index);
				if (End.ec != std::errc{} || End.ptr != Member.data() + Member.size())
					return { {}, L"Invalid checked item index." };
				const auto Before = std::get<TIndexSet>(Record).GetValues();
				std::vector<std::size_t> After(Before.begin(), Before.end());
				if (std::get<bool>(Value))
					After.push_back(Index);
				else
					std::erase(After, Index);
				return { TMetadataValue(TIndexSet(After)), {} };
			});
	}

	TMetadataPatchResult DoConvert(const TPropertyDescriptor& Property, const TPropertyDialogValue& Input) const override
	{
		return Detail::FrameworkCallback(
			[&]() -> TMetadataPatchResult
			{
				if (const auto* Labels = std::get_if<TStringList>(&Input); Labels && Property.GetKind() == TValueKind::Utf16StringList)
					return { { { std::string(Property.GetName()), *Labels } }, {}, {} };
				const auto* Candidate = std::get_if<TCheckedItemsEditValue>(&Input);
				if (!Candidate)
					return { {}, L"The Items editor requires a checked-items candidate.", {} };
				TMetadataPatchResult Patch;
				Patch.Values = { { "Items", Candidate->Items }, { "CheckedIndices", Candidate->CheckedIndices },
					{ "DisabledIndices", Candidate->DisabledIndices } };
				if (Candidate->SelectedIndices)
				{
					Patch.Values.push_back({ "SelectedIndices", *Candidate->SelectedIndices });
					Patch.Values.push_back({ "GrayedIndices", Candidate->GrayedIndices });
				}
				return Patch;
			});
	}
};
