namespace
{
	bool GridSame(const TPropertyValue& A, const TPropertyValue& B)
	{
		if (A.index() != B.index())
			return false;
		return std::visit(
			[&](const auto& V)
			{
				using T = std::decay_t<decltype(V)>;
				if constexpr (std::is_same_v<T, TComponentRef<TComponent>>)
				{
					const auto& R = std::get<T>(B);
					return V.GetIdentity() == R.GetIdentity() && V.Get() == R.Get();
				}
				else
					return V == std::get<T>(B);
			},
			A);
	}

	std::string GridIdentity(TComponentRef<TComponent> Ref)
	{
		return Ref.GetIdentity() ? "component:" + std::to_string(Ref.GetIdentity()) : std::string{};
	}

	std::vector<std::pair<TComponentRef<TPropertyGrid>, TComponentRef<TComponent>>> GridTargetChain(
		TPropertyGrid& Grid, TComponentRef<TComponent> Target)
	{
		std::vector<std::pair<TComponentRef<TPropertyGrid>, TComponentRef<TComponent>>> Chain;
		unsigned Links = 0;
		while (Target.GetIdentity())
		{
			if (Links++ == 32)
				throw std::out_of_range("Property grid Target chain exceeds 32 links.");
			auto* C = Target.Get();
			if (!C)
			{
				if (Links == 1)
					throw std::invalid_argument("Property grid Target expired.");
				break;
			}
			Grid.CheckRelationship(*C);
			if (C->GetMode() != Grid.GetMode() || !C->IsConstructionComplete() || (!Grid.IsLoading() && C->IsLoading()))
				throw std::invalid_argument("Property grid Target requires a complete committed component in the same mode.");
			if (C == &Grid)
				throw std::invalid_argument("Property grid Target cycle.");
			if (!C->GetClassIdentity().IsA(TPropertyGrid::StaticIdentity()))
				break;
			auto* Next = static_cast<TPropertyGrid*>(C);
			for (const auto& Old : Chain)
				if (Old.first.Get() == Next)
					throw std::invalid_argument("Property grid Target cycle.");
			const auto Ref = Next->GetTarget();
			Chain.emplace_back(TComponentRef<TPropertyGrid>(*Next), Ref);
			Target = Ref;
		}
		return Chain;
	}

	void GridTargetGraph(const TComponentGraphNode& Node, const TComponentGraphView& Graph)
	{
		auto Target = Node.GetReference("Target", "GridTarget");
		std::array<std::string_view, 32> Seen;
		std::size_t Count = 0;
		while (Target)
		{
			if (Count == Seen.size())
				throw TComponentGraphError(TComponentGraphErrorKind::Reference, Node.Id, "Target", "Property grid Target chain exceeds 32 links.");
			if (*Target == Node.Id)
				throw TComponentGraphError(TComponentGraphErrorKind::Reference, Node.Id, "Target", "Property grid Target cycle.");
			const auto& N = Graph.Find(*Target);
			if (!N.IsClassAvailable())
			{
				Graph.Defer(N, "GridTarget");
				return;
			}
			for (std::size_t I = 0; I < Count; ++I)
				if (Seen[I] == N.Id)
					throw TComponentGraphError(TComponentGraphErrorKind::Reference, Node.Id, "Target", "Property grid Target cycle.");
			Seen[Count++] = N.Id;
			if (!N.RequireClass("GridTarget").IsA(TPropertyGrid::StaticIdentity()))
				return;
			Target = N.GetReference("Target", "GridTarget");
		}
	}
}

namespace Detail
{
	struct TGridBinding
	{
		struct TNode
		{
			TComponentRef<TComponent> Ref, Owner;
			const TClassDescriptor* Type = nullptr;
			std::string Id, Name;
			std::vector<TComponentRef<TComponent>> Children;
			std::vector<TPropertyAssignment> Values;
			std::vector<std::string> ReferenceIds;
			TComponentRef<TImageList> Images;
			std::uint64_t ImageVersion{};
		};

		std::vector<TNode> Nodes;
		TComponentRef<TPropertyGrid> InspectingGrid;
		std::shared_ptr<const TFormComponentSet> Metadata;
		TComponentRef<TComponent> FutureTarget;
		std::size_t Target = 0, ScopeCount = 0;
		std::unique_ptr<TMetadataRows> Plan;
		std::vector<TPropertyGridRow> Rows;

