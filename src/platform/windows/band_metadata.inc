TComponentRef<TWinControl> TCoolBand::GetControl() const
{
	GetContext().CheckThread();
	return Control_;
}

std::wstring TCoolBand::GetText() const
{
	GetContext().CheckThread();
	return Text_;
}

void TCoolBand::SetText(std::wstring Value)
{
	CheckMutable();
	TControl::ValidateCaption(Value);
	Detail::TBandAccess::Set<TCoolBand, &TCoolBand::Text_>(*this, std::move(Value));
}

int TCoolBand::GetWidth() const
{
	GetContext().CheckThread();
	return Width_;
}

void TCoolBand::SetWidth(int Value)
{
	CheckMutable();
	if (Value < 0)
		throw std::out_of_range("Invalid Width.");
	Detail::TBandAccess::Set<TCoolBand, &TCoolBand::Width_>(*this, Value);
}

int TCoolBand::GetMinWidth() const
{
	GetContext().CheckThread();
	return MinWidth_;
}

void TCoolBand::SetMinWidth(int Value)
{
	CheckMutable();
	if (Value < 0)
		throw std::out_of_range("Invalid MinWidth.");
	Detail::TBandAccess::Set<TCoolBand, &TCoolBand::MinWidth_>(*this, Value);
}

int TCoolBand::GetMinHeight() const
{
	GetContext().CheckThread();
	return MinHeight_;
}

void TCoolBand::SetMinHeight(int Value)
{
	CheckMutable();
	if (Value < 0)
		throw std::out_of_range("Invalid MinHeight.");
	Detail::TBandAccess::Set<TCoolBand, &TCoolBand::MinHeight_>(*this, Value);
}

bool TCoolBand::GetBreak() const
{
	GetContext().CheckThread();
	return Break_;
}

void TCoolBand::SetBreak(bool Value)
{
	CheckMutable();
	Detail::TBandAccess::Set<TCoolBand, &TCoolBand::Break_>(*this, Value);
}

bool TCoolBand::GetFixedSize() const
{
	GetContext().CheckThread();
	return FixedSize_;
}

void TCoolBand::SetFixedSize(bool Value)
{
	CheckMutable();
	Detail::TBandAccess::Set<TCoolBand, &TCoolBand::FixedSize_>(*this, Value);
}

int TCoolBand::GetImageIndex() const
{
	GetContext().CheckThread();
	return ImageIndex_;
}

void TCoolBand::SetImageIndex(int Value)
{
	CheckMutable();
	if (Value < -1)
		throw std::out_of_range("Invalid ImageIndex.");
	Detail::TBandAccess::Set<TCoolBand, &TCoolBand::ImageIndex_>(*this, Value);
}

bool TCoolBand::GetVisible() const
{
	GetContext().CheckThread();
	return Visible_;
}

void TCoolBand::SetVisible(bool Value)
{
	CheckMutable();
	Detail::TBandAccess::Set<TCoolBand, &TCoolBand::Visible_>(*this, Value);
}

TImageCollection TCoolBand::GetBitmap() const
{
	GetContext().CheckThread();
	return Bitmap_;
}

void TCoolBand::SetBitmap(const TImageCollection& Value)
{
	CheckMutable();
	if (Value.GetCount() > 1)
		throw std::invalid_argument("A band background accepts one picture.");
	Detail::TBandAccess::Set<TCoolBand, &TCoolBand::Bitmap_>(*this, Value);
}

TColorValue TCoolBand::GetBackgroundColor() const
{
	GetContext().CheckThread();
	return BackgroundColor_;
}

void TCoolBand::SetBackgroundColor(TColorValue Value)
{
	CheckMutable();
	Detail::ValidateColorValue(Value);
	Detail::TBandAccess::Set<TCoolBand, &TCoolBand::BackgroundColor_>(*this, Value);
}

