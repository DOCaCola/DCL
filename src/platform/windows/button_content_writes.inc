namespace Detail
{
	void TButtonContent::Redraw()
	{
		SourceImage.reset();
		StockImage.reset();
		auto* Control = Self.Get();
		if (!Control)
			return;
		if (auto* Graphic = TControlAccess::Graphic(*Control))
			Graphic->Invalidate();
		else if (auto* Button = TControlAccess::Window(*Control); Button && Button->HandleAllocated())
			if (!InvalidateRect(Button->GetHandle(), nullptr, FALSE))
				NativeError("Invalidate button content");
	}

	struct TButtonContent::TWrite final : TPreparedPropertyWrite
	{
		std::shared_ptr<TButtonContent> State;
		TComponentRef<TImageList> Source;
		TImageMembershipWrite Membership;
		std::uint64_t Before;
		int Index, Margin, Spacing;
		TButtonLayout Layout;

		TWrite(std::shared_ptr<TButtonContent> S, TComponentRef<TImageList> I, int Slot, TButtonLayout Alignment, int M, int Gap)
			: State(std::move(S))
			, Source(I)
			, Before(State->Revision)
			, Index(Slot)
			, Margin(M)
			, Spacing(Gap)
			, Layout(Alignment)
		{
			if (Before == UINT64_MAX)
				throw std::overflow_error("Button content revision exhausted.");
			if (Source.GetIdentity() && !Source)
				throw std::invalid_argument("Button image source expired.");
			if (Source)
			{
				State->Self.Model()->CheckRelationship(*Source.Get());
				if (State->Self.Model()->GetMode() != Source.Get()->GetMode())
					throw std::invalid_argument("Button and images require matching modes.");
			}
			if (Index < -1 || (Index >= 0 && Source && static_cast<std::size_t>(Index) >= Source.Get()->GetCount()))
				throw std::out_of_range("Button image index is outside the image list.");
			if (Margin < -1 || Spacing < 0)
				throw std::out_of_range("Invalid button content distances.");
			if (Layout < TButtonLayout::Left || Layout > TButtonLayout::Bottom)
				throw std::invalid_argument("Unknown button layout.");
			const auto* Native = TControlAccess::Window(*State->Self.Model());
			if (!Native)
				Native = State->Self.Model()->GetParent();
			if (Native)
				if (const auto Dpi = Native->GetWindowDpi())
					(void)LogicalToPixels(TLogicalSize{ std::max(0, Margin), Spacing }, *Dpi);
			Membership.Bind(std::weak_ptr<TButtonContent>(State), std::array{ State->Images }, std::array{ Source });
		}

		bool IsCurrent() const override
		{
			return State->Self.Model() && State->Revision == Before && (!Source.GetIdentity() || Source) && Membership.Current();
		}

		void Publish() noexcept override
		{
			Membership.Publish();
			State->Images = Source;
			State->Index = Index;
			State->Layout = Layout;
			State->Margin = Margin;
			State->Spacing = Spacing;
			++State->Revision;
		}

		void Complete() override
		{
			State->Redraw();
		}
	};

	void TButtonContent::Set(TComponentRef<TImageList> Source, int Slot, TButtonLayout Alignment, int M, int Gap)
	{
		TWrite Write(shared_from_this(), Source, Slot, Alignment, M, Gap);
		if (!Write.IsCurrent())
			throw std::logic_error("Button content changed during preparation.");
		Write.Publish();
		Write.Complete();
	}

	void TButtonContent::DropImages()
	{
		Set({}, -1, Layout, Margin, Spacing);
	}

	std::shared_ptr<TPreparedImageClient> TButtonContent::PrepareRemap(TImageSourceChange& Change, std::shared_ptr<TPreparedImageClient> ActionWrite)
	{
		if (!Change.Data(Images))
			return ActionWrite;

		struct TRemap final : TPreparedImageClient
		{
			std::shared_ptr<TButtonContent> Content;
			std::shared_ptr<TPreparedImageClient> Action;
			std::uint64_t Revision;
			int Index;

			TRemap(std::shared_ptr<TButtonContent> C, TImageSourceChange& Edit, std::shared_ptr<TPreparedImageClient> A)
				: Content(std::move(C))
				, Action(std::move(A))
				, Revision(Content->Revision)
				, Index(Edit.Map(Content->Images, Content->Index))
			{
				if (Revision == UINT64_MAX)
					throw std::overflow_error("Button content revision exhausted.");
				if (Index >= 0 && static_cast<std::size_t>(Index) >= Edit.Count(Content->Images))
					Index = -1;
			}

			TImageClientPhase Phase() const noexcept override
			{
				return TImageClientPhase::Buttons;
			}

			bool IsCurrent() const override
			{
				return Content->Self && Content->Revision == Revision && (!Action || Action->IsCurrent());
			}

			void PrepareNative() override
			{
				if (Action)
					Action->PrepareNative();
			}

			void FinalizeNative() override
			{
				if (Action)
					Action->FinalizeNative();
			}

			void Publish() noexcept override
			{
				Content->Index = Index;
				++Content->Revision;
				if (Action)
					Action->Publish();
			}

			void Complete() override
			{
				if (Action)
					Action->Complete();
				Content->Redraw();
			}
		};

		return std::make_shared<TRemap>(shared_from_this(), Change, std::move(ActionWrite));
	}
} // namespace Detail

