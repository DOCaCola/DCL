namespace
{
	struct TGridStaleEdit
	{
	};

	bool GridSameContext(const TMetadataEditorContext& A, const TMetadataEditorContext& B)
	{
		if (A.Hidden != B.Hidden || A.SingleSelection != B.SingleSelection || A.Name != B.Name || A.ReadOnlyReason != B.ReadOnlyReason ||
			A.IntegerRange != B.IntegerRange || A.Editor != B.Editor || A.Choices != B.Choices || A.DialogValue != B.DialogValue ||
			A.ListKind != B.ListKind || A.ImageSourceToken != B.ImageSourceToken || A.ListImageSourceTokens != B.ListImageSourceTokens ||
			A.RemapImageSource != B.RemapImageSource || A.Members != B.Members || A.ImageOptions.has_value() != B.ImageOptions.has_value() ||
			A.FontOptions.has_value() != B.FontOptions.has_value() || A.ColorOptions.has_value() != B.ColorOptions.has_value())
			return false;
		if (A.FontOptions && (A.FontOptions->InheritedFont != B.FontOptions->InheritedFont || A.FontOptions->Styles != B.FontOptions->Styles))
			return false;
		if (A.ColorOptions &&
			(A.ColorOptions->ParentColor != B.ColorOptions->ParentColor || A.ColorOptions->SemanticDefault != B.ColorOptions->SemanticDefault))
			return false;
		if (!A.ImageOptions)
			return true;
		const auto& X = *A.ImageOptions;
		const auto& Y = *B.ImageOptions;
		return X.SourceSize == Y.SourceSize && X.DisplaySize == Y.DisplaySize && X.Depth == Y.Depth && X.Images == Y.Images && X.Mode == Y.Mode &&
			X.ProfileEditable == Y.ProfileEditable && X.SelectedIndex == Y.SelectedIndex && X.ReferencedIndices == Y.ReferencedIndices;
	}

	class TGridCurrentSource final : public TMetadataPresentationSource
	{
	public:
		const Detail::TGridBinding& Binding;
		std::size_t At;
		const std::function<bool()>& Current;

		TGridCurrentSource(const Detail::TGridBinding& B, std::size_t I, const std::function<bool()>& C)
			: Binding(B)
			, At(I)
			, Current(C)
		{
		}

		void Require() const
		{
			if (!Current() || !Binding.Nodes[At].Ref)
				throw TGridStaleEdit{};
		}

		const TClassDescriptor& GetType() const override
		{
			Require();
			const auto& N = Binding.Nodes[At];
			const auto* Type = Detail::ApplicationCallback(
				[&]
				{
					return &Binding.Metadata->Describe(*N.Ref.Get());
				});
			Require();
			if (Type != N.Type)
				throw TGridStaleEdit{};
			return *Type;
		}

		TPropertyValue Value(std::string_view Name) const
		{
			const auto& Type = GetType();
			const auto* P = Type.FindProperty(Name);
			if (!P)
				throw TGridStaleEdit{};
			auto V = Detail::ApplicationCallback(
				[&]
				{
					return P->Get(*Binding.Nodes[At].Ref.Get());
				});
			Require();
			return V;
		}

		TMetadataValue Read(std::string_view Name) const override
		{
			auto V = Value(Name);
			if (const auto* Ref = std::get_if<TComponentRef<TComponent>>(&V))
			{
				// Check the live token against the edit basis. Choice enumeration and
				// assignment constraints are resolved afresh at admission.
				auto R = std::get<TMetadataReferenceValue>(TGridSource(Binding, At).Read(Name));
				const auto Token = Detail::Wide(GridIdentity(*Ref));
				if (R.Token != Token)
				{
					if (!Ref->GetIdentity())
						R.Label = L"(none)";
					else if (!*Ref)
						R.Label = L"(expired)";
					else if (const auto* N = Binding.Find(*Ref))
						R.Label = Detail::Wide(N->Id);
					else
						R.Label = L"(outside scope)";
				}
				R.Token = Token;
				Require();
				return R;
			}
			return MetadataValue(V);
		}

		std::unique_ptr<TMetadataPresentationSource> Follow(const TMetadataContextStep& Step) const override
		{
			Require();
			const auto& N = Binding.Nodes[At];
			const auto Ref = Step.Kind == TMetadataContextStepKind::Owner
				? (N.Ref.Get()->GetOwner() ? TComponentRef<TComponent>(*N.Ref.Get()->GetOwner()) : TComponentRef<TComponent>{})
				: std::get<TComponentRef<TComponent>>(Value(Step.Property));
			Require();
			if (!Ref.GetIdentity())
				return {};
			const auto* Found = Binding.Find(Ref);
			if (!Found || !Ref)
				throw TGridStaleEdit{};
			return std::make_unique<TGridCurrentSource>(Binding, static_cast<std::size_t>(Found - Binding.Nodes.data()), Current);
		}
	};
}