const TClassIdentity& TCoolBand::StaticIdentity()
{
	static const TClassIdentity Id("TCoolBand", &TComponent::StaticIdentity(),
		[]
		{
			auto Traits = TComponent::StaticIdentity().GetTraits();
			Traits.PublishesVisible = true;
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TCoolBand::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TCoolBand::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TCoolBand;
		constexpr auto P = TPropertyRole::PersistentValue;
		std::vector<TPropertyDescriptor> Props;
		Props.emplace_back(
			"Control", TValueKind::ComponentReference,
			+[](const TComponent& O) -> TPropertyValue
			{
				return TComponentRef<TComponent>(Detail::DescriptorReceiver<C>(O).GetControl());
			},
			+[](TComponent& O, const TPropertyValue& V)
			{
				Detail::DescriptorReceiver<C>(O).SetControl(Detail::StoredReferenceValue<TWinControl>(V));
			},
			&TWinControl::StaticIdentity(), P, nullptr, nullptr,
			+[](TComponent& O)
			{
				(void)Detail::DescriptorReceiver<C>(O);
			},
			L"Windowed child hosted in this band.", std::span<const TPropertyChoice>{}, TReferenceLoadPhase::Attachments, nullptr,
			+[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
			{
				return std::make_unique<Detail::TBandAccess::TControlWrite>(
					Detail::DescriptorReceiver<C>(O), Detail::StoredReferenceValue<TWinControl>(V.front()));
			},
			std::shared_ptr<const TPropertyPresentation>{}, TReferenceDeletion::Clear);
		Props.push_back(MakeProperty<C, std::wstring, &C::GetText, &C::SetText>(
			"Text", nullptr, P, nullptr, L"Caption displayed alongside the band control.", {}, Detail::TBandAccess::TWrite<C, &C::Text_>::Prepare)
				.WithCategory(TPropertyCategory::Appearance));
		Props.push_back(MakeProperty<C, std::int64_t, &C::GetWidth, &C::SetWidth>(
			"Width", nullptr, P, Detail::BandMinimum<0>, L"Band width in logical units.", {}, Detail::TBandAccess::TWrite<C, &C::Width_>::Prepare)
				.WithCategory(TPropertyCategory::Layout));
		Props.push_back(MakeProperty<C, std::int64_t, &C::GetMinWidth, &C::SetMinWidth>("MinWidth", nullptr, P, Detail::BandMinimum<0>,
			L"Minimum child width in logical units.", {}, Detail::TBandAccess::TWrite<C, &C::MinWidth_>::Prepare)
				.WithCategory(TPropertyCategory::Layout));
		Props.push_back(MakeProperty<C, std::int64_t, &C::GetMinHeight, &C::SetMinHeight>("MinHeight", nullptr, P, Detail::BandMinimum<0>,
			L"Minimum child height in logical units.", {}, Detail::TBandAccess::TWrite<C, &C::MinHeight_>::Prepare)
				.WithCategory(TPropertyCategory::Layout));
		Props.push_back(MakeProperty<C, bool, &C::GetBreak, &C::SetBreak>(
			"Break", nullptr, P, nullptr, L"Start a new band row.", {}, Detail::TBandAccess::TWrite<C, &C::Break_>::Prepare)
				.WithCategory(TPropertyCategory::Behavior));
		Props.push_back(MakeProperty<C, bool, &C::GetFixedSize, &C::SetFixedSize>(
			"FixedSize", nullptr, P, nullptr, L"Prevent resizing this band.", {}, Detail::TBandAccess::TWrite<C, &C::FixedSize_>::Prepare)
				.WithCategory(TPropertyCategory::Behavior));
		Props.push_back(MakeProperty<C, std::int64_t, &C::GetImageIndex, &C::SetImageIndex>("ImageIndex", nullptr, P, Detail::BandMinimum<-1>,
			L"Header image index, or -1 for no image.", {}, Detail::TBandAccess::TWrite<C, &C::ImageIndex_>::Prepare)
				.WithCategory(TPropertyCategory::Appearance));
		Props.push_back(MakeProperty<C, bool, &C::GetVisible, &C::SetVisible>(
			"Visible", nullptr, P, nullptr, L"Display this band and its control.", {}, Detail::TBandAccess::TWrite<C, &C::Visible_>::Prepare)
				.WithCategory(TPropertyCategory::Behavior));
		Props.push_back(MakeProperty<C, TImageCollection, &C::GetBitmap, &C::SetBitmap>(
			"Bitmap", nullptr, P,
			[](const TPropertyValue& V)
			{
				if (std::get<TImageCollection>(V).GetCount() > 1)
					throw std::invalid_argument("A band background accepts one picture.");
			},
			L"Tiled band background picture.", {}, Detail::TBandAccess::TWrite<C, &C::Bitmap_>::Prepare)
				.WithCategory(TPropertyCategory::Appearance)
				.WithWireFormat(TPropertyWireFormat::SingleImage)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Picture)));
		Props.push_back(MakeProperty<C, TColorValue, &C::GetBackgroundColor, &C::SetBackgroundColor>(
			"BackgroundColor", nullptr, P,
			[](const TPropertyValue& V)
			{
				Detail::ValidateColorValue(std::get<TColorValue>(V));
			},
			L"Band background, inherited from the bar by default.", {}, Detail::TBandAccess::TWrite<C, &C::BackgroundColor_>::Prepare)
				.WithCategory(TPropertyCategory::Appearance)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Color)));
		return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(), std::move(Props), {}, TClassConstruction::Concrete,
			{ { "Control", TComponentRef<TComponent>{} }, { "Text", std::wstring{} }, { "Width", std::int64_t{ 40 } },
				{ "MinWidth", std::int64_t{ 0 } }, { "MinHeight", std::int64_t{ 25 } }, { "Break", true }, { "FixedSize", false },
				{ "ImageIndex", std::int64_t{ -1 } }, { "Visible", true }, { "Bitmap", TImageCollection{} },
				{ "BackgroundColor", TColorValue{ TParentColor{} } } },
			{}, {}, Detail::BandOwner, Detail::BandLeaf, nullptr);
	}();
	return Type;
}

