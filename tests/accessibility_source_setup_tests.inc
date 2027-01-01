void DrainAccessibleSourceCommands()
{
	MSG M{};
	while (PeekMessageW(&M, nullptr, Detail::AccessibilityCommandMessage, Detail::AccessibilityCommandMessage, PM_REMOVE))
		DispatchMessageW(&M);
	TNativeCallbackScope::Check("accessible source command drain");
}

void AccessibilitySourcePolicies()
{
	using K = Detail::TNativeAccessibleSourceKind;
	using P = Detail::TNativeAccessibleProviderPolicy;
	const std::array Cases{ std::pair{ K::WindowRoot, P{ true, true, true, true, true } },
		std::pair{ K::Windowless, P{ false, false, false, false, false } }, std::pair{ K::OwnedWindow, P{ true, true, true, true, true } },
		std::pair{ K::LogicalWindow, P{ false, false, false, true, true } } };
	for (const auto& [Kind, Expected] : Cases)
	{
		const auto Actual = Detail::NativeAccessibleProviderPolicy(Kind);
		CHECK(Actual == Expected);
		std::printf("ACCESSIBILITY_SOURCE_POLICY kind=%u identity=%d root=%d handle=%d focus=%d teardown=%d\n", static_cast<unsigned>(Kind),
			Actual.NativeIdentity, Actual.FragmentRoot, Actual.NativeHandle, Actual.NativeFocusOwner, Actual.NativeTeardown);
	}
}

class TAccessibleDeclaredWindowAdapter final : public Detail::TNativeAccessibleSourceAdapter
{
public:
	explicit TAccessibleDeclaredWindowAdapter(TWinControl& Child)
		: Child_(Child)
	{
	}

	bool FragmentMember(const Detail::TNativeAccessiblePresentationSource& Source, const TAccessibleReference& Reference) const override
	{
		return Reference.Owner.GetIdentity() == Child_.GetIdentity() || TNativeAccessibleSourceAdapter::FragmentMember(Source, Reference);
	}

private:
	TComponentRef<TWinControl> Child_;
};

class TAccessibleNativeMemberReadAdapter final : public Detail::TNativeAccessibleSourceAdapter
{
public:
	explicit TAccessibleNativeMemberReadAdapter(unsigned& Reads)
		: Reads_(Reads)
	{
	}

	TAccessibleSnapshot Project(const Detail::TNativeAccessiblePresentationSource&, TAccessiblePartId, TAccessibleSnapshot State) const override
	{
		++Reads_;
		return State;
	}

private:
	unsigned& Reads_;
};

struct TAccessibleDeclaredWindowTag
{
};

void AccessibilityDeclaredWindowTraversal()
{
	using Microsoft::WRL::ComPtr;
	using A = Detail::TNativeAccessibilityTestAccess;
	TNativeFixtureLease<TAccessibleDeclaredWindowTag> F;
	auto& Form = *F.Host();
	auto& Host = Form.Create<TPanel>();
	Host.Parent = &Form;
	auto& Child = Host.Create<TTextEdit>();
	Child.Parent = &Host;
	unsigned Reads = 0;
	A::ConfigureSource(Host, Host, std::make_shared<TAccessibleDeclaredWindowAdapter>(Child));
	A::ConfigureSource(Child, Child, std::make_shared<TAccessibleNativeMemberReadAdapter>(Reads), TComponentRef<TWinControl>(Host));
	RealizeHost(Form, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(Host);
	ComPtr<IRawElementProviderFragment> Fragment, Member;
	CHECK(Raw.As(&Fragment) == S_OK);
	CHECK(Fragment->Navigate(NavigateDirection_FirstChild, &Member) == S_OK && Member);
	if (!Member)
		throw TScenarioFailure{};
	ComPtr<IRawElementProviderSimple> MemberRaw;
	CHECK(Member.As(&MemberRaw) == S_OK);
	ComPtr<IRawElementProviderSimple> NativeHost;
	CHECK(MemberRaw->get_HostRawElementProvider(&NativeHost) == S_OK && NativeHost);
	SAFEARRAY* Runtime = nullptr;
	CHECK(Member->GetRuntimeId(&Runtime) == S_OK && !Runtime);
	const auto Before = Reads;
	CHECK(A::HitTarget(Host, -100000, -100000) == S_OK && Reads > Before);
	CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
	std::puts("ACCESSIBILITY_DECLARED_WINDOW_TRAVERSAL navigation=1 hit_reads_member=1 native_identity_kept=1 hidden=1");
}
