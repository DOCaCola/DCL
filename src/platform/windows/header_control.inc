namespace Detail
{
	struct THeaderAccess
	{
		static void CheckImages(const THeaderSections& Sections, TComponentRef<TImageList> Images)
		{
			if (!Images)
				return;
			const auto Count = Images.Get()->GetImages().GetCount();
			for (const auto& S : Sections.GetValues())
				if (S.ImageIndex >= 0 && static_cast<std::size_t>(S.ImageIndex) >= Count)
					throw std::invalid_argument("Header section image exceeds source count.");
		}

		static void Graph(const TComponentGraphNode& N, const TComponentGraphView& G)
		{
			auto Id = N.GetReference("Images", "HeaderImages");
			if (!Id)
				return;
			const auto Count = std::get<TImageCollection>(G.Find(*Id).GetValue("Images", "HeaderImages")).GetCount();
			const auto Sections = std::get<THeaderSections>(N.GetValue("Sections", "HeaderImages"));
			for (const auto& S : Sections.GetValues())
				if (S.ImageIndex >= 0 && static_cast<std::size_t>(S.ImageIndex) >= Count)
					throw TComponentGraphError(TComponentGraphErrorKind::Property, N.Id, "Sections", "Header section image exceeds source count.");
		}

		static DWORD Style(const THeaderControl& H)
		{
			return WS_CLIPSIBLINGS | HDS_FULLDRAG | (H.Style_ == THeaderStyle::Buttons ? HDS_BUTTONS : HDS_FLAT) | (H.HotTrack_ ? HDS_HOTTRACK : 0) |
				(H.DragReorder_ ? HDS_DRAGDROP : 0);
		}

		static void Project(THeaderControl& H)
		{
			auto W = H.GetHandle();
			if (!W || H.Updating_)
				return;

			struct TUpdate
			{
				bool& Flag;

				~TUpdate()
				{
					Flag = false;
				}
			} Guard{ H.Updating_ };

			H.Updating_ = true;
			auto Dpi = *H.GetWindowDpi();
			auto View = H.Images_ ? std::optional{ H.Images_.Get()->AcquireNativeView(Dpi) } : std::nullopt;
			Header_SetImageList(W, View ? View->GetHandle() : nullptr);
			H.View_ = std::move(View);
			int Native = Header_GetItemCount(W);
			int Count = CheckedIntegerCast<int>(H.Sections_.GetCount());
			while (Native > Count)
			{
				if (!Header_DeleteItem(W, --Native))
					NativeError("Remove header section");
			}
			for (int I = 0; I < Count; ++I)
			{
				const auto& S = H.Sections_.GetValues()[I];
				HDITEMW Item{};
				Item.mask = HDI_WIDTH | HDI_TEXT | HDI_FORMAT | HDI_ORDER | HDI_IMAGE;
				Item.iOrder = I;
				Item.cxy = LogicalToPixels(TLogicalSize{ S.Width, 0 }, Dpi).Width;
				Item.pszText = const_cast<wchar_t*>(S.Text.c_str());
				Item.fmt = HDF_STRING | std::array{ HDF_LEFT, HDF_RIGHT, HDF_CENTER }.at(static_cast<unsigned>(S.Alignment));
				Item.iImage = S.ImageIndex;
				if (H.View_ && S.ImageIndex >= 0)
					Item.fmt |= HDF_IMAGE;
				const auto Result = SendMessageW(W, I < Native ? HDM_SETITEMW : HDM_INSERTITEMW, I, reinterpret_cast<LPARAM>(&Item));
				if (I < Native ? !Result : Result < 0)
					NativeError("Project header section");
			}
		}

		static std::optional<LRESULT> Notify(THeaderControl& H, NMHEADERW& N)
		{
			constexpr std::array SectionNotifications{ HDN_ITEMCLICKW, HDN_ITEMCLICKA, HDN_BEGINTRACKW, HDN_BEGINTRACKA, HDN_TRACKW, HDN_TRACKA,
				HDN_ITEMCHANGINGW, HDN_ITEMCHANGINGA, HDN_ITEMCHANGEDW, HDN_ITEMCHANGEDA, HDN_ENDTRACKW, HDN_ENDTRACKA, HDN_ENDDRAG };
			if (std::ranges::find(SectionNotifications, N.hdr.code) == SectionNotifications.end())
				return {};
			if (H.Updating_ || !H.IsApplicationReady() || N.iItem < 0 || static_cast<std::size_t>(N.iItem) >= H.Sections_.GetCount())
				return {};
			const int I = N.iItem;
			const auto S = H.Sections_.GetValues()[I];
			const TComponentRef<THeaderControl> Self(H);
			THeaderSectionArgs A{ I, S.Width, I };
			const auto Dpi = *H.GetWindowDpi();
			if (N.pitem && (N.pitem->mask & HDI_WIDTH))
				A.Width = std::clamp(PixelsToLogical(TPixelSize{ N.pitem->cxy, 0 }, Dpi).Width, S.MinWidth, S.MaxWidth);
			switch (N.hdr.code)
			{
				case HDN_ITEMCLICKW:
				case HDN_ITEMCLICKA:
					if (S.AllowClick)
						ApplicationCallback(
							[&]
							{
								H.Click_.Invoke(A);
							});
					return 0;
				case HDN_BEGINTRACKW:
				case HDN_BEGINTRACKA:
				case HDN_TRACKW:
				case HDN_TRACKA:
				case HDN_ENDTRACKW:
				case HDN_ENDTRACKA:
					if (N.hdr.code == HDN_BEGINTRACKW || N.hdr.code == HDN_BEGINTRACKA)
						A.TrackState = THeaderTrackState::Begin;
					if (N.hdr.code == HDN_ENDTRACKW || N.hdr.code == HDN_ENDTRACKA)
						A.TrackState = THeaderTrackState::End;
					ApplicationCallback(
						[&]
						{
							H.Track_.Invoke(A);
						});
					if (!Self || !A.Allow)
						return TRUE;
					if (N.pitem)
						N.pitem->cxy = LogicalToPixels(TLogicalSize{ std::clamp(A.Width, S.MinWidth, S.MaxWidth), 0 }, Dpi).Width;
					return 0;
				case HDN_ITEMCHANGINGW:
				case HDN_ITEMCHANGINGA:
					if (N.pitem && (N.pitem->mask & HDI_WIDTH))
						N.pitem->cxy = LogicalToPixels(TLogicalSize{ A.Width, 0 }, Dpi).Width;
					return 0;
				case HDN_ITEMCHANGEDW:
				case HDN_ITEMCHANGEDA:
					if (A.Width != S.Width)
					{
						auto Rows = H.Sections_.GetValues();
						std::vector<THeaderSection> Next(Rows.begin(), Rows.end());
						Next[I].Width = A.Width;
						H.Sections_ = THeaderSections(Next);
						ApplicationCallback(
							[&]
							{
								H.Resize_.Invoke(A);
							});
					}
					return 0;
				case HDN_ENDDRAG:
				{
					if (!H.DragReorder_ || !N.pitem)
						return TRUE;
					const auto Before = H.Sections_;
					A.Order = N.pitem->iOrder;
					ApplicationCallback(
						[&]
						{
							H.Drag_.Invoke(A);
						});
					if (Self && H.Sections_ == Before && A.Allow && A.Order >= 0 && static_cast<std::size_t>(A.Order) < H.Sections_.GetCount() &&
						A.Order != I)
					{
						auto Rows = H.Sections_.GetValues();
						std::vector<THeaderSection> Next(Rows.begin(), Rows.end());
						Next.erase(Next.begin() + I);
						Next.insert(Next.begin() + A.Order, S);
						H.SetSections(THeaderSections(Next));
					}
					return TRUE;
				}
			}
			return {};
		}

		struct TImagesWrite final : TPreparedPropertyWrite
		{
			TPropertyReceiver<THeaderControl> Target;
			TComponentRef<TImageList> Before, After;
			TImageMembershipWrite Links;

			TImagesWrite(THeaderControl& H, TComponentRef<TImageList> V)
				: Target(H)
				, Before(H.Images_)
				, After(V)
			{
				if (V.GetIdentity() && (!V || V.Get()->GetMode() != H.GetMode() || &V.Get()->GetContext() != &H.GetContext()))
					throw std::invalid_argument("Invalid header image source.");
				CheckImages(H.Sections_, V);
				Links.Bind(Target.PublishedRef(), std::array{ Before }, std::array{ After });
			}

			bool IsCurrent() const override
			{
				return Target.Model() && Target.Model()->Images_.GetIdentity() == Before.GetIdentity() && Links.Current();
			}

			void Publish() noexcept override
			{
				Links.Publish();
				Target.Model()->Images_ = After;
			}

			void Complete() override
			{
				if (Target)
					Project(*Target.Get());
			}
		};

		template<auto Field>
		struct TWrite final : TPreparedPropertyWrite
		{
			using V = std::remove_cvref_t<decltype(std::declval<THeaderControl&>().*Field)>;
			TPropertyReceiver<THeaderControl> Target;
			V Before, After;

			TWrite(THeaderControl& H, V New)
				: Target(H)
				, Before(H.*Field)
				, After(std::move(New))
			{
				if constexpr (std::same_as<V, THeaderSections>)
					CheckImages(After, H.Images_);
			}

			static std::unique_ptr<TPreparedPropertyWrite> Prepare(
				TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> New)
			{
				auto& H = DescriptorReceiver<THeaderControl>(O);
				if constexpr (std::is_enum_v<V>)
					return std::make_unique<TWrite>(H, static_cast<V>(std::get<std::int64_t>(New.front())));
				else
					return std::make_unique<TWrite>(H, std::get<V>(New.front()));
			}

			bool IsCurrent() const override
			{
				return Target.Model() && Target.Model()->*Field == Before;
			}

			void Publish() noexcept override
			{
				Target.Model()->*Field = After;
			}

			void Complete() override
			{
				if (!Target)
					return;
				auto& H = *Target.Get();
				if constexpr (std::same_as<V, THeaderSections>)
					Project(H);
				else if (H.GetHandle() && Before != After)
					H.RecreateHandle();
			}
		};
	};
} // namespace Detail