namespace Detail
{
	TComponentRef<TImageList> ButtonImageSource(const TPropertyValue& V)
	{
		const auto& Ref = std::get<TComponentRef<TComponent>>(V);
		if (!Ref.GetIdentity())
			return {};
		auto* Images = Ref.Get();
		if (!Images || !Images->GetClassIdentity().IsA(TImageList::StaticIdentity()))
			throw std::invalid_argument("Button Images requires a live image list.");
		return TComponentRef<TImageList>(static_cast<TImageList&>(*Images));
	}

	void TButtonContent::ValidateGraph(const TComponentGraphNode& N, const TComponentGraphView& Graph)
	{
		const auto Source = N.GetReference("Images", "ButtonImages");
		if (!Source)
			return;
		const auto Count = std::get<TImageCollection>(Graph.Find(*Source).GetValue("Images", "ButtonImages")).GetCount();
		const auto Slot = std::get<std::int64_t>(N.GetValue("ImageIndex", "ButtonImages"));
		if (Slot >= 0 && static_cast<std::size_t>(Slot) >= Count)
			throw TComponentGraphError(TComponentGraphErrorKind::Property, N.Id, "ImageIndex", "Button image index exceeds source count.");
	}

	template<class Button>
	std::vector<TPropertyDescriptor> TButtonContent::Properties()
	{
		enum class Field
		{
			Source,
			Index,
			Layout,
			Margin,
			Spacing
		};
		const auto Receiver = +[](TComponent& C)
		{
			(void)DescriptorReceiver<Button>(C);
		};
		const auto Prepare = []<Field F>()
		{
			return +[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
			{
				const auto State = DescriptorReceiver<Button>(C).Content_;
				auto Source = State->Images;
				int Index = State->Index, Margin = State->Margin, Spacing = State->Spacing;
				auto Layout = State->Layout;
				if constexpr (F == Field::Source)
					Source = ButtonImageSource(V[0]);
				if constexpr (F == Field::Index)
					Index = CheckedIntegerCast<int>(std::get<std::int64_t>(V[0]));
				if constexpr (F == Field::Layout)
					Layout = ParseButtonLayout(V[0]);
				if constexpr (F == Field::Margin)
					Margin = CheckedIntegerCast<int>(std::get<std::int64_t>(V[0]));
				if constexpr (F == Field::Spacing)
					Spacing = CheckedIntegerCast<int>(std::get<std::int64_t>(V[0]));
				return std::make_unique<TWrite>(State, Source, Index, Layout, Margin, Spacing);
			};
		};
		const auto Distance = +[](const TPropertyValue& V)
		{
			if (std::get<std::int64_t>(V) < -1 || std::get<std::int64_t>(V) > INT_MAX)
				throw std::out_of_range("Invalid button distance or index.");
		};
		const auto Gap = +[](const TPropertyValue& V)
		{
			if (std::get<std::int64_t>(V) < 0 || std::get<std::int64_t>(V) > INT_MAX)
				throw std::out_of_range("Invalid button spacing.");
		};
		const auto P = TPropertyRole::PersistentValue;
		std::vector<TPropertyChoice> Choices;
		for (const auto Name : ButtonLayouts)
			Choices.push_back({ std::string(Name), Wide(Name) });
		return { TPropertyDescriptor(
					 "Images", TValueKind::ComponentReference,
					 [](const TComponent& C) -> TPropertyValue
					 {
						 return TComponentRef<TComponent>(DescriptorReceiver<Button>(C).GetImages());
					 },
					 [](TComponent& C, const TPropertyValue& V)
					 {
						 DescriptorReceiver<Button>(C).SetImages(ButtonImageSource(V));
					 },
					 &TImageList::StaticIdentity(), P, nullptr, nullptr, Receiver, L"Image list containing the local button glyph.", {},
					 TReferenceLoadPhase::References, nullptr, Prepare.template operator()<Field::Source>(), {}, TReferenceDeletion::Clear)
					 .WithCategory(TPropertyCategory::Appearance),
			MakeProperty<Button, std::int64_t, &Button::GetImageIndex, &Button::SetImageIndex>("ImageIndex", nullptr, P, Distance,
				L"Local glyph index. Choose -1 to leave the slot empty.", {}, Prepare.template operator()<Field::Index>())
				.WithCategory(TPropertyCategory::Appearance),
			TPropertyDescriptor(
				"Layout", TValueKind::String,
				[](const TComponent& C) -> TPropertyValue
				{
					return std::string(ButtonLayouts.at(static_cast<std::size_t>(DescriptorReceiver<Button>(C).GetLayout())));
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					DescriptorReceiver<Button>(C).SetLayout(ParseButtonLayout(V));
				},
				nullptr, P,
				[](const TPropertyValue& V)
				{
					(void)ParseButtonLayout(V);
				},
				nullptr, Receiver, L"Position of the glyph relative to the caption.", Choices, TReferenceLoadPhase::References, nullptr,
				Prepare.template operator()<Field::Layout>())
				.WithCompiledRead("Dcl::TCompiledFormReads::Layout")
				.WithCompiledWrite(TCompiledFormWrite::Operation)
				.WithCategory(TPropertyCategory::Appearance),
			MakeProperty<Button, std::int64_t, &Button::GetMargin, &Button::SetMargin>("Margin", nullptr, P, Distance,
				L"Distance from the leading content edge in logical pixels. Choose -1 to center the group.", {},
				Prepare.template operator()<Field::Margin>())
				.WithCategory(TPropertyCategory::Layout),
			MakeProperty<Button, std::int64_t, &Button::GetSpacing, &Button::SetSpacing>(
				"Spacing", nullptr, P, Gap, L"Logical pixels between the glyph and caption.", {}, Prepare.template operator()<Field::Spacing>())
				.WithCategory(TPropertyCategory::Layout) };
	}
} // namespace Detail

const TClassDescriptor& TBitBtn::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using namespace Detail;
		auto Properties = TButtonContent::Properties<TBitBtn>();
		const auto Receiver = +[](TComponent& C)
		{
			(void)DescriptorReceiver<TBitBtn>(C);
		};
		std::vector<TPropertyChoice> Choices;
		for (const auto& Preset : BitButtonPresets)
			Choices.push_back({ std::string(Preset.Name), Wide(Preset.Name) });
		Properties.emplace_back(
			"Kind", TValueKind::String,
			+[](const TComponent& C) -> TPropertyValue
			{
				return std::string(BitButtonPresets.at(static_cast<std::size_t>(DescriptorReceiver<TBitBtn>(C).GetKind())).Name);
			},
			+[](TComponent& C, const TPropertyValue& V)
			{
				DescriptorReceiver<TBitBtn>(C).SetKind(ParseBitKind(V));
			},
			nullptr, TPropertyRole::PersistentValue,
			+[](const TPropertyValue& V)
			{
				(void)ParseBitKind(V);
			},
			nullptr, Receiver, L"Preset for the caption, glyph and modal result.", Choices);
		std::move(Properties.back()).WithCompiledRead("Dcl::TCompiledFormReads::Kind");
		return TClassDescriptor(StaticIdentity(), &TButton::StaticClass(), std::move(Properties), {}, TClassConstruction::Concrete,
			{ { "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 80, 26 } } }, { "Kind", std::string("Custom") },
				{ "Images", TComponentRef<TComponent>{} }, { "ImageIndex", std::int64_t{ -1 } }, { "Layout", std::string("Left") },
				{ "Margin", std::int64_t{ -1 } }, { "Spacing", std::int64_t{ 4 } } },
			{ TPropertyGroupDescriptor("ButtonPreset", BitKindFields, ValidateBitPreset, TBitButtonAccess::Apply, Receiver, PatchBitPreset,
				TPropertyGroupLoadPhase::Ordinary, TBitButtonAccess::Prepare) },
			std::nullopt, nullptr, nullptr, TButtonContent::ValidateGraph);
	}();
	return Type;
}

