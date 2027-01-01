namespace Detail
{
	void TScrollingAccess::Initialize(TScrollingWinControl& C)
	{
		C.NativeState_->Scrolling = C.Scrolling_;
	}

	std::shared_ptr<TScrollingState> TScrollingAccess::State(const TWinControl& C)
	{
		return C.NativeState_->Scrolling;
	}

	bool TScrollingAccess::Active(const TWinControl& C)
	{
		const auto S = State(C);
		return S && S->Configuration.Active();
	}

	TPixelPoint TScrollingAccess::OffsetPixels(const TWinControl& C, TDpi Dpi)
	{
		const auto S = State(C);
		return S ? LogicalToPixels(S->Offset, Dpi) : TPixelPoint{};
	}

	TPixelBounds TScrollingAccess::ProjectChild(const TControl& C, TPixelBounds Bounds, TDpi Dpi)
	{
		if (C.Parent_ && C.Parent_->NativeState_->Scrolling)
		{
			const auto Offset = OffsetPixels(*C.Parent_, Dpi);
			const auto Left = static_cast<std::int64_t>(Bounds.Left) - Offset.X;
			const auto Top = static_cast<std::int64_t>(Bounds.Top) - Offset.Y;
			if (Left < INT_MIN || Left > INT_MAX || Top < INT_MIN || Top > INT_MAX)
				throw std::overflow_error("The scrolled position cannot be represented.");
			Bounds.Left = static_cast<int>(Left);
			Bounds.Top = static_cast<int>(Top);
		}
		return Bounds;
	}

	TPixelBounds TScrollingAccess::UnprojectChild(const TControl& C, TPixelBounds Bounds, TDpi Dpi)
	{
		if (C.Parent_ && C.Parent_->NativeState_->Scrolling)
		{
			const auto Offset = OffsetPixels(*C.Parent_, Dpi);
			const auto Left = static_cast<std::int64_t>(Bounds.Left) + Offset.X;
			const auto Top = static_cast<std::int64_t>(Bounds.Top) + Offset.Y;
			if (Left < INT_MIN || Left > INT_MAX || Top < INT_MIN || Top > INT_MAX)
				throw std::overflow_error("The content position cannot be represented.");
			Bounds.Left = static_cast<int>(Left);
			Bounds.Top = static_cast<int>(Top);
		}
		return Bounds;
	}

	TLogicalPoint TScrollingAccess::ContentPoint(const TWinControl& Parent, TPixelPoint Point, TDpi Dpi)
	{
		const auto Offset = OffsetPixels(Parent, Dpi);
		const auto X = static_cast<std::int64_t>(Point.X) + Offset.X, Y = static_cast<std::int64_t>(Point.Y) + Offset.Y;
		if (X < INT_MIN || X > INT_MAX || Y < INT_MIN || Y > INT_MAX)
			throw std::overflow_error("The content point cannot be represented.");
		return PixelsToLogical(TPixelPoint{ static_cast<int>(X), static_cast<int>(Y) }, Dpi);
	}

	namespace
	{
		template<class Current>
		void ApplyClientEdge(HWND Window, TBorderStyle Border, bool FrameLine, Current IsCurrent)
		{
			const int Index = FrameLine ? GWL_STYLE : GWL_EXSTYLE;
			const LONG_PTR Bit = FrameLine ? WS_BORDER : WS_EX_CLIENTEDGE;
			const auto Before = GetWindowLongPtrW(Window, Index);
			const auto After = Border == TBorderStyle::Single ? Before | Bit : Before & ~Bit;
			if (After == Before)
				return;
			// The previous style can be zero. Synchronous style notifications can also change the last error.
			SetWindowLongPtrW(Window, Index, After);
			if (!IsCurrent())
				return;
			if ((GetWindowLongPtrW(Window, Index) & Bit) != (After & Bit))
				throw std::runtime_error("The client edge was not applied.");
			if (!SetWindowPos(Window, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE))
				NativeError("Apply client edge");
		}

		constexpr std::array<std::string_view, 3> ScrollingMembers{ "AutoScroll", "HorzScrollBar", "VertScrollBar" };

		TScrollConfiguration ScrollConfiguration(std::span<const TPropertyValue> V)
		{
			return { std::get<bool>(V[0]), std::get<TControlScrollBarValue>(V[1]), std::get<TControlScrollBarValue>(V[2]) };
		}

		void ValidateScrolling(std::span<const TPropertyValue> V)
		{
			const auto C = ScrollConfiguration(V);
			if (C.AutoScroll && (C.Horizontal.Range || C.Vertical.Range))
				throw std::out_of_range("AutoScroll requires zero scroll bar ranges.");
		}

		// A Range write turns AutoScroll off, and turning AutoScroll on clears the
		// ranges that the same edit does not supply.
		void CoupleScrolling(std::span<const TPropertyValue> Current, std::span<TPropertyValue> Candidate, std::span<const std::string_view> Supplied)
		{
			const auto Has = [&](std::string_view Name)
			{
				return std::find(Supplied.begin(), Supplied.end(), Name) != Supplied.end();
			};
			auto& Auto = std::get<bool>(Candidate[0]);
			if (!Has(ScrollingMembers[0]))
			{
				for (std::size_t I = 1; I < ScrollingMembers.size(); ++I)
					if (Has(ScrollingMembers[I]) &&
						std::get<TControlScrollBarValue>(Candidate[I]).Range != std::get<TControlScrollBarValue>(Current[I]).Range)
						Auto = false;
			}
			else if (Auto)
			{
				for (std::size_t I = 1; I < ScrollingMembers.size(); ++I)
					if (!Has(ScrollingMembers[I]))
						std::get<TControlScrollBarValue>(Candidate[I]).Range = 0;
			}
		}
	}

	struct TScrollingAccess::TWrite final : TPreparedPropertyWrite
	{
		TPropertyReceiver<TScrollingWinControl> Target;
		std::shared_ptr<TScrollingState> Source;
		TLayoutAccess::TWriteGuard Layout;
		std::uint64_t Revision, Published = 0;
		TScrollConfiguration Configuration;
		TBorderStyle Border;
		bool Frame;

		TWrite(TScrollingWinControl& C, const TScrollConfiguration& Next, TBorderStyle Style)
			: Target(C)
			, Source(State(C))
			, Layout(C)
			, Revision(Source->ModelRevision)
			, Configuration(Next)
			, Border(Style)
			, Frame(Style != Source->Border)
		{
			if (Revision == UINT64_MAX || Source->ViewRevision == UINT64_MAX)
				throw std::overflow_error("The scrolling revision is exhausted.");
			TLayoutAccess::ValidateScrollingProjection(C, Configuration, Border);
		}

		bool IsCurrent() const override
		{
			return Target.Model() && State(*Target.Model()) == Source && Source->ModelRevision == Revision && Layout.Current();
		}

		void Publish() noexcept override
		{
			Source->Configuration = Configuration;
			Source->Border = Border;
			// A suspended axis returns to its origin and drops its wheel residue.
			const auto Axes = Configuration.Axes();
			if (!Axes.Horizontal)
			{
				Source->Offset.X = 0;
				Source->WheelHorizontal = 0;
			}
			if (!Axes.Vertical)
			{
				Source->Offset.Y = 0;
				Source->WheelVertical = 0;
			}
			++Source->ViewRevision;
			Published = ++Source->ModelRevision;
		}

		void Complete() override
		{
			if (Target.Model() && !Target)
				return;
			if (!Target || Source->ModelRevision != Published)
				throw std::logic_error("The scrolling edit was superseded.");
			auto& C = *Target.Get();
			TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
			// A failed child view is retired and recreated under its parent; a form root keeps its window.
			const auto Retirement = C.GetParent() ? std::optional<TViewRetirement>(TDeferredAccess::Capture(C, TDeferredFailureSource::Layout))
												  : std::optional<TViewRetirement>{};
			try
			{
				if (C.Design_)
					C.Design_->Projection.Basis(C, true);
				TControlInputAccess::Retire(C, true, TControlInputRetirement::Pointer);
				if (!Target || Source->ModelRevision != Published)
					throw std::logic_error("The scrolling edit was superseded.");
				if (C.Handle_ && Frame)
				{
					const auto Window = C.Handle_;
					const auto Generation = C.NativeGeneration_;
					ApplyClientEdge(Window, Border, Source->FrameLine,
						[&]
						{
							return Target && C.Handle_ == Window && C.NativeGeneration_ == Generation && Source->ModelRevision == Published;
						});
					if (!Target || C.Handle_ != Window || C.NativeGeneration_ != Generation || Source->ModelRevision != Published)
						throw std::logic_error("The scroll box frame was superseded.");
				}
				if (!Target || Source->ModelRevision != Published)
					throw std::logic_error("The scrolling edit was superseded.");
				TLayoutAccess::Request(C);
				TLayoutAccess::Flush(C);
				TCallbackFailureScope::Check();
			}
			catch (...)
			{
				TProjectionFailureScope::Capture(TDeferredFailureSource::Layout);
				if (Retirement && Target && Source->ModelRevision == Published)
					TDeferredAccess::Retire(*Retirement);
				throw;
			}
			if (!Target || Source->ModelRevision != Published)
				throw std::logic_error("The scrolling edit was superseded.");
			// The configuration decides Scroll pattern availability and scrollability,
			// which can change while the projected geometry stays the same.
			TNativeAccessibilityAccess::PhysicalChanged(C, TAccessibleChangeKind::State);
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> TScrollingAccess::PrepareWrite(
		TScrollingWinControl& C, const TScrollConfiguration& Configuration, TBorderStyle Border)
	{
		return std::make_unique<TWrite>(C, Configuration, Border);
	}

	std::unique_ptr<TPreparedPropertyWrite> TScrollingAccess::PrepareConfiguration(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
	{
		auto& View = DescriptorReceiver<TScrollingWinControl>(C);
		return PrepareWrite(View, ScrollConfiguration(Values), State(View)->Border);
	}

	std::unique_ptr<TPreparedPropertyWrite> TScrollingAccess::PrepareBorder(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
	{
		auto& Box = DescriptorReceiver<TScrollBox>(C);
		const auto Value = std::get<std::int64_t>(Values[0]);
		if (Value < 0 || Value > 1)
			throw std::out_of_range("Invalid scroll box border style.");
		return PrepareWrite(Box, State(Box)->Configuration, static_cast<TBorderStyle>(Value));
	}

	void TScrollingAccess::Write(TScrollingWinControl& C, std::size_t Member, const TPropertyValue& Value)
	{
		TDispatchScope Scope(C.GetContext());
		C.CheckMutable();
		if (Member)
			ValidateControlScrollBarValue(std::get<TControlScrollBarValue>(Value));
		const auto S = State(C);
		const auto& Before = S->Configuration;
		const std::array<TPropertyValue, 3> Current{ Before.AutoScroll, Before.Horizontal, Before.Vertical };
		auto Candidate = Current;
		Candidate[Member] = Value;
		const std::array Supplied{ ScrollingMembers[Member] };
		CoupleScrolling(Current, Candidate, Supplied);
		ValidateScrolling(Candidate);
		const auto Next = ScrollConfiguration(Candidate);
		if (Next == Before)
			return;
		auto Write = PrepareWrite(C, Next, S->Border);
		if (!Write->IsCurrent())
			throw std::logic_error("The scrolling edit was superseded.");
		TAccessiblePublicationBatch Accessibility(C.GetContext());
		Write->Publish();
		Write->Complete();
	}
}

TScrollingWinControl::TScrollingWinControl(TConstructionKey Key, TNativeKind Kind, TConstructionModes Modes, bool InitialAutoScroll)
	: TWinControl(Key, Kind, Modes)
	, Scrolling_(std::make_shared<Detail::TScrollingState>(*this, InitialAutoScroll))
{
	Detail::TScrollingAccess::Initialize(*this);
}

TScrollingWinControl::~TScrollingWinControl() noexcept = default;

bool TScrollingWinControl::GetAutoScroll() const
{
	GetContext().CheckThread();
	return Scrolling_->Configuration.AutoScroll;
}

void TScrollingWinControl::SetAutoScroll(bool Value)
{
	Detail::TScrollingAccess::Write(*this, 0, Value);
}

TControlScrollBarValue TScrollingWinControl::GetHorzScrollBar() const
{
	GetContext().CheckThread();
	return Scrolling_->Configuration.Horizontal;
}

void TScrollingWinControl::SetHorzScrollBar(const TControlScrollBarValue& Value)
{
	Detail::TScrollingAccess::Write(*this, 1, Value);
}

TControlScrollBarValue TScrollingWinControl::GetVertScrollBar() const
{
	GetContext().CheckThread();
	return Scrolling_->Configuration.Vertical;
}

void TScrollingWinControl::SetVertScrollBar(const TControlScrollBarValue& Value)
{
	Detail::TScrollingAccess::Write(*this, 2, Value);
}

TScrollBox::TScrollBox(TConstructionKey Key)
	: TScrollingWinControl(Key, TNativeKind::Panel, TConstructionModes::RuntimeAndDesign, true)
{
	Detail::TScrollingAccess::State(*this)->Border = TBorderStyle::Single;
	SetBackgroundColor(TParentColor{});
	SetGeometry(TChildGeometry{ { 0, 0 }, 185, 41 });
}

TBorderStyle TScrollBox::GetBorderStyle() const
{
	GetContext().CheckThread();
	return Detail::TScrollingAccess::State(*this)->Border;
}

void TScrollBox::SetBorderStyle(TBorderStyle Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Value != TBorderStyle::None && Value != TBorderStyle::Single)
		throw std::out_of_range("Invalid scroll box border style.");
	if (Value == GetBorderStyle())
		return;
	auto Write = Detail::TScrollingAccess::PrepareWrite(*this, Detail::TScrollingAccess::State(*this)->Configuration, Value);
	if (!Write->IsCurrent())
		throw std::logic_error("The scrolling edit was superseded.");
	Detail::TAccessiblePublicationBatch Accessibility(GetContext());
	Write->Publish();
	Write->Complete();
}

const TClassIdentity& TScrollingWinControl::StaticIdentity()
{
	static const TClassIdentity Identity("TScrollingWinControl", &TWinControl::StaticIdentity(),
		[]
		{
			auto Traits = TWinControl::StaticIdentity().GetTraits();
			Traits.Visual = { true, true, false, false, false };
			return Traits;
		}());
	return Identity;
}

const TClassDescriptor& TScrollingWinControl::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		const auto Bar = StockPropertyPresentation(TStockPropertyPresentation::ScrollBar);
		const std::array Properties{
			MakeProperty<TScrollingWinControl, bool, &TScrollingWinControl::GetAutoScroll, &TScrollingWinControl::SetAutoScroll>("AutoScroll",
				nullptr, TPropertyRole::PersistentValue, nullptr,
				L"Show native scroll bars when visible content exceeds the client. Scrolling preserves authored geometry; turning it on clears both ranges.")
				.WithCategory(TPropertyCategory::Layout),
			MakeProperty<TScrollingWinControl, TControlScrollBarValue, &TScrollingWinControl::GetHorzScrollBar,
				&TScrollingWinControl::SetHorzScrollBar>("HorzScrollBar", nullptr, TPropertyRole::PersistentValue, nullptr,
				L"Horizontal axis: line increment, reveal margin, explicit range, thumb tracking and visibility.")
				.WithCategory(TPropertyCategory::Behavior)
				.WithPresentation(Bar),
			MakeProperty<TScrollingWinControl, TControlScrollBarValue, &TScrollingWinControl::GetVertScrollBar,
				&TScrollingWinControl::SetVertScrollBar>("VertScrollBar", nullptr, TPropertyRole::PersistentValue, nullptr,
				L"Vertical axis: line increment, reveal margin, explicit range, thumb tracking and visibility.")
				.WithCategory(TPropertyCategory::Behavior)
				.WithPresentation(Bar)
		};
		const std::array<TPropertyAssignment, 3> Defaults{ { { "AutoScroll", false }, { "HorzScrollBar", TControlScrollBarValue{} },
			{ "VertScrollBar", TControlScrollBarValue{} } } };
		const std::array Groups{ TPropertyGroupDescriptor(
			"Scrolling", Detail::ScrollingMembers, Detail::ValidateScrolling,
			+[](TComponent& C, std::span<const TPropertyValue> V)
			{
				auto W = Detail::TScrollingAccess::PrepareConfiguration(C, {}, V);
				if (!W->IsCurrent())
					throw std::logic_error("The scrolling edit was superseded.");
				W->Publish();
				W->Complete();
			},
			+[](TComponent& C)
			{
				(void)Detail::DescriptorReceiver<TScrollingWinControl>(C);
			},
			Detail::CoupleScrolling, TPropertyGroupLoadPhase::Ordinary, Detail::TScrollingAccess::PrepareConfiguration) };
		return TClassDescriptor(StaticIdentity(), &TWinControl::StaticClass(), std::vector(Properties.begin(), Properties.end()), {},
			TClassConstruction::Abstract, std::vector(Defaults.begin(), Defaults.end()), std::vector(Groups.begin(), Groups.end()),
			TVisualCapabilities{ true, true, false });
	}();
	return Type;
}

const TClassIdentity& TScrollingWinControl::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassIdentity& TScrollBox::StaticIdentity()
{
	static const TClassIdentity Identity("TScrollBox", &TScrollingWinControl::StaticIdentity(),
		[]
		{
			auto Traits = TScrollingWinControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Layout = { 63, true, true, true, false };
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 185, 41 };
			Traits.InputEvents |= Dcl::Detail::InputClick | Dcl::Detail::InputDoubleClick | Dcl::Detail::InputMouseDown | Dcl::Detail::InputMouseUp |
				Dcl::Detail::InputMouseMove | Dcl::Detail::InputMouseEnter | Dcl::Detail::InputMouseLeave | Dcl::Detail::InputEnter |
				Dcl::Detail::InputExit;
			return Traits;
		}());
	return Identity;
}