		const TNode* Find(TComponentRef<TComponent> Ref) const
		{
			for (const auto& N : Nodes)
				if (N.Ref.GetIdentity() == Ref.GetIdentity() && N.Ref.Get() == Ref.Get())
					return &N;
			return nullptr;
		}

		const TPropertyValue& Value(const TNode& N, std::string_view Name) const
		{
			for (const auto& V : N.Values)
				if (V.Name == Name)
					return V.Value;
			throw std::logic_error("Grid snapshot property is unavailable.");
		}

		bool StructureCurrent(std::size_t Count = SIZE_MAX) const
		{
			for (std::size_t I = 0; I < std::min(Count, Nodes.size()); ++I)
			{
				const auto& N = Nodes[I];
				auto* C = N.Ref.Get();
				if (!C || C->GetOwner() != N.Owner.Get() || C->GetComponentCount() != N.Children.size())
					return false;
				for (std::size_t J = 0; J < N.Children.size(); ++J)
					if (&C->GetComponent(J) != N.Children[J].Get())
						return false;
			}
			return true;
		}

		bool ValuesCurrent(const std::function<bool()>& Current) const
		{
			for (const auto& N : Nodes)
			{
				if (!Current() || !N.Ref)
					return false;
				const auto* Type = ApplicationCallback(
					[&]
					{
						return &Metadata->Describe(*N.Ref.Get());
					});
				if (!Current() || !N.Ref || Type != N.Type)
					return false;
				for (const auto& V : N.Values)
				{
					auto Actual = ApplicationCallback(
						[&]
						{
							return N.Type->FindProperty(V.Name)->Get(*N.Ref.Get());
						});
					if (!Current() || !N.Ref || !GridSame(Actual, V.Value))
						return false;
				}
			}
			return StructureCurrent();
		}
	};
}

namespace
{
	struct TGridGraph
	{
		struct TStorage
		{
			std::vector<TPropertyAssignment> Values;
			std::vector<TComponentGraphReference> References;
			std::vector<std::string_view> Children, Visual;
		};

		std::vector<TStorage> Storage;
		std::vector<TComponentGraphNode> Nodes;
		std::vector<TComponentGraphIndex> Index;
		TComponentGraphView View;

		TGridGraph(const Detail::TGridBinding& B, std::string_view Property, TComponentRef<TComponent> Candidate)
			: Storage(B.Nodes.size())
			, Nodes(B.Nodes.size())
		{
			Index.reserve(Nodes.size());
			for (std::size_t I = 0; I < Nodes.size(); ++I)
			{
				const auto& S = B.Nodes[I];
				auto& N = Nodes[I];
				auto& V = Storage[I];
				N.Id = S.Id;
				N.SetClass(S.Type->GetName(), S.Type);
				Index.push_back({ N.Id, I });
				if (const auto* Owner = B.Find(S.Owner))
					N.Owner = Owner->Id;
				for (const auto Child : S.Children)
					if (const auto* C = B.Find(Child))
						V.Children.push_back(C->Id);
				V.Values = S.Values;
				if (S.Ref.Get() == B.InspectingGrid.Get())
					for (auto& Cell : V.Values)
						if (Cell.Name == "Target")
							Cell.Value = B.FutureTarget;
				if (I == B.Target)
					for (auto& Value : V.Values)
						if (Value.Name == Property)
							Value.Value = Candidate;
				for (std::size_t J = 0; J < V.Values.size(); ++J)
				{
					const auto& Value = V.Values[J];
					if (const auto* R = std::get_if<TComponentRef<TComponent>>(&Value.Value))
					{
						std::optional<std::string_view> Id;
						if (R->GetIdentity())
						{
							if (const auto* C = B.Find(*R))
								Id = C->Id;
							else
								Id = S.ReferenceIds[J];
						}
						V.References.push_back({ Value.Name, Id });
						if (Value.Name == "Parent")
							N.Parent = Id;
					}
				}
				N.HasParent = S.Type->GetVisualCapabilities().Visual && !S.Type->GetVisualCapabilities().TopLevelOnly;
				if (auto* Object = S.Ref.Get(); Object && Object->GetClassIdentity().IsA(TWinControl::StaticIdentity()))
				{
					auto* C = static_cast<TWinControl*>(Object);
					for (std::size_t J = 0; J < C->GetControlCount(); ++J)
						if (const auto* Child = B.Find(TComponentRef<TComponent>(C->GetControl(J))))
							V.Visual.push_back(Child->Id);
				}
				N.Values = V.Values;
				N.References = V.References;
				N.Children = V.Children;
				N.VisualChildren = V.Visual;
			}
			std::sort(Index.begin(), Index.end(),
				[](const auto& A, const auto& C)
				{
					return A.Id < C.Id;
				});
			View.Root = B.Nodes.front().Id;
			View.Nodes = Nodes;
			View.Index = Index;
		}
	};