namespace Detail
{
	struct TGridEditLease
	{
		std::shared_ptr<TGridBinding> Binding;
		const TMetadataRowPlan* Row = nullptr;
		const TPropertyGroupDescriptor* Group = nullptr;
		std::vector<TPropertyAssignment> Values;
		std::vector<std::pair<TComponentRef<TImageList>, std::uint64_t>> Images;
		std::function<bool()> BasisCurrent;

		bool PublicationCurrent() const
		{
			if (!BasisCurrent() || !Binding->StructureCurrent(Binding->ScopeCount))
				return false;
			for (const auto& Image : Images)
				if (!Image.first || ImageRevision(*Image.first.Get()) != Image.second)
					return false;
			return true;
		}

		bool Current() const
		{
			try
			{
				if (!PublicationCurrent())
					return false;
				const auto& N = Binding->Nodes[Binding->Target];
				TGridCurrentSource Source(*Binding, Binding->Target, BasisCurrent);
				const auto& Type = Source.GetType();
				const auto* P = Row->GetProperty();
				if (Type.FindProperty(P->GetName()) != P)
					return false;
				const TPropertyGroupDescriptor* ActualGroup = nullptr;
				for (const auto* G : Type.GetEffectiveGroups())
					if (std::find(G->GetMembers().begin(), G->GetMembers().end(), P->GetName()) != G->GetMembers().end())
						ActualGroup = G;
				if (Group != ActualGroup)
					return false;
				for (const auto& V : Values)
					if (!GridSame(Source.Value(V.Name), V.Value))
						return false;
				if (const auto* Provider = P->GetMetadataProvider())
				{
					const auto Context = Provider->Prepare(Source, *P);
					const auto* Owner = Row->IsRecordMember() ? Binding->Plan->Find(Row->GetRow().Parent) : Row;
					if (!BasisCurrent() || !N.Ref || !GridSameContext(Context, Owner->GetContext()))
						return false;
				}
				return PublicationCurrent();
			}
			catch (const TGridStaleEdit&)
			{
				return false;
			}
		}
	};
}

