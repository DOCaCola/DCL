// A paint order. The wall color comes from a color box, the woodwork from a color list of the shop's own colors and the
// stencil frieze from a color grid, where the left button picks the dots and the right button the ground. A lookup combo
// box picks the finish from a small table, a check combo box what else gets painted, and a popup memo holds notes for the
// painter. Each control shows its value as text below it.
class TFinishes final : public TLookupSource
{
public:
	struct TFinish
	{
		std::wstring_view Code, Name;
		int Sheen, PriceCents;
	};

	static constexpr std::array<TFinish, 5> Rows{ { { L"MAT", L"Matt", 2, 2490 }, { L"EGG", L"Eggshell", 12, 2850 }, { L"SAT", L"Satin", 30, 3190 },
		{ L"SEM", L"Semi-gloss", 55, 3450 }, { L"GLO", L"Gloss", 85, 3790 } } };

	TListColumnCollection GetColumns() const override
	{
		return TListColumnCollection(std::array{ TListViewColumn{ L"Finish", 100 }, TListViewColumn{ L"Code", 50 }, TListViewColumn{ L"Sheen", 60 },
			TListViewColumn{ L"Per litre", 80 } });
	}

	int GetRowCount() const override
	{
		return static_cast<int>(Rows.size());
	}

	// The key is the code, which the face shows when ListFieldIndex selects the Code column.
	std::wstring GetKey(int row) const override
	{
		return std::wstring(Rows[row].Code);
	}

	std::wstring GetText(int row, int column) const override
	{
		const auto& finish = Rows[row];
		switch (column)
		{
			case 0:
				return std::wstring(finish.Name);
			case 1:
				return std::wstring(finish.Code);
			case 2:
				return std::format(L"{}%", finish.Sheen);
			default:
				return std::format(L"\u20AC{}.{:02}", finish.PriceCents / 100, finish.PriceCents % 100);
		}
	}
};

class TPickersPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_Pickers::Fields FormFields;

	void ConfigureExample() override
	{
		Demo<TLookupComboBox>("Finish").SetSource(finishes);
		ShowResults();
	}

	// System colors follow the color mode, so a wall in Window color turns dark with the Gallery.
	void Handle_OptionClick(TComponent& sender)
	{
		const bool system = OptionChecked();
		Demo<TColorBox>("Wall").SystemColors = system;
		Log(sender, L"OnClick", system ? L"Wall colors include the system colors" : L"No system colors on the wall");
	}

	// ShowCustomColor adds a "Custom…" entry at the top, which opens the color dialog.
	void Handle_CustomColorsClick(TComponent& sender)
	{
		const bool custom = static_cast<TCheckBox&>(sender).Checked;
		Demo<TColorBox>("Wall").ShowCustomColor = custom;
		Log(sender, L"OnClick", custom ? L"Custom colors offered" : L"Named colors only");
	}

	void Handle_ExtendedColorsClick(TComponent& sender)
	{
		const bool extended = static_cast<TCheckBox&>(sender).Checked;
		Demo<TColorBox>("Wall").ExtendedColors = extended;
		Log(sender, L"OnClick", extended ? L"Wall colors include money green, sky blue, cream and medium gray" : L"Sixteen standard wall colors");
	}

	// The woodwork list stores the shop's colors in CustomColors. Standard colors add the sixteen named ones before them.
	void Handle_StandardTrimClick(TComponent& sender)
	{
		const bool standard = static_cast<TCheckBox&>(sender).Checked;
		Demo<TColorListBox>("Trim").StandardColors = standard;
		Log(sender, L"OnClick", standard ? L"Woodwork in the shop's and the standard colors" : L"Woodwork in the shop's colors");
	}

	void Handle_OneRowClick(TComponent& sender)
	{
		const bool oneRow = static_cast<TCheckBox&>(sender).Checked;
		Demo<TColorGrid>("Stencil").GridOrdering = oneRow ? TGridOrdering::SixteenByOne : TGridOrdering::EightByTwo;
		Log(sender, L"OnClick", oneRow ? L"Palette in one row of sixteen" : L"Palette in two rows of eight");
	}

	// ListFieldIndex picks the column the face shows. The key stays the same.
	void Handle_FinishCodesClick(TComponent& sender)
	{
		auto& finish = Demo<TLookupComboBox>("Finish");
		finish.ListFieldIndex = static_cast<TCheckBox&>(sender).Checked ? 1 : 0;
		Log(sender, L"OnClick", std::format(L"Key {} shown as {}", finish.KeyValue, finish.Text));
	}

	// Each change shows the control's value below it and logs the same text.
	void Handle_WallChanged(TComponent& sender)
	{
		Log(sender, L"OnChange", ShowResult("WallResult", WallText()));
	}

	void Handle_TrimChanged(TComponent& sender)
	{
		Log(sender, L"OnChange", ShowResult("TrimResult", TrimText()));
	}

	// A left click sets ForegroundIndex, a right click BackgroundIndex. F and B do the same from the keyboard.
	void Handle_StencilChanged(TComponent& sender)
	{
		Log(sender, L"OnChange", ShowResult("StencilResult", StencilText()));
	}

	void Handle_FinishChanged(TComponent& sender)
	{
		ShowEstimate();
		Log(sender, L"OnChange", ShowResult("FinishResult", FinishText()));
	}

	void Handle_ExtrasChanged(TComponent& sender)
	{
		ShowEstimate();
		Log(sender, L"OnChange", ShowResult("ExtrasResult", ExtrasText()));
	}

	void Handle_NotesChanged(TComponent& sender)
	{
		Log(sender, L"OnChange", ShowResult("NotesResult", NotesText()));
	}

