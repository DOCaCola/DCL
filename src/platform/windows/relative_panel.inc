namespace
{
	constexpr std::array<std::string_view, 6> RelativeEdges{ "AlignLeftWithPanel", "AlignTopWithPanel", "AlignRightWithPanel", "AlignBottomWithPanel",
		"AlignHorizontalCenterWithPanel", "AlignVerticalCenterWithPanel" };
	constexpr std::array<std::string_view, 10> RelativeRelations{ "AlignLeftWith", "AlignTopWith", "AlignRightWith", "AlignBottomWith",
		"AlignHorizontalCenterWith", "AlignVerticalCenterWith", "LeftOf", "RightOf", "Above", "Below" };

	TRelativePanel* RelativePanelOf(TWinControl* Parent)
	{
		return Parent && Parent->GetClassIdentity().IsA(TRelativePanel::StaticIdentity()) ? static_cast<TRelativePanel*>(Parent) : nullptr;
	}

	void CheckRelativeChild(const TRelativePanel& Panel, const TControl& Child)
	{
		if (Child.GetParent() != &Panel)
			throw std::invalid_argument("Relative placement requires a child of this panel.");
	}

	void CheckRelativeTarget(const TRelativePanel& Panel, const TControl& Child, TControl* Target)
	{
		if (!Target)
			return;
		CheckRelativeChild(Panel, *Target);
		std::unordered_set<const TControl*> Seen;
		auto Visit = [&](auto&& Self, const TControl* Node) -> void
		{
			if (Node == &Child)
				throw std::invalid_argument("Relative placement would create a cycle.");
			if (!Seen.insert(Node).second)
				return;
			for (unsigned I = 0; I < RelativeRelations.size(); ++I)
				if (auto* Next = Panel.GetRelation(*Node, static_cast<TRelativeRelation>(I)))
					Self(Self, Next);
		};
		Visit(Visit, Target);
	}

	void ValidateRelativePanel(const TComponentGraphNode& Panel, const TComponentGraphView& Graph)
	{
		std::unordered_map<std::string_view, int> State;
		auto Visit = [&](auto&& Self, const TComponentGraphNode& Node) -> void
		{
			if (!Node.IsClassAvailable())
			{
				Graph.Defer(Node, "RelativePlacement");
				return;
			}
			if (State[Node.Id] == 2)
				return;
			State[Node.Id] = 1;
			for (const auto& Ref : Node.References)
			{
				if (!Ref.Target || std::ranges::find(RelativeRelations, Ref.Name) == RelativeRelations.end())
					continue;
				const auto& Other = Graph.Find(*Ref.Target);
				if (Other.Parent != Node.Parent || State[Other.Id] == 1)
					throw TComponentGraphError(
						TComponentGraphErrorKind::Reference, Node.Id, Ref.Name, "Relative target must be a sibling and placement must be acyclic.");
				Self(Self, Other);
			}
			State[Node.Id] = 2;
		};
		for (auto Id : Panel.VisualChildren)
			Visit(Visit, Graph.Find(Id));
	}
} // namespace

TRelativePanel::TRelativePanel(TConstructionKey Key)
	: TPanel(Key)
{
}

