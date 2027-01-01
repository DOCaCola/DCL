struct TAccessibleTextDialogFixtureTag
{
};

void AccessibleTextDialogWindow()
{
	using Access = Detail::TAccessibleTextDialogAccess;
	TAccessibleTextModalActorScope Guard;
	TNativeFixtureLease<TAccessibleTextDialogFixtureTag> Fixture;
	auto& Owner = *Fixture.Host();
	RealizeHost(Owner, TDesktopPolicy::Hidden);
	auto Dialog = MakeComponent<TAccessibleTextDialog>(TConstructionContext(Owner.GetContext()));

	struct TRestore
	{
		~TRestore()
		{
			Access::Opened(nullptr);
		}
	} Restore;

	TAccessibleTextDialogOptions Options;
	Options.Value = TAutomaticAccessibleText{};
	unsigned Accepted = 0;
	Options.Accept = [&](const TAccessibleText& Value)
	{
		++Accepted;
		CHECK(Value == *Options.Value);
		return TAccessibleTextAcceptResult{};
	};
	Access::Opened(+[](TAccessibleTextDialog& D)
		{
			TModalCompletion Completion(D);
			CHECK(!IsWindowVisible(D.GetHandle()) && D.GetDialogActive());
			CHECK(!IsWindowEnabled(D.GetWindowOwnerReference().Get()->GetHandle()));
			CHECK(Access::Mode(D).GetSelectedIndex() == 0 && !Access::Text(D).GetEnabled() && Access::Ok(D).GetEnabled());
			NativeSendMessage(Access::Ok(D).GetHandle(), BM_CLICK, 0, 0);
		});
	auto Result = Dialog->Execute(Owner, Options, SW_HIDE);
	CHECK(Result.Result == TModalResult::Accepted && Result.Value == Options.Value && Accepted == 1);
	Options.Value = TExplicitAccessibleText{ L"" };
	Access::Opened(+[](TAccessibleTextDialog& D)
		{
			TModalCompletion Completion(D);
			CHECK(Access::Mode(D).GetSelectedIndex() == 1 && Access::Text(D).GetEnabled() && Access::Text(D).GetEditText().empty());
			CHECK(Access::Ok(D).GetEnabled());
			NativeSendMessage(Access::Ok(D).GetHandle(), BM_CLICK, 0, 0);
		});
	Result = Dialog->Execute(Owner, Options, SW_HIDE);
	CHECK(Result.Result == TModalResult::Accepted && Result.Value == Options.Value && Accepted == 2);
	Options.Value = TExplicitAccessibleText{ L"Description\nUnicode \u2713 \U0001F600" };
	Access::Opened(+[](TAccessibleTextDialog& D)
		{
			TModalCompletion Completion(D);
			CHECK(Access::Text(D).GetEditText() == L"Description\nUnicode \u2713 \U0001F600");
			NativeSendMessage(Access::Ok(D).GetHandle(), BM_CLICK, 0, 0);
		});
	Result = Dialog->Execute(Owner, Options, SW_HIDE);
	CHECK(Result.Result == TModalResult::Accepted && Result.Value == Options.Value && Accepted == 3);
	Options.Value.reset();
	Options.Accept = {};
	Access::Opened(+[](TAccessibleTextDialog& D)
		{
			TModalCompletion Completion(D);
			CHECK(!Access::Mode(D).GetSelectedIndex() && !Access::Ok(D).GetEnabled());
			Access::Mode(D).SetSelectedIndex(1);
			Access::Refresh(D);
			CHECK(Access::Ok(D).GetEnabled());
			NativeSendMessage(Access::Ok(D).GetHandle(), BM_CLICK, 0, 0);
		});
	Result = Dialog->Execute(Owner, Options, SW_HIDE);
	CHECK(Result.Result == TModalResult::Accepted && Result.Value == std::optional<TAccessibleText>{ TExplicitAccessibleText{ L"" } });
	Options.Value = TExplicitAccessibleText{ L"retain this exact text" };
	Access::Opened(+[](TAccessibleTextDialog& D)
		{
			TModalCompletion Completion(D);
			Access::Mode(D).SetSelectedIndex(0);
			Access::Refresh(D);
			CHECK(!Access::Text(D).GetEnabled() && Access::Text(D).GetEditText() == L"retain this exact text");
			Access::Mode(D).SetSelectedIndex(1);
			Access::Refresh(D);
			CHECK(Access::Text(D).GetEditText() == L"retain this exact text");
			NativeSendMessage(Access::Cancel(D).GetHandle(), BM_CLICK, 0, 0);
		});
	CHECK(Dialog->Execute(Owner, Options, SW_HIDE).Result == TModalResult::Cancelled);
	Options.Accept = [&](const TAccessibleText&)
	{
		++Accepted;
		return TAccessibleTextAcceptResult{ false, L"Refused candidate" };
	};
	Access::Opened(+[](TAccessibleTextDialog& D)
		{
			TModalCompletion Completion(D);
			NativeSendMessage(Access::Ok(D).GetHandle(), BM_CLICK, 0, 0);
			CHECK(D.GetDialogActive() && Access::Status(D) == L"Refused candidate");
			NativeSendMessage(Access::Cancel(D).GetHandle(), BM_CLICK, 0, 0);
		});
	Result = Dialog->Execute(Owner, Options, SW_HIDE);
	CHECK(Result.Result == TModalResult::Cancelled && !Result.Value && Accepted == 4);
	Options.Current = [&]
	{
		return Owner.GetAccessibleName() == TAccessibleText{ TAutomaticAccessibleText{} };
	};
	Options.Accept = {};
	Access::Opened(+[](TAccessibleTextDialog& D)
		{
			TModalCompletion Completion(D);
			D.GetWindowOwnerReference().Get()->SetAccessibleName(TExplicitAccessibleText{ L"changed target lease" });
			Access::Refresh(D);
		});
	Result = Dialog->Execute(Owner, Options, SW_HIDE);
	CHECK(Result.Result == TModalResult::Aborted && !Result.Value && IsWindowEnabled(Owner.GetHandle()));
	Options.Current = {};

	Access::Opened(+[](TAccessibleTextDialog& D)
		{
			TModalCompletion Completion(D);
			Detail::TAccessibleTextDialogAccess::Text(D).SetText(L"uncommitted draft");
			D.GetWindowOwnerReference().Get()->Close();
		});
	CHECK(Dialog->Execute(Owner, Options, SW_HIDE).Result == TModalResult::Aborted);
	CHECK(!Fixture.App().GetLastException());
	std::puts("ACCESSIBLE_TEXT_DIALOG auto=1 explicit_empty=1 multiline=1 mixed=1 cancel=1 refusal=1 stale_lease=1 owner_abort=1");
}