std::shared_ptr<Detail::TGridEditLease> TPropertyGrid::PrepareBoundEdit(std::string_view Key, std::uint64_t Generation)
{
	if (!Grid_->Target.GetIdentity())
		return {};
	const auto B = Grid_->Binding;
	if (!B)
		throw std::logic_error("Property grid binding is unavailable.");
	const auto* Row = B->Plan->Find(Key);
	if (!Row || !Row->GetProperty())
		throw std::logic_error("Bound edit requires a property row.");
	auto Lease = std::make_shared<Detail::TGridEditLease>();
	Lease->Binding = B;
	Lease->Row = Row;
	const auto& N = B->Nodes[B->Target];
	const auto* P = Row->GetProperty();
	for (const auto* G : N.Type->GetEffectiveGroups())
		if (std::find(G->GetMembers().begin(), G->GetMembers().end(), P->GetName()) != G->GetMembers().end())
			Lease->Group = G;
	const auto Add = [&](std::string_view Member)
	{
		Lease->Values.push_back({ Member, B->Value(N, Member) });
	};
	if (Lease->Group)
		for (const auto& Member : Lease->Group->GetMembers())
			Add(Member);
	else
		Add(P->GetName());
	const auto Pin = [&](TComponentRef<TComponent> Ref)
	{
		const auto* Node = B->Find(Ref);
		if (!Node || !Node->Images)
			throw std::logic_error("Declared image source is unavailable.");
		Lease->Images.emplace_back(Node->Images, Node->ImageVersion);
	};
	const auto& Context = Row->GetContext();
	if (Context.RemapImageSource)
		Pin(N.Ref);
	const auto PinToken = [&](const std::wstring& Token)
	{
		if (Token.empty())
			return;
		const auto Found = std::find_if(B->Nodes.begin(), B->Nodes.end(),
			[&](const auto& E)
			{
				return Detail::Wide(E.Id) == Token;
			});
		if (Found == B->Nodes.end())
			throw std::logic_error("Declared image source token is unavailable.");
		Pin(Found->Ref);
	};
	PinToken(Context.ImageSourceToken);
	for (const auto& Token : Context.ListImageSourceTokens)
		PinToken(Token);
	const TComponentRef<TPropertyGrid> Self(*this);
	const auto Serial = Grid_->BindingSerial;
	const auto Window = GetHandle();
	const std::string OwnedKey(Key);
	Lease->BasisCurrent = [Self, Serial, Generation, Window, OwnedKey, Target = Grid_->Target]
	{
		return Self && Target && Self.Get()->Grid_->BindingSerial == Serial && Self.Get()->Grid_->Generation == Generation &&
			Self.Get()->GetHandle() == Window &&
			(Self.Get()->HasPendingEdit() ? Self.Get()->Grid_->Editing : Self.Get()->Grid_->Selected) == OwnedKey &&
			Self.Get()->Grid_->Target.GetIdentity() == Target.GetIdentity();
	};
	return Lease;
}

void TPropertyGrid::RetireBoundView()
{
	auto& S = *Grid_;
	auto Members = Detail::PrepareGridAccessibleMembers(S, {}, true);
	S.Rows.clear();
	S.Visible.clear();
	S.Selected.clear();
	S.Binding.reset();
	S.BindingPending = false;
	S.Members = std::move(Members);
	Detail::TNativeAccessibilityAccess::RetireMissingParts(*this, S.Members->All);
	++S.Meaning;
	CloseEditor();
	Invalidate();
}

