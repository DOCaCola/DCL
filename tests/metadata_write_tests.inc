struct TTaggedMetadataFailure : std::invalid_argument
{
	const void* Token;

	explicit TTaggedMetadataFailure(const void* V)
		: std::invalid_argument("Application metadata failure.")
		, Token(V)
	{
	}
};

class TWriteProbe final : public TComponent
{
public:
	explicit TWriteProbe(TConstructionKey Key)
		: TComponent(Key)
	{
	}

	std::int64_t First = 2, Second = 8, Other = 11;
	std::string Text = "initial owned text beyond small string storage";
	unsigned Ordinary = 0, Publications = 0, Completions = 0, Generation = 0;
	bool RefusePreparation = false, EmptyPreparation = false, FailCompletion = false;
	bool GetterFailure = false, PreparerFailure = false;
	std::function<void()> Completion;

	std::int64_t GetFirst() const
	{
		if (GetterFailure)
			throw TTaggedMetadataFailure(this);
		return First;
	}

	void SetFirst(std::int64_t V)
	{
		++Ordinary;
		First = V;
	}

	std::int64_t GetSecond() const
	{
		return Second;
	}

	void SetSecond(std::int64_t V)
	{
		++Ordinary;
		Second = V;
	}

	std::int64_t GetOther() const
	{
		return Other;
	}

	void SetOther(std::int64_t V)
	{
		++Ordinary;
		Other = V;
	}

	std::string_view GetText() const
	{
		return Text;
	}

	void SetText(std::string_view V)
	{
		++Ordinary;
		Text = V;
	}

	struct TTextWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TWriteProbe> Ref;
		std::string Value;

		TTextWrite(TWriteProbe& P, std::string Next)
			: Ref(P)
			, Value(std::move(Next))
		{
		}

		bool IsCurrent() const override
		{
			return static_cast<bool>(Ref);
		}

		void Publish() noexcept override
		{
			Ref.Get()->Text.swap(Value);
		}

