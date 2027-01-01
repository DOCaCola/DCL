bool TGestureListView::GetGroupView() const
{
	GetContext().CheckThread();
	return Groups_;
}

void TGestureListView::SetGroupView(bool Value)
{
	CheckMutable();
	if (Value == Groups_)
		return;
	Groups_ = Value;
	Refresh();
}

const TClassIdentity& TGestureListView::StaticIdentity()
{
	static const TClassIdentity Id("TGestureListView", &TListView::StaticIdentity(),
		[]
		{
			auto Traits = TListView::StaticIdentity().GetTraits();
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 240, 180 };
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TGestureListView::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TGestureListView::StaticClass()
{
	using C = TGestureListView;
	static const TClassDescriptor Type = []
	{
		std::vector<TPropertyDescriptor> P;
		std::vector<TPropertyAssignment> D;
		P.push_back(Detail::StoredReferenceProperty<C, TGestureManager, &C::GetGestureManager, &C::SetGestureManager,
			[](C& O) -> auto&
			{
				return O.Manager_;
			},
			[](TComponent& O)
			{
				Detail::DescriptorReceiver<C>(O).Refresh();
			}>("SourceManager", L"Gesture manager supplying the custom gesture collection.")
				.WithCompiledRead("GetGestureManager")
				.WithCompiledWrite(TCompiledFormWrite::Operation));
		D.emplace_back("SourceManager", TComponentRef<TComponent>{});
		P.push_back(Detail::TModernControlAccess::Property<C, &C::Groups_, &C::SetGroupView>(
			"GroupView", L"Organize the gesture list into standard and custom groups.", nullptr, {}));
		D.emplace_back("GroupView", false);
		D.emplace_back("Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 240, 180 } });
		return TClassDescriptor(StaticIdentity(), &TListView::StaticClass(), std::move(P), {}, TClassConstruction::Concrete, std::move(D), {},
			TVisualCapabilities{ true, false, false }, nullptr, nullptr, nullptr, Detail::ListDataMembers, {},
			std::array{ TPropertyGroupReplacement{ "ListData", std::nullopt } });
	}();
	return Type;
}

const TClassIdentity& TGestureRecorder::StaticIdentity()
{
	static const TClassIdentity Id("TGestureRecorder", &TCustomControl::StaticIdentity(),
		[]
		{
			auto Traits = TCustomControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Visual = { true, false, false, false, false };
			Traits.Layout = { 63, true, true, true, false };
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 200, 200 };
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TGestureRecorder::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TGestureRecorder::StaticClass()
{
	using C = TGestureRecorder;
	static const TClassDescriptor Type = []
	{
		const auto& Layout = GetCustomControlLayoutMetadata();
		auto P = Layout.Properties;
		auto D = Layout.Defaults;
		P.push_back(Detail::StoredReferenceProperty<C, TGestureManager, &C::GetGestureManager, &C::SetGestureManager,
			[](C& O) -> auto&
			{
				return O.Manager_;
			}>("SourceManager", L"Gesture manager supplying the custom gesture collection.")
				.WithCompiledRead("GetGestureManager")
				.WithCompiledWrite(TCompiledFormWrite::Operation));
		D.emplace_back("SourceManager", TComponentRef<TComponent>{});
		D.emplace_back("Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 200, 200 } });
		D.emplace_back("InteractiveGestures", std::int64_t{ 0 });
		D.emplace_back("InteractiveGestureOptions", std::int64_t{ 0 });
		D.emplace_back("TabletOptions", std::int64_t{ 0 });
		D.emplace_back("ParentTabletOptions", false);
		return TClassDescriptor(StaticIdentity(), &TCustomControl::StaticClass(), std::move(P),
			{ MakeEvent<C, &C::GetOnGestureRecorded>("OnGestureRecorded", L"A stroke was recorded and added to the assigned manager.")
					.WithCategory(TPropertyCategory::Behavior) },
			TClassConstruction::Concrete, std::move(D), {}, TVisualCapabilities{ true, false, false }, nullptr, nullptr, nullptr,
			std::array<std::string_view, 1>{ "Caption" }, Layout.Capabilities);
	}();
	return Type;
}

int TGesturePreview::GetGestureID() const
{
	GetContext().CheckThread();
	return Id_;
}

void TGesturePreview::SetGestureID(int Value)
{
	CheckMutable();
	Detail::GestureRange<-512, 34>(static_cast<std::int64_t>(Value));
	if (Value == Id_)
		return;
	Id_ = Value;
	Refresh();
}

bool TGesturePreview::GetAnimate() const
{
	GetContext().CheckThread();
	return Animate_;
}

void TGesturePreview::SetAnimate(bool Value)
{
	CheckMutable();
	if (Value == Animate_)
		return;
	Animate_ = Value;
	Refresh();
}

int TGesturePreview::GetAnimateShortDelay() const
{
	GetContext().CheckThread();
	return Short_;
}

void TGesturePreview::SetAnimateShortDelay(int Value)
{
	CheckMutable();
	Detail::GestureRange<1, 2147483647>(static_cast<std::int64_t>(Value));
	if (Value == Short_)
		return;
	Short_ = Value;
	Refresh();
}

int TGesturePreview::GetAnimateLongDelay() const
{
	GetContext().CheckThread();
	return Long_;
}

void TGesturePreview::SetAnimateLongDelay(int Value)
{
	CheckMutable();
	Detail::GestureRange<1, 2147483647>(static_cast<std::int64_t>(Value));
	if (Value == Long_)
		return;
	Long_ = Value;
	Refresh();
}

const TClassIdentity& TGesturePreview::StaticIdentity()
{
	static const TClassIdentity Id("TGesturePreview", &TCustomControl::StaticIdentity(),
		[]
		{
			auto Traits = TCustomControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Visual = { true, false, false, false, false };
			Traits.Layout = { 63, true, true, true, false };
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 200, 200 };
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TGesturePreview::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TGesturePreview::StaticClass()
{
	using C = TGesturePreview;
	static const TClassDescriptor Type = []
	{
		const auto& Layout = GetCustomControlLayoutMetadata();
		auto P = Layout.Properties;
		auto D = Layout.Defaults;
		P.push_back(Detail::StoredReferenceProperty<C, TGestureListView, &C::GetGestureProvider, &C::SetGestureProvider,
			[](C& O) -> auto&
			{
				return O.Provider_;
			},
			[](TComponent& O)
			{
				Detail::DescriptorReceiver<C>(O).Refresh();
			}>("GestureProvider", L"List view supplying the selected gesture."));
		D.emplace_back("GestureProvider", TComponentRef<TComponent>{});
		P.push_back(Detail::TModernControlAccess::Property<C, &C::Id_, &C::SetGestureID>(
			"GestureID", L"Gesture shown when there is no provider.", Detail::GestureRange<-512, 34>, {}));
		D.emplace_back("GestureID", std::int64_t{ 0 });
		P.push_back(Detail::TModernControlAccess::Property<C, &C::Animate_, &C::SetAnimate>(
			"Animate", L"Animate a point along the displayed gesture.", nullptr, {}));
		D.emplace_back("Animate", true);
		P.push_back(Detail::TModernControlAccess::Property<C, &C::Short_, &C::SetAnimateShortDelay>(
			"AnimateShortDelay", L"Milliseconds between points.", Detail::GestureRange<1, 2147483647>, {}));
		D.emplace_back("AnimateShortDelay", std::int64_t{ 75 });
		P.push_back(Detail::TModernControlAccess::Property<C, &C::Long_, &C::SetAnimateLongDelay>(
			"AnimateLongDelay", L"Milliseconds to pause at the ends of the path.", Detail::GestureRange<1, 2147483647>, {}));
		D.emplace_back("AnimateLongDelay", std::int64_t{ 500 });
		D.emplace_back("Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 200, 200 } });
		return TClassDescriptor(StaticIdentity(), &TCustomControl::StaticClass(), std::move(P), {}, TClassConstruction::Concrete, std::move(D), {},
			TVisualCapabilities{ true, false, false }, nullptr, nullptr, nullptr, std::array<std::string_view, 1>{ "Caption" }, Layout.Capabilities);
	}();
	return Type;
}

TTouchKeyboardLayout TTouchKeyboard::GetLayout() const
{
	GetContext().CheckThread();
	return Layout_;
}

void TTouchKeyboard::SetLayout(TTouchKeyboardLayout Value)
{
	CheckMutable();
	Detail::GestureRange<0, 1>(static_cast<std::int64_t>(Value));
	if (Value == Layout_)
		return;
	CancelInteraction();
	Control_ = Alt_ = Shift_ = false;
	Layout_ = Value;
	Refresh();
}

int TTouchKeyboard::GetRepeatDelay() const
{
	GetContext().CheckThread();
	return Delay_;
}

void TTouchKeyboard::SetRepeatDelay(int Value)
{
	CheckMutable();
	Detail::GestureRange<0, 2147483647>(static_cast<std::int64_t>(Value));
	if (Value == Delay_)
		return;
	Delay_ = Value;
	Refresh();
}

int TTouchKeyboard::GetRepeatRate() const
{
	GetContext().CheckThread();
	return Rate_;
}

void TTouchKeyboard::SetRepeatRate(int Value)
{
	CheckMutable();
	Detail::GestureRange<0, 2147483647>(static_cast<std::int64_t>(Value));
	if (Value == Rate_)
		return;
	Rate_ = Value;
	Refresh();
}

const TClassIdentity& TTouchKeyboard::StaticIdentity()
{
	static const TClassIdentity Id("TTouchKeyboard", &TCustomControl::StaticIdentity(),
		[]
		{
			auto Traits = TCustomControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Visual = { true, false, false, false, false };
			Traits.Layout = { 63, true, true, true, false };
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 660, 210 };
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TTouchKeyboard::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TTouchKeyboard::StaticClass()
{
	using C = TTouchKeyboard;
	static const TClassDescriptor Type = []
	{
		const auto& Layout = GetCustomControlLayoutMetadata();
		auto P = Layout.Properties;
		auto D = Layout.Defaults;
		P.push_back(Detail::TModernControlAccess::Property<C, &C::Layout_, &C::SetLayout>("Layout",
			L"Display the standard keyboard or numeric keypad.", Detail::GestureRange<0, 1>,
			std::array{ TPropertyChoice{ std::int64_t{ 0 }, L"Standard" }, TPropertyChoice{ std::int64_t{ 1 }, L"NumPad" } }));
		D.emplace_back("Layout", std::int64_t{ 0 });
		P.push_back(Detail::TModernControlAccess::Property<C, &C::Delay_, &C::SetRepeatDelay>(
			"RepeatDelay", L"Milliseconds before a held key repeats.", Detail::GestureRange<0, 2147483647>, {}));
		D.emplace_back("RepeatDelay", std::int64_t{ 300 });
		P.push_back(Detail::TModernControlAccess::Property<C, &C::Rate_, &C::SetRepeatRate>(
			"RepeatRate", L"Milliseconds between repeated keys.", Detail::GestureRange<0, 2147483647>, {}));
		D.emplace_back("RepeatRate", std::int64_t{ 50 });
		D.emplace_back("Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 660, 210 } });
		return TClassDescriptor(StaticIdentity(), &TCustomControl::StaticClass(), std::move(P), {}, TClassConstruction::Concrete, std::move(D), {},
			TVisualCapabilities{ true, false, false }, nullptr, nullptr, nullptr, std::array<std::string_view, 1>{ "Caption" }, Layout.Capabilities);
	}();
	return Type;
}

void TCompiledFormWrites::SourceManager(TGestureListView& Control, TGestureManager& Manager)
{
	Control.SetGestureManager(TComponentRef<TGestureManager>(Manager));
}

void TCompiledFormWrites::SourceManager(TGestureRecorder& Control, TGestureManager& Manager)
{
	Control.SetGestureManager(TComponentRef<TGestureManager>(Manager));
}
