void DialogControlsLayoutProof(TForm& D, TRadioGroup& Mode, std::span<TWinControl* const> Following)
{
	const auto Geometry = std::get<TFormGeometry>(D.GetGeometry());
	const auto Verify = [&]
	{
		RECT Client{};
		CHECK(GetClientRect(D.GetHandle(), &Client));
		const auto Logical = PixelsToLogical(TPixelSize{ Client.right, Client.bottom }, *D.GetWindowDpi());
		std::vector<RECT> Rectangles;
		for (std::size_t I = 0; I < D.GetControlCount(); ++I)
		{
			auto& C = dynamic_cast<TWinControl&>(D.GetControl(I));
			RECT R{};
			CHECK(GetWindowRect(C.GetHandle(), &R));
			MapWindowPoints(nullptr, D.GetHandle(), reinterpret_cast<POINT*>(&R), 2);
			CHECK(R.left >= 0 && R.top >= 0 && R.right <= Client.right && R.bottom <= Client.bottom && R.right > R.left && R.bottom > R.top);
			for (const auto& Before : Rectangles)
			{
				RECT Overlap{};
				CHECK(!IntersectRect(&Overlap, &R, &Before));
			}
			Rectangles.push_back(R);
			for (const auto Scale : { 96u, 144u, 192u })
			{
				const auto Bounds = Detail::ProjectControlGeometry(C, C.GetGeometry(), TDpi(Scale));
				const auto Frame = LogicalToPixels(Logical, TDpi(Scale));
				CHECK(Bounds.Left >= 0 && Bounds.Top >= 0 && Bounds.Left + Bounds.Width <= Frame.Width && Bounds.Top + Bounds.Height <= Frame.Height);
			}
		}
		for (unsigned I = 0; I < 3; ++I)
		{
			const auto Item = GetDlgItem(Mode.GetHandle(), static_cast<int>(I + 1));
			RECT R{}, Area{};
			CHECK(Item && (GetWindowLongPtrW(Item, GWL_STYLE) & BS_TYPEMASK) == BS_RADIOBUTTON);
			CHECK(GetClientRect(Mode.GetHandle(), &Area) && GetWindowRect(Item, &R));
			MapWindowPoints(nullptr, Mode.GetHandle(), reinterpret_cast<POINT*>(&R), 2);
			CHECK(R.left >= 0 && R.top > 0 && R.right <= Area.right && R.bottom <= Area.bottom);
		}
	};
	Verify();
	auto Minimum = Geometry;
	Minimum.ClientSize = { D.GetMinWidth(), D.GetMinHeight() };
	D.SetGeometry(Minimum);
	Verify();
	D.SetGeometry(Geometry);
	Verify();
	const auto Radio = GetDlgItem(Mode.GetHandle(), static_cast<int>(Mode.GetItemIndex().value_or(0) + 1));
	CHECK(GetNextDlgTabItem(D.GetHandle(), nullptr, FALSE) == Radio);
	auto Previous = Radio;
	for (auto* C : Following)
	{
		CHECK(GetNextDlgTabItem(D.GetHandle(), Previous, FALSE) == C->GetHandle());
		Previous = C->GetHandle();
	}
	CHECK(GetNextDlgTabItem(D.GetHandle(), Previous, FALSE) == Radio);
	CHECK(D.GetDefaultButton().GetIdentity() != 0 && D.GetCancelButton().GetIdentity() != 0);
	std::printf(
		"EDITOR_CONTROL_LAYOUT min_default_native_containment=1 no_overlap=1 projection_96_144_192=1 radio_children=3 tab_cycle=1 physical_dpi=unrun\n");
}

void DialogToggleProof(TCheckBox& Check, ToggleState Expected)
{
	CHECK((GetWindowLongPtrW(Check.GetHandle(), GWL_STYLE) & BS_TYPEMASK) == BS_3STATE);
	auto Raw = NativeAccessibleRaw(Check);
	Microsoft::WRL::ComPtr<IUnknown> Pattern;
	CHECK(Raw->GetPatternProvider(UIA_TogglePatternId, &Pattern) == S_OK && Pattern);
	Microsoft::WRL::ComPtr<IToggleProvider> Toggle;
	CHECK(Pattern.As(&Toggle) == S_OK);
	if (!Toggle)
		throw TScenarioFailure{};
	ToggleState State = ToggleState_Off;
	CHECK(Toggle->get_ToggleState(&State) == S_OK && State == Expected);
}