THeaderControl::THeaderControl(TConstructionKey Key)
	: TWinControl(Key, TNativeKind::Header, TConstructionModes::RuntimeAndDesign)
	, Click_(*this)
	, Resize_(*this)
	, Drag_(*this)
	, Track_(*this)
{
	Detail::TControlInputAccess::SetClickCapture(*this, Detail::TClickCapture::NativeGesture);
	SetGeometry(TChildGeometry{ { 0, 0 }, 240, 24 });
	SetAlign(TAlign::Top);
}

THeaderSections THeaderControl::GetSections() const
{
	GetContext().CheckThread();
	return Sections_;
}

void THeaderControl::SetSections(const THeaderSections& V)
{
	CheckMutable();
	ValidateHeaderSections(V);
	Detail::THeaderAccess::CheckImages(V, Images_);
	Sections_ = V;
	Detail::THeaderAccess::Project(*this);
}

void THeaderControl::SetSection(std::size_t I, const THeaderSection& S)
{
	auto Values = GetSections();
	auto Span = Values.GetValues();
	std::vector<THeaderSection> Next(Span.begin(), Span.end());
	Next.at(I) = S;
	SetSections(THeaderSections(Next));
}

void THeaderControl::AddSection(const THeaderSection& S)
{
	auto Span = Sections_.GetValues();
	std::vector<THeaderSection> Next(Span.begin(), Span.end());
	Next.push_back(S);
	SetSections(THeaderSections(Next));
}