TPropertyAcceptResult TPropertyGrid::AcceptBoundValue(const TPropertyGridEdit& Edit, bool& Changed, std::uint64_t& Serial, bool& Discarded)
{
	auto& S = *Grid_;
	const TComponentRef<TPropertyGrid> Self(*this);
	const auto Lease = S.EditLease;
	const auto Stale = [&]() -> TPropertyAcceptResult
	{
		if (Self && S.EditLease == Lease)
		{
			Discarded = HasPendingEdit();
			if (Discarded)
				CloseEditor();
		}
		return { false, L"Pending property edit discarded because its Target, property, scope or value changed." };
	};
	Changed = false;
	Serial = S.BindingSerial;
	Discarded = false;
	if (!Lease || !Lease->Current())
		return Stale();
	const auto& B = *Lease->Binding;
	const auto BoundControl = B.Nodes[B.Target].Ref;
	const auto* P = Lease->Row->GetProperty();
	TMetadataPatchResult Patch;
	if (Edit.DialogValue)
		Patch = B.Plan->ConvertDialog(Edit.Key, *Edit.DialogValue);
	else
	{
		auto Converted = [&]
		{
			if (P->GetKind() != TValueKind::ComponentReference)
				return B.Plan->Convert(Edit.Key, Edit.Text, Lease->Row->GetRow().Choices, Edit.Choice);
			const auto Choices = ResolveChoices(Edit.Key);
			if (!Lease->Current())
				return TMetadataTextResult{ {}, L"The property choice scope changed." };
			if (Choices != S.EditingChoices)
				return TMetadataTextResult{ {}, L"The reference choices changed; select the property again." };
			return B.Plan->Convert(Edit.Key, Edit.Text, Choices, Edit.Choice);
		}();
		if (!Converted.Value)
			return { false, std::move(Converted.Error) };
		if (const auto* Ref = std::get_if<TMetadataReferenceValue>(&*Converted.Value))
		{
			TComponentRef<TComponent> Candidate;
			if (!Ref->Token.empty())
			{
				const auto At = std::find_if(B.Nodes.begin(), B.Nodes.begin() + B.ScopeCount,
					[&](const auto& N)
					{
						return Detail::Wide(N.Id) == Ref->Token;
					});
				if (At == B.Nodes.begin() + B.ScopeCount || !At->Ref)
					return Stale();
				Candidate = At->Ref;
			}
			if (!Lease->Current())
				return Stale();
			// Build the candidate graph from current values; old choice labels
			// never authorize an assignment that is no longer valid.
			const auto Current = [&]
			{
				return Self && Lease->BasisCurrent();
			};
			auto Live = PrepareGridBinding(BoundControl, Current, *this);
			if (!GridReferenceValid(*Live, *P, Candidate))
				return { false, L"The selected reference no longer satisfies its assignment constraints." };
			Patch.Values.push_back({ std::string(P->GetName()), Candidate });
		}
		else
			std::visit(
				[&](const auto& V)
				{
					using T = std::decay_t<decltype(V)>;
					if constexpr (!std::is_same_v<T, TMetadataReferenceValue>)
						Patch.Values.push_back({ std::string(P->GetName()), V });
				},
				*Converted.Value);
	}
	if (!Patch.Error.empty())
		return { false, std::move(Patch.Error) };
	if (!Lease->Current())
		return Stale();
	const auto Apply = [&](auto& Operation) -> TPropertyAcceptResult
	{
		if (!Lease->Current() ||
			!Detail::ApplicationCallback(
				[&]
				{
					return Operation.IsCurrent();
				}))
			return Stale();
		if (!Operation.HasChanges())
			return {};
		try
		{
			const auto Applied = Detail::ApplicationCallback(
				[&]
				{
					return Detail::TPreparedEditAccess::Apply(Operation,
						[&]
						{
							return Lease->PublicationCurrent();
						});
				});
			if (!Applied)
				return Stale();
			Changed = Operation.WasPublished();
			if (!Self || !Lease->BasisCurrent())
				return {};
			auto Refresh = std::make_unique<Detail::TCollectionAccess::TGridTargetWrite>(*this, S.Target, true, true);
			if (!Lease->BasisCurrent())
				return {};
			Refresh->Publish();
			Serial = S.BindingSerial;
			Refresh->Complete();
		}
		catch (...)
		{
			const auto Error = std::current_exception();
			if (Operation.WasPublished() && Self && S.EditLease == Lease)
			{
				// Retirement cannot replace the original published-write failure.
				try
				{
					RetireBoundView();
				}
				catch (...)
				{
				}
			}
			std::rethrow_exception(Error);
		}
		return {};
	};
	if (Patch.ImageRemap)
	{
		const auto TargetImages = B.Nodes[B.Target].Images;
		if (!TargetImages)
			throw std::logic_error("Image remapping requires an Image List target.");
		const auto& Options = *Lease->Row->GetContext().ImageOptions;
		auto Operation =
			PrepareImageListEdit(std::array{ TImageListEditRequest{ TargetImages, std::move(*Patch.ImageRemap), Options.ProfileEditable } });
		return Apply(Operation);
	}
	std::vector<TPropertyAssignment> Values;
	for (const auto& V : Patch.Values)
		Values.push_back({ V.Name, V.Value });
	auto Prepared = Detail::ApplicationCallback(
		[&]
		{
			return B.Nodes[B.Target].Type->TryPrepareEdit(*BoundControl.Get(), Values);
		});
	if (Prepared.Refusal)
		return { false, Detail::Wide(Prepared.Refusal->Message) };
	return Apply(*Prepared.Edit);
}