std::shared_ptr<Detail::TPreparedImageClient> TBitBtn::PrepareImageSourceChange(Detail::TImageSourceChange& Change)
{
	return Content_->PrepareRemap(Change, TButtonControl::PrepareImageSourceChange(Change));
}

TComponentRef<TImageList> TBitBtn::GetImages() const
{
	GetContext().CheckThread();
	return Content_->Images;
}

void TBitBtn::SetImages(TComponentRef<TImageList> Value)
{
	CheckMutable();
	Content_->Set(Value, Content_->Index, Content_->Layout, Content_->Margin, Content_->Spacing);
}

int TBitBtn::GetImageIndex() const
{
	GetContext().CheckThread();
	return Content_->Index;
}

void TBitBtn::SetImageIndex(int Value)
{
	CheckMutable();
	Content_->Set(Content_->Images, Value, Content_->Layout, Content_->Margin, Content_->Spacing);
}

TButtonLayout TBitBtn::GetLayout() const
{
	GetContext().CheckThread();
	return Content_->Layout;
}

void TBitBtn::SetLayout(TButtonLayout Value)
{
	CheckMutable();
	Content_->Set(Content_->Images, Content_->Index, Value, Content_->Margin, Content_->Spacing);
}

int TBitBtn::GetMargin() const
{
	GetContext().CheckThread();
	return Content_->Margin;
}