const TClassDescriptor& TScrollBox::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		const std::array Choices{ TPropertyChoice{ std::int64_t{ 0 }, L"None" }, TPropertyChoice{ std::int64_t{ 1 }, L"Single" } };
		const std::array OwnProperties{ TPropertyDescriptor(
			"BorderStyle", TValueKind::Integer,
			+[](const TComponent& C) -> TPropertyValue
			{
				return static_cast<std::int64_t>(Detail::DescriptorReceiver<TScrollBox>(C).GetBorderStyle());
			},
			+[](TComponent& C, const TPropertyValue& V)
			{
				Detail::DescriptorReceiver<TScrollBox>(C).SetBorderStyle(static_cast<TBorderStyle>(std::get<std::int64_t>(V)));
			},
			nullptr, TPropertyRole::PersistentValue,
			+[](const TPropertyValue& V)
			{
				const auto Value = std::get<std::int64_t>(V);
				if (Value < 0 || Value > 1)
					throw std::out_of_range("Invalid scroll box border style.");
			},
			nullptr,
			+[](TComponent& C)
			{
				(void)Detail::DescriptorReceiver<TScrollBox>(C);
			},
			L"Native client frame around the scrolling viewport.", Choices, TReferenceLoadPhase::References, nullptr,
			Detail::TScrollingAccess::PrepareBorder)
				.WithCategory(TPropertyCategory::Appearance) };
		const std::array<TPropertyAssignment, 3> OwnDefaults{ { { "AutoScroll", true }, { "BorderStyle", std::int64_t{ 1 } },
			{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 185, 41 } } } } };
		auto Colors = Detail::ParentBackgroundMetadata(ColorDefaults_);
		for (const auto& Property : Detail::WithLayoutProperties<63>(OwnProperties))
			Colors.Properties.push_back(Property);
		const auto Defaults = Detail::WithLayoutDefaults<63>(OwnDefaults);
		Colors.Defaults.insert(Colors.Defaults.end(), Defaults.begin(), Defaults.end());
		return TClassDescriptor(StaticIdentity(), &TScrollingWinControl::StaticClass(), std::move(Colors.Properties),
			Detail::ControlInputEvents<TScrollBox,
				Detail::InputClick | Detail::InputDoubleClick | Detail::InputMouseDown | Detail::InputMouseUp | Detail::InputMouseMove |
					Detail::InputMouseEnter | Detail::InputMouseLeave | Detail::InputEnter | Detail::InputExit>(),
			TClassConstruction::Concrete, std::move(Colors.Defaults), std::move(Colors.Groups), TVisualCapabilities{ true, true, false }, nullptr,
			nullptr, nullptr, {}, Detail::OrdinaryLayout);
	}();
	return Type;
}

const TClassIdentity& TScrollBox::GetClassIdentity() const
{
	return StaticIdentity();
}

std::optional<TContentColorDefaults> TScrollBox::GetContentColorDefaults() const
{
	return ColorDefaults_;
}

bool TScrollBox::EraseNativeContentBackground(HDC Dc)
{
	return Detail::TNativeContentAccess::FillBackground(*this, Dc);
}

void TCompiledFormWrites::Scrolling(
	TScrollingWinControl& Control, bool AutoScroll, const TControlScrollBarValue& HorzScrollBar, const TControlScrollBarValue& VertScrollBar)
{
	using namespace Detail;
	const std::array<TPropertyValue, 3> Values{ AutoScroll, HorzScrollBar, VertScrollBar };
	auto Write = TScrollingAccess::PrepareConfiguration(Control, {}, Values);
	if (!Write->IsCurrent())
		throw std::logic_error("Compiled group was superseded.");
	Write->Publish();
	Write->Complete();
}