void THeaderControl::SetImages(TComponentRef<TImageList> Value)
{
	CheckMutable();
	if (Images_.GetIdentity() == Value.GetIdentity())
		return;
	Detail::THeaderAccess::TImagesWrite Write(*this, Value);
	Write.Publish();
	Write.Complete();
}

std::shared_ptr<Detail::TPreparedImageClient> THeaderControl::PrepareImageSourceChange(Detail::TImageSourceChange& Change)
{
	if (!Change.Data(Images_))
		return {};

	struct TRemap final : Detail::TPreparedImageClient
	{
		TComponentRef<THeaderControl> Self;
		TComponentRef<TImageList> Source;
		THeaderSections Before, After;

		TRemap(THeaderControl& C, Detail::TImageSourceChange& Change)
			: Self(C)
			, Source(C.GetImages())
			, Before(C.GetSections())
		{
			const auto V = Before.GetValues();
			std::vector<THeaderSection> Rows(V.begin(), V.end());
			for (auto& Row : Rows)
			{
				Row.ImageIndex = Change.Map(Source, Row.ImageIndex);
				if (Row.ImageIndex >= 0 && static_cast<std::size_t>(Row.ImageIndex) >= Change.Count(Source))
					Row.ImageIndex = -1;
			}
			After = THeaderSections(Rows);
		}

		Detail::TImageClientPhase Phase() const noexcept override
		{
			return Detail::TImageClientPhase::Lists;
		}

		bool IsCurrent() const override
		{
			return Self && Self.Get()->GetImages().GetIdentity() == Source.GetIdentity() && Self.Get()->GetSections() == Before;
		}

		void PrepareNative() override
		{
		}

		void Publish() noexcept override
		{
			Self.Get()->Sections_ = After;
		}

		void Complete() override
		{
			if (Self)
				Detail::THeaderAccess::Project(*Self.Get());
		}
	};

	return std::make_shared<TRemap>(*this, Change);
}