void DialogModeProof(TRadioGroup& Mode, std::size_t Expected)
{
	auto Raw = NativeAccessibleRaw(Mode);
	Microsoft::WRL::ComPtr<IUnknown> Pattern;
	CHECK(Raw->GetPatternProvider(UIA_SelectionPatternId, &Pattern) == S_OK && Pattern);
	Microsoft::WRL::ComPtr<ISelectionProvider> Selection;
	CHECK(Pattern.As(&Selection) == S_OK);
	if (!Selection)
		throw TScenarioFailure{};
	SAFEARRAY* Values = nullptr;
	CHECK(Selection->GetSelection(&Values) == S_OK);
	LONG Low = 0, High = -1;
	if (Values)
	{
		CHECK(SafeArrayGetLBound(Values, 1, &Low) == S_OK && SafeArrayGetUBound(Values, 1, &High) == S_OK);
		CHECK(SafeArrayDestroy(Values) == S_OK);
	}
	CHECK(static_cast<std::size_t>(High - Low + 1) == Expected);
}

void ColorEditorValues()
{
	using namespace Detail;
	CHECK((ColorHexInput(L"#204080") == TRgbColor{ 32, 64, 128 }));
	CHECK((ColorHexInput(L" #aBcDeF ") == TRgbColor{ 171, 205, 239 }));
	for (const auto Text : { L"", L"204080", L"#20408", L"#204080FF", L"#XX4080" })
		CHECK(!ColorHexInput(Text));
	for (const auto Value : { 0, 1, 127, 255 })
		CHECK(ColorByteInput(std::to_wstring(Value)) == Value);
	for (const auto Text : { L"", L"-1", L"256", L"1.5", L"1234" })
		CHECK(!ColorByteInput(Text));
	const auto Actual = ReadNativeColorEnvironment();
	auto HighContrast = Actual;
	HighContrast.HighContrast = true;
	CHECK(ColorEditorPreview(TRgbColor{ 32, 64, 128 }, {}, {}, Actual) ==
		(Actual.HighContrast ? std::optional<COLORREF>{} : std::optional<COLORREF>{ RGB(32, 64, 128) }));
	CHECK(!ColorEditorPreview(TParentColor{}, {}, TSystemColor::Window, Actual));
	CHECK(!ColorEditorPreview(TRgbColor{ 32, 64, 128 }, {}, {}, HighContrast));
	CHECK(ColorEditorPreview(TRgbColor{ 32, 64, 128 }, {}, TSystemColor::Window, HighContrast) ==
		HighContrast.Colors[static_cast<unsigned>(TSystemColor::Window)]);
	CHECK(ColorRoleChoices.size() == 12 && ColorValueText(TSystemColor::InfoBackground) == L"System: Information background");
	CHECK(Throws<std::invalid_argument>(
		[]
		{
			(void)MakeContentColorMetadata({});
		}));
	CHECK(Throws<std::invalid_argument>(
		[]
		{
			(void)MakeContentColorMetadata(TContentColorDefaults{ static_cast<TSystemColor>(99), TSystemColor::WindowText });
		}));
	const auto Metadata = MakeContentColorMetadata(TContentColorDefaults{});
	CHECK(Metadata.Properties.size() == 2 && Metadata.Defaults.size() == 2 && Metadata.Groups.size() == 1);
	CHECK(Metadata.Groups[0].GetName() == "ContentColors" && Metadata.Groups[0].HasPreparedWrite());
	for (const auto& Property : Metadata.Properties)
		CHECK(Property.GetKind() == TValueKind::Color && Property.HasPreparedWrite() && Property.GetPresentation());
	std::printf("COLOR_EDITOR_VALUES bytes=1 hex=1 roles=12 parent_basis=1 semantic_basis=1 high_contrast_operand=1\n");
}

