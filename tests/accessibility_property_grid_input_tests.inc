void AccessibilityPropertyGridInput(TPanel& Panel, TButton& Other)
{
	using Microsoft::WRL::ComPtr;
	auto& Grid = Panel.Create<TPropertyGrid>();
	Grid.SetPropertySort(TPropertySort::Unsorted);
	Grid.Parent = &Panel;
	Grid.SetGeometry(TChildGeometry{ { 5, 5 }, 185, 120 });
	TPropertyGridRow Row;
	Row.Key = "caption";
	Row.Name = L"Caption";
	Row.Value = L"Example";
	Grid.SetRows(std::array{ Row });
	Grid.Realize();
	Detail::TFormAccess::Focus(Grid, Grid.GetHandle());
	auto Raw = NativeAccessibleRaw(Grid);
	ComPtr<IRawElementProviderFragmentRoot> Root;
	CHECK(Raw.As(&Root) == S_OK && Grid.BeginEdit());
	ComPtr<IRawElementProviderFragment> Editor, Hit;
	CHECK(Root->GetFocus(&Editor) == S_OK && Editor);
	UiaRect Bounds{};
	CHECK(Editor->get_BoundingRectangle(&Bounds) == S_OK && Bounds.width > 0 && Bounds.height > 0);
	CHECK(Root->ElementProviderFromPoint(Bounds.left + Bounds.width / 2, Bounds.top + Bounds.height / 2, &Hit) == S_OK && Hit == Editor);
	Grid.CancelEdit();
	ComPtr<IRawElementProviderFragment> Selected;
	CHECK(Root->GetFocus(&Selected) == S_OK && Selected && Selected != Editor);
	Detail::TFormAccess::Focus(Other, Other.GetHandle());
	Panel.Erase(Grid);
}
