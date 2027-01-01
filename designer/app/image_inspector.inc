TComboExItems ImageComboItems(const TFormNode& N, const TDesignerComponentCatalog& Catalog)
{
	return std::get<TComboExItems>(Value(N, *Catalog.RequireNodeEntry(N, "read combo items").Type, "Items"));
}

bool IsImageConsumer(const TFormNode& N)
{
	return N.Class == "TMainMenu" || N.Class == "TContextMenu" || N.Class == "TPageControl" || N.Class == "TButtonGroup" ||
		N.Class == "TCategoryButtons" || N.Class == "THeaderControl" || N.Class == "TComboBoxEx" || N.Class == "TActionManager" ||
		N.Class == "TActionList" || N.Class == "TToolBar" || N.Class == "TTreeView" || N.Class == "TListView";
}

std::span<const std::string_view> ImageSourceKeys(const TFormNode& N)
{
	static constexpr std::array<std::string_view, 1> Ordinary{ "Images" };
	static constexpr std::array<std::string_view, 2> List{ "SmallImages", "LargeImages" };
	return N.Class == "TListView" ? std::span<const std::string_view>(List) : std::span<const std::string_view>(Ordinary);
}

bool UsesImageSource(const TFormNode& N, std::string_view Id, const TDesignerComponentCatalog& C)
{
	for (const auto Key : ImageSourceKeys(N))
	{
		const auto R = std::get<TDocumentReference>(Value(N, *C.RequireNodeEntry(N, "read component presentation").Type, Key));
		if (R.Id && *R.Id == Id)
			return true;
	}
	return false;
}

std::span<const std::string_view> ImageSlotKeys(const TFormNode& N)
{
	static constexpr std::array<std::string_view, 1> Ordinary{ "ImageIndex" };
	static constexpr std::array<std::string_view, 2> Tree{ "ImageIndex", "SelectedImageIndex" };
	return N.Class == "TTreeNode" ? std::span<const std::string_view>(Tree) : std::span<const std::string_view>(Ordinary);
}

std::vector<std::string> ImageSlotIds(const TFormDocument& Doc, const TFormNode& Consumer)
{
	if (Consumer.Class == "TActionManager" || Consumer.Class == "TMainMenu" || Consumer.Class == "TContextMenu")
	{
		std::vector<std::string> Result;
		const auto Append = [&](auto&& Visit, const TFormNode& Parent) -> void
		{
			for (const auto& Id : Parent.Components)
			{
				const auto& Child = Node(Doc, Id);
				if (Child.Class == "TAction" || Child.Class == "TActionClientItem" || Child.Class == "TMenuItem")
					Result.push_back(Id);
				Visit(Visit, Child);
			}
		};
		Append(Append, Consumer);
		return Result;
	}
	if (Consumer.Class != "TCategoryButtons")
		return Consumer.Components;
	std::vector<std::string> Result;
	for (const auto& Id : Consumer.Components)
	{
		const auto& C = Node(Doc, Id);
		Result.insert(Result.end(), C.Components.begin(), C.Components.end());
	}
	return Result;
}

TDocumentTarget ImageSlotSource(const TFormDocument& Document, std::string_view Action, const TDesignerComponentCatalog& Catalog)
{
	if (Node(Document, Action).Class == "TToolBarButton")
		for (const auto& N : Document.GetData().Nodes)
			if (N.Class == "TToolBar" && std::find(N.Components.begin(), N.Components.end(), Action) != N.Components.end())
			{
				const auto R = std::get<TDocumentReference>(Value(N, *Catalog.RequireNodeEntry(N, "read component presentation").Type, "Images"));
				return ReferenceTarget(Document, R);
			}
	for (const auto& N : Document.GetData().Nodes)
		if (IsImageConsumer(N))
		{
			const auto Slots = ImageSlotIds(Document, N);
			if (std::ranges::find(Slots, Action) == Slots.end())
				continue;
			const auto Ref = std::get<TDocumentReference>(Value(N, *Catalog.RequireNodeEntry(N, "read component presentation").Type, "Images"));
			return ReferenceTarget(Document, Ref);
		}
	return {};
}

