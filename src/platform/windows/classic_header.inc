namespace Detail
{
	struct TClassicHeaderAccess
	{
		// Client bounds of a section; the last section extends to the right edge.
		static RECT SectionBounds(const THeader& H, int Index)
		{
			const auto Area = ModernBounds(H);
			const auto Dpi = H.GetWindowDpi()->GetValue();
			int Left = 0;
			for (int I = 0; I < Index; ++I)
				Left += MulDiv(H.Widths_[I], Dpi, 96);
			const bool Last = Index + 1 == static_cast<int>(H.Sections_.GetCount());
			const int Right = Last ? Area.right : Left + MulDiv(H.Widths_[Index], Dpi, 96);
			return { Left, 0, Right, Area.bottom };
		}

		// Sections exposed as header items in one row.
		struct TSectionParts
		{
			static constexpr TAccessibleRole Role = TAccessibleRole::Header;
			static constexpr bool Focusable = false;

			static int Rows(const THeader&)
			{
				return 1;
			}

			static int Columns(const THeader& H)
			{
				return static_cast<int>(H.Sections_.GetCount());
			}

			static std::uint64_t Revision(const THeader& H)
			{
				return H.Sections_.GetCount();
			}

			static RECT Bounds(const THeader& H, int, int Col)
			{
				return SectionBounds(H, Col);
			}

			static std::optional<TGridCoord> Hit(const THeader& H, TPixelPoint Point)
			{
				return HitGridPart<TSectionParts>(H, Point);
			}

			static void AddPatterns(const THeader&, bool, TAccessiblePatternSet&)
			{
			}

			static void ReadRoot(const THeader&, TAccessibleSnapshot&)
			{
			}

			static void ReadPart(const THeader& H, int, int Col, TAccessibleSnapshot& S)
			{
				S.Role = TAccessibleRole::HeaderItem;
				S.Name = std::wstring(H.Sections_.GetItem(Col));
			}

			static void Execute(THeader&, int, int, TAccessibleOperation)
			{
				throw std::logic_error("A header section has no operation.");
			}
		};

		static TStringList Encode(const THeader& H)
		{
			std::vector<std::wstring> Text;
			for (int N : H.Widths_)
				Text.push_back(N == 75 ? std::wstring{} : std::to_wstring(N));
			while (!Text.empty() && Text.back().empty())
				Text.pop_back();
			return TStringList(std::vector<std::wstring_view>(Text.begin(), Text.end()));
		}

		static std::vector<int> Decode(const TStringList& S, std::size_t Count)
		{
			if (S.GetCount() > Count)
				throw std::invalid_argument("SectionWidths exceeds the section count.");
			std::vector<int> Widths(Count, 75);
			for (std::size_t I = 0; I < S.GetCount(); ++I)
			{
				auto Text = S.GetItem(I);
				if (Text.empty())
					continue;
				int N = 0;
				for (auto Ch : Text)
				{
					if (Ch < L'0' || Ch > L'9' || N > 3276)
						throw std::invalid_argument("Invalid section width.");
					N = N * 10 + Ch - L'0';
				}
				ModernInteger<1, 32767>(std::int64_t{ N });
				Widths[I] = N;
			}
			return Widths;
		}

		static TPropertyDescriptor WidthProperty()
		{
			return TPropertyDescriptor(
				"SectionWidths", TValueKind::Utf16StringList,
				[](const TComponent& O) -> TPropertyValue
				{
					return Encode(DescriptorReceiver<THeader>(O));
				},
				[](TComponent& O, const TPropertyValue& V)
				{
					auto& H = DescriptorReceiver<THeader>(O);
					H.Widths_ = Decode(std::get<TStringList>(V), H.Sections_.GetCount());
					H.Refresh();
				},
				nullptr, TPropertyRole::PersistentValue, nullptr, nullptr,
				[](TComponent& O)
				{
					(void)DescriptorReceiver<THeader>(O);
				},
				L"Section widths in logical pixels. An empty entry uses the default width.")
				.WithCompiledRead("Dcl::TCompiledFormReads::SectionWidths")
				.WithCategory(TPropertyCategory::Data)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::StringList));
		}

		struct TWrite final : TPreparedPropertyWrite
		{
			TComponentRef<THeader> Header;
			TStringList Sections, Before;
			std::vector<int> Widths, BeforeWidths;

			TWrite(THeader& H, std::span<const TPropertyValue> V)
				: Header(H)
				, Sections(std::get<TStringList>(V[0]))
				, Before(H.Sections_)
				, Widths(Decode(std::get<TStringList>(V[1]), Sections.GetCount()))
				, BeforeWidths(H.Widths_)
			{
			}

			bool IsCurrent() const override
			{
				return Header && Header.Get()->Sections_ == Before && Header.Get()->Widths_ == BeforeWidths;
			}

			void Publish() noexcept override
			{
				std::swap(Header.Get()->Sections_, Sections);
				Header.Get()->Widths_.swap(Widths);
			}

			void Complete() override
			{
				if (Header)
					Header.Get()->Refresh();
			}
		};

		static TPropertyGroupDescriptor Group()
		{
			return { "HeaderLayout", std::array<std::string_view, 2>{ "Sections", "SectionWidths" },
				[](std::span<const TPropertyValue> V)
				{
					(void)Decode(std::get<TStringList>(V[1]), std::get<TStringList>(V[0]).GetCount());
				},
				[](TComponent& O, std::span<const TPropertyValue> V)
				{
					TWrite Write(DescriptorReceiver<THeader>(O), V);
					Write.Publish();
					Write.Complete();
				},
				[](TComponent& O)
				{
					(void)DescriptorReceiver<THeader>(O);
				},
				[](std::span<const TPropertyValue>, std::span<TPropertyValue> V, std::span<const std::string_view> Keys)
				{
					if (std::ranges::find(Keys, "SectionWidths") != Keys.end())
						return;
					const auto Count = std::get<TStringList>(V[0]).GetCount();
					auto& W = std::get<TStringList>(V[1]);
					if (W.GetCount() > Count)
					{
						const auto Values = W.GetValues().first(Count);
						W = TStringList(std::vector<std::wstring_view>(Values.begin(), Values.end()));
					}
				},
				TPropertyGroupLoadPhase::Ordinary,
				[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					return std::make_unique<TWrite>(DescriptorReceiver<THeader>(O), V);
				} };
		}
	};
} // namespace Detail

