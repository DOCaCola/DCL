namespace Detail
{
	struct TSampleAccess
	{
		struct TColorParts;
		struct TSpinParts;

		static int Integer(const TPropertyValue& V)
		{
			return CheckedIntegerCast<int>(std::get<std::int64_t>(V));
		}

		struct TFocusWrite final : TPreparedPropertyWrite
		{
			TComponentRef<TSpinButton> Owner;
			TComponentRef<TWinControl> Old, New;

			TFocusWrite(TSpinButton& B, const TPropertyValue& V)
				: Owner(B)
				, Old(B.FocusControl_)
			{
				const auto Ref = std::get<TComponentRef<TComponent>>(V);
				if (Ref)
				{
					auto& C = DescriptorReceiver<TWinControl>(*Ref.Get());
					B.CheckRelationship(C);
					New = TComponentRef<TWinControl>(C);
				}
			}

			bool IsCurrent() const override
			{
				return Owner && Owner.Get()->FocusControl_.GetIdentity() == Old.GetIdentity() && (!New.GetIdentity() || New);
			}

			void Publish() noexcept override
			{
				Owner.Get()->FocusControl_ = New;
			}

			void Complete() override
			{
			}
		};

		static std::unique_ptr<TPreparedPropertyWrite> PrepareFocus(TComponent& B, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
		{
			return std::make_unique<TFocusWrite>(DescriptorReceiver<TSpinButton>(B), V.front());
		}

		static void CheckPicture(const TPropertyValue& V)
		{
			if (std::get<TImageCollection>(V).GetCount() > 1)
				throw std::invalid_argument("A spin glyph accepts at most one image.");
		}

		static void DateCheck(std::span<const TPropertyValue> V)
		{
			const TCivilDate D(Integer(V[0]), Integer(V[1]), Integer(V[2]));
			if (std::get<bool>(V[3]) && D != TCivilDate(2000, 1, 1))
				throw std::invalid_argument("Automatic calendar date conflicts with explicit date parts.");
		}

		static void DatePatch(std::span<const TPropertyValue>, std::span<TPropertyValue> V, std::span<const std::string_view> Keys)
		{
			const bool Mode = std::ranges::find(Keys, "UseCurrentDate") != Keys.end();
			if (Mode && std::get<bool>(V[3]))
			{
				V[0] = std::int64_t{ 2000 };
				V[1] = std::int64_t{ 1 };
				V[2] = std::int64_t{ 1 };
				return;
			}
			if (!Mode)
				V[3] = false;
			if (std::ranges::find(Keys, "Day") == Keys.end() && Integer(V[1]) >= 1 && Integer(V[1]) <= 12)
				V[2] = std::int64_t{ Calendar::InMonth(Integer(V[0]), Integer(V[1]), Integer(V[2])).GetDay() };
		}

		struct TDateWrite final : TPreparedPropertyWrite
		{
			TComponentRef<TCalendar> Owner;
			TCivilDate Before, Next;
			bool OldMode, Mode;

			TDateWrite(TCalendar& C, std::span<const TPropertyValue> V)
				: Owner(C)
				, Before(C.Date_)
				, Next(std::get<bool>(V[3]) ? LocalCivilSeed(C.GetMode()).GetDate() : TCivilDate(Integer(V[0]), Integer(V[1]), Integer(V[2])))
				, OldMode(C.Current_)
				, Mode(std::get<bool>(V[3]))
			{
			}

			bool IsCurrent() const override
			{
				return Owner && Owner.Get()->Date_ == Before && Owner.Get()->Current_ == OldMode;
			}

			void Publish() noexcept override
			{
				Owner.Get()->Date_ = Next;
				Owner.Get()->Current_ = Mode;
			}

			void Complete() override
			{
				if (Owner)
					Owner.Get()->Refresh();
			}
		};

		static TCivilDate StoredDate(const TCalendar& C)
		{
			return C.Current_ ? TCivilDate(2000, 1, 1) : C.Date_;
		}

		template<int I>
		static TPropertyDescriptor DatePart(const char* Name)
		{
			return TPropertyDescriptor{
				Name, TValueKind::Integer,
				[](const TComponent& O) -> TPropertyValue
				{
					const auto D = StoredDate(DescriptorReceiver<TCalendar>(O));
					return std::int64_t{ I == 0 ? D.GetYear() : I == 1 ? D.GetMonth() : D.GetDay() };
				},
				[](TComponent& O, const TPropertyValue& V)
				{
					auto& C = DescriptorReceiver<TCalendar>(O);
					if constexpr (I == 0)
						C.SetYear(Integer(V));
					else if constexpr (I == 1)
						C.SetMonth(Integer(V));
					else
						C.SetDay(Integer(V));
				},
				nullptr, TPropertyRole::PersistentValue, nullptr, nullptr,
				[](TComponent& O)
				{
					(void)DescriptorReceiver<TCalendar>(O);
				}
			}.WithCompiledRead("Dcl::TCompiledFormReads::Calendar" + std::string(Name));
		}
	};

	// The sixteen color cells in grid order. The selected cell is the foreground color.
	struct TSampleAccess::TColorParts
	{
		static constexpr TAccessibleRole Role = TAccessibleRole::Table;
		static constexpr bool Focusable = true;

		static int Rows(const TColorGrid& G)
		{
			return 1 << static_cast<int>(G.GridOrdering_);
		}

		static int Columns(const TColorGrid& G)
		{
			return 16 / Rows(G);
		}

		static std::uint64_t Revision(const TColorGrid& G)
		{
			return static_cast<std::uint64_t>(G.GridOrdering_);
		}

		static RECT Bounds(const TColorGrid& G, int Row, int Col)
		{
			return ColorGridCell(ModernBounds(G), G.GridOrdering_, Row * Columns(G) + Col);
		}

		static std::optional<TGridCoord> Hit(const TColorGrid& G, TPixelPoint Point)
		{
			return HitGridPart<TColorParts>(G, Point);
		}

		static void AddPatterns(const TColorGrid& C, bool Part, TAccessiblePatternSet& Patterns)
		{
			if (!Part)
			{
				Patterns.Add(TAccessiblePattern::Grid);
				Patterns.Add(TAccessiblePattern::Selection);
			}
			else
			{
				Patterns.Add(TAccessiblePattern::GridItem);
				if (C.GetMode() == TCreationMode::Runtime)
					Patterns.Add(TAccessiblePattern::SelectionItem);
			}
		}

		static void ReadRoot(TColorGrid& G, TAccessibleSnapshot& S)
		{
			S.Grid = TAccessibleGrid{ Rows(G), Columns(G) };
			S.SelectionPolicy = { false, false };
		}

		static void ReadPart(TColorGrid& G, int Row, int Col, TAccessibleSnapshot& S)
		{
			constexpr std::array<const wchar_t*, 16> Names{ L"Black", L"Maroon", L"Green", L"Olive", L"Navy", L"Purple", L"Teal", L"Gray", L"Silver",
				L"Red", L"Lime", L"Yellow", L"Blue", L"Fuchsia", L"Aqua", L"White" };
			const int Index = Row * Columns(G) + Col;
			const bool Foreground = G.ForegroundEnabled_ && G.ForegroundIndex_ == Index;
			const bool Background = G.BackgroundEnabled_ && G.BackgroundIndex_ == Index;
			S.Role = TAccessibleRole::DataItem;
			S.Name = Names[Index];
			S.GridItem = TAccessibleGridItem{ { TComponentRef<TColorGrid>(G), 0 }, Row, Col, 1, 1 };
			S.Enabled = S.Enabled && (G.ForegroundEnabled_ || G.ClickEnablesColor_);
			S.Selected = Foreground;
			if (Foreground)
				S.Description = L"Foreground";
			if (Foreground && Background)
				S.Description += L", ";
			if (Background)
				S.Description += L"Background";
		}

		static void Execute(TColorGrid& G, int Row, int Col, TAccessibleOperation Operation)
		{
			if (Operation != TAccessibleOperation::Select)
				throw std::logic_error("A color cell supports only select.");
			G.Selection_ = Row * Columns(G) + Col;
			G.Choose(true);
		}
	};

	// The up and down halves of a spin button in one column.
	struct TSampleAccess::TSpinParts
	{
		static constexpr TAccessibleRole Role = TAccessibleRole::Spinner;
		static constexpr bool Focusable = true;

		static int Rows(const TSpinButton&)
		{
			return 2;
		}

		static int Columns(const TSpinButton&)
		{
			return 1;
		}

		static std::uint64_t Revision(const TSpinButton&)
		{
			return 0;
		}

		static RECT Bounds(const TSpinButton& B, int Row, int)
		{
			const auto Box = ModernBounds(B);
			const int Middle = Box.bottom / 2;
			if (Row == 0)
				return { Box.left, Box.top, Box.right, Middle };
			return { Box.left, Middle, Box.right, Box.bottom };
		}

		static std::optional<TGridCoord> Hit(const TSpinButton& B, TPixelPoint Point)
		{
			return HitGridPart<TSpinParts>(B, Point);
		}

		static void AddPatterns(const TSpinButton& C, bool Part, TAccessiblePatternSet& Patterns)
		{
			if (Part && C.GetMode() == TCreationMode::Runtime)
				Patterns.Add(TAccessiblePattern::Invoke);
		}

		static void ReadRoot(TSpinButton&, TAccessibleSnapshot&)
		{
		}

		static void ReadPart(TSpinButton&, int Row, int, TAccessibleSnapshot& S)
		{
			S.Role = TAccessibleRole::Button;
			S.Name = Row == 0 ? L"Up" : L"Down";
		}

		static void Execute(TSpinButton& B, int Row, int, TAccessibleOperation Operation)
		{
			if (Operation != TAccessibleOperation::Invoke)
				throw std::logic_error("A spin button part supports only invoke.");
			B.ClickDirection(Row == 0 ? 1 : -1);
		}
	};
} // namespace Detail

std::unique_ptr<TAccessiblePeer> TColorGrid::CreateAccessibilityPeer()
{
	return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TGridPartPeer<TColorGrid, Detail::TSampleAccess::TColorParts>>(*this);
}

std::unique_ptr<TAccessiblePeer> TSpinButton::CreateAccessibilityPeer()
{
	return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TGridPartPeer<TSpinButton, Detail::TSampleAccess::TSpinParts>>(*this);
}

void TSpinButton::SetFocusControl(TComponentRef<TWinControl> C)
{
	CheckMutable();
	if (C.GetIdentity())
	{
		if (!C)
			throw std::invalid_argument("Expired focus control.");
		CheckRelationship(*C.Get());
	}
	FocusControl_ = C;
}