	bool GridReferenceValid(const Detail::TGridBinding& B, const TPropertyDescriptor& P, TComponentRef<TComponent> Candidate)
	{
		const auto& N = B.Nodes[B.Target];
		if (Candidate && P.GetReferenceType() && !B.Find(Candidate)->Type->IsA(*P.GetReferenceType()))
			return false;
		std::vector<TPropertyAssignment> Current;
		for (const auto& V : N.Values)
			if (N.Type->FindProperty(V.Name)->GetRole() == TPropertyRole::PersistentValue)
				Current.push_back(V);
		try
		{
			(void)N.Type->PreparePersistentPatch(Current, std::array{ TPropertyAssignment{ P.GetName(), Candidate } });
			TGridGraph Graph(B, P.GetName(), Candidate);
			for (std::size_t I = 0; I < Graph.Nodes.size(); ++I)
				B.Nodes[I].Type->ValidateGraph(Graph.Nodes[I], Graph.View);
			return true;
		}
		catch (const std::invalid_argument&)
		{
			return false;
		}
		catch (const std::out_of_range&)
		{
			return false;
		}
	}

	class TGridSource final : public TMetadataPresentationSource
	{
	public:
		const Detail::TGridBinding& Binding;
		std::size_t At;
		std::string_view ChoiceProperty;

		TGridSource(const Detail::TGridBinding& B, std::size_t I, std::string_view Choices = {})
			: Binding(B)
			, At(I)
			, ChoiceProperty(Choices)
		{
		}

		const TClassDescriptor& GetType() const override
		{
			return *Binding.Nodes[At].Type;
		}

		TMetadataValue Read(std::string_view Name) const override
		{
			return Detail::FrameworkCallback(
				[&]() -> TMetadataValue
				{
					const auto& Node = Binding.Nodes[At];
					const TPropertyValue Future(Binding.FutureTarget);
					const auto& V = Node.Ref.Get() == Binding.InspectingGrid.Get() && Name == "Target" ? Future : Binding.Value(Node, Name);
					if (const auto* R = std::get_if<TComponentRef<TComponent>>(&V))
					{
						TMetadataReferenceValue Value;
						Value.Token = Detail::Wide(GridIdentity(*R));
						if (!R->GetIdentity())
							Value.Label = L"(none)";
						else if (!*R)
							Value.Label = L"(expired)";
						else if (const auto* N = Binding.Find(*R))
							Value.Label = Label(*N);
						else
							Value.Label = L"(outside scope)";
						const auto* P = GetType().FindProperty(Name);
						if (At == Binding.Target && Name == ChoiceProperty && P->GetRole() == TPropertyRole::PersistentValue)
						{
							if (GridReferenceValid(Binding, *P, {}))
								Value.Choices.emplace_back(L"(none)", L"");
							for (std::size_t I = 0; I < Binding.ScopeCount; ++I)
							{
								const auto& N = Binding.Nodes[I];
								if (GridReferenceValid(Binding, *P, N.Ref))
									Value.Choices.emplace_back(Label(N), Detail::Wide(N.Id));
							}
						}
						return Value;
					}
					return MetadataValue(V);
				});
		}

		std::unique_ptr<TMetadataPresentationSource> Follow(const TMetadataContextStep& Step) const override
		{
			return Detail::FrameworkCallback(
				[&]() -> std::unique_ptr<TMetadataPresentationSource>
				{
					const auto& N = Binding.Nodes[At];
					auto Ref = Step.Kind == TMetadataContextStepKind::Owner ? N.Owner
						: N.Ref.Get() == Binding.InspectingGrid.Get() && Step.Property == "Target"
						? Binding.FutureTarget
						: std::get<TComponentRef<TComponent>>(Binding.Value(N, Step.Property));
					const auto* Found = Binding.Find(Ref);
					return Found ? std::make_unique<TGridSource>(Binding, static_cast<std::size_t>(Found - Binding.Nodes.data())) : nullptr;
				});
		}

