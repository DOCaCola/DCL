class TDeletionPolicyProbe : public TComponent
{
public:
	explicit TDeletionPolicyProbe(TConstructionKey K)
		: TComponent(K)
	{
	}

	TComponentRef<TComponent> GetClearing() const
	{
		return Clearing_;
	}

	TComponentRef<TComponent> GetRetained() const
	{
		return Retained_;
	}

	void SetClearing(TComponentRef<TComponent> V)
	{
		CheckMutable();
		if (V)
			CheckRelationship(*V.Get());
		Clearing_ = V;
	}

	void SetRetained(TComponentRef<TComponent> V)
	{
		CheckMutable();
		if (V)
			CheckRelationship(*V.Get());
		Retained_ = V;
	}

	using TIdentityClass = TDeletionPolicyProbe;
	static const TClassIdentity& StaticIdentity()
	{
		static const TClassIdentity I("TDeletionPolicyProbe", &TComponent::StaticIdentity());
		return I;
	}

	static const TClassDescriptor& StaticClass()
	{
		static const TClassDescriptor Type = []
		{
			const std::array Properties{
				MakeProperty<TDeletionPolicyProbe, TComponentRef<TComponent>, &TDeletionPolicyProbe::GetClearing, &TDeletionPolicyProbe::SetClearing>(
					"Clearing", &TComponent::StaticIdentity(), TPropertyRole::PersistentValue, nullptr, {}, {}, nullptr, TReferenceDeletion::Clear),
				MakeProperty<TDeletionPolicyProbe, TComponentRef<TComponent>, &TDeletionPolicyProbe::GetRetained, &TDeletionPolicyProbe::SetRetained>(
					"Retained", &TComponent::StaticIdentity(), TPropertyRole::PersistentValue)
			};
			const std::array Defaults{ TPropertyAssignment{ "Clearing", TComponentRef<TComponent>{} },
				TPropertyAssignment{ "Retained", TComponentRef<TComponent>{} } };
			return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(), std::vector(Properties.begin(), Properties.end()), {},
				TClassConstruction::Concrete, std::vector(Defaults.begin(), Defaults.end()));
		}();
		return Type;
	}

	const TClassIdentity& GetClassIdentity() const override
	{
		return StaticIdentity();
	}

private:
	TComponentRef<TComponent> Clearing_, Retained_;
};

class TDerivedDeletionPolicyProbe final : public TDeletionPolicyProbe
{
public:
	explicit TDerivedDeletionPolicyProbe(TConstructionKey K)
		: TDeletionPolicyProbe(K)
	{
	}

	using TIdentityClass = TDerivedDeletionPolicyProbe;
	static const TClassIdentity& StaticIdentity()
	{
		static const TClassIdentity I("TDerivedDeletionPolicyProbe", &TDeletionPolicyProbe::StaticIdentity());
		return I;
	}

	static const TClassDescriptor& StaticClass()
	{
		static const TClassDescriptor Type(StaticIdentity(), &TDeletionPolicyProbe::StaticClass(), {}, {}, TClassConstruction::Concrete);
		return Type;
	}

	const TClassIdentity& GetClassIdentity() const override
	{
		return StaticIdentity();
	}
};

struct TDeletionPolicyDesignerTag
{
	static TDesignerHostOptions HostOptions()
	{
		static const auto Components = CreateFullFormComponentSet(
			std::array{ MakeFormComponentRegistration<TDeletionPolicyProbe>("TDeletionPolicyProbe", "reference_deletion_designer_tests.inc"),
				MakeFormComponentRegistration<TDerivedDeletionPolicyProbe>("TDerivedDeletionPolicyProbe", "reference_deletion_designer_tests.inc") });
		static const std::array Presentation{ TComponentPresentation{
												  "TDeletionPolicyProbe", L"Deletion Policy", L"Tests", 1, "Policy", 1001, L"", true, true },
			TComponentPresentation{ "TDerivedDeletionPolicyProbe", L"Derived Policy", L"Tests", 2, "DerivedPolicy", 1001, L"", true, true } };
		TDesignerHostOptions O;
		O.Components = Components;
		O.AdditionalPresentation = Presentation;
		O.ResourceModule = GetModuleHandleW(nullptr);
		return O;
	}
};

void ReferenceDeletionDesigner()
{
	TDesignerFixture<TDeletionPolicyDesignerTag> F;
	auto& S = *F.Shell;
	auto Edit = F.Session().BeginEdit("Inherited deletion policy fixture");
	const auto Host = Edit.Insert("TPanel", F.Root(), F.Root(), "Host", false);
	const auto Buddy = Edit.Insert("TTextEdit", Host, Host, "Buddy", false);
	const auto Probe = Edit.Insert("TDerivedDeletionPolicyProbe", F.Root(), {}, "Probe", false);
	Edit.SetProperties(Probe, std::array{ TFormProperty{ "Clearing", TDocumentReference(Buddy) } });
	CHECK(F.Session().Commit(std::move(Edit)));
	Access::Settle(S);
	F.Select(Host);
	const auto Before = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	F.Click(K::Delete);
	const auto Deleted = F.Snapshot();
	CHECK(F.Session().GetUndoCount() == History + 1);
	CHECK(!std::get<TDocumentReference>(Value(Node(Deleted.GetDocument(), Probe), "Clearing")).Id);
	CHECK(!Access::Preview(S).GetReference<TDeletionPolicyProbe>(Probe).Get()->GetClearing());
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Before.GetDocument());
	F.Click(K::Redo);
	CHECK(F.Snapshot().GetDocument() == Deleted.GetDocument());
	F.Click(K::Undo);
	F.Select(Buddy);
	const auto CutBefore = F.Snapshot();
	const auto CutHistory = F.Session().GetUndoCount();
	F.Click(K::Cut);
	CHECK(F.Session().GetUndoCount() == CutHistory + 1 && TTestClipboardScope::Current->Present);
	CHECK(!std::get<TDocumentReference>(Value(Node(F.Snapshot().GetDocument(), Probe), "Clearing")).Id);
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == CutBefore.GetDocument());
	auto Keep = F.Session().BeginEdit("Retained reference blocks deletion");
	Keep.SetProperties(Probe, std::array{ TFormProperty{ "Retained", TDocumentReference(Buddy) } });
	CHECK(F.Session().Commit(std::move(Keep)));
	Access::Settle(S);
	F.Select(Buddy);
	const auto Retained = F.Snapshot();
	const auto RetainedHistory = F.Session().GetUndoCount();
	F.Click(K::Delete);
	CHECK(F.Snapshot().GetDocument() == Retained.GetDocument() && F.Session().GetUndoCount() == RetainedHistory);
	CHECK(Access::OperationError(S) && !F.App.GetLastException() && !F.App.GetLastDeferredFailure());
	CHECK(std::get<TDocumentReference>(Value(Node(F.Snapshot().GetDocument(), Probe), "Clearing")).Id == Buddy);
	std::puts("REFERENCE_DELETION_DESIGNER metadata=generic inherited=1 subtree=clear cut=clear undo_redo=exact refuse=atomic");
}