		void Complete() override
		{
		}
	};

	static std::unique_ptr<TPreparedPropertyWrite> PrepareText(TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> Next)
	{
		return std::make_unique<TTextWrite>(dynamic_cast<TWriteProbe&>(C), std::get<std::string>(Next[0]));
	}

	struct TWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TWriteProbe> Ref;
		unsigned Generation;
		std::span<const TPropertyValue> Expected, Candidate;

		TWrite(TWriteProbe& P, std::span<const TPropertyValue> Old, std::span<const TPropertyValue> Next)
			: Ref(P)
			, Generation(P.Generation)
			, Expected(Old)
			, Candidate(Next)
		{
		}

		bool IsCurrent() const override
		{
			return Ref && Ref.Get()->Generation == Generation;
		}

		void Publish() noexcept override
		{
			auto& P = *Ref.Get();
			P.First = std::get<std::int64_t>(Candidate[0]);
			P.Second = std::get<std::int64_t>(Candidate[1]);
			++P.Publications;
		}

		void Complete() override
		{
			auto& P = *Ref.Get();
			++P.Completions;
			if (P.FailCompletion)
				throw std::runtime_error("Prepared completion failure.");
			auto Call = P.Completion;
			if (Call)
				Call();
		}
	};

	static std::unique_ptr<TPreparedPropertyWrite> Prepare(TComponent& C, std::span<const TPropertyValue> Old, std::span<const TPropertyValue> Next)
	{
		auto& P = dynamic_cast<TWriteProbe&>(C);
		if (P.PreparerFailure)
			throw TTaggedMetadataFailure(&P);
		if (P.RefusePreparation)
			throw std::bad_alloc();
		if (P.EmptyPreparation)
			return {};
		return std::make_unique<TWrite>(P, Old, Next);
	}

	using TIdentityClass = TWriteProbe;
	static const Dcl::TClassIdentity& StaticIdentity()
	{
		static const Dcl::TClassIdentity Identity("TPreparedWriteProbe", &TComponent::StaticIdentity());
		return Identity;
	}

	static const TClassDescriptor& StaticClass()
	{
		static const Dcl::TClassDescriptor Type = []
		{
			constexpr auto Role = TPropertyRole::PersistentValue;
			const std::array Properties{ MakeProperty<TWriteProbe, std::int64_t, &TWriteProbe::GetFirst, &TWriteProbe::SetFirst>(
											 "First", nullptr, Role),
				MakeProperty<TWriteProbe, std::int64_t, &TWriteProbe::GetSecond, &TWriteProbe::SetSecond>("Second", nullptr, Role),
				MakeProperty<TWriteProbe, std::int64_t, &TWriteProbe::GetOther, &TWriteProbe::SetOther>("Other", nullptr, Role),
				MakeProperty<TWriteProbe, std::string, &TWriteProbe::GetText, &TWriteProbe::SetText>(
					"Text", nullptr, Role,
					[](const TPropertyValue& V)
					{
						const auto& S = std::get<std::string>(V);
						if (S == "refused")
							throw std::out_of_range("Text is refused.");
						if (S == "unexpected")
							throw std::runtime_error("Unexpected validator failure.");
					},
					L"", {}, PrepareText) };
			const std::array<std::string_view, 2> Members{ "First", "Second" };
			const std::array Groups{ TPropertyGroupDescriptor(
				"Pair", Members,
				[](std::span<const TPropertyValue> V)
				{
					const auto A = std::get<std::int64_t>(V[0]), B = std::get<std::int64_t>(V[1]);
					if (A < 0 || B < 0 || A > 10 || B > 10 || A + B != 10)
						throw std::invalid_argument("Pair must total ten.");
				},
				[](TComponent& C, std::span<const TPropertyValue> V)
				{
					auto& P = dynamic_cast<TWriteProbe&>(C);
					P.SetFirst(std::get<std::int64_t>(V[0]));
					P.SetSecond(std::get<std::int64_t>(V[1]));
				},
				[](TComponent& C)
				{
					(void)dynamic_cast<TWriteProbe&>(C);
				},
				[](std::span<const TPropertyValue>, std::span<TPropertyValue> V, std::span<const std::string_view> Names)
				{
					if (std::get<std::int64_t>(V[0]) == 99)
						throw std::out_of_range("Pair patch refuses 99.");
					if (Names.size() == 1)
					{
						const auto I = Names.front() == "First" ? 0u : 1u;
						V[1 - I] = std::int64_t{ 10 } - std::get<std::int64_t>(V[I]);
					}
				},
				TPropertyGroupLoadPhase::Ordinary, Prepare) };
			const std::array<TPropertyAssignment, 4> Defaults{ { { "First", std::int64_t{ 2 } }, { "Second", std::int64_t{ 8 } },
				{ "Other", std::int64_t{ 11 } }, { "Text", std::string("initial owned text beyond small string storage") } } };

			return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(), std::vector(Properties.begin(), Properties.end()), {},
				Dcl::TClassConstruction::Abstract, std::vector(Defaults.begin(), Defaults.end()), std::vector(Groups.begin(), Groups.end()));
		}();
		return Type;
	}

	const TClassIdentity& GetClassIdentity() const override
	{
		return StaticIdentity();
	}
};