	private:
		std::wstring Label(const Detail::TGridBinding::TNode& N) const
		{
			std::wstring Path = Detail::Wide(N.Name.empty() ? N.Id : N.Name);
			auto* P = Binding.Find(N.Owner);
			while (P)
			{
				Path = Detail::Wide(P->Name.empty() ? P->Id : P->Name) + L"/" + Path;
				P = Binding.Find(P->Owner);
			}
			return Path + L" : " + Detail::Wide(N.Type->GetName()) + L" [" + Detail::Wide(N.Id) + L"]";
		}
	};

	void GridRowPresentation(const TMetadataRowPlan& P, TPropertyGridRow& R)
	{
		const auto* Property = P.GetProperty();
		if (!Property)
			return;
		const auto& Context = P.GetContext();
		if (R.Editor == TPropertyEditorKind::Choice && R.Choices.size() == 2 && R.Choices[0].Token == L"false" && R.Choices[1].Token == L"true")
			R.Presentation = TGridFace::CheckBox;
		else if (!P.IsRecordMember() && !Property->GetSetMembers().empty())
		{
			R.Presentation = TGridFace::Buttons;
			for (const auto& M : Property->GetSetMembers())
				R.Buttons.push_back({ Detail::Wide(M.Name), {}, M.Bit, {} });
		}
		else if (const auto& Range = Context.IntegerRange; Range && R.Editor == TPropertyEditorKind::Text && !P.IsRecordMember())
		{
			R.Presentation = TGridFace::Slider;
			R.Min = Range->Min;
			R.Max = Range->Max;
			R.Step = Range->Step;
		}
		if (R.Editor != TPropertyEditorKind::Dialog)
			return;
		if (const auto* Font = std::get_if<TFontValue>(&R.DialogValue))
		{
			const auto Basis = std::holds_alternative<TParentFont>(*Font) && Context.FontOptions && Context.FontOptions->InheritedFont
				? *Context.FontOptions->InheritedFont
				: *Font;
			if (const auto* F = std::get_if<TExplicitFont>(&Basis))
				R.FontBasis = *F;
			else
			{
				NONCLIENTMETRICSW Metrics{ sizeof(Metrics) };
				GridRequire(SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(Metrics), &Metrics, 0, 96) != FALSE, "Read inspector font");
				const auto& Face = Metrics.lfMessageFont;
				R.FontBasis = TExplicitFont{ Face.lfFaceName, MulDiv(std::abs(Face.lfHeight), 72 * 64, 96), static_cast<int>(Face.lfWeight),
					Face.lfItalic != 0, Face.lfUnderline != 0, Face.lfStrikeOut != 0 };
			}
			R.Presentation = TGridFace::Buttons;
			using Glyph = TPropertyGridButtonGlyph;
			R.Buttons = { { L"Bold", {}, 1, {}, Glyph::Bold }, { L"Italic", {}, 2, {}, Glyph::Italic }, { L"Underline", {}, 4, {}, Glyph::Underline },
				{ L"Strikeout", {}, 8, {}, Glyph::Strikeout } };
		}
		else if (const auto* Color = std::get_if<TColorValue>(&R.DialogValue); Color && R.Preview == TPropertyPreview::Color)
		{
			auto Entries = Detail::PaletteEntries({}, {});
			if (std::ranges::none_of(Entries,
					[&](const auto& Entry)
					{
						return Entry.Value == *Color;
					}))
				Entries.insert(Entries.begin(), { R.Value, *Color });
			for (const auto& Entry : Entries)
			{
				auto Token = std::to_wstring(R.Choices.size());
				if (Entry.Value == *Color)
				{
					R.ChoiceToken = Token;
					R.Value = Entry.Name;
				}
				R.Choices.emplace_back(Entry.Name, Token);
				R.ChoicePreviews.push_back({ Entry.Value == *Color ? R.PreviewColor : Entry.Value, {} });
			}
		}
		else if (const auto* Index = std::get_if<std::int64_t>(&R.DialogValue); Index && R.Preview == TPropertyPreview::Image && Context.ImageOptions)
		{
			const auto& Images = Context.ImageOptions->Images;
			R.Choices.emplace_back(L"None", L"-1");
			R.ChoicePreviews.emplace_back();
			R.ChoiceToken = std::to_wstring(*Index);
			for (std::size_t I = 0; I < Images.GetCount(); ++I)
			{
				auto Text = std::to_wstring(I);
				R.Choices.emplace_back(Text, Text);
				R.ChoicePreviews.push_back({ TParentColor{}, Images.GetAsset(I) });
			}
		}
	}

	std::shared_ptr<Detail::TGridBinding> PrepareGridBinding(
		TComponentRef<TComponent> Target, const std::function<bool()>& Current, TPropertyGrid& Grid, std::string_view ChoiceProperty = {})
	{
		auto B = std::make_shared<Detail::TGridBinding>();
		if (!Target)
			return B;
		B->InspectingGrid = TComponentRef<TPropertyGrid>(Grid);
		B->FutureTarget = Target;
		B->Metadata = Grid.GetConstructionContext().GetMetadata();
		const auto AddRoot = [&](TComponent& Start)
		{
			auto* Root = &Start;
			while (Root->GetOwner())
				Root = Root->GetOwner();
			if (B->Find(TComponentRef<TComponent>(*Root)))
				return;
			std::vector<TComponentRef<TComponent>> Pending{ TComponentRef<TComponent>(*Root) };
			for (std::size_t I = 0; I < Pending.size(); ++I)
			{
				auto* C = Pending[I].Get();
				if (!C)
					throw std::logic_error("Grid ownership scope expired.");
				Detail::TGridBinding::TNode N;
				N.Ref = Pending[I];
				N.Id = GridIdentity(N.Ref);
				N.Name = C->GetName();
				if (C->GetOwner())
					N.Owner = TComponentRef<TComponent>(*C->GetOwner());
				for (std::size_t J = 0; J < C->GetComponentCount(); ++J)
					N.Children.emplace_back(C->GetComponent(J));
				Pending.insert(Pending.end(), N.Children.begin(), N.Children.end());
				B->Nodes.push_back(std::move(N));
			}
		};
		AddRoot(*Target.Get());
		B->ScopeCount = B->Nodes.size();
		for (std::size_t I = 0; I < B->Nodes.size(); ++I)
		{
			const auto Ref = B->Nodes[I].Ref;
			if (!Current() || !Ref)
				throw std::logic_error("Grid binding scope expired while reading metadata.");
			if (!Ref.Get()->IsConstructionComplete() || Ref.Get()->IsLoading())
				throw std::logic_error("Grid metadata requires a committed ownership scope.");
			const auto& Type = Detail::ApplicationCallback(
				[&]() -> const TClassDescriptor&
				{
					return B->Metadata->Describe(*Ref.Get());
				});
			if (!Current() || !Ref)
				throw std::logic_error("Grid binding was superseded while reading metadata.");
			B->Nodes[I].Type = &Type;
			std::vector<TPropertyAssignment> Values;
			std::vector<std::string> Ids;
			for (const auto* P : Type.GetEffectiveProperties())
			{
				auto V = Detail::ApplicationCallback(
					[&]
					{
						return P->Get(*Ref.Get());
					});
				if (!Current() || !Ref)
					throw std::logic_error("Grid binding was superseded while reading values.");
				if (const auto* R = std::get_if<TComponentRef<TComponent>>(&V))
				{
					Ids.push_back(GridIdentity(*R));
					const auto Expand = Ref.Get() == &Grid && P->GetName() == "Target" ? Target : *R;
					if (Expand)
					{
						if (&Expand.Get()->GetContext() != &Target.Get()->GetContext() || Expand.Get()->GetMode() != Target.Get()->GetMode())
							throw std::invalid_argument("Grid metadata returned a reference in another context or mode.");
						AddRoot(*Expand.Get());
					}
				}
				else
					Ids.emplace_back();
				Values.push_back({ P->GetName(), std::move(V) });
			}
			B->Nodes[I].Values = std::move(Values);
			B->Nodes[I].ReferenceIds = std::move(Ids);
			if (auto* Object = Ref.Get(); Object && Object->GetClassIdentity().IsA(TImageList::StaticIdentity()))
			{
				auto& Images = static_cast<TImageList&>(*Object);
				B->Nodes[I].Images = TComponentRef<TImageList>(Images);
				B->Nodes[I].ImageVersion = Detail::ImageRevision(Images);
			}
			if (Ref.Get() == Target.Get())
				B->Target = I;
		}
		if (!B->StructureCurrent() || !Current())
			throw std::logic_error("Grid ownership scope changed during preparation.");
		auto Snapshot = CaptureMetadataRows(TGridSource(*B, B->Target, ChoiceProperty));
		B->Plan = std::make_unique<TMetadataRows>(std::span(&Snapshot, 1),
			TMetadataRowOptions{ TMetadataRowPolicy::Runtime, true,
				ChoiceProperty.empty() ? TMetadataRowOptions::TReferenceChoices::OnDemand : TMetadataRowOptions::TReferenceChoices::Prepared });
		for (const auto& P : B->Plan->GetRows())
		{
			auto Row = P.GetRow();
			GridRowPresentation(P, Row);
			if (Row.Editor == TPropertyEditorKind::Reference && P.GetProperty())
			{
				const auto& Reference = std::get<TComponentRef<TComponent>>(B->Value(B->Nodes[B->Target], P.GetProperty()->GetName()));
				if (Reference.GetIdentity())
				{
					const auto* Candidate = B->Find(Reference);
					if (!Reference || !Candidate || static_cast<std::size_t>(Candidate - B->Nodes.data()) >= B->ScopeCount)
						Row.UnlistedReference = true;
				}
			}
			B->Rows.push_back(std::move(Row));
		}
		std::vector<const TClassDescriptor*> Chain;
		for (auto* T = B->Nodes[B->Target].Type; T; T = T->GetBase())
			Chain.push_back(T);
		for (auto C = Chain.rbegin(); C != Chain.rend(); ++C)
			for (const auto& E : (*C)->GetDeclaredEvents())
			{
				if (B->Nodes[B->Target].Type->FindEvent(E.GetName()) != &E)
					continue;
				if (!Current() || !Target)
					throw std::logic_error("Grid binding changed while reading events.");
				auto Value = Detail::ApplicationCallback(
					[&]
					{
						const auto& Event = E.Get(*Target.Get());
						return std::pair{ Event.GetBindingKind(), std::string(Event.GetSymbol()) };
					});
				if (!Current() || !Target)
					throw std::logic_error("Grid binding changed while reading events.");
				TPropertyGridRow Row;
				Row.Key = "event:" + std::string(E.GetName());
				Row.Name = Detail::Wide(E.GetName());
				Row.ReadOnly = true;
				Row.Description = std::wstring(E.GetDescription()) + L"\nEvent bindings are read-only.";
				Row.Value = Value.first == TEventBindingKind::Empty ? L"(unbound)"
					: Value.first == TEventBindingKind::Runtime     ? L"Runtime"
																	: L"Named: " + Detail::Wide(Value.second);
				B->Rows.push_back(std::move(Row));
			}
		return B;
	}
}