void TBitBtn::SetMargin(int Value)
{
	CheckMutable();
	Content_->Set(Content_->Images, Content_->Index, Content_->Layout, Value, Content_->Spacing);
}

int TBitBtn::GetSpacing() const
{
	GetContext().CheckThread();
	return Content_->Spacing;
}

void TBitBtn::SetSpacing(int Value)
{
	CheckMutable();
	Content_->Set(Content_->Images, Content_->Index, Content_->Layout, Content_->Margin, Value);
}

void TCompiledFormWrites::ButtonPreset(TBitBtn& Control, const std::string& Kind, const std::wstring& Caption, const std::string& ModalResult)
{
	using namespace Detail;
	const std::array<TPropertyValue, 3> Values{ Kind, Caption, ModalResult };
	TBitButtonAccess::Apply(Control, Values);
}

void TCompiledFormWrites::Layout(TBitBtn& Control, const std::string& Value)
{
	Control.SetLayout(Detail::ParseButtonLayout(Value));
}

void TCompiledFormWrites::Layout(TSpeedButton& Control, const std::string& Value)
{
	Control.SetLayout(Detail::ParseButtonLayout(Value));
}

std::string TCompiledFormReads::Layout(const TBitBtn& C)
{
	return std::string(Detail::ButtonLayouts.at(static_cast<std::size_t>(C.GetLayout())));
}

std::string TCompiledFormReads::Layout(const TSpeedButton& C)
{
	return std::string(Detail::ButtonLayouts.at(static_cast<std::size_t>(C.GetLayout())));
}

std::string TCompiledFormReads::Kind(const TBitBtn& C)
{
	return std::string(Detail::BitButtonPresets.at(static_cast<std::size_t>(C.GetKind())).Name);
}