void THeaderControl::PresentationChanged(const TPresentationChange& Change)
{
	TWinControl::PresentationChanged(Change);
	Detail::THeaderAccess::Project(*this);
}

TComponentRef<TImageList> THeaderControl::GetImages() const
{
	GetContext().CheckThread();
	return Images_;
}

const TClassIdentity& THeaderControl::StaticIdentity()
{
	static const TClassIdentity Id("THeaderControl", &TWinControl::StaticIdentity(),
		[]
		{
			auto Traits = TWinControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Layout = { 63, true, true, true, false };
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 240, 24 };
			return Traits;
		}());
	return Id;
}

const TClassIdentity& THeaderControl::GetClassIdentity() const
{
	return StaticIdentity();
}

THeaderStyle THeaderControl::GetStyle() const
{
	GetContext().CheckThread();
	return Style_;
}

void THeaderControl::SetStyle(THeaderStyle Value)
{
	CheckMutable();
	if (static_cast<unsigned>(Value) > 1)
		throw std::invalid_argument("Invalid header style.");
	if (Style_ == Value)
		return;
	Style_ = Value;
	if (GetHandle())
		RecreateHandle();
}

bool THeaderControl::GetHotTrack() const
{
	GetContext().CheckThread();
	return HotTrack_;
}

void THeaderControl::SetHotTrack(bool Value)
{
	CheckMutable();
	if (HotTrack_ == Value)
		return;
	HotTrack_ = Value;
	if (GetHandle())
		RecreateHandle();
}

bool THeaderControl::GetDragReorder() const
{
	GetContext().CheckThread();
	return DragReorder_;
}

void THeaderControl::SetDragReorder(bool Value)
{
	CheckMutable();
	if (DragReorder_ == Value)
		return;
	DragReorder_ = Value;
	if (GetHandle())
		RecreateHandle();
}

TEvent<THeaderSectionArgs&>& THeaderControl::GetOnSectionClick()
{
	return Click_;
}

TEvent<THeaderSectionArgs&>& THeaderControl::GetOnSectionResize()
{
	return Resize_;
}

TEvent<THeaderSectionArgs&>& THeaderControl::GetOnSectionDrag()
{
	return Drag_;
}

TEvent<THeaderSectionArgs&>& THeaderControl::GetOnSectionTrack()
{
	return Track_;
}

