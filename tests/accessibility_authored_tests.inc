template<class T>
void AuthoredAccessibilityCase(T& C)
{
	const auto& Type = C.StaticClass();
	CHECK(C.GetAccessibleName() == TAccessibleText{ TAutomaticAccessibleText{} });
	CHECK(C.GetAccessibleDescription() == TAccessibleText{ TAutomaticAccessibleText{} });
	CHECK(C.GetAccessibleRole() == TAccessibleRole::Auto);
	CHECK(Type.FindProperty("AccessibleName")->HasPreparedWrite());
	const auto* Role = Type.FindProperty("AccessibleRole");
	CHECK(Role);
	const TMetadataObjectSnapshot RoleSnapshot{ &Type, { { Role, TMetadataValue{ TAccessibleRole::Auto }, {}, {} } } };
	const TMetadataRows ChoiceRows(std::span<const TMetadataObjectSnapshot>(&RoleSnapshot, 1), { TMetadataRowPolicy::Document });
	for (int I = 0; I <= static_cast<int>(TAccessibleRole::ScrollBar); ++I)
	{
		C.SetAccessibleRole(static_cast<TAccessibleRole>(I));
		CHECK(C.GetAccessibleRole() == static_cast<TAccessibleRole>(I));
		const auto Converted = ChoiceRows.Convert(
			"property:AccessibleRole", L"", ChoiceRows.Find("property:AccessibleRole")->GetRow().Choices, static_cast<std::size_t>(I));
		CHECK(Converted.Value && Converted.Error.empty() && std::get<TAccessibleRole>(*Converted.Value) == static_cast<TAccessibleRole>(I));
	}
	C.SetAccessibleRole(TAccessibleRole::Auto);
	const TAccessibleText Name = TExplicitAccessibleText{ L"Accessible name with owned string storage" };
	const TAccessibleText Description = TExplicitAccessibleText{ L"Description\nwith another line" };
	const std::array Patch{ TPropertyAssignment{ "AccessibleName", Name }, TPropertyAssignment{ "AccessibleDescription", Description },
		TPropertyAssignment{ "AccessibleRole", TAccessibleRole::Button } };
	auto Edit = Type.PrepareEdit(C, Patch);
	CHECK(Edit.HasChanges() && Edit.IsCurrent());
	CHECK(C.GetAccessibleName() == TAccessibleText{ TAutomaticAccessibleText{} });
	Edit.Apply();
	CHECK(Edit.WasPublished() && C.GetAccessibleName() == Name && C.GetAccessibleDescription() == Description &&
		C.GetAccessibleRole() == TAccessibleRole::Button);
	auto Noop = Type.PrepareEdit(C, Patch);
	CHECK(!Noop.HasChanges());
	Noop.Apply();
	CHECK(!Noop.WasPublished());
	const TAccessibleText Empty = TExplicitAccessibleText{ L"" };
	auto Stale = Type.PrepareEdit(C, std::array{ TPropertyAssignment{ "AccessibleName", Empty } });
	C.SetAccessibleDescription(TAutomaticAccessibleText{});
	C.SetAccessibleDescription(Description);
	CHECK(!Stale.IsCurrent() &&
		Throws<std::logic_error>(
			[&]
			{
				Stale.Apply();
			}));
	CHECK(C.GetAccessibleName() == Name && C.GetAccessibleDescription() == Description);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			C.SetAccessibleRole(static_cast<TAccessibleRole>(static_cast<int>(TAccessibleRole::ScrollBar) + 1));
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			C.SetAccessibleName(TExplicitAccessibleText{ std::wstring(1, L'\0') });
		}));
	CHECK(C.GetAccessibleName() == Name && C.GetAccessibleRole() == TAccessibleRole::Button);

	C.SetAccessibleName(Empty);
	CHECK(C.GetAccessibleName() == Empty);
	C.SetAccessibleName(TAutomaticAccessibleText{});
	CHECK(C.GetAccessibleName() != Empty);
	auto Pending = Type.PrepareEdit(C, Patch);
	C.SetAccessibleName(TAutomaticAccessibleText{});
	CHECK(Pending.IsCurrent());
	Pending.Apply();
}

void AuthoredAccessibility()
{
	TUiContext Ui;
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
	AuthoredAccessibilityCase(*Root);
	auto& Tree = Root->Create<TTreeView>();
	auto& Node = Tree.AddNode({}, L"Node");
	AuthoredAccessibilityCase(Node);
	auto& Menu = Root->Create<TMainMenu>();
	auto& Item = Menu.AddItem(TMenuItemKind::Separator);
	AuthoredAccessibilityCase(Item);
	CHECK(Item.GetKind() == TMenuItemKind::Separator);
	auto& Toolbar = Root->Create<TToolBar>();
	auto& Tool = Toolbar.AddItem(TToolBarButtonStyle::Separator);
	AuthoredAccessibilityCase(Tool);
	CHECK(Tool.GetStyle() == TToolBarButtonStyle::Separator);
	auto Child = MakeComponent<TButton>(TConstructionContext(Ui));
	auto Dead = Child->StaticClass().PrepareEdit(*Child, std::array{ TPropertyAssignment{ "AccessibleRole", TAccessibleRole::Table } });
	Child.reset();
	CHECK(!Dead.IsCurrent());
	std::printf("ACCESSIBILITY_AUTHORED owners=4 roles=27 atomic=1 aba_refused=1 separator_kind_retained=1\n");
}