TComponentRef<TComponent> TPropertyGrid::GetTarget() const
{
	GetContext().CheckThread();
	return Grid_->Target;
}

struct Detail::TCollectionAccess::TGridTargetWrite final : TPreparedPropertyWrite
{
	TComponentRef<TPropertyGrid> Grid;
	TComponentRef<TComponent> Value;
	std::uint64_t Serial;
	std::vector<std::pair<TComponentRef<TPropertyGrid>, TComponentRef<TComponent>>> Chain;
	std::shared_ptr<TGridBinding> Binding;
	std::unique_ptr<TPreparedGridRows> Rows;
	bool Pending;

	TGridTargetWrite(TPropertyGrid& C, TComponentRef<TComponent> V, bool Projection = false, bool AcceptedRefresh = false)
		: Grid(C)
		, Value(V)
		, Serial(C.Grid_->BindingSerial)
		, Chain(GridTargetChain(C, V))
		, Pending(C.IsLoading() || (!C.HandleAllocated() && !Projection))
	{
		if (Value && !C.GetConstructionContext().GetMetadata())
			throw std::invalid_argument(
				"Property grid inspection of " + std::string(Value.Get()->GetClassIdentity().GetName()) + " requires a component set.");
		if (Serial == UINT64_MAX || C.Grid_->Generation > UINT64_MAX - 2)
			throw std::overflow_error("Property grid binding generation exhausted.");
		const auto Current = [&]
		{
			return Grid && C.Grid_->BindingSerial == Serial && (!Value.GetIdentity() || Value);
		};
		if (Value && !Pending)
			Binding = PrepareGridBinding(Value, Current, C);
		if (!Current())
			throw std::logic_error("Property grid Target preparation was superseded.");
		Rows = Pending ? std::make_unique<TPreparedGridRows>()
					   : C.PrepareRows(Binding ? std::span<const TPropertyGridRow>(Binding->Rows) : std::span<const TPropertyGridRow>{},
							 Value.GetIdentity() != 0, C.Grid_->Sort);
		if (Binding && C.GetMode() == TCreationMode::Runtime && C.GetOnGetRowImage().GetBindingKind() != TEventBindingKind::Empty)
		{
			for (auto& Row : Rows->Rows)
			{
				const auto* Plan = Binding->Plan->Find(Row.Key);
				const auto* Property = Plan ? Plan->GetProperty() : nullptr;
				TPropertyGridRowImage Request{ Row.Key, GridCategoryRow(Row) ? Row.Name : Row.Category,
					Property ? Property->GetName() : std::string_view{} };
				ApplicationCallback(
					[&]
					{
						C.GetOnGetRowImage().Invoke(Request);
					});
				if (!Current())
					throw std::logic_error("Property grid Target preparation was superseded.");
				Row.ImageIndex = ItemImageIndex(Request.ImageIndex);
			}
		}
		if (Pending || !Projection)
			Rows->Members = PrepareGridAccessibleMembers(*C.Grid_, Rows->Rows, true);
		Rows->Close = !AcceptedRefresh;
		Rows->Discard = !AcceptedRefresh && !C.Grid_->Accepting && (!C.Grid_->Editing.empty() || C.Grid_->DialogLease);
		if (Rows->Discard)
			Rows->DiscardMessage = L"Pending property edit discarded because its Target or view changed.";
		if (!IsCurrent())
			throw std::logic_error("Property grid Target preparation was superseded.");
	}