void PreparedWrites()
{
	TUiContext Context;
	auto Probe = MakeComponent<TWriteProbe>(TConstructionContext(Context));
	auto& P = *Probe;
	const auto& Type = TWriteProbe::StaticClass();
	{
		auto Derived = MakeComponent<TWriteProbe>(TConstructionContext(Context));
		auto ThroughBase = Type.PrepareEdit(*Derived, std::array{ TPropertyAssignment{ "First", std::int64_t{ 9 } } });
		ThroughBase.Apply();
		CHECK(ThroughBase.WasPublished() && Derived->First == 9 && Derived->Second == 1 && !Derived->Ordinary && Derived->Completions == 1);
	}
	const auto Change = [&](std::int64_t Value)
	{
		return Type.PrepareEdit(P, std::array{ TPropertyAssignment{ "First", Value } });
	};
	CHECK(Type.GetEffectiveGroups().back()->HasPreparedWrite() && !Type.FindProperty("Other")->HasPreparedWrite());
	CHECK(Throws<std::logic_error>(
		[&]
		{
			Type.PrepareEdit(P, std::array{ TPropertyAssignment{ "Other", std::int64_t{ 12 } } });
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Type.PrepareEdit(P, std::array{ TPropertyAssignment{ "First", std::int64_t{ 4 } }, TPropertyAssignment{ "Other", std::int64_t{ 12 } } });
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Type.PrepareEdit(P, std::array{ TPropertyAssignment{ "First", std::int64_t{ 9 } }, TPropertyAssignment{ "Second", std::int64_t{ 9 } } });
		}));
	auto Edit = Change(3);
	CHECK(Edit.HasChanges() && Edit.IsCurrent() && !Edit.WasPublished() && P.First == 2 && P.Second == 8 && !P.Ordinary);
	auto Moved = std::move(Edit);
	CHECK(!Edit.HasChanges() && !Edit.IsCurrent() &&
		Throws<std::logic_error>(
			[&]
			{
				Edit.Apply();
			}));
	Moved.Apply();
	CHECK(Moved.WasPublished() && P.First == 3 && P.Second == 7 && P.Publications == 1 && P.Completions == 1 && !P.Ordinary && P.Other == 11);
	CHECK(Throws<std::logic_error>(
		[&]
		{
			Moved.Apply();
		}));
	auto Noop = Change(3);
	CHECK(!Noop.HasChanges() && Noop.IsCurrent());
	Noop.Apply();
	CHECK(!Noop.WasPublished() && P.Publications == 1);
	auto Unrelated = Change(4);
	P.Other = 19;
	CHECK(Unrelated.IsCurrent());
	Unrelated.Apply();
	CHECK(P.First == 4 && P.Second == 6 && P.Other == 19 && !P.Ordinary);
	auto Stale = Change(5);
	P.First = 3;
	P.Second = 7;
	CHECK(!Stale.IsCurrent() &&
		Throws<std::logic_error>(
			[&]
			{
				Stale.Apply();
			}) &&
		!Stale.WasPublished() && P.First == 3 && P.Second == 7);
	auto Stamp = Change(5);
	++P.Generation;
	CHECK(!Stamp.IsCurrent() &&
		Throws<std::logic_error>(
			[&]
			{
				Stamp.Apply();
			}) &&
		!Stamp.WasPublished());
	P.RefusePreparation = true;
	CHECK(Throws<std::bad_alloc>(
		[&]
		{
			Change(5);
		}));
	P.RefusePreparation = false;
	P.EmptyPreparation = true;
	CHECK(Throws<std::logic_error>(
		[&]
		{
			Change(5);
		}));
	P.EmptyPreparation = false;
	CHECK(P.First == 3 && P.Second == 7 && P.Publications == 2 && !P.Ordinary);
	P.FailCompletion = true;
	auto After = Change(6);
	CHECK(Throws<std::runtime_error>(
		[&]
		{
			After.Apply();
		}));
	CHECK(After.WasPublished() && P.First == 6 && P.Second == 4 && P.Publications == 3 && P.Completions == 3);
	CHECK(Throws<std::logic_error>(
		[&]
		{
			After.Apply();
		}));
	P.FailCompletion = false;
	const auto OriginalText = P.Text;
	const std::string NewText = "replacement owned text beyond small string storage";
	auto Single = Type.PrepareEdit(P, std::array{ TPropertyAssignment{ "Text", NewText } });
	CHECK(Type.FindProperty("Text")->HasPreparedWrite() && P.Text == OriginalText && Single.IsCurrent());
	P.Other = 23;
	Single.Apply();
	CHECK(Single.WasPublished() && P.Text == NewText && P.Other == 23 && !P.Ordinary);
	P.Other = 19;

	auto Disposal = Change(7);
	P.Completion = [&]
	{
		Probe.reset();
	};
	Disposal.Apply();
	CHECK(!Probe && Disposal.WasPublished() && !Disposal.IsCurrent());
	auto Retired = MakeComponent<TWriteProbe>(TConstructionContext(Context));
	auto Abandoned = Type.PrepareEdit(*Retired, std::array{ TPropertyAssignment{ "First", std::int64_t{ 4 } } });
	Retired.reset();
	CHECK(!Abandoned.IsCurrent() &&
		Throws<std::logic_error>(
			[&]
			{
				Abandoned.Apply();
			}) &&
		!Abandoned.WasPublished());
	std::printf(
		"PREPARED_WRITE_BOUNDARY grouped=1 coupled=1 no_setter_replay=1 no_op=1 stale=1 explicit_capability=1 post_publish_failure=1 single_use=1 disposal=1\n");
}