THeader::THeader(TConstructionKey Key)
	: TCustomControl(Key)
	, OnSizing_(*this)
	, OnSized_(*this)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 250, 25 });
}

const TClassIdentity& THeader::StaticIdentity()
{
	static const TClassIdentity Id("THeader", &TCustomControl::StaticIdentity(),
		[]
		{
			auto Traits = TCustomControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Visual = { true, false, false, false, false };
			Traits.Layout = { 63, true, true, true, false };
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 250, 25 };
			return Traits;
		}());
	return Id;
}

const TClassIdentity& THeader::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& THeader::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = THeader;
		using A = Detail::TModernControlAccess;
		const auto& Layout = GetCustomControlLayoutMetadata();
		auto Props = Layout.Properties;
		Props.push_back(A::Property<C, &C::Sections_, &C::SetSections>("Sections", L"Section captions in display order.", nullptr, {}));
		Props.push_back(A::Property<C, &C::AllowResize_, &C::SetAllowResize>("AllowResize", L"Allow dragging section dividers.", nullptr, {}));
		Props.push_back(Detail::TClassicHeaderAccess::WidthProperty());
		auto Defs = Layout.Defaults;
		Defs.emplace_back("SectionWidths", TStringList{});
		Defs.emplace_back("Sections", TStringList{});
		Defs.emplace_back("AllowResize", true);
		Defs.emplace_back("Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 250, 25 } });
		return TClassDescriptor(StaticIdentity(), &TCustomControl::StaticClass(), std::move(Props),
			{ MakeEvent<C, &C::GetOnSizing>("OnSizing", L"While a section divider moves.").WithCategory(TPropertyCategory::Layout),
				MakeEvent<C, &C::GetOnSized>("OnSized", L"When a section drag finishes.").WithCategory(TPropertyCategory::Layout) },
			TClassConstruction::Concrete, std::move(Defs), { Detail::TClassicHeaderAccess::Group() }, TVisualCapabilities{ true, false, false },
			nullptr, nullptr, nullptr, std::array<std::string_view, 1>{ "Caption" }, Layout.Capabilities);
	}();
	return Type;
}

TStringList THeader::GetSections() const
{
	GetContext().CheckThread();
	return Sections_;
}

void THeader::SetSections(const TStringList& Value)
{
	CheckMutable();
	Sections_ = Value;
	Refresh();
}

bool THeader::GetAllowResize() const
{
	GetContext().CheckThread();
	return AllowResize_;
}

void THeader::SetAllowResize(bool Value)
{
	CheckMutable();
	AllowResize_ = Value;
	Refresh();
}

