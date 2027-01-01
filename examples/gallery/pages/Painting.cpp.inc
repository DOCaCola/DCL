class TPaintingPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_Painting::Fields FormFields;

	void Handle_OptionClick(TComponent& sender)
	{
		cross = OptionChecked();
		Demo<TPaintBox>("Canvas").Invalidate();
		Log(sender, L"OnClick", cross ? L"Show crosshairs on" : L"Show crosshairs off");
	}

	void Handle_ChangeInkClick(TComponent& s)
	{
		inkSet = (inkSet + 1) % inkSets.size();
		Demo<TLabel>("InkBar.Ink").Caption = inkSets[inkSet].Name;
		Demo<TPaintBox>("Canvas").Invalidate();
		Log(s, L"OnClick", inkSets[inkSet].Name);
	}

	void Handle_Paint(TComponent&, TPaintEventArgs& e)
	{
		auto& c = e.Canvas;
		const auto bounds = c.GetBounds();
		const auto& inks = inkSets[inkSet].Colors;
		const TPenValue none{ TRgbColor{}, 0, TPenStyle::Clear };
		const TPenValue mark{ TRgbColor{ 0x1A, 0x1A, 0x1A }, 1 };
		c.Rectangle(bounds, none, TBrushValue{ TSystemColor::ControlFace });

		const int height = std::min(bounds.Height - 16, 360);
		const int width = std::min(bounds.Width - 16, height * 3 / 2);
		const TLogicalBounds sheet{ bounds.Left + (bounds.Width - width) / 2, bounds.Top + (bounds.Height - height) / 2, width, height };
		c.Rectangle({ sheet.Left + 3, sheet.Top + 3, sheet.Width, sheet.Height }, none, TBrushValue{ TSystemColor::GrayText });
		c.Rectangle(sheet, TPenValue{ TSystemColor::GrayText, 1 }, TBrushValue{ TRgbColor{ 255, 255, 255 } });

		const int bleed = 24;
		const TLogicalBounds trim{ sheet.Left + bleed, sheet.Top + bleed, sheet.Width - 2 * bleed, sheet.Height - 2 * bleed };
		const int right = trim.Left + trim.Width, bottom = trim.Top + trim.Height;
		for (const auto [x, y, dx, dy] : { std::array{ trim.Left, trim.Top, -1, -1 }, std::array{ right, trim.Top, 1, -1 },
				 std::array{ trim.Left, bottom, -1, 1 }, std::array{ right, bottom, 1, 1 } })
		{
			c.Line({ x + dx * 4, y }, { x + dx * 16, y }, mark);
			c.Line({ x, y + dy * 4 }, { x, y + dy * 16 }, mark);
		}
		for (const int x : { sheet.Left + bleed / 2, sheet.Left + sheet.Width - bleed / 2 })
		{
			const int y = trim.Top + trim.Height / 2;
			c.Ellipse({ x - 6, y - 6, 13, 13 }, mark, TBrushValue{ TRgbColor{}, TBrushStyle::Clear });
			c.Line({ x - 9, y }, { x + 10, y }, mark);
			c.Line({ x, y - 9 }, { x, y + 10 }, mark);
		}
		for (std::size_t i = 0; i < 8; ++i)
		{
			const auto color = i < 4 ? inks[i] : Tint(inks[i - 4]);
			c.Rectangle({ trim.Left + static_cast<int>(i) * 14, bottom + 7, 12, 10 }, none, TBrushValue{ color });
		}

		const auto& ink = inks[3];
		c.Text({ trim.Left + 12, trim.Top + 8, trim.Width - 24, 26 }, L"Autumn field guide", TExplicitFont{ L"Segoe UI", 14 * 64, 600 }, ink);
		c.Text({ trim.Left + 12, trim.Top + 34, trim.Width - 24, 16 }, L"Chapter 3  ·  The beech forest", TExplicitFont{ L"Segoe UI", 8 * 64, 400 },
			inks[1]);
		const int column = (trim.Width - 36) / 2;
		const TLogicalBounds picture{ trim.Left + 12, trim.Top + 56, column, trim.Height - 68 };
		c.Rectangle(picture, none, TBrushValue{ Tint(inks[0]) });
		c.Ellipse({ picture.Left + picture.Width - 44, picture.Top + 10, 28, 28 }, none, TBrushValue{ inks[2] });
		c.Rectangle({ picture.Left, picture.Top + picture.Height * 2 / 3, picture.Width, picture.Height - picture.Height * 2 / 3 }, none,
			TBrushValue{ inks[0] });
		const int text = picture.Left + column + 12;
		for (int line = 0; trim.Top + 60 + line * 12 < bottom - 12; ++line)
		{
			const int length = line % 5 == 4 ? column / 2 : column - (line * 13) % 24;
			c.Rectangle({ text, trim.Top + 60 + line * 12, length, 5 }, none, TBrushValue{ TRgbColor{ 0xC8, 0xCC, 0xD4 } });
		}
		if (cross)
		{
			const TPenValue guide{ inks[1], 1, TPenStyle::Dash };
			c.Line({ sheet.Left, trim.Top + trim.Height / 2 }, { sheet.Left + sheet.Width, trim.Top + trim.Height / 2 }, guide);
			c.Line({ trim.Left + trim.Width / 2, sheet.Top }, { trim.Left + trim.Width / 2, sheet.Top + sheet.Height }, guide);
		}
	}

protected:
	struct TInkSet
	{
		const wchar_t* Name;
		std::array<TRgbColor, 4> Colors;
	};

	static constexpr std::array inkSets{ TInkSet{ L"Process colours: cyan, magenta, yellow and black",
											 { { { 0, 160, 227 }, { 228, 0, 124 }, { 255, 221, 0 }, { 26, 26, 26 } } } },
		TInkSet{ L"Spot colours: teal, coral, saffron and slate", { { { 42, 157, 143 }, { 231, 111, 81 }, { 233, 196, 106 }, { 38, 70, 83 } } } },
		TInkSet{ L"Duotone: indigo and copper", { { { 63, 72, 140 }, { 196, 113, 62 }, { 232, 190, 150 }, { 34, 36, 64 } } } } };
	std::size_t inkSet = 0;
	bool cross = false;

	static TRgbColor Tint(TRgbColor color)
	{
		const auto lighten = [](std::uint8_t value)
		{
			return static_cast<std::uint8_t>(value + (255 - value) * 3 / 5);
		};
		return { lighten(color.Red), lighten(color.Green), lighten(color.Blue) };
	}
};