struct TColorEditorDialogFixtureTag
{
};

thread_local HWND ColorChooserExpectedOwner = nullptr;
thread_local TForm* ColorChooserActiveOwner = nullptr;
thread_local HWND ColorChooserWindow = nullptr;
thread_local unsigned ColorChooserAccepted = 0, ColorChooserCancelled = 0;

void ColorDialogWindow()
{
	using Access = Detail::TColorEditorDialogAccess;
	TColorModalActorScope ModalGuard;
	TNativeFixtureLease<TColorEditorDialogFixtureTag> Fixture;
	auto& Owner = *Fixture.Host();
	RealizeHost(Owner, TDesktopPolicy::Hidden);
	auto Dialog = MakeComponent<TColorEditorDialog>(TConstructionContext(Owner.GetContext()));
	TColorEditorDialogOptions Options;
	Options.Value = TRgbColor{ 32, 64, 128 };
	Options.SemanticDefault = TSystemColor::Window;
	unsigned Accepted = 0;
	Options.Accept = [&](const TColorValue& V)
	{
		++Accepted;
		CHECK(V == *Options.Value);
		return TColorAcceptResult{};
	};
	Access::Opened(+[](TColorEditorDialog& D)
		{
			TModalCompletion Completion(D);
			CHECK(!IsWindowVisible(D.GetHandle()) && D.GetDialogActive());
			CHECK(!IsWindowEnabled(D.GetWindowOwnerReference().Get()->GetHandle()));
			CHECK(Access::Mode(D).GetItemIndex() == 2 && Access::Hex(D).GetText() == L"#204080");
			CHECK(Access::Byte(D, 0).GetText() == L"32" && Access::Role(D).GetItemCount() == 12);
			CHECK(Access::Ok(D).GetEnabled());
			DialogControlsLayoutProof(D, Access::Mode(D),
				std::array<TWinControl*, 7>{ &Access::Hex(D), &Access::Choose(D), &Access::Byte(D, 0), &Access::Byte(D, 1), &Access::Byte(D, 2),
					&Access::Ok(D), &Access::Cancel(D) });
			DialogModeProof(Access::Mode(D), 1);
			const auto Parts = Detail::TCheckTestAccess::Parts(Access::Mode(D));
			CHECK(Parts.size() == 3);
			Detail::TCheckTestAccess::Arrow(Access::Mode(D), Parts[2], true);
			CHECK(Access::Mode(D).GetItemIndex() == 1 && Access::Role(D).GetEnabled() && !Access::Hex(D).GetEnabled());
			Detail::TCheckTestAccess::Arrow(Access::Mode(D), Parts[1], false);
			CHECK(Access::Mode(D).GetItemIndex() == 2 && !Access::Role(D).GetEnabled() && Access::Hex(D).GetEnabled());
			CHECK(Detail::TBarTestAccess::DispatchMnemonic(D, L'Y') && Access::Mode(D).GetItemIndex() == 1);
			CHECK(Detail::TBarTestAccess::DispatchMnemonic(D, L'R') && Access::Mode(D).GetItemIndex() == 2);
			NativeSendMessage(D.GetHandle(), WM_COMMAND, IDOK, 0);
		});
	CHECK(Dialog->Execute(Owner, Options, SW_HIDE).Result == TModalResult::Accepted && Accepted == 1);
	CHECK(IsWindowEnabled(Owner.GetHandle()));
	Options.Value.reset();
	Options.SemanticDefault.reset();
	Options.Accept = {};
	Access::Opened(+[](TColorEditorDialog& D)
		{
			TModalCompletion Completion(D);
			CHECK(!Access::Mode(D).GetItemIndex() && !Access::Ok(D).GetEnabled());
			DialogModeProof(Access::Mode(D), 0);
			Access::Mode(D).SetItemIndex(0);
			Access::Refresh(D);
			CHECK(Access::Ok(D).GetEnabled() && Access::Effective(D).find(L"unavailable") != std::wstring_view::npos);
			NativeSendMessage(D.GetHandle(), WM_COMMAND, IDCANCEL, 0);
		});
	CHECK(Dialog->Execute(Owner, Options, SW_HIDE).Result == TModalResult::Cancelled);
	Options.Value = TSystemColor::InfoBackground;
	Access::Opened(+[](TColorEditorDialog& D)
		{
			TModalCompletion Completion(D);
			CHECK(Access::Role(D).GetSelectedIndex() == static_cast<unsigned>(TSystemColor::InfoBackground));
			Access::Mode(D).SetItemIndex(2);
			Access::Hex(D).SetText(L"#abc");
			Access::Refresh(D);
			CHECK(!Access::Ok(D).GetEnabled());
			NativeSendMessage(Access::Hex(D).GetHandle(), EM_SETSEL, 0, -1);
			NativeSendMessage(Access::Hex(D).GetHandle(), EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"#010203"));
			Access::Refresh(D);
			CHECK(Access::Ok(D).GetEnabled() && Access::Byte(D, 0).GetText() == L"1" && Access::Byte(D, 1).GetText() == L"2" &&
				Access::Byte(D, 2).GetText() == L"3");
			NativeSendMessage(Access::Ok(D).GetHandle(), BM_CLICK, 0, 0);
		});
	const auto Rgb = Dialog->Execute(Owner, Options, SW_HIDE);
	CHECK((Rgb.Result == TModalResult::Accepted && Rgb.Value == TColorValue{ TRgbColor{ 1, 2, 3 } }));
	Options.Value = TRgbColor{ 32, 64, 128 };
	Access::Opened(+[](TColorEditorDialog& D)
		{
			TModalCompletion Completion(D);
			auto& Outer = *D.GetWindowOwnerReference().Get();
			const auto Before = Detail::TFormTestAccess::Counts(D);
			CHECK(Throws<std::logic_error>(
				[&]
				{
					(void)AskSaveChanges(D, {});
				}));
			const auto After = Detail::TFormTestAccess::Counts(D);
			CHECK(After.ModalFrames == Before.ModalFrames && After.EnableLeases == Before.EnableLeases);
			CHECK(Throws<std::logic_error>(
				[&]
				{
					(void)Detail::TFormAccess::BeginNativeDialog(Outer);
				}));
			ColorChooserExpectedOwner = D.GetHandle();
			ColorChooserActiveOwner = &D;
			Access::ChooserCreated(+[](HWND Window)
				{
					ColorChooserWindow = Window;
					++ColorChooserAccepted;
					CHECK(GetWindow(Window, GW_OWNER) == ColorChooserExpectedOwner && !IsWindowEnabled(ColorChooserExpectedOwner) &&
						!IsWindowVisible(Window));
					CHECK(Throws<std::logic_error>(
						[&]
						{
							(void)Detail::TFormAccess::BeginNativeDialog(*ColorChooserActiveOwner);
						}));
					SendMessageW(Window, WM_COMMAND, IDOK, 0);
				});
			NativeSendMessage(Access::Choose(D).GetHandle(), BM_CLICK, 0, 0);
			CHECK(IsWindowEnabled(D.GetHandle()) && Access::Hex(D).GetText() == L"#204080");
			CHECK(!IsWindowEnabled(D.GetWindowOwnerReference().Get()->GetHandle()));
			const auto Focus = GetFocus();
			CHECK(!Focus ||
				(IsWindow(Focus) && GetWindowThreadProcessId(Focus, nullptr) == GetCurrentThreadId() && Focus != ColorChooserWindow &&
					!IsChild(ColorChooserWindow, Focus)));
			NativeSendMessage(Access::Ok(D).GetHandle(), BM_CLICK, 0, 0);
			ColorChooserExpectedOwner = nullptr;
			ColorChooserActiveOwner = nullptr;
		});
	CHECK(Dialog->Execute(Owner, Options, SW_HIDE).Result == TModalResult::Accepted && ColorChooserAccepted == 1);
	Access::Opened(+[](TColorEditorDialog& D)
		{
			TModalCompletion Completion(D);
			ColorChooserExpectedOwner = D.GetHandle();
			Access::ChooserCreated(+[](HWND Window)
				{
					++ColorChooserCancelled;
					CHECK(GetWindow(Window, GW_OWNER) == ColorChooserExpectedOwner);
					SendMessageW(Window, WM_COMMAND, IDCANCEL, 0);
				});
			NativeSendMessage(Access::Choose(D).GetHandle(), BM_CLICK, 0, 0);
			CHECK(IsWindowEnabled(D.GetHandle()) && Access::Hex(D).GetText() == L"#204080");
			NativeSendMessage(Access::Cancel(D).GetHandle(), BM_CLICK, 0, 0);
			ColorChooserExpectedOwner = nullptr;
		});
	CHECK(Dialog->Execute(Owner, Options, SW_HIDE).Result == TModalResult::Cancelled && ColorChooserCancelled == 1);
	Access::Opened(+[](TColorEditorDialog& D)
		{
			TModalCompletion Completion(D);
			Access::ChooserCreated(+[](HWND Window)
				{
					CHECK(DestroyWindow(Window));
				});
			CHECK(Throws<std::runtime_error>(
				[&]
				{
					Access::ChooseRgb(D);
				}));
			CHECK(IsWindowEnabled(D.GetHandle()) && !IsWindowEnabled(D.GetWindowOwnerReference().Get()->GetHandle()));
			NativeSendMessage(Access::Cancel(D).GetHandle(), BM_CLICK, 0, 0);
		});
	CHECK(Dialog->Execute(Owner, Options, SW_HIDE).Result == TModalResult::Cancelled && !Fixture.App().GetLastException());
	Access::Opened(+[](TColorEditorDialog& D)
		{
			const auto Before = Detail::TFormTestAccess::Counts(D);
			const auto Frame = Detail::TFormAccess::BeginNativeDialog(D);
			D.ReleaseHandle();
			Detail::TFormAccess::EndNativeDialog(Frame);
			const auto After = Detail::TFormTestAccess::Counts(D);
			CHECK(After.ModalFrames == Before.ModalFrames && After.EnableLeases == Before.EnableLeases);
			CHECK(!D.HandleAllocated());
		});
	CHECK(Dialog->Execute(Owner, Options, SW_HIDE).Result == TModalResult::Aborted);
	CHECK(IsWindowEnabled(Owner.GetHandle()) && Detail::TFormAccess::Input(Owner));
	Access::Opened(+[](TColorEditorDialog& D)
		{
			ColorChooserActiveOwner = &D;
			Access::ChooserCreated(+[](HWND Window)
				{
					CHECK(!IsWindowVisible(Window));
					ColorChooserActiveOwner->ReleaseHandle();
				});
			NativeSendMessage(Access::Choose(D).GetHandle(), BM_CLICK, 0, 0);
			CHECK(!D.HandleAllocated());
			ColorChooserActiveOwner = nullptr;
		});
	CHECK(Dialog->Execute(Owner, Options, SW_HIDE).Result == TModalResult::Aborted);
	CHECK(IsWindowEnabled(Owner.GetHandle()) && Detail::TFormAccess::Input(Owner));
	Access::Opened(+[](TColorEditorDialog& D)
		{
			TModalCompletion Completion(D);
			ColorChooserActiveOwner = &D;
			const auto Before = Detail::TFormTestAccess::Counts(D);
			const auto ParentWindow = D.GetHandle();
			Access::ChooserCreated(+[](HWND Window)
				{
					ColorChooserWindow = Window;
					CHECK(!IsWindowVisible(Window));
					const auto Parent = ColorChooserActiveOwner->GetHandle();
					Detail::TFormAccess::AbortModal(*ColorChooserActiveOwner);
					CHECK(IsWindow(Parent) && ColorChooserActiveOwner->GetHandle() == Parent &&
						Detail::TFormTestAccess::ModalResult(*ColorChooserActiveOwner) == TModalResult::Aborted);
				});
			NativeSendMessage(Access::Choose(D).GetHandle(), BM_CLICK, 0, 0);
			const auto After = Detail::TFormTestAccess::Counts(D);
			CHECK(!IsWindow(ColorChooserWindow) && D.GetHandle() == ParentWindow && After.ModalFrames == Before.ModalFrames &&
				After.EnableLeases == Before.EnableLeases);
			ColorChooserActiveOwner = nullptr;
		});
	CHECK(Dialog->Execute(Owner, Options, SW_HIDE).Result == TModalResult::Aborted);
	CHECK(IsWindowEnabled(Owner.GetHandle()) && Detail::TFormAccess::Input(Owner) && !Fixture.App().GetLastException());
	std::puts("MODAL_ABORT_NATIVE hook_created=1 hidden=1 parent_window_preserved=1 native_cancel=1 leases_restored=1");
	Accepted = 0;
	Options.Accept = [&](const TColorValue& V)
	{
		++Accepted;
		CHECK(V == *Options.Value);
		return TColorAcceptResult{};
	};
	Access::Opened(+[](TColorEditorDialog& D)
		{
			TModalCompletion Completion(D);
			NativeSendMessage(D.GetHandle(), WM_CLOSE, 0, 0);
		});
	const auto Closed = Dialog->Execute(Owner, Options, SW_HIDE);
	CHECK(Closed.Result == TModalResult::Cancelled && !Closed.Value && Accepted == 0);
	for (const TColorValue Value : { TColorValue{ TParentColor{} }, TColorValue{ TSystemColor::Window } })
	{
		Options.Value = Value;
		Access::Opened(+[](TColorEditorDialog& D)
			{
				TModalCompletion Completion(D);
				CHECK(Access::Ok(D).GetEnabled() && Access::Mode(D).GetItemIndex() == Access::Options(D).Value->index());
				NativeSendMessage(D.GetHandle(), WM_COMMAND, IDOK, 0);
			});
		const auto Complete = Dialog->Execute(Owner, Options, SW_HIDE);
		CHECK(Complete.Result == TModalResult::Accepted && Complete.Value == Options.Value);
	}
	CHECK(Accepted == 2);
	Options.ParentColor = TParentColor{};
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Dialog->Execute(Owner, Options, SW_HIDE);
		}));
	CHECK(IsWindowEnabled(Owner.GetHandle()) && !Fixture.App().GetLastException());
	std::printf(
		"COLOR_DIALOG hidden_window=1 typed_accept=1 mixed_parent=1 cancel=1 rgb_validation=1 named_system=1 options_refusal=1 owner_restored=1 native_rgb_accept_cancel=1 native_hex_input=1 nested_refusals=1 nested_owner_retirement=1 hidden_question_refused=1\n");
}

