void ReferenceDeletionMetadata()
{
	CHECK(TProbe::StaticClass().FindProperty("Target")->GetReferenceDeletion() == TReferenceDeletion::Refuse);
	const auto Clear = MakeProperty<TProbe, TComponentRef<TComponent>, &TProbe::GetTarget, &TProbe::SetTarget>(
		"ClearTarget", &TComponent::StaticIdentity(), TPropertyRole::PersistentValue, nullptr, {}, {}, nullptr, TReferenceDeletion::Clear);
	CHECK(Clear.GetReferenceDeletion() == TReferenceDeletion::Clear);
	auto Presentation = std::make_shared<TPropertyPresentation>();
	const auto Decorated = Clear.WithPresentation(Presentation);
	CHECK(Decorated.GetReferenceDeletion() == TReferenceDeletion::Clear && Decorated.GetPresentation() == Presentation.get());
	const TClassIdentity BaseIdentity("DeletionPolicyBase", &TProbe::StaticIdentity());
	const TClassDescriptor Base(BaseIdentity, &TProbe::StaticClass(), std::vector{ Clear }, {}, TClassConstruction::Abstract);
	const TClassIdentity DerivedIdentity("DeletionPolicyDerived", &BaseIdentity);
	const TClassDescriptor Derived(DerivedIdentity, &Base, {}, {}, TClassConstruction::Abstract);
	CHECK(Derived.FindProperty("ClearTarget") == Base.FindProperty("ClearTarget") &&
		Derived.FindProperty("ClearTarget")->GetReferenceDeletion() == TReferenceDeletion::Clear);
	CHECK(Throws<std::invalid_argument>(
		[]
		{
			MakeProperty<TProbe, bool, &TProbe::GetFlag, &TProbe::SetFlag>(
				"Bad", nullptr, TPropertyRole::PersistentValue, nullptr, {}, {}, nullptr, TReferenceDeletion::Clear);
		}));
	CHECK(Throws<std::invalid_argument>(
		[]
		{
			MakeProperty<TProbe, TComponentRef<TComponent>, &TProbe::GetTarget, &TProbe::SetTarget>(
				"Bad", nullptr, TPropertyRole::RuntimeOnly, nullptr, {}, {}, nullptr, TReferenceDeletion::Clear);
		}));
	CHECK(Throws<std::invalid_argument>(
		[]
		{
			MakeReadOnlyProperty<TProbe, TComponentRef<TComponent>, &TProbe::GetTarget>(
				"Bad", nullptr, TPropertyRole::RuntimeOnly, nullptr, {}, {}, TReferenceDeletion::Clear);
		}));
	CHECK(Throws<std::invalid_argument>(
		[]
		{
			MakeProperty<TProbe, TComponentRef<TComponent>, &TProbe::GetTarget, &TProbe::SetTarget>(
				"Bad", nullptr, TPropertyRole::PersistentValue, nullptr, {}, {}, nullptr, static_cast<TReferenceDeletion>(99));
		}));
	TClassRegistry Registry;
	RegisterWindowsClasses(Registry);
	for (std::size_t I = 0; I < Registry.GetClassCount(); ++I)
	{
		const auto& Type = Registry.GetClass(I);
		for (const auto* P : Type.GetEffectiveProperties())
		{
			const bool Expected = (Type.IsA(TControl::StaticIdentity()) && P->GetName() == "GestureManager") ||
				(Type.IsA(TButton::StaticIdentity()) && P->GetName() == "DropDownMenu") ||
				((Type.IsA(TForm::StaticIdentity()) || Type.GetName() == "TActionMainMenuBar") && P->GetName() == "WindowMenu") ||
				((Type.GetName() == "TGestureListView" || Type.GetName() == "TGestureRecorder") && P->GetName() == "SourceManager") ||
				(Type.GetName() == "TRibbon" && (P->GetName() == "ActionManager" || P->GetName() == "ScreenTipsManager")) ||
				(Type.GetName() == "TActionClientItem" && P->GetName() == "Control") ||
				(Type.GetName() == "TScreenTipItem" && P->GetName() == "Action") ||
				(Type.GetName() == "TScreenTipsPopup" &&
					(P->GetName() == "Associate" || P->GetName() == "ScreenTipManager" || P->GetName() == "ScreenTip")) ||
				(Type.GetName() == "TRibbonGroup" && P->GetName() == "DialogAction") ||
				(Type.GetName() == "TGesturePreview" && P->GetName() == "GestureProvider") ||
				(Type.GetName() == "TGestureBinding" && (P->GetName() == "Control" || P->GetName() == "Action")) ||
				((Type.IsA(TLabel::StaticIdentity()) || Type.GetName() == "TSpinButton") && P->GetName() == "FocusControl") ||
				(Type.GetName() == "TButtonedEdit" &&
					(P->GetName() == "Images" || P->GetName() == "LeftButtonDropDownMenu" || P->GetName() == "RightButtonDropDownMenu")) ||
				(Type.GetName() == "TFileListBox" && P->GetName() == "FileEdit") ||
				(Type.GetName() == "TDirectoryListBox" && (P->GetName() == "DirLabel" || P->GetName() == "FileList")) ||
				(Type.GetName() == "TDriveComboBox" && P->GetName() == "DirList") ||
				(Type.GetName() == "TFilterComboBox" && P->GetName() == "FileList") ||
				(Type.GetName() == "TDdeClientItem" && P->GetName() == "DdeConv") ||
				(Type.GetName() == "TDdeServerItem" && P->GetName() == "ServerConv") ||
				(Type.GetName() == "TMediaPlayer" && P->GetName() == "Display") ||
				(Type.IsA(TCoolBand::StaticIdentity()) && P->GetName() == "Control") ||
				((Type.IsA(TPageControl::StaticIdentity()) || Type.IsA(TMainMenu::StaticIdentity()) || Type.IsA(TContextMenu::StaticIdentity()) ||
					 Type.IsA(TCustomButtonList::StaticIdentity()) || Type.IsA(TCoolBar::StaticIdentity()) ||
					 Type.IsA(THeaderControl::StaticIdentity()) || Type.IsA(TDataGrid::StaticIdentity()) ||
					 Type.IsA(TPropertyGrid::StaticIdentity())) &&
					P->GetName() == "Images") ||
				(Type.GetIdentity().IsA(TPageControl::StaticIdentity()) && P->GetName() == "ActivePage") ||
				(Type.IsA(TCardPanel::StaticIdentity()) && P->GetName() == "ActiveCard") ||
				(Type.GetIdentity().IsA(TUpDown::StaticIdentity()) && P->GetName() == "Associate") ||
				(Type.GetIdentity().IsA(TPageScroller::StaticIdentity()) && P->GetName() == "Control") ||
				((Type.GetIdentity().IsA(TBitBtn::StaticIdentity()) || Type.GetIdentity().IsA(TSpeedButton::StaticIdentity())) &&
					P->GetName() == "Images") ||
				((Type.GetIdentity().IsA(TBalloonHint::StaticIdentity()) || Type.GetIdentity().IsA(TComboBoxEx::StaticIdentity()) ||
					 Type.IsA(TCategoryPanelGroup::StaticIdentity()) || Type.GetIdentity().IsA(TTabControl::StaticIdentity())) &&
					P->GetName() == "Images") ||
				(Type.GetIdentity().IsA(TApplicationProperties::StaticIdentity()) && P->GetName() == "HelpDatabase") ||
				(Type.GetIdentity().IsA(THTMLHelpDatabase::StaticIdentity()) && P->GetName() == "Viewer") ||
				(Type.GetIdentity().IsA(TTrayIcon::StaticIdentity()) && (P->GetName() == "ContextMenu" || P->GetName() == "Icons"));
			CHECK((P->GetReferenceDeletion() == TReferenceDeletion::Clear) == Expected);
		}
	}
	std::puts("REFERENCE_DELETION_METADATA default=refuse clear=writable_persistent_reference inherited=1 presentation=preserved");
}