	bool IsCurrent() const override
	{
		if (!Grid || Grid.Get()->Grid_->BindingSerial != Serial || (Value.GetIdentity() && !Value))
			return false;
		for (const auto& C : Chain)
			if (!C.first || C.first.Get()->GetTarget().Get() != C.second.Get() || C.first.Get()->GetTarget().GetIdentity() != C.second.GetIdentity())
				return false;
		return !Binding ||
			Binding->ValuesCurrent(
				[&]
				{
					return Grid && Grid.Get()->Grid_->BindingSerial == Serial && Value;
				});
	}

	void Publish() noexcept override
	{
		auto& C = *Grid.Get();
		C.Grid_->Target = Value;
		C.Grid_->Binding.swap(Binding);
		C.Grid_->BindingPending = Pending && Value.GetIdentity() != 0;
		Rows->BindingSerial = ++C.Grid_->BindingSerial;
		C.Grid_->Error.clear();
		C.PublishRows(*Rows);
	}

	void Complete() override
	{
		if (Grid && !Pending)
			Grid.Get()->CompleteRows(*Rows);
	}
};

struct Detail::TPreparedGridPreview
{
	std::unique_ptr<TCollectionAccess::TGridTargetWrite> Write;
};

std::shared_ptr<Detail::TPreparedGridPreview> Detail::TCollectionAccess::PrepareGridPreview(TPropertyGrid& Grid)
{
	if (!Grid.Grid_->Target.GetIdentity())
		return {};
	auto P = std::make_shared<TPreparedGridPreview>();
	P->Write = std::make_unique<TGridTargetWrite>(Grid, Grid.Grid_->Target, true);
	return P;
}