struct TColorBindingFixtureTag
{
};

void ColorMetadataBinding()
{
	using Access = Detail::TColorEditorDialogAccess;
	TColorModalActorScope Guard;
	TNativeFixtureLease<TColorBindingFixtureTag> Fixture;
	auto& Form = *Fixture.Host();
	Form.Name = "ColorHost";
	Form.BackgroundColor = TSystemColor::ControlFace;
	auto& Target = Form.Create<TTextEdit>();
	Target.Name = "ColorTarget";
	Target.Parent = &Form;
	Target.BackgroundColor = TParentColor{};
	Target.TextColor = TSystemColor::InfoText;
	auto& Other = Form.Create<TPanel>();
	Other.Name = "ColorOther";
	Other.Parent = &Form;
	auto& Grid = Form.Adopt(MakeComponent<TPropertyGrid>(TConstructionContext(Form.GetContext(), {}, GetBuiltinFormComponents())));
	Grid.Name = "ColorInspector";
	Grid.Parent = &Form;
	Grid.SetPropertySort(TPropertySort::Unsorted);
	Grid.SetGeometry(TChildGeometry{ { 0, 50 }, 460, 300 });
	Grid.SetTarget(TComponentRef<TComponent>(Target));
	RealizeHost(Form, TDesktopPolicy::Hidden);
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

	const auto* Row = Grid.FindRow("property:BackgroundColor");
	CHECK(Row && !Row->ReadOnly && Row->Editor == TPropertyEditorKind::Dialog);
	CHECK(!TTextEdit::StaticClass().FindProperty("BackgroundSystemColor"));
	Access::Opened(+[](TColorEditorDialog& D)
		{
			TModalCompletion Completion(D);
			CHECK(Access::Mode(D).GetItemIndex() == 0 && Access::Ok(D).GetEnabled());
			Access::Mode(D).SetItemIndex(1);
			Access::Role(D).SetSelectedIndex(static_cast<unsigned>(TSystemColor::InfoBackground));
			Access::Refresh(D);
			NativeSendMessage(Access::Ok(D).GetHandle(), BM_CLICK, 0, 0);
		});
	CHECK(Grid.SelectRow("property:BackgroundColor") && Grid.BeginEdit());
	CHECK(Target.GetBackgroundColor() == TColorValue{ TSystemColor::InfoBackground } && !Grid.HasPendingEdit());
	const auto Captured = CaptureForm(Form);
	std::string TargetId;
	for (const auto& N : Captured.GetDocument().GetData().Nodes)
		if (N.Name == "ColorTarget")
			TargetId = N.Id;
	CHECK(!TargetId.empty());
	TFormLoadOptions Load;
	Load.Mode = TConstructionMode::Design();
	Load.Components = CreateFullFormComponentSet();
	auto Design = LoadForm(Fixture.Ui(), Captured.GetDocument(), Load);
	CHECK(Design.GetReference<TTextEdit>(TargetId).Get()->GetBackgroundColor() == Target.GetBackgroundColor());
	Load.Mode = TConstructionMode::Runtime();
	auto Runtime = LoadForm(Fixture.Ui(), Captured.GetDocument(), Load);
	RealizeHost(Runtime.GetRoot(), TDesktopPolicy::Hidden);
	const auto& Reload = *Runtime.GetReference<TTextEdit>(TargetId).Get();
	CHECK(Reload.GetBackgroundColor() == Target.GetBackgroundColor() && Reload.GetTextColor() == Target.GetTextColor());
	CHECK(Detail::TNativeContentTestAccess::View(Reload)->Defaults.Background == TSystemColor::Window);
	Target.BackgroundColor = TParentColor{};
	Grid.RefreshView();
	Access::Opened(+[](TColorEditorDialog& D)
		{
			TModalCompletion Completion(D);
			D.GetWindowOwnerReference().Get()->SetBackgroundColor(TSystemColor::Highlight);
			NativeSendMessage(Access::Ok(D).GetHandle(), BM_CLICK, 0, 0);
		});
	CHECK(Grid.SelectRow("property:BackgroundColor") && Grid.BeginEdit());
	CHECK(Target.GetBackgroundColor() == TColorValue{ TParentColor{} } && !Grid.HasPendingEdit());
	Grid.RefreshView();
	Access::Opened(+[](TColorEditorDialog& D)
		{
			TModalCompletion Completion(D);
			auto& Root = *D.GetWindowOwnerReference().Get();
			auto& G = dynamic_cast<TPropertyGrid&>(*Root.FindComponent("ColorInspector"));
			G.SetTarget(TComponentRef<TComponent>(*Root.FindComponent("ColorOther")));
		});
	CHECK(Grid.SelectRow("property:BackgroundColor") && Grid.BeginEdit());
	CHECK(Target.GetBackgroundColor() == TColorValue{ TParentColor{} } && Other.GetBackgroundColor() == TColorValue{ TParentColor{} });
	CHECK(IsWindowEnabled(Form.GetHandle()) && !Form.GetDialogActive() && !Fixture.App().GetLastException());
	std::puts(
		"COLOR_METADATA_BINDING typed_dialog=1 prepared=1 capture_design_runtime=1 text_edit_profile=1 stale_ancestor=1 stale_target=1 owner_restored=1");
}