struct TAccessibleTextBindingFixtureTag
{
};

class TAccessiblePeerlessControl final : public TCustomControl
{
public:
	explicit TAccessiblePeerlessControl(TConstructionKey Key)
		: TCustomControl(Key, TConstructionModes::RuntimeAndDesign)
	{
	}

protected:
	std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override
	{
		return {};
	}

	void Paint(HDC, const RECT&) override
	{
	}
};

void AccessibilityPeerlessWindowRouting(TForm&, TWinControl&);

void AccessibleTextMetadataBinding()
{
	using Access = Detail::TAccessibleTextDialogAccess;
	TAccessibleTextModalActorScope Guard;
	TNativeFixtureLease<TAccessibleTextBindingFixtureTag> Fixture;
	auto& Form = *Fixture.Host();
	Form.Name = "AccessibleHost";
	auto& Target = Form.Create<TButton>();
	Target.Name = "AccessibleTarget";
	Target.Parent = &Form;
	auto& Other = Form.Create<TPanel>();
	Other.Name = "AccessibleOther";
	Other.Parent = &Form;
	auto& Grid = Form.Adopt(MakeComponent<TPropertyGrid>(TConstructionContext(Form.GetContext(), {}, GetBuiltinFormComponents())));
	Grid.Name = "AccessibleInspector";
	Grid.Parent = &Form;
	Grid.SetPropertySort(TPropertySort::Unsorted);
	Grid.SetGeometry(TChildGeometry{ { 0, 50 }, 460, 300 });
	Grid.SetTarget(TComponentRef<TComponent>(Target));
	auto& Peerless = Form.Create<TAccessiblePeerlessControl>();
	Peerless.Parent = &Form;
	CHECK(Detail::NativeAccessibleChildren(Form).empty() && !Peerless.HandleAllocated());
	RealizeHost(Form, TDesktopPolicy::Hidden);
	AccessibilityPropertyGridMembers(Grid);
	AccessibilityPeerlessWindowRouting(Form, Peerless);
	CHECK(!Detail::TAccessibilityAccess::Peer(Peerless) && Detail::TNativeAccessibilityTestAccess::DomainCount(Peerless) == 0);
	Form.Erase(Peerless);
	Grid.RefreshView();
	{
		using Microsoft::WRL::ComPtr;
		using A = Detail::TNativeAccessibilityTestAccess;
		const auto GridPeer = Detail::TAccessibilityAccess::Peer(Grid);
		const auto GridDomains = A::DomainCount(Grid);
		auto Raw = NativeAccessibleRaw(Form);
		ComPtr<IRawElementProviderFragmentRoot> FragmentRoot;
		CHECK(Raw.As(&FragmentRoot) == S_OK);
		RECT Bounds{};
		CHECK(GetWindowRect(Grid.GetHandle(), &Bounds));
		const double X = (Bounds.left + Bounds.right) / 2.0, Y = (Bounds.top + Bounds.bottom) / 2.0;
		ComPtr<IRawElementProviderFragment> Hit;
		CHECK(FragmentRoot->ElementProviderFromPoint(X, Y, &Hit) == S_OK);
		CHECK(A::HitTarget(Form, X, Y) == S_OK);
		CHECK(Detail::TAccessibilityAccess::Peer(Grid) == GridPeer && A::DomainCount(Grid) == GridDomains);
		CHECK(!Fixture.App().GetLastException() && !Fixture.App().GetLastDeferredFailure());
		std::printf(
			"ACCESSIBILITY_PEERLESS_CHILD_QUERY focused_form=1 property_grid=1 hidden_hit_target=1 no_grid_resolution=1 grid_domains_before=%zu grid_domains_after=%zu\n",
			GridDomains, A::DomainCount(Grid));
	}
	const auto Visibility = Access::Visibility();
	Access::Visibility(SW_HIDE);

	struct TRestore
	{
		int Visibility;

		~TRestore()
		{
			Access::Opened(nullptr);
			Access::Visibility(Visibility);
		}
	} Restore{ Visibility };

	const auto* Row = Grid.FindRow("property:AccessibleDescription");
	CHECK(Row && !Row->ReadOnly && Row->Editor == TPropertyEditorKind::Dialog);
	const auto* Role = Grid.FindRow("property:AccessibleRole");
	CHECK(Role && !Role->ReadOnly && std::ranges::find(Role->Choices, L"Link", &TMetadataChoice::Label) != Role->Choices.end());
	const TAccessibleText Description = TExplicitAccessibleText{ L"Authored description\nsecond line" };
	const TComponentRef<TComponent> TargetRef(Target);
	unsigned Accepted = 0, Errors = 0;
	Grid.GetOnAccepted().BindRuntime(Form,
		[&](TComponent&)
		{
			++Accepted;
		});
	Grid.GetOnError().BindRuntime(Form,
		[&](TComponent&)
		{
			++Errors;
		});
	const auto BeforeInvoke = Target.GetAccessibleDescription();
	Access::Opened(+[](TAccessibleTextDialog& D)
		{
			TModalCompletion Completion(D);
			CHECK(Detail::TNativeAccessibilityTestAccess::ComDepth() == 0 && D.GetDialogActive());
			NativeSendMessage(Access::Cancel(D).GetHandle(), BM_CLICK, 0, 0);
		});
	AccessibilityPropertyGridDialogCancel(Grid);
	CHECK(!Access::ActorArmed() && !Grid.HasPendingEdit() && Target.GetAccessibleDescription() == BeforeInvoke && Accepted == 0 && Errors == 0);
	const auto Trace = [&](const char* Phase, const TAccessibleText& Actual)
	{
		const auto* Text = std::get_if<TExplicitAccessibleText>(&Actual);
		const auto& Expected = std::get<TExplicitAccessibleText>(Description).Text;
		const auto Selected = Grid.GetSelectedKey();
		const auto Error = Grid.GetError();
		std::printf(
			"ACCESSIBILITY_METADATA_COMMIT phase=%s expected_variant=%zu actual_variant=%zu expected_text=[%ls] actual_text=[%ls] selected=[%.*s] pending=%d error=[%.*ls] target=%llu target_live=%d accepted=%u errors=%u\n",
			Phase, Description.index(), Actual.index(), Expected.c_str(), Text ? Text->Text.c_str() : L"<automatic>",
			static_cast<int>(Selected.size()), Selected.data(), Grid.HasPendingEdit(), static_cast<int>(Error.size()), Error.data(),
			static_cast<unsigned long long>(TargetRef.GetIdentity()), static_cast<bool>(TargetRef), Accepted, Errors);
	};
	Trace("before-select", Target.GetAccessibleDescription());
	Access::Opened(+[](TAccessibleTextDialog& D)
		{
			TModalCompletion Completion(D);
			Access::Mode(D).SetSelectedIndex(1);
			Access::Text(D).SetText(L"Authored description\nsecond line");
			Access::Refresh(D);
			NativeSendMessage(Access::Ok(D).GetHandle(), BM_CLICK, 0, 0);
		});
	CHECK(Grid.SelectRow("property:AccessibleDescription") && Grid.BeginEdit());
	Trace("after-dialog", Target.GetAccessibleDescription());
	CHECK(Target.GetAccessibleDescription() == Description && !Grid.HasPendingEdit());
	Trace("before-capture", Target.GetAccessibleDescription());
	Grid.GetOnAccepted().Clear();
	Grid.GetOnError().Clear();
	const auto Captured = CaptureForm(Form);
	std::string Id;
	for (const auto& N : Captured.GetDocument().GetData().Nodes)
		if (N.Name == "AccessibleTarget")
			Id = N.Id;
	CHECK(!Id.empty());
	TFormLoadOptions Load;
	Load.Mode = TConstructionMode::Design();
	Load.Components = CreateFullFormComponentSet();
	auto Design = LoadForm(Fixture.Ui(), Captured.GetDocument(), Load);
	Trace("loaded-design", Design.GetReference<TButton>(Id).Get()->GetAccessibleDescription());
	CHECK(Design.GetReference<TButton>(Id).Get()->GetAccessibleDescription() == Description);
	Load.Mode = TConstructionMode::Runtime();
	auto Runtime = LoadForm(Fixture.Ui(), Captured.GetDocument(), Load);
	RealizeHost(Runtime.GetRoot(), TDesktopPolicy::Hidden);
	Trace("loaded-runtime", Runtime.GetReference<TButton>(Id).Get()->GetAccessibleDescription());
	CHECK(Runtime.GetReference<TButton>(Id).Get()->GetAccessibleDescription() == Description);
	Access::Opened(+[](TAccessibleTextDialog& D)
		{
			TModalCompletion Completion(D);
			auto& Root = *D.GetWindowOwnerReference().Get();
			auto& G = dynamic_cast<TPropertyGrid&>(*Root.FindComponent("AccessibleInspector"));
			G.SetTarget(TComponentRef<TComponent>(*Root.FindComponent("AccessibleOther")));
		});
	CHECK(Grid.SelectRow("property:AccessibleName") && Grid.BeginEdit());
	CHECK(Target.GetAccessibleName() == TAccessibleText{ TAutomaticAccessibleText{} } &&
		Other.GetAccessibleName() == TAccessibleText{ TAutomaticAccessibleText{} });
	CHECK(IsWindowEnabled(Form.GetHandle()) && !Form.GetDialogActive() && !Fixture.App().GetLastException());
	std::puts("ACCESSIBLE_TEXT_BINDING typed_dialog=1 prepared=1 capture_design_runtime=1 stale_target=1 owner_restored=1");
}