void THeader::Refresh()
{
	if (!AllowResize_ || Resizing_ >= static_cast<int>(Sections_.GetCount()) - 1)
		CancelInteraction();
	Widths_.resize(Sections_.GetCount(), 75);
	if (HandleAllocated())
		Invalidate();
	Detail::TAccessibilityAccess::Changed(*this, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Structure } });
}

int THeader::GetSectionWidth(int Index) const
{
	GetContext().CheckThread();
	const int Width = Widths_.at(Index);
	if (Index + 1 != static_cast<int>(Widths_.size()) || !HandleAllocated())
		return Width;
	auto Remaining = PixelsToLogical(TPixelSize{ ModernBounds(*this).right, 0 }, *GetWindowDpi()).Width;
	for (int I = 0; I < Index; ++I)
		Remaining = std::max(0, Remaining - Widths_[I]);
	return Remaining;
}

void THeader::SetSectionWidth(int Index, int Width)
{
	CheckMutable();
	Detail::ModernInteger<1, 32767>(std::int64_t{ Width });
	Widths_.at(Index) = Width;
	if (HandleAllocated())
		Invalidate();
}

void THeader::Paint(HDC Dc, const RECT&)
{
	const auto Area = ModernBounds(*this);
	HTHEME Theme = ::Dcl::Detail::OpenColorTheme(GetHandle(), L"HEADER");
	for (int I = 0; I < static_cast<int>(Sections_.GetCount()); ++I)
	{
		auto Box = Detail::TClassicHeaderAccess::SectionBounds(*this, I);
		if (Box.left >= Area.right)
			break;
		if (Theme)
			DrawThemeBackground(Theme, Dc, HP_HEADERITEM, HIS_NORMAL, &Box, nullptr);
		else
			DrawEdge(Dc, &Box, EDGE_RAISED, BF_RECT | BF_MIDDLE);
		Box.left += 3;
		const auto Text = Sections_.GetItem(I);
		DrawTextW(Dc, Text.data(), static_cast<int>(Text.size()), &Box, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
	}
	if (Theme)
		CloseThemeData(Theme);
}

std::unique_ptr<TAccessiblePeer> THeader::CreateAccessibilityPeer()
{
	return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TGridPartPeer<THeader, Detail::TClassicHeaderAccess::TSectionParts>>(*this);
}

void THeader::CancelInteraction()
{
	if (Resizing_ < 0)
		return;
	Resizing_ = -1;
	if (GetCapture() == GetHandle())
		ReleaseCapture();
}

bool THeader::Input(const TCustomInput& V)
{
	if (!AllowResize_ || !IsApplicationReady())
		return false;
	const auto Dpi = *GetWindowDpi();
	const int X = PixelsToLogical(TPixelSize{ std::max(0, V.ClientPosition.X), 0 }, Dpi).Width;
	if (V.Kind == TCustomInputKind::PointerDown && V.Button == TPointerButton::Left)
	{
		int Edge = 0;
		for (int I = 0; I + 1 < static_cast<int>(Widths_.size()); ++I)
		{
			Edge += Widths_[I];
			if (std::abs(X - Edge) <= 4)
			{
				Resizing_ = I;
				StartX_ = X;
				StartWidth_ = Widths_[I];
				Detail::CaptureGesture(GetHandle());
				return true;
			}
			if (Edge > X + 4)
				break;
		}
	}
	if (Resizing_ >= 0 && (V.Kind == TCustomInputKind::PointerMove || V.Kind == TCustomInputKind::PointerUp))
	{
		const int Index = Resizing_;
		const int Width = std::clamp(StartWidth_ + X - StartX_, 1, 32767);
		SetSectionWidth(Index, Width);
		const bool End = V.Kind == TCustomInputKind::PointerUp;
		if (End)
			CancelInteraction();
		const THeaderSectionArgs A{ Index, Width, Index, End ? THeaderTrackState::End : THeaderTrackState::Move };
		(End ? OnSized_ : OnSizing_).Invoke(A);
		return true;
	}
	return false;
}

void TCompiledFormWrites::HeaderLayout(THeader& Control, const TStringList& Sections, const TStringList& SectionWidths)
{
	using namespace Detail;
	const std::array<TPropertyValue, 2> Values{ Sections, SectionWidths };
	TClassicHeaderAccess::TWrite Write(Control, Values);
	Write.Publish();
	Write.Complete();
}

TStringList TCompiledFormReads::SectionWidths(const THeader& C)
{
	return Detail::TClassicHeaderAccess::Encode(C);
}