void Detail::TCollectionAccess::InstallGridPreview(const std::shared_ptr<TPreparedGridPreview>& P) noexcept
{
	P->Write->Publish();
}

std::shared_ptr<Detail::TPreparedControlPresentation> TPropertyGrid::PrepareNativePresentation(TDpi)
{
	auto Prepared = Detail::TCollectionAccess::PrepareGridPreview(*this);
	if (!Prepared)
		return {};

	struct TPresentation final : Detail::TPreparedControlPresentation
	{
		std::shared_ptr<Detail::TPreparedGridPreview> View;

		explicit TPresentation(std::shared_ptr<Detail::TPreparedGridPreview> V)
			: View(std::move(V))
		{
		}

		Detail::TNativePresentationPhase GetPhase() const noexcept override
		{
			return Detail::TNativePresentationPhase::Rows;
		}

		bool IsCurrent() const override
		{
			return View->Write->IsCurrent();
		}

		void Publish() noexcept override
		{
			Detail::TCollectionAccess::InstallGridPreview(View);
		}

		bool Complete(Detail::TNativePresentationMode Mode) override
		{
			if (!Detail::NativePresentationCurrent(IsCurrent(), Mode, "Grid DPI presentation was superseded."))
				return false;
			View->Write->Complete();
			return true;
		}

		void Abandon() noexcept override
		{
		}

		void FinishSourceChange() override
		{
		}
	};

	return std::make_shared<TPresentation>(std::move(Prepared));
}