bool TCoolBar::GetFixedOrder() const
{
	GetContext().CheckThread();
	return FixedOrder_;
}

void TCoolBar::SetFixedOrder(bool Value)
{
	CheckMutable();
	Detail::TBandAccess::Set<TCoolBar, &TCoolBar::FixedOrder_>(*this, Value);
}

bool TCoolBar::GetShowChevron() const
{
	GetContext().CheckThread();
	return ShowChevron_;
}

void TCoolBar::SetShowChevron(bool Value)
{
	CheckMutable();
	Detail::TBandAccess::Set<TCoolBar, &TCoolBar::ShowChevron_>(*this, Value);
}

bool TCoolBar::GetShowText() const
{
	GetContext().CheckThread();
	return ShowText_;
}

void TCoolBar::SetShowText(bool Value)
{
	CheckMutable();
	Detail::TBandAccess::Set<TCoolBar, &TCoolBar::ShowText_>(*this, std::move(Value));
}

bool TCoolBar::GetVertical() const
{
	GetContext().CheckThread();
	return Vertical_;
}

void TCoolBar::SetVertical(bool Value)
{
	CheckMutable();
	Detail::TBandAccess::Set<TCoolBar, &TCoolBar::Vertical_>(*this, Value);
}

TComponentRef<TImageList> TCoolBar::GetImages() const
{
	GetContext().CheckThread();
	return Images_;
}