const TClassDescriptor& THeaderControl::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = THeaderControl;
		using A = Detail::THeaderAccess;
		constexpr auto P = TPropertyRole::PersistentValue;
		const auto Receiver = +[](TComponent& O)
		{
			(void)Detail::DescriptorReceiver<C>(O);
		};
		const std::array Choices{ TPropertyChoice{ std::int64_t{ 0 }, L"Buttons" }, TPropertyChoice{ std::int64_t{ 1 }, L"Flat" } };
		const std::array Own{ MakeProperty<C, THeaderSections, &C::GetSections, &C::SetSections>(
								  "Sections", nullptr, P, nullptr, L"Header sections in display order.", {}, A::TWrite<&C::Sections_>::Prepare)
								  .WithCategory(TPropertyCategory::Data)
								  .WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::HeaderSections)),
			TPropertyDescriptor(
				"Style", TValueKind::Integer,
				[](const TComponent& O) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<C>(O).GetStyle());
				},
				[](TComponent& O, const TPropertyValue& V)
				{
					Detail::DescriptorReceiver<C>(O).SetStyle(static_cast<THeaderStyle>(std::get<std::int64_t>(V)));
				},
				nullptr, P, nullptr, nullptr, Receiver, L"Header face style.", Choices, TReferenceLoadPhase::References, nullptr,
				A::TWrite<&C::Style_>::Prepare)
				.WithCategory(TPropertyCategory::Appearance),
			MakeProperty<C, bool, &C::GetHotTrack, &C::SetHotTrack>(
				"HotTrack", nullptr, P, nullptr, L"Highlight the section under the pointer.", {}, A::TWrite<&C::HotTrack_>::Prepare)
				.WithCategory(TPropertyCategory::Appearance),
			MakeProperty<C, bool, &C::GetDragReorder, &C::SetDragReorder>(
				"DragReorder", nullptr, P, nullptr, L"Allow reordering by dragging sections.", {}, A::TWrite<&C::DragReorder_>::Prepare)
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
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
				L"Image list shared by the header sections.", std::span<const TPropertyChoice>{}, TReferenceLoadPhase::References, nullptr,
				+[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					return std::make_unique<Detail::THeaderAccess::TImagesWrite>(
						Detail::DescriptorReceiver<C>(O), Detail::StoredReferenceValue<TImageList>(V.front()));
				},
				std::shared_ptr<const TPropertyPresentation>{}, TReferenceDeletion::Clear)
				.WithCategory(TPropertyCategory::Appearance) };
		const auto Props = Detail::WithLayoutProperties<63>(Own);
		const std::array<TPropertyAssignment, 6> Initial{ { { "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 240, 24 } } },
			{ "Sections", THeaderSections{} }, { "Style", std::int64_t{ 0 } }, { "HotTrack", false }, { "DragReorder", false },
			{ "Images", TComponentRef<TComponent>{} } } };
		auto Defaults = Detail::WithLayoutDefaults<63>(Initial, TAlign::Top);
		return TClassDescriptor(StaticIdentity(), &TWinControl::StaticClass(), { Props.begin(), Props.end() },
			{ MakeEvent<C, &C::GetOnSectionClick>("OnSectionClick", L"A clickable section was pressed.").WithCategory(TPropertyCategory::Action),
				MakeEvent<C, &C::GetOnSectionResize>("OnSectionResize", L"A section width changed.").WithCategory(TPropertyCategory::Layout),
				MakeEvent<C, &C::GetOnSectionDrag>("OnSectionDrag", L"Allow or adjust a section reorder.").WithCategory(TPropertyCategory::DragDrop),
				MakeEvent<C, &C::GetOnSectionTrack>("OnSectionTrack", L"Allow or adjust the tracking width.")
					.WithCategory(TPropertyCategory::Layout) },
			TClassConstruction::Concrete, { Defaults.begin(), Defaults.end() }, {}, {}, nullptr, nullptr, A::Graph,
			std::array<std::string_view, 1>{ "Caption" }, Detail::OrdinaryLayout);
	}();
	return Type;
}

bool THeaderControl::ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_NOTIFY)
	{
		if (const auto Handled = Detail::THeaderAccess::Notify(*this, *reinterpret_cast<NMHEADERW*>(LParam)))
		{
			Result = *Handled;
			return true;
		}
	}
	return TWinControl::ReflectedQuery(Message, WParam, LParam, Result);
}