bool ImageProfileEqual(const TFormDocument& A, const TFormDocument& B, std::string_view Id, const TDesignerComponentCatalog& Catalog)
{
	const auto Find = [&](const TFormDocument& D) -> const TFormNode*
	{
		for (const auto& N : D.GetData().Nodes)
			if (N.Id == Id)
				return &N;
		return nullptr;
	};
	const auto* Old = Find(A);
	const auto* New = Find(B);
	if (!Old || !New || Old->Class != New->Class || Old->Class != "TImageList")
		return false;
	for (const auto Key : { "SourceWidth", "SourceHeight", "DisplayWidth", "DisplayHeight", "ColorDepth", "Images" })
		if (Value(*Old, *Catalog.RequireNodeEntry(*Old, "compare image profile").Type, Key) !=
			Value(*New, *Catalog.RequireNodeEntry(*New, "compare image profile").Type, Key))
			return false;
	return true;
}

bool ImageReferencesEqual(const TFormDocument& A, const TFormDocument& B, std::string_view Id, const TDesignerComponentCatalog& Catalog)
{
	std::size_t Before = 0, After = 0;
	for (const auto& N : B.GetData().Nodes)
		if (IsImageConsumer(N) && UsesImageSource(N, Id, Catalog))
			++After;
	for (const auto& N : A.GetData().Nodes)
		if (IsImageConsumer(N) && UsesImageSource(N, Id, Catalog))
		{
			++Before;
			const auto Found = std::find_if(B.GetData().Nodes.begin(), B.GetData().Nodes.end(),
				[&](const auto& V)
				{
					return V.Id == N.Id && V.Class == N.Class;
				});
			if (Found == B.GetData().Nodes.end() || !UsesImageSource(*Found, Id, Catalog) || Found->Components != N.Components)
				return false;
			if (N.Class == "THeaderControl")
			{
				const auto& Type = *Catalog.RequireNodeEntry(N, "compare header sections").Type;
				if (Value(N, Type, "Sections") != Value(*Found, Type, "Sections"))
					return false;
			}
			if (N.Class == "TComboBoxEx" && ImageComboItems(N, Catalog) != ImageComboItems(*Found, Catalog))
				return false;
			if (N.Class == "TListView")
			{
				for (const auto Key : ImageSourceKeys(N))
					if (Value(N, *Catalog.RequireNodeEntry(N, "read component presentation").Type, Key) !=
						Value(*Found, *Catalog.RequireNodeEntry(N, "read component presentation").Type, Key))
						return false;
				if (Value(N, TListView::StaticClass(), "Items") != Value(*Found, TListView::StaticClass(), "Items"))
					return false;
				for (const auto Key : ImageSourceKeys(N))
				{
					const auto Other = std::get<TDocumentReference>(Value(N, TListView::StaticClass(), Key));
					if (Other.Id && *Other.Id != Id && !ImageProfileEqual(A, B, *Other.Id, Catalog))
						return false;
				}
				continue;
			}
			if (ImageSlotIds(A, N) != ImageSlotIds(B, *Found))
				return false;
			for (const auto& Action : ImageSlotIds(A, N))
			{
				const auto& Old = Node(A, Action);
				const auto& New = Node(B, Action);
				if (Old.Class != New.Class)
					return false;
				for (const auto Key : ImageSlotKeys(Old))
					if (Value(Old, *Catalog.RequireNodeEntry(Old, "read component presentation").Type, Key) !=
						Value(New, *Catalog.RequireNodeEntry(New, "read component presentation").Type, Key))
						return false;
			}
		}
	return Before == After;
}