const TClassIdentity& TCoolBar::StaticIdentity()
{
	static const TClassIdentity Id("TCoolBar", &TPanel::StaticIdentity(),
		[]
		{
			auto Traits = TPanel::StaticIdentity().GetTraits();
			Traits.Layout = { 63, true, true, true, true };
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 200, 50 };
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TCoolBar::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TCoolBar::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TCoolBar;
		constexpr auto P = TPropertyRole::PersistentValue;
		std::vector<TPropertyDescriptor> Props;
		Props.push_back(MakeProperty<C, bool, &C::GetFixedOrder, &C::SetFixedOrder>("FixedOrder", nullptr, P, nullptr,
			L"Keep bands in collection order during a drag.", {}, Detail::TBandAccess::TWrite<C, &C::FixedOrder_>::Prepare)
				.WithCategory(TPropertyCategory::Behavior));
		Props.push_back(MakeProperty<C, bool, &C::GetShowChevron, &C::SetShowChevron>("ShowChevron", nullptr, P, nullptr,
			L"Show clipped toolbar buttons in the band's overflow menu.", {}, Detail::TBandAccess::TWrite<C, &C::ShowChevron_>::Prepare)
				.WithCategory(TPropertyCategory::Behavior));
		Props.push_back(MakeProperty<C, bool, &C::GetShowText, &C::SetShowText>(
			"ShowText", nullptr, P, nullptr, L"Display band captions.", {}, Detail::TBandAccess::TWrite<C, &C::ShowText_>::Prepare)
				.WithCategory(TPropertyCategory::Appearance));
		Props.push_back(MakeProperty<C, bool, &C::GetVertical, &C::SetVertical>(
			"Vertical", nullptr, P, nullptr, L"Arrange bands vertically.", {}, Detail::TBandAccess::TWrite<C, &C::Vertical_>::Prepare)
				.WithCategory(TPropertyCategory::Behavior));
		Props.emplace_back(
			"Images", TValueKind::ComponentReference,
			+[](const TComponent& O) -> TPropertyValue
			{
				return TComponentRef<TComponent>(Detail::DescriptorReceiver<C>(O).GetImages());
			},
			+[](TComponent& O, const TPropertyValue& V)
			{
				Detail::DescriptorReceiver<C>(O).SetImages(Detail::StoredReferenceValue<TImageList>(V));
			},
			&TImageList::StaticIdentity(), P, nullptr, nullptr,
			+[](TComponent& O)
			{
				(void)Detail::DescriptorReceiver<C>(O);
			},
			L"Image list shared by the bands.", std::span<const TPropertyChoice>{}, TReferenceLoadPhase::References, nullptr,
			+[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
			{
				return std::make_unique<Detail::TCoolImagesWrite>(
					Detail::DescriptorReceiver<C>(O), Detail::StoredReferenceValue<TImageList>(V.front()));
			},
			std::shared_ptr<const TPropertyPresentation>{}, TReferenceDeletion::Clear);
		auto Layout = TPanel::StaticClass().GetLayoutCapabilities();
		Layout.ManagesChildren = true;
		return TClassDescriptor(StaticIdentity(), &TPanel::StaticClass(), std::move(Props),
			{ MakeEvent<C, &C::GetOnChange>("OnChange", L"After bands are moved or resized.").WithCategory(TPropertyCategory::Behavior) },
			TClassConstruction::Concrete,
			{ { "FixedOrder", false }, { "ShowChevron", false }, { "ShowText", true }, { "Vertical", false },
				{ "Images", TComponentRef<TComponent>{} }, { "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 200, 50 } } },
				{ "Align", static_cast<std::int64_t>(TAlign::Top) } },
			{}, {}, nullptr, Detail::BandChildren, Detail::BandGraph, PanelFrameProperties, Layout);
	}();
	return Type;
}

int TControlBar::GetRowSize() const
{
	GetContext().CheckThread();
	return RowSize_;
}

void TControlBar::SetRowSize(int Value)
{
	CheckMutable();
	if (Value < 1)
		throw std::out_of_range("Invalid RowSize.");
	Detail::TBandAccess::Set<TControlBar, &TControlBar::RowSize_>(*this, Value);
}

bool TControlBar::GetRowSnap() const
{
	GetContext().CheckThread();
	return RowSnap_;
}

void TControlBar::SetRowSnap(bool Value)
{
	CheckMutable();
	Detail::TBandAccess::Set<TControlBar, &TControlBar::RowSnap_>(*this, Value);
}

bool TControlBar::GetAutoDrag() const
{
	GetContext().CheckThread();
	return AutoDrag_;
}

void TControlBar::SetAutoDrag(bool Value)
{
	CheckMutable();
	Detail::TBandAccess::Set<TControlBar, &TControlBar::AutoDrag_>(*this, Value);
}

bool TControlBar::GetAutoDock() const
{
	GetContext().CheckThread();
	return AutoDock_;
}

void TControlBar::SetAutoDock(bool Value)
{
	CheckMutable();
	Detail::TBandAccess::Set<TControlBar, &TControlBar::AutoDock_>(*this, Value);
}

TBarDrawingStyle TControlBar::GetDrawingStyle() const
{
	GetContext().CheckThread();
	return DrawingStyle_;
}

void TControlBar::SetDrawingStyle(TBarDrawingStyle Value)
{
	CheckMutable();
	Detail::BarDrawingStyle(static_cast<std::int64_t>(Value));
	Detail::TBandAccess::Set<TControlBar, &TControlBar::DrawingStyle_>(*this, Value);
}

const TClassIdentity& TControlBar::StaticIdentity()
{
	static const TClassIdentity Id("TControlBar", &TPanel::StaticIdentity(),
		[]
		{
			auto Traits = TPanel::StaticIdentity().GetTraits();
			Traits.Layout = { 63, true, true, true, true };
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 200, 52 };
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TControlBar::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TControlBar::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TControlBar;
		constexpr auto P = TPropertyRole::PersistentValue;
		std::vector<TPropertyDescriptor> Props;
		Props.push_back(MakeProperty<C, std::int64_t, &C::GetRowSize, &C::SetRowSize>("RowSize", nullptr, P, Detail::BandMinimum<1>,
			L"Height of one band row in logical units.", {}, Detail::TBandAccess::TWrite<C, &C::RowSize_>::Prepare)
				.WithCategory(TPropertyCategory::Layout));
		Props.push_back(MakeProperty<C, bool, &C::GetRowSnap, &C::SetRowSnap>(
			"RowSnap", nullptr, P, nullptr, L"Snap band positions and heights to rows.", {}, Detail::TBandAccess::TWrite<C, &C::RowSnap_>::Prepare)
				.WithCategory(TPropertyCategory::Layout));
		Props.push_back(MakeProperty<C, bool, &C::GetAutoDrag, &C::SetAutoDrag>("AutoDrag", nullptr, P, nullptr,
			L"Start a dock drag when a band leaves the bar.", {}, Detail::TBandAccess::TWrite<C, &C::AutoDrag_>::Prepare)
				.WithCategory(TPropertyCategory::DragDrop));
		Props.push_back(MakeProperty<C, bool, &C::GetAutoDock, &C::SetAutoDock>("AutoDock", nullptr, P, nullptr,
			L"Accept incoming floating controls automatically.", {}, Detail::TBandAccess::TWrite<C, &C::AutoDock_>::Prepare)
				.WithCategory(TPropertyCategory::DragDrop));
		const std::array DrawingStyles{ TPropertyChoice{ std::int64_t{ 0 }, L"Normal" }, TPropertyChoice{ std::int64_t{ 1 }, L"Flat" } };
		Props.push_back(TPropertyDescriptor(
			"DrawingStyle", TValueKind::Integer,
			[](const TComponent& Owner) -> TPropertyValue
			{
				return static_cast<std::int64_t>(Detail::DescriptorReceiver<C>(Owner).GetDrawingStyle());
			},
			[](TComponent& Owner, const TPropertyValue& Value)
			{
				Detail::DescriptorReceiver<C>(Owner).SetDrawingStyle(Detail::BarDrawingStyle(Value));
			},
			nullptr, P,
			[](const TPropertyValue& Value)
			{
				(void)Detail::BarDrawingStyle(Value);
			},
			nullptr,
			[](TComponent& Owner)
			{
				(void)Detail::DescriptorReceiver<C>(Owner);
			},
			L"How the bar and its band grips are painted: the system look, or flat in the command bar colors.", DrawingStyles,
			TReferenceLoadPhase::References, nullptr, Detail::TBandAccess::TWrite<C, &C::DrawingStyle_>::Prepare)
				.WithCategory(TPropertyCategory::Appearance));
		auto Layout = TPanel::StaticClass().GetLayoutCapabilities();
		Layout.ManagesChildren = true;
		return TClassDescriptor(StaticIdentity(), &TPanel::StaticClass(), std::move(Props),
			{ MakeEvent<C, &C::GetOnBandMove>("OnBandMove", L"Adjust the proposed band position during a gripper drag.")
					.WithCategory(TPropertyCategory::Layout),
				MakeEvent<C, &C::GetOnBandInfo>("OnBandInfo", L"Supply the gripper width, preferred child width and number of rows for a band.")
					.WithCategory(TPropertyCategory::Layout),
				MakeEvent<C, &C::GetOnBandPaint>("OnBandPaint", L"Paint a band gripper or allow default drawing.")
					.WithCategory(TPropertyCategory::Appearance) },
			TClassConstruction::Concrete,
			{ { "RowSize", std::int64_t{ 26 } }, { "DockSite", true }, { "RowSnap", true }, { "AutoDrag", true }, { "AutoDock", true },
				{ "DrawingStyle", std::int64_t{ 0 } }, { "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 200, 52 } } } },
			{}, {}, nullptr, nullptr, nullptr, PanelFrameProperties, Layout, {}, {}, &ChildPlacement());
	}();
	return Type;
}