std::unique_ptr<TPreparedPropertyWrite> Detail::TCollectionAccess::PrepareGridTarget(
	TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
{
	return std::make_unique<TGridTargetWrite>(DescriptorReceiver<TPropertyGrid>(C), std::get<TComponentRef<TComponent>>(Values[0]));
}

std::vector<TMetadataChoice> TPropertyGrid::ResolveBoundChoices(std::string_view Key)
{
	const TComponentRef<TPropertyGrid> Self(*this);
	const auto Serial = Grid_->BindingSerial, Generation = Grid_->Generation;
	const auto BoundControl = Grid_->Target;
	const auto Members = Grid_->Members;
	const auto Current = [&]
	{
		return Self && BoundControl && Self.Get()->Grid_->BindingSerial == Serial && Self.Get()->Grid_->Generation == Generation &&
			Self.Get()->Grid_->Target.GetIdentity() == BoundControl.GetIdentity() && Self.Get()->Grid_->Members == Members;
	};
	if (!Current())
		throw std::logic_error("The property choice binding has expired.");
	const auto Binding = Grid_->Binding;
	const auto* Published = Binding ? Binding->Plan->Find(Key) : nullptr;
	if (!Published || !Published->GetProperty())
		throw std::logic_error("The property choice binding is unavailable.");
	const std::string Property(Published->GetProperty()->GetName());
	const auto Live = PrepareGridBinding(BoundControl, Current, *this, Property);
	const auto* Plan = Live->Plan->Find(Key);
	if (!Plan || !Plan->GetProperty() || Plan->GetProperty()->GetKind() != TValueKind::ComponentReference)
		throw std::logic_error("The reference property is no longer available.");
	auto Choices = Plan->GetRow().Choices;
	if (!Current() || !Live->StructureCurrent())
		throw std::logic_error("The reference choice scope changed.");
	return Choices;
}

void TPropertyGrid::SetTarget(TComponentRef<TComponent> Value)
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	if (Grid_->Target.GetIdentity() == Value.GetIdentity() && Grid_->Target.Get() == Value.Get())
		return;
	if (Value.GetIdentity() && !Value)
		throw std::invalid_argument("Property grid Target expired.");
	auto Prepared = std::make_unique<Detail::TCollectionAccess::TGridTargetWrite>(*this, Value);
	Prepared->Publish();
	Prepared->Complete();
}

void TPropertyGrid::RefreshView()
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	if (IsLoading())
		throw std::logic_error("Property grid refresh requires a committed component.");
	if (!Grid_->Target.GetIdentity())
		return;
	if (Grid_->Target.GetIdentity() && !Grid_->Target)
	{
		(void)CheckBinding();
		return;
	}
	auto Prepared = std::make_unique<Detail::TCollectionAccess::TGridTargetWrite>(*this, Grid_->Target, true);
	Prepared->Publish();
	Prepared->Complete();
}

bool TPropertyGrid::CheckBinding()
{
	auto& S = *Grid_;
	if (S.Target.GetIdentity() && !S.Target)
	{
		if (S.Binding || !S.Rows.empty() || !S.Editing.empty())
		{
			const TComponentRef<TPropertyGrid> Self(*this);
			const bool PendingEdit = !S.Editing.empty();
			if (S.BindingSerial == UINT64_MAX)
				throw std::overflow_error("Property grid binding generation exhausted.");
			auto Members = Detail::PrepareGridAccessibleMembers(S, {}, true);
			const auto Serial = ++S.BindingSerial;
			S.Rows.clear();
			S.Visible.clear();
			S.Included.clear();
			S.Selected.clear();
			S.Binding.reset();
			S.BindingPending = false;
			S.Members = std::move(Members);
			Detail::TNativeAccessibilityAccess::RetireMissingParts(*this, S.Members->All);
			++S.Meaning;
			S.Error = L"The property grid Target expired.";
			CloseEditor();
			if (Self && S.BindingSerial == Serial)
			{
				Invalidate();
				if (PendingEdit)
					Detail::ApplicationCallback(
						[&]
						{
							OnError_.Invoke();
						});
			}
		}
		return false;
	}
	if (S.BindingPending && !IsLoading())
		RefreshView();
	return !S.Target.GetIdentity() || static_cast<bool>(S.Binding);
}