protected:
	static constexpr int Door = 0, WindowFrame = 1, Skirting = 2, Cornice = 3, SecondCoat = 4;
	// The room has 36 square metres of wall, and a litre covers 12 of them per coat. Woodwork takes one small tin a part.
	static constexpr int WallArea = 36, Coverage = 12, TinCents = 1490;
	// The color grid shows the sixteen colors of the default palette in this order.
	static constexpr std::array<std::wstring_view, 16> PaletteNames{ L"black", L"maroon", L"green", L"olive", L"navy", L"purple", L"teal", L"silver",
		L"gray", L"red", L"lime", L"yellow", L"blue", L"fuchsia", L"aqua", L"white" };
	std::shared_ptr<TFinishes> finishes = std::make_shared<TFinishes>();

	std::wstring ShowResult(const char* label, std::wstring text)
	{
		Demo<TLabel>(label).Caption = text;
		return text;
	}

	void ShowResults()
	{
		ShowResult("WallResult", WallText());
		ShowResult("TrimResult", TrimText());
		ShowResult("StencilResult", StencilText());
		ShowResult("FinishResult", FinishText());
		ShowResult("ExtrasResult", ExtrasText());
		ShowResult("NotesResult", NotesText());
		ShowEstimate();
	}

	std::wstring WallText()
	{
		return L"Wall: " + Describe(Demo<TColorBox>("Wall"));
	}

	std::wstring TrimText()
	{
		return L"Woodwork: " + Describe(Demo<TColorListBox>("Trim"));
	}

	std::wstring StencilText()
	{
		const auto& stencil = Demo<TColorGrid>("Stencil");
		return std::format(L"Frieze: {} dots on {}", PaletteNames[stencil.ForegroundIndex], PaletteNames[stencil.BackgroundIndex]);
	}

	std::wstring FinishText()
	{
		const auto& finish = Finish();
		return std::format(L"Finish: {} ({}), {}% sheen, \u20AC{}.{:02} per litre", finish.Name, finish.Code, finish.Sheen, finish.PriceCents / 100,
			finish.PriceCents % 100);
	}

	// The face of the check combo box summarizes the checked items.
	std::wstring ExtrasText()
	{
		const std::wstring summary = Demo<TCheckComboBox>("Extras").Text;
		return L"Paint also: " + (summary.empty() ? std::wstring(L"nothing") : summary);
	}

	std::wstring NotesText()
	{
		std::wstring text = L"Notes:";
		std::wistringstream memo(Demo<TPopupMemoEdit>("Notes").Text);
		const wchar_t* separator = L" ";
		for (std::wstring line; std::getline(memo, line);)
		{
			if (line.ends_with(L'\r'))
				line.pop_back();
			if (line.empty())
				continue;
			text += separator + line;
			separator = L" / ";
		}
		return text;
	}

	bool Paints(int part)
	{
		const auto checked = Demo<TCheckComboBox>("Extras").CheckedIndices;
		const auto values = checked.GetValues();
		return std::ranges::find(values, static_cast<std::size_t>(part)) != values.end();
	}

	const TFinishes::TFinish& Finish()
	{
		return TFinishes::Rows[finishes->FindKey(Demo<TLookupComboBox>("Finish").KeyValue)];
	}

	// For example "Sage (#A3B18A)". A system color has no fixed value and shows its name only. With ShowCustomColor the
	// first entry is the custom color.
	static std::wstring Describe(TCustomColorList& list)
	{
		const auto selected = list.Selected;
		std::wstring name = L"Custom color";
		for (std::size_t index = list.ShowCustomColor ? 1 : 0; index < list.GetColorCount(); ++index)
		{
			if (list.GetColor(index) == selected)
				name = list.GetColorName(index);
		}
		if (const auto* rgb = std::get_if<TRgbColor>(&selected))
			return std::format(L"{} (#{:02X}{:02X}{:02X})", name, rgb->Red, rgb->Green, rgb->Blue);
		return name;
	}

	void ShowEstimate()
	{
		const int coats = Paints(SecondCoat) ? 2 : 1;
		const int litres = (WallArea * coats + Coverage - 1) / Coverage;
		const int tins = Paints(Door) + Paints(WindowFrame) + Paints(Skirting) + Paints(Cornice);
		const int cents = litres * Finish().PriceCents + tins * TinCents;
		Demo<TLabel>("Estimate").Caption =
			std::format(L"Estimate: {} litres, {} woodwork tins, \u20AC{}.{:02}", litres, tins, cents / 100, cents % 100);
	}
};
