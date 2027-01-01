const TClassIdentity& TOutline::StaticIdentity()
{
	static const TClassIdentity Id("TOutline", &TDrawGrid::StaticIdentity(),
		[]
		{
			auto Traits = TDrawGrid::StaticIdentity().GetTraits();
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 121, 97 };
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TOutline::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TOutline::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TOutline;
		using A = Detail::TModernControlAccess;
		const std::array Styles{ TPropertyChoice{ std::int64_t{ 0 }, L"Text" },
			TPropertyChoice{ std::int64_t{ 1 }, L"PlusMinusText", L"Plus/minus text" },
			TPropertyChoice{ std::int64_t{ 2 }, L"PictureText", L"Picture text" },
			TPropertyChoice{ std::int64_t{ 3 }, L"PlusMinusPictureText", L"Plus/minus picture text" },
			TPropertyChoice{ std::int64_t{ 4 }, L"TreeText", L"Tree text" },
			TPropertyChoice{ std::int64_t{ 5 }, L"TreePictureText", L"Tree picture text" } };
		const auto Picture = +[](const TPropertyValue& V)
		{
			if (std::get<TImageCollection>(V).GetCount() > 1)
				throw std::invalid_argument("An outline glyph contains one image.");
		};
		return TClassDescriptor(StaticIdentity(), &TDrawGrid::StaticClass(),
			{ A::Property<C, &C::Lines_, &C::SetLines>("Lines", L"Indented outline, one node per line.",
				  [](const TPropertyValue& V)
				  {
					  (void)ParseOutline(std::get<TStringList>(V));
				  },
				  {}),
				A::Property<C, &C::Style_, &C::SetOutlineStyle>(
					"OutlineStyle", L"Connectors, expand buttons and item pictures.", Detail::ModernInteger<0, 5>, Styles),
				A::Property<C, &C::Separator_, &C::SetItemSeparator>("ItemSeparator", L"Separator between names in an item path.", nullptr, {}),
				A::Property<C, &C::PicturePlus_, &C::SetPicturePlus>("PicturePlus", L"Plus glyph.", Picture, {}),
				A::Property<C, &C::PictureMinus_, &C::SetPictureMinus>("PictureMinus", L"Minus glyph.", Picture, {}),
				A::Property<C, &C::PictureOpen_, &C::SetPictureOpen>("PictureOpen", L"Open glyph.", Picture, {}),
				A::Property<C, &C::PictureClosed_, &C::SetPictureClosed>("PictureClosed", L"Closed glyph.", Picture, {}),
				A::Property<C, &C::PictureLeaf_, &C::SetPictureLeaf>("PictureLeaf", L"Leaf glyph.", Picture, {}) },
			{ MakeEvent<C, &C::GetOnExpand>("OnExpand", L"After an item expands.").WithCategory(TPropertyCategory::Behavior),
				MakeEvent<C, &C::GetOnCollapse>("OnCollapse", L"After an item collapses.").WithCategory(TPropertyCategory::Behavior),
				MakeEvent<C, &C::GetOnDrawItem>("OnDrawItem", L"Paint the outline item content.").WithCategory(TPropertyCategory::Appearance) },
			TClassConstruction::Concrete,
			{ { "Lines", TStringList{} }, { "OutlineStyle", std::int64_t{ 5 } }, { "ItemSeparator", std::wstring(L"\\") },
				{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 121, 97 } } }, { "PicturePlus", TImageCollection{} },
				{ "PictureMinus", TImageCollection{} }, { "PictureOpen", TImageCollection{} }, { "PictureClosed", TImageCollection{} },
				{ "PictureLeaf", TImageCollection{} } },
			{}, {}, nullptr, nullptr, nullptr,
			std::array<std::string_view, 9>{
				"ColCount", "RowCount", "FixedCols", "FixedRows", "DefaultColWidth", "DefaultRowHeight", "ColWidths", "RowHeights", "Options" },
			{}, std::array{ TPropertyGroupReplacement{ "GridData", std::nullopt } });
	}();
	return Type;
}