const TClassIdentity& TRelativePanel::StaticIdentity()
{
	static const TClassIdentity Id("TRelativePanel", &TPanel::StaticIdentity(),
		[]
		{
			auto Traits = TPanel::StaticIdentity().GetTraits();
			Traits.Layout = { 63, true, true, true, true };
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TRelativePanel::GetClassIdentity() const
{
	return StaticIdentity();
}

TControl* TRelativePanel::GetRelation(const TControl& Child, TRelativeRelation Relation) const
{
	CheckRelativeChild(*this, Child);
	const auto I = static_cast<unsigned>(Relation);
	(void)RelativeRelations.at(I);
	return Child.RelativePlacement_ ? Child.RelativePlacement_->Relations[I].Get() : nullptr;
}

bool TRelativePanel::GetAlignWithPanel(const TControl& Child, TRelativeEdge Edge) const
{
	CheckRelativeChild(*this, Child);
	const auto I = static_cast<unsigned>(Edge);
	(void)RelativeEdges.at(I);
	return Child.RelativePlacement_ && Child.RelativePlacement_->Edges[I];
}

void TRelativePanel::SetRelation(TControl& Child, TRelativeRelation Relation, TControl* Target)
{
	CheckMutable();
	if (GetRelation(Child, Relation) == Target)
		return;
	CheckRelativeTarget(*this, Child, Target);
	if (!Child.RelativePlacement_)
		Child.RelativePlacement_ = std::make_unique<Detail::TRelativePlacement>();
	Child.RelativePlacement_->Relations[static_cast<unsigned>(Relation)] = Target ? TComponentRef<TControl>(*Target) : TComponentRef<TControl>{};
	Detail::TLayoutAccess::ChangePublished(Child);
}

void TRelativePanel::SetAlignWithPanel(TControl& Child, TRelativeEdge Edge, bool Value)
{
	CheckMutable();
	if (GetAlignWithPanel(Child, Edge) == Value)
		return;
	if (!Child.RelativePlacement_)
		Child.RelativePlacement_ = std::make_unique<Detail::TRelativePlacement>();
	Child.RelativePlacement_->Edges[static_cast<unsigned>(Edge)] = Value;
	Detail::TLayoutAccess::ChangePublished(Child);
}

void TRelativePanel::Detach(TControl& Child, TWinControl* Old, TWinControl* Next)
{
	if (auto* Panel = RelativePanelOf(Old))
	{
		for (std::size_t I = 0; I < Panel->GetControlCount(); ++I)
		{
			auto& Other = Panel->GetControl(I);
			if (Other.RelativePlacement_)
				for (auto& R : Other.RelativePlacement_->Relations)
					if (R.GetIdentity() == Child.GetIdentity())
						R = {};
		}
	}
	if (Old || !RelativePanelOf(Next))
		Child.RelativePlacement_.reset();
}

std::vector<TPropertyAssignment> TRelativePanel::SaveChildPlacement(const TControl& Child) const
{
	std::vector<TPropertyAssignment> Placement;
	Placement.reserve(RelativeEdges.size() + RelativeRelations.size());
	for (std::size_t I = 0; I < RelativeEdges.size(); ++I)
		Placement.emplace_back(RelativeEdges[I], GetAlignWithPanel(Child, static_cast<TRelativeEdge>(I)));
	for (std::size_t I = 0; I < RelativeRelations.size(); ++I)
	{
		auto* Target = GetRelation(Child, static_cast<TRelativeRelation>(I));
		Placement.emplace_back(RelativeRelations[I], Target ? TComponentRef<TComponent>(*Target) : TComponentRef<TComponent>{});
	}
	return Placement;
}

void TRelativePanel::RestoreChildPlacement(TControl& Child, std::span<const TPropertyAssignment> Placement)
{
	for (std::size_t I = 0; I < RelativeEdges.size(); ++I)
		SetAlignWithPanel(Child, static_cast<TRelativeEdge>(I), std::get<bool>(Placement[I].Value));
	for (std::size_t I = 0; I < RelativeRelations.size(); ++I)
	{
		const auto& Ref = std::get<TComponentRef<TComponent>>(Placement[RelativeEdges.size() + I].Value);
		SetRelation(Child, static_cast<TRelativeRelation>(I), static_cast<TControl*>(Ref.Get()));
	}
}

const TClassDescriptor& TRelativePanel::ChildPlacement()
{
	static const TClassIdentity Id("TRelativeChildPlacement", nullptr);
	static const TClassDescriptor Type = []
	{
		std::vector<TPropertyDescriptor> Props;
		std::vector<TPropertyAssignment> Defaults;
		auto Add = [&]<std::size_t I, bool Ref>()
		{
			const auto Name = Ref ? RelativeRelations[I] : RelativeEdges[I];
			const auto Get = +[](const TComponent& O) -> TPropertyValue
			{
				const auto& C = Detail::DescriptorReceiver<TControl>(O);
				if constexpr (Ref)
					return C.RelativePlacement_ ? TComponentRef<TComponent>(C.RelativePlacement_->Relations[I]) : TComponentRef<TComponent>{};
				else
					return C.RelativePlacement_ && C.RelativePlacement_->Edges[I];
			};
			const auto Set = +[](TComponent& O, const TPropertyValue& V)
			{
				auto& C = Detail::DescriptorReceiver<TControl>(O);
				auto* P = RelativePanelOf(C.GetParent());
				if constexpr (Ref)
				{
					if (!P)
						throw std::invalid_argument("Relative target requires an attached child.");
					auto* Target = std::get<TComponentRef<TComponent>>(V).Get();
					P->SetRelation(C, static_cast<TRelativeRelation>(I), static_cast<TControl*>(Target));
				}
				else if (P)
					P->SetAlignWithPanel(C, static_cast<TRelativeEdge>(I), std::get<bool>(V));
				else if (C.IsLoading() && !C.GetParent())
				{
					TCompiledFormWrites::RelativeEdge(C, I, std::get<bool>(V));
				}
				else
					throw std::invalid_argument("Relative placement requires a relative panel parent.");
			};
			struct TWrite final : TPreparedPropertyWrite
			{
				TComponentRef<TControl> Child, Target, Before;
				TComponentRef<TRelativePanel> Panel;
				bool Old = false, New = false;
				TWrite(TControl& C, TRelativePanel& P, const TPropertyValue& V)
					: Child(C)
					, Panel(P)
				{
					if constexpr (Ref)
					{
						auto* T = static_cast<TControl*>(std::get<TComponentRef<TComponent>>(V).Get());
						CheckRelativeTarget(P, C, T);
						if (T)
							Target = TComponentRef<TControl>(*T);
						if (auto* B = P.GetRelation(C, static_cast<TRelativeRelation>(I)))
							Before = TComponentRef<TControl>(*B);
					}
					else
					{
						Old = P.GetAlignWithPanel(C, static_cast<TRelativeEdge>(I));
						New = std::get<bool>(V);
					}
					if (!C.RelativePlacement_)
						C.RelativePlacement_ = std::make_unique<Detail::TRelativePlacement>();
				}
				bool IsCurrent() const override
				{
					if (!Child || !Panel || Child.Get()->GetParent() != Panel.Get() || !Child.Get()->RelativePlacement_)
						return false;
					if constexpr (Ref)
					{
						if (Target.GetIdentity() && !Target)
							return false;
						try
						{
							CheckRelativeTarget(*Panel.Get(), *Child.Get(), Target.Get());
						}
						catch (const std::invalid_argument&)
						{
							return false;
						}
						return Panel.Get()->GetRelation(*Child.Get(), static_cast<TRelativeRelation>(I)) == Before.Get();
					}
					else
						return Child.Get()->RelativePlacement_->Edges[I] == Old;
				}
				void Publish() noexcept override
				{
					auto& P = *Child.Get()->RelativePlacement_;
					if constexpr (Ref)
						P.Relations[I] = Target;
					else
						P.Edges[I] = New;
				}
				void Complete() override
				{
					if (Child)
						Detail::TLayoutAccess::ChangePublished(*Child.Get());
				}
			};
			Props.emplace_back(
				Name, Ref ? TValueKind::ComponentReference : TValueKind::Boolean, Get, Set, Ref ? &TControl::StaticIdentity() : nullptr,
				TPropertyRole::PersistentValue, nullptr, nullptr,
				+[](TComponent& O)
				{
					(void)Detail::DescriptorReceiver<TControl>(O);
				},
				std::wstring(Name.begin(), Name.end()), std::span<const TPropertyChoice>{},
				Ref ? TReferenceLoadPhase::Attachments : TReferenceLoadPhase::References, nullptr,
				+[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					auto& C = Detail::DescriptorReceiver<TControl>(O);
					auto* P = RelativePanelOf(C.GetParent());
					if (!P)
						throw std::invalid_argument("Invalid relative parent.");
					return std::make_unique<TWrite>(C, *P, V.front());
				},
				std::shared_ptr<const TPropertyPresentation>{}, Ref ? TReferenceDeletion::Clear : TReferenceDeletion::Refuse);
			std::move(Props.back()).WithCompiledWrite(Ref ? TCompiledFormWrite::RelativeRelation : TCompiledFormWrite::RelativeEdge, I);
			if constexpr (Ref)
				Defaults.emplace_back(Name, TComponentRef<TComponent>{});
			else
				Defaults.emplace_back(Name, false);
		};
		[&]<std::size_t... I>(std::index_sequence<I...>)
		{
			(Add.template operator()<I, false>(), ...);
		}(std::make_index_sequence<6>{});
		[&]<std::size_t... I>(std::index_sequence<I...>)
		{
			(Add.template operator()<I, true>(), ...);
		}(std::make_index_sequence<10>{});
		return TClassDescriptor(Id, nullptr, std::move(Props), {}, TClassConstruction::Abstract, std::move(Defaults));
	}();
	return Type;
}

const TClassDescriptor& TRelativePanel::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		auto Layout = TPanel::StaticClass().GetLayoutCapabilities();
		Layout.ManagesChildren = true;
		return TClassDescriptor(StaticIdentity(), &TPanel::StaticClass(), {}, {}, TClassConstruction::Concrete, {}, {}, {}, nullptr, nullptr,
			ValidateRelativePanel, {}, Layout, {}, {}, &ChildPlacement());
	}();
	return Type;
}

void TCompiledFormWrites::RelativeEdge(TControl& Child, unsigned Edge, bool Value)
{
	if (!Child.RelativePlacement_)
		Child.RelativePlacement_ = std::make_unique<Detail::TRelativePlacement>();
	Child.RelativePlacement_->Edges.at(Edge) = Value;
}

bool TCompiledFormReads::RelativeEdge(const TControl& Child, std::size_t Index)
{
	return Child.RelativePlacement_ && Child.RelativePlacement_->Edges.at(Index);
}

TComponentRef<TControl> TCompiledFormReads::RelativeRelation(const TControl& Child, std::size_t Index)
{
	return Child.RelativePlacement_ ? Child.RelativePlacement_->Relations.at(Index) : TComponentRef<TControl>{};
}