TImageListDialogOptions ImageDialogOptions(const TFormDocument& Document, std::string_view Id, const TDesignerComponentCatalog& Catalog)
{
	const auto& N = Node(Document, Id);
	auto Options = ImageProfileContext(Document, Id, Catalog);
	Options.Title = L"Image List Editor - " + Wide(N.Name);
	if (Document.GetData().Nodes.front().Class == "TDataModule")
		Options.Mode = TImageListDialogMode::EditShared;
	for (const auto& List : Document.GetData().Nodes)
		if (IsImageConsumer(List))
		{
			if (!UsesImageSource(List, Id, Catalog))
				continue;
			if (List.Class == "THeaderControl")
			{
				const auto Sections =
					std::get<THeaderSections>(Value(List, *Catalog.RequireNodeEntry(List, "read header sections").Type, "Sections"));
				for (const auto& Section : Sections.GetValues())
					Options.ReferencedIndices.push_back(Section.ImageIndex);
			}
			else if (List.Class == "TComboBoxEx")
			{
				const auto Items = ImageComboItems(List, Catalog);
				for (const auto& R : Items.GetValues())
					for (int I : { R.ImageIndex, R.SelectedImageIndex, R.OverlayImageIndex })
						Options.ReferencedIndices.push_back(I);
			}
			else if (List.Class == "TListView")
			{
				for (const auto& Row : std::get<TFormListItemCollection>(Value(List, TListView::StaticClass(), "Items")).GetValues())
					Options.ReferencedIndices.push_back(Row.ImageIndex ? static_cast<std::int64_t>(*Row.ImageIndex) : -1);
			}
			else
				for (const auto& ActionId : ImageSlotIds(Document, List))
				{
					const auto& Action = Node(Document, ActionId);
					for (const auto Key : ImageSlotKeys(Action))
						Options.ReferencedIndices.push_back(
							std::get<std::int64_t>(Value(Action, *Catalog.RequireNodeEntry(Action, "read component presentation").Type, Key)));
				}
		}
	return Options;
}

struct TImageDocumentEdit
{
	std::string_view Id;
	const TImageListEditValue* Value;
};

