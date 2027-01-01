class TCorePeerOwner;

class TCorePeer final : public TAccessiblePeer
{
public:
	TCorePeer(TCorePeerOwner&, unsigned&);

	~TCorePeer() override
	{
		++DestructionCount_;
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId) const override
	{
		return { TAccessiblePattern::Legacy };
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId) const override;

	std::vector<TAccessibleReference> Children(TAccessiblePartId) const override
	{
		return {};
	}

	std::optional<TAccessibleReference> Parent(TAccessiblePartId) const override
	{
		return {};
	}

	std::vector<TAccessibleReference> Selection(TAccessiblePartId) const override
	{
		return {};
	}

	void Execute(const TAccessibleRequest&) override
	{
		throw std::logic_error("The core test peer is passive.");
	}

	TAccessiblePartId Allocate()
	{
		return NewPartId();
	}

private:
	TComponentRef<TCorePeerOwner> Owner_;
	unsigned& DestructionCount_;
};

class TCorePeerOwner final : public TPanel
{
public:
	TCorePeerOwner(TConstructionKey Key, unsigned& DestructionCount)
		: TPanel(Key)
		, DestructionCount_(DestructionCount)
	{
	}

	unsigned Factories = 0;
	mutable unsigned AuthoredReads = 0;

protected:
	std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override
	{
		CHECK(IsConstructionComplete());
		++Factories;
		return std::make_unique<TCorePeer>(*this, DestructionCount_);
	}

	const Detail::TAuthoredAccessibility* GetAuthoredAccessibility() const override
	{
		CHECK(IsApplicationReady());
		++AuthoredReads;
		return TPanel::GetAuthoredAccessibility();
	}

private:
	unsigned& DestructionCount_;
};

TCorePeer::TCorePeer(TCorePeerOwner& Owner, unsigned& DestructionCount)
	: TAccessiblePeer(Owner)
	, Owner_(Owner)
	, DestructionCount_(DestructionCount)
{
}

TAccessibleSnapshot TCorePeer::ReadState(TAccessiblePartId Part) const
{
	TAccessibleSnapshot S;
	S.Role = TAccessibleRole::Pane;
	S.Name = Part ? L"part text" : std::wstring(Owner_.Get()->GetCaption());
	S.Description = L"automatic description";
	return S;
}

struct TCoreDisconnectionOrder final : Detail::TAccessibleDisconnectionBackend
{
	std::array<TComponent*, 4> Expected{}, Queued{};
	unsigned Count = 0, Drains = 0;

	explicit TCoreDisconnectionOrder(TUiContext& C)
		: TAccessibleDisconnectionBackend(C)
	{
	}

	void DisconnectSubtree(TComponent& Root) noexcept override
	{
		++Drains;
		const auto Collect = [&](auto&& Self, TComponent& C) -> void
		{
			CHECK(C.IsApplicationReady() && Count < Queued.size());
			if (Count < Queued.size())
				Queued[Count++] = &C;
			for (std::size_t I = 0; I < C.GetComponentCount(); ++I)
				Self(Self, C.GetComponent(I));
		};
		Collect(Collect, Root);
		CHECK(Queued == Expected);
		for (auto* C : Expected)
			CHECK(C->IsApplicationReady());
	}
};

class TCoreBinding final : public Detail::TAccessibleBinding
{
public:
	TComponentRef<TComponent> Owner;
	std::optional<TAccessibleSnapshot> Last;
	unsigned Comparisons = 0, Notifications = 0, Failures = 0, Disconnects = 0;
	bool Disconnected = false;
	std::function<void()> BeforeRead;

	explicit TCoreBinding(TComponent& C)
		: Owner(C)
	{
	}