void DeclaredValidationRefusals()
{
	TUiContext Ui;
	auto P = MakeComponent<TWriteProbe>(TConstructionContext(Ui));
	const auto& Type = P->StaticClass();
	const auto Try = [&](std::int64_t V)
	{
		return Type.TryPrepareEdit(*P, std::array{ TPropertyAssignment{ "First", V } });
	};
	for (const auto Value : { -1, 99 })
	{
		const auto R = Try(Value);
		CHECK(!R.Edit && R.Refusal && R.Refusal->Property.empty() && R.Refusal->Group == "Pair");
		CHECK(R.Refusal->Message == (Value == -1 ? "Pair must total ten." : "Pair patch refuses 99."));
		CHECK(Throws<std::logic_error>(
			[&]
			{
				std::rethrow_exception(R.Refusal->Error);
			}));
	}
	const auto Text = Type.TryPrepareEdit(*P, std::array{ TPropertyAssignment{ "Text", std::string("refused") } });
	CHECK(
		!Text.Edit && Text.Refusal && Text.Refusal->Property == "Text" && Text.Refusal->Group.empty() && Text.Refusal->Message == "Text is refused.");
	CHECK(Throws<std::out_of_range>(
		[&]
		{
			std::rethrow_exception(Text.Refusal->Error);
		}));
	CHECK(Throws<std::out_of_range>(
		[&]
		{
			Type.PrepareEdit(*P, std::array{ TPropertyAssignment{ "Text", std::string("refused") } });
		}));
	CHECK(Throws<std::runtime_error>(
		[&]
		{
			Type.TryPrepareEdit(*P, std::array{ TPropertyAssignment{ "Text", std::string("unexpected") } });
		}));
	const auto Tagged = [&]
	{
		try
		{
			(void)Try(4);
			CHECK(false);
		}
		catch (const TTaggedMetadataFailure& E)
		{
			CHECK(E.Token == P.get());
		}
	};
	P->GetterFailure = true;
	Tagged();
	P->GetterFailure = false;
	P->PreparerFailure = true;
	Tagged();
	P->PreparerFailure = false;
	P->RefusePreparation = true;
	CHECK(Throws<std::bad_alloc>(
		[&]
		{
			(void)Try(4);
		}));
	P->RefusePreparation = false;
	CHECK(P->First == 2 && P->Second == 8 && !P->Ordinary && !P->Publications && !P->Completions);
	auto Good = Try(4);
	CHECK(Good.Edit && !Good.Refusal && Good.Edit->HasChanges());
	Good.Edit->Apply();
	CHECK(P->First == 4 && P->Second == 6 && P->Publications == 1 && P->Completions == 1);
	auto Noop = Try(4);
	CHECK(Noop.Edit && !Noop.Refusal && !Noop.Edit->HasChanges());

	std::printf(
		"DECLARED_VALIDATION_REFUSAL property=1 group=1 patch=1 original=1 arbitrary_getter=1 arbitrary_preparer=1 unexpected_validator=1 no_write=1\n");
}