void ApplyImageEditCandidates(
	TDocumentEdit& Edit, const TFormDocument& Document, const TDesignerComponentCatalog& Catalog, std::span<const TImageDocumentEdit> Candidates)
{
	const auto Find = [&](std::string_view Id) -> const TImageListEditValue*
	{
		for (const auto& C : Candidates)
			if (C.Id == Id)
				return C.Value;
		return nullptr;
	};
	for (std::size_t I = 0; I < Candidates.size(); ++I)
	{
		const auto& C = Candidates[I];
		for (std::size_t J = 0; J < I; ++J)
			if (Candidates[J].Id == C.Id)
				throw std::invalid_argument("Duplicate image edit source.");
		const auto Old = std::get<TImageCollection>(Value(Node(Document, C.Id), *Catalog.Find("TImageList").Type, "Images"));
		if (C.Value->OriginalToFinal.size() != Old.GetCount())
			throw std::invalid_argument("Image identity mapping changed.");
		std::vector<bool> Used(C.Value->Images.GetCount(), false);
		for (const auto Index : C.Value->OriginalToFinal)
			if (Index)
			{
				if (*Index >= Used.size() || Used[*Index])
					throw std::invalid_argument("Invalid image identity mapping.");
				Used[*Index] = true;
			}
	}
	// Validate coupled identity maps before changing even the private candidate.
	for (const auto& List : Document.GetData().Nodes)
		if (List.Class == "TListView")
		{
			const auto Small = std::get<TDocumentReference>(Value(List, TListView::StaticClass(), "SmallImages"));
			const auto Large = std::get<TDocumentReference>(Value(List, TListView::StaticClass(), "LargeImages"));
			if (!Small.Id || !Large.Id || Small.Id == Large.Id)
				continue;
			const auto* A = Find(*Small.Id);
			const auto* B = Find(*Large.Id);
			for (const auto& Row : std::get<TFormListItemCollection>(Value(List, TListView::StaticClass(), "Items")).GetValues())
				if (Row.ImageIndex)
				{
					const auto Changed = [&](const TImageListEditValue* C)
					{
						return C && C->OriginalToFinal.at(*Row.ImageIndex) != Row.ImageIndex;
					};
					if ((Changed(A) || Changed(B)) && (!A || !B || A->OriginalToFinal != B->OriginalToFinal))
						throw std::invalid_argument(
							"SmallImages and LargeImages share one item index. Clear the other binding or remap both sources with the identical permutation in one transaction.");
				}
		}
	for (const auto& C : Candidates)
		Edit.SetProperties(C.Id,
			std::array{ TFormProperty("SourceWidth", std::int64_t{ C.Value->SourceSize.Width }),
				TFormProperty("SourceHeight", std::int64_t{ C.Value->SourceSize.Height }),
				TFormProperty("DisplayWidth", std::int64_t{ C.Value->DisplaySize.Width }),
				TFormProperty("DisplayHeight", std::int64_t{ C.Value->DisplaySize.Height }),
				TFormProperty("ColorDepth", Dcl::Detail::ImageDepthValue(C.Value->Depth)), TFormProperty("Images", C.Value->Images) });
	for (const auto& List : Document.GetData().Nodes)
		if (IsImageConsumer(List))
		{
			const TImageListEditValue* Candidate = nullptr;
			for (const auto Key : ImageSourceKeys(List))
			{
				const auto R = std::get<TDocumentReference>(Value(List, *Catalog.RequireNodeEntry(List, "read component presentation").Type, Key));
				if (R.Id)
					if (const auto* C = Find(*R.Id))
					{
						Candidate = C;
						break;
					}
			}
			if (!Candidate)
				continue;
			if (List.Class == "THeaderControl")
			{
				const auto Sections =
					std::get<THeaderSections>(Value(List, *Catalog.RequireNodeEntry(List, "remap header sections").Type, "Sections"));
				const auto Values = Sections.GetValues();
				std::vector<THeaderSection> Rows(Values.begin(), Values.end());
				for (auto& Row : Rows)
				{
					if (Row.ImageIndex < 0)
						continue;
					const auto Index = Candidate->OriginalToFinal.at(Row.ImageIndex);
					Row.ImageIndex = Index ? static_cast<int>(*Index) : -1;
				}
				Edit.SetProperties(List.Id, std::array{ TFormProperty("Sections", THeaderSections(Rows)) });
				continue;
			}
			if (List.Class == "TComboBoxEx")
			{
				const auto Items = ImageComboItems(List, Catalog);
				const auto Values = Items.GetValues();
				std::vector<TComboExItem> Rows(Values.begin(), Values.end());
				for (auto& Row : Rows)
					for (auto* I : { &Row.ImageIndex, &Row.SelectedImageIndex, &Row.OverlayImageIndex })
						if (*I >= 0)
						{
							const auto Next = Candidate->OriginalToFinal.at(*I);
							*I = Next ? static_cast<int>(*Next) : -1;
						}
				Edit.SetProperties(List.Id, std::array{ TFormProperty("Items", TComboExItems(Rows)) });
				continue;
			}
			if (List.Class == "TListView")
			{
				const auto Items = std::get<TFormListItemCollection>(Value(List, TListView::StaticClass(), "Items"));
				auto Rows = std::vector<TFormListItem>(Items.GetValues().begin(), Items.GetValues().end());
				for (auto& R : Rows)
					if (R.ImageIndex)
						R.ImageIndex = Candidate->OriginalToFinal.at(*R.ImageIndex);
				Edit.SetProperties(List.Id, std::array{ TFormProperty("Items", TFormListItemCollection(Rows)) });
			}
			else
				for (const auto& Id : ImageSlotIds(Document, List))
				{
					const auto& Action = Node(Document, Id);
					std::vector<TFormProperty> Patch;
					for (const auto Key : ImageSlotKeys(Action))
					{
						const auto Index =
							std::get<std::int64_t>(Value(Action, *Catalog.RequireNodeEntry(Action, "read component presentation").Type, Key));
						if (Index < 0)
							continue;
						const auto& Next = Candidate->OriginalToFinal.at(static_cast<std::size_t>(Index));
						Patch.emplace_back(Key, Next ? static_cast<std::int64_t>(*Next) : std::int64_t{ -1 });
					}
					if (!Patch.empty())
						Edit.SetProperties(Id, Patch);
				}
		}
}

void ApplyImageEdit(TDocumentEdit& Edit, const TFormDocument& Document, const TFormNode& Image, const TDesignerComponentCatalog& Catalog,
	const TImageListEditValue& Candidate)
{
	ApplyImageEditCandidates(Edit, Document, Catalog, std::array{ TImageDocumentEdit{ Image.Id, &Candidate } });
}