	void Compare(std::span<const TAccessibleChange>) noexcept override
	{
		if (Disconnected)
			return;
		try
		{
			++Comparisons;
			if (BeforeRead)
				BeforeRead();
			auto& C = *Owner.Get();
			auto Next = Detail::TAccessibilityAccess::Resolve(C, 0, Detail::TAccessibilityAccess::Peer(C)->Read(0));
			if (Last && (Last->Name != Next.Name || Last->Description != Next.Description || Last->Role != Next.Role))
				++Notifications;
			Last = std::move(Next);
		}
		catch (...)
		{
			NotificationFailed(std::current_exception());
		}
	}

	void NotificationFailed(std::exception_ptr) noexcept override
	{
		++Failures;
	}

	void Disconnect() noexcept override
	{
		Disconnected = true;
		++Disconnects;
	}
};

void AccessibilityPublicationCheckpoint();

void AccessibilityPeerCore()
{
	using A = Detail::TAccessibilityAccess;
	TUiContext Ui;
	unsigned PeerDestructions = 0;
	auto C = MakeComponent<TCorePeerOwner>(TConstructionContext(Ui), PeerDestructions);
	C->SetCaption(L"automatic caption");
	CHECK(C->Factories == 0 && C->AuthoredReads == 0 && !C->HandleAllocated());
	CHECK(!A::Peer(*C) && C->Factories == 0);
	auto Peer = A::Create(*C);
	CHECK(Peer && C->Factories == 1 && C->AuthoredReads == 0);
	const auto Part = static_cast<TCorePeer&>(*Peer).Allocate();
	CHECK(Part != 0);
	auto Binding = std::make_shared<TCoreBinding>(*C);
	A::Attach(*C, std::move(Peer), Binding);
	const std::weak_ptr<TCoreBinding> OwnedBinding = Binding;
	Binding.reset();
	CHECK(!OwnedBinding.expired());
	Binding = OwnedBinding.lock();
	CHECK(A::Binding(*C) == Binding);
	const std::array Hints{ TAccessibleChange{ 0, TAccessibleChangeKind::Properties } };
	A::Changed(*C, Hints);
	CHECK(Binding->Comparisons == 1 && Binding->Last->Name == L"automatic caption");
	C->SetAccessibleName(TExplicitAccessibleText{ L"automatic caption" });
	CHECK(Binding->Notifications == 0);
	C->SetAccessibleName(TAutomaticAccessibleText{});
	CHECK(Binding->Notifications == 0);
	C->SetAccessibleName(TExplicitAccessibleText{ L"" });
	CHECK(Binding->Last->Name.empty() && Binding->Notifications == 1);
	const auto Automatic = A::Peer(*C)->Read(0);
	CHECK(Automatic.Name == L"automatic caption");
	const auto PartSnapshot = A::Resolve(*C, Part, A::Peer(*C)->Read(Part));
	CHECK(PartSnapshot.Name == L"part text" && PartSnapshot.Role == TAccessibleRole::Pane);
	C->SetAccessibleRole(TAccessibleRole::Table);
	CHECK(Binding->Last->Role == TAccessibleRole::Table);
	CHECK(Binding->Last->Patterns.Contains(TAccessiblePattern::Legacy) && !Binding->Last->Patterns.Contains(TAccessiblePattern::Grid));
	const auto Before = Binding->Comparisons;
	{
		Detail::TAccessiblePublicationBatch Batch(Ui);
		C->SetAccessibleName(TExplicitAccessibleText{ L"replacement" });
		C->SetAccessibleDescription(TExplicitAccessibleText{ L"description" });
		A::Changed(*C, Hints);
		CHECK(Binding->Comparisons == Before);
	}
	CHECK(Binding->Comparisons == Before + 1 && Binding->Last->Name == L"replacement" && Binding->Last->Description == L"description");
	const auto Values = C->StaticClass().PreparePersistentValues(std::array{ TPropertyAssignment{ "Caption", std::wstring(L"new automatic caption") },
		TPropertyAssignment{ "AccessibleName", TAccessibleText{ TAutomaticAccessibleText{} } } });
	const auto Prior = Binding->Comparisons;
	Values.Apply(*C);
	CHECK(Binding->Comparisons == Prior + 1 && Binding->Last->Name == L"new automatic caption");
	auto Other = MakeComponent<TCorePeerOwner>(TConstructionContext(Ui), PeerDestructions);
	auto Another = A::Create(*Other);
	CHECK(static_cast<TCorePeer&>(*Another).Allocate() > Part);
	Another.reset();
	Other.reset();
	const auto Count = Binding->Comparisons;
	const TComponentRef<TComponent> Weak(*C);
	{
		Detail::TAccessiblePublicationBatch Batch(Ui);
		C->SetAccessibleName(TExplicitAccessibleText{ L"retired before comparison" });
		C.reset();
		CHECK(!Weak && Binding->Disconnected && Binding->Disconnects == 1);
	}
	CHECK(Binding->Comparisons == Count && PeerDestructions == 2 && Binding->Failures == 0);
	Binding.reset();
	CHECK(OwnedBinding.expired());
	auto Base = MakeComponent<TComponent>(TConstructionContext(Ui));
	CHECK(!A::Create(*Base));
	{
		std::array<TComponent*, 4> Expected;
		auto Tree = MakeComponent<TCorePeerOwner>(TConstructionContext(Ui), PeerDestructions);
		auto& First = Tree->Create<TCorePeerOwner>(PeerDestructions);
		auto& Grandchild = First.Create<TCorePeerOwner>(PeerDestructions);
		auto& Second = Tree->Create<TCorePeerOwner>(PeerDestructions);
		Expected = { Tree.get(), &First, &Grandchild, &Second };
		std::array<std::shared_ptr<TCoreBinding>, 4> Bindings;
		for (std::size_t I = 0; I < Bindings.size(); ++I)
		{
			auto& Node = *Expected[I];
			Bindings[I] = std::make_shared<TCoreBinding>(Node);
			A::Attach(Node, A::Create(Node), Bindings[I]);
		}
		Tree.reset();
		for (const auto& B : Bindings)
			CHECK(!B->Owner && B->Disconnected && B->Disconnects == 1);
	}
	{
		TUiContext Plain;
		const auto Build = [&]
		{
			auto Tree = MakeComponent<TComponent>(TConstructionContext(Plain));
			auto& First = Tree->Create<TComponent>();
			First.Create<TComponent>();
			Tree->Create<TComponent>();
			return Tree;
		};
		std::shared_ptr<const Detail::TAccessibleDisconnectionIdentity> Old;
		for (unsigned Epoch = 0; Epoch < 2; ++Epoch)
		{
			TCoreDisconnectionOrder Order(Plain);
			auto Tree = Build();
			auto& First = Tree->GetComponent(0);
			Order.Expected = { Tree.get(), &First, &First.GetComponent(0), &Tree->GetComponent(1) };
			CHECK(!Old || Old != Order.Identity());
			Old = Order.Identity();
			CHECK(Throws<std::logic_error>(
				[&]
				{
					TCoreDisconnectionOrder Duplicate(Plain);
				}));
			Tree.reset();
			CHECK(Order.Drains == 1 && Order.Count == 4 && Order.Queued == Order.Expected);
		}
	}
	std::printf("ACCESSIBILITY_CONTEXT_LAYOUT size=%zu align=%zu backend_epochs=2 exclusive=1\n", sizeof(TUiContext), alignof(TUiContext));
	TAccessibleSnapshot Layout;
	std::printf("ACCESSIBILITY_SNAPSHOT_LAYOUT size=%zu align=%zu has_popup_offset=%zu default=%d\n", sizeof(Layout), alignof(TAccessibleSnapshot),
		static_cast<std::size_t>(reinterpret_cast<const unsigned char*>(&Layout.HasPopup) - reinterpret_cast<const unsigned char*>(&Layout)),
		Layout.HasPopup);
	CHECK(!Layout.HasPopup);
	AccessibilityPublicationCheckpoint();
	std::puts(
		"ACCESSIBILITY_PEER_CORE construction_pure=1 class_semantics=1 owner_override=1 parts_not_overridden=1 patterns_unchanged=1 batch_once=1 complete_state=1 weak_retirement=1 nonreused_parts=1 no_native=1");
}

struct TCoreCheckpointCompletion
{
	inline static TUiContext* Context = nullptr;
	inline static unsigned Calls = 0;

	static void Complete() noexcept
	{
		CHECK(Context && !Detail::TAccessibilityAccess::PublicationActive(*Context));
		++Calls;
	}
};

void AccessibilityPublicationCheckpoint()
{
	using A = Detail::TAccessibilityAccess;
	TUiContext Ui;
	unsigned Destructions = 0;
	auto First = MakeComponent<TCorePeerOwner>(TConstructionContext(Ui), Destructions);
	auto Second = MakeComponent<TCorePeerOwner>(TConstructionContext(Ui), Destructions);
	const auto Attach = [&](TCorePeerOwner& C)
	{
		auto B = std::make_shared<TCoreBinding>(C);
		A::Attach(C, A::Create(C), B);
		A::Changed(C, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Properties } });
		return B;
	};
	const auto B1 = Attach(*First), B2 = Attach(*Second);
	TCoreCheckpointCompletion::Context = &Ui;
	TCoreCheckpointCompletion::Calls = 0;
	{
		Detail::TAccessiblePublicationBatch Outer(Ui);
		First->SetAccessibleName(TExplicitAccessibleText{ L"first" });
		Second->SetAccessibleName(TExplicitAccessibleText{ L"second" });
		bool Reentered = false;
		B1->BeforeRead = [&]
		{
			if (Reentered)
				return;
			Reentered = true;
			Second->SetAccessibleName(TExplicitAccessibleText{ L"reentrant" });
			First->SetAccessibleDescription(TExplicitAccessibleText{ L"reentrant description" });
			A::Checkpoint(Ui);
			CHECK(A::PublicationActive(Ui) && !TCoreCheckpointCompletion::Calls);
		};
		{
			Detail::TAccessiblePublicationBatch Inner(Ui);
			A::AfterPublication(Ui, &TCoreCheckpointCompletion::Complete);
			CHECK(B1->Comparisons == 1 && B2->Comparisons == 1);
			A::Checkpoint(Ui);
			B1->BeforeRead = {};
			CHECK(A::PublicationActive(Ui) && !TCoreCheckpointCompletion::Calls);
			CHECK(B1->Comparisons == 3 && B2->Comparisons == 2 && B1->Last->Name == L"first" && B1->Last->Description == L"reentrant description" &&
				B2->Last->Name == L"reentrant");
			A::Checkpoint(Ui);
			CHECK(B1->Comparisons == 3 && B2->Comparisons == 2);
		}
		CHECK(!TCoreCheckpointCompletion::Calls && A::PublicationActive(Ui));
		B1->BeforeRead = []
		{
			throw std::runtime_error("injected checkpoint comparison failure");
		};
		First->SetAccessibleName(TExplicitAccessibleText{ L"failed" });
		A::Checkpoint(Ui);
		CHECK(B1->Failures == 1 && B1->Last->Name == L"first");
		B1->BeforeRead = {};
		First->SetAccessibleName(TExplicitAccessibleText{ L"recovered" });
		A::Checkpoint(Ui);
		CHECK(B1->Last->Name == L"recovered" && !TCoreCheckpointCompletion::Calls);
		Second->SetAccessibleName(TExplicitAccessibleText{ L"outer exit" });
	}
	CHECK(TCoreCheckpointCompletion::Calls == 1 && !A::PublicationActive(Ui) && B2->Last->Name == L"outer exit");
	const auto Comparisons = B1->Comparisons;
	A::Checkpoint(Ui);
	CHECK(B1->Comparisons == Comparisons);
	TCoreCheckpointCompletion::Context = nullptr;
	std::puts("ACCESSIBILITY_PUBLICATION_CHECKPOINT nested=1 reentrant=1 multiple=1 failure_recovery=1 completion_after_outer=1");
}
