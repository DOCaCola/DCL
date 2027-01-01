class TToolbarsPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_Toolbars::Fields FormFields;

	void ConfigureExample() override
	{
		using G = Dcl::Detail::TCommandGlyph;
		sampleText = Demo<TTextEdit>("Draft").GetEditText();
		AddCommands(Demo<TToolBar>("Bands.DocumentTools"), "DocumentImages",
			{ { G::New, L"New",
				  [](TTextEdit& draft)
				  {
					  draft.SetCaption(L"");
				  } },
				{ G::Open, L"Open",
					[this](TTextEdit& draft)
					{
						draft.SetCaption(sampleText);
					} },
				{ G::Save, L"Save", Send(EM_SETMODIFY) } });
		AddCommands(Demo<TToolBar>("Tray.Commands"), "CommandImages",
			{ { G::Cut, L"Cut", Send(WM_CUT) }, { G::Copy, L"Copy", Send(WM_COPY) }, { G::Paste, L"Paste", Send(WM_PASTE) },
				{ G::Delete, L"Delete", Send(WM_CLEAR) } });
		AddCommands(Demo<TToolBar>("Tray.History"), "HistoryImages", { { G::Undo, L"Undo", Send(EM_UNDO) } });
		// A toolbar aligned to a side stacks its buttons vertically, one per row.
		AddCommands(Demo<TToolBar>("LineTools"), "LineImages",
			{ { G::Indent, L"Indent line",
				  ChangeLine(
					  [](std::vector<std::wstring>& lines, std::size_t line)
					  {
						  lines[line].insert(0, L"\t");
						  return line;
					  }) },
				{ G::Outdent, L"Outdent line",
					ChangeLine(
						[](std::vector<std::wstring>& lines, std::size_t line)
						{
							if (lines[line].starts_with(L'\t'))
								lines[line].erase(0, 1);
							return line;
						}) },
				{ G::MoveUp, L"Move line up",
					ChangeLine(
						[](std::vector<std::wstring>& lines, std::size_t line)
						{
							if (line == 0)
								return line;
							std::swap(lines[line], lines[line - 1]);
							return line - 1;
						}) },
				{ G::MoveDown, L"Move line down",
					ChangeLine(
						[](std::vector<std::wstring>& lines, std::size_t line)
						{
							if (line + 1 == lines.size())
								return line;
							std::swap(lines[line], lines[line + 1]);
							return line + 1;
						}) } });
	}

	void Handle_OptionClick(TComponent& sender)
	{
		const bool enabled = OptionChecked();
		const auto style = enabled ? TBarDrawingStyle::Flat : TBarDrawingStyle::Normal;
		Demo<TToolBar>("Bands.DocumentTools").SetDrawingStyle(style);
		Demo<TToolBar>("Tray.Commands").SetDrawingStyle(style);
		Demo<TToolBar>("Tray.History").SetDrawingStyle(style);
		Demo<TControlBar>("Tray").DrawingStyle = style;
		Log(sender, L"OnClick", enabled ? L"Flat drawing style on" : L"Flat drawing style off");
	}

	// A band narrower than its toolbar shows a chevron. Its menu lists the buttons that do not fit and runs their commands.
	void Handle_ShowChevronClick(TComponent& sender)
	{
		const bool shown = static_cast<TCheckBox&>(sender).Checked;
		Demo<TCoolBar>("Bands").ShowChevron = shown;
		Log(sender, L"OnClick", shown ? L"Clipped buttons are offered by the chevron" : L"Clipped buttons stay hidden");
	}

	// Left and Right both keep the bar vertical. The margin keeps a gap toward the draft on either side.
	void Handle_LinesOnRightClick(TComponent& sender)
	{
		const bool right = static_cast<TCheckBox&>(sender).Checked;
		auto& lineTools = Demo<TToolBar>("LineTools");
		lineTools.Align = right ? TAlign::Right : TAlign::Left;
		lineTools.Margins = right ? TInsets{ 6, 6, 0, 0 } : TInsets{ 0, 6, 6, 0 };
		Log(sender, L"OnClick", right ? L"Line tools on the right of the draft" : L"Line tools on the left of the draft");
	}

	// The Find band selects the next match after the current selection and wraps to the start of the draft.
	void Handle_FindInvoked(TComponent& sender)
	{
		const auto pattern = static_cast<TSearchBox&>(sender).GetEditText();
		auto& draft = Demo<TTextEdit>("Draft");
		const auto text = draft.GetEditText();
		DWORD selectionEnd = 0;
		SendMessageW(draft.GetHandle(), EM_GETSEL, 0, reinterpret_cast<LPARAM>(&selectionEnd));
		auto found = text.find(pattern, selectionEnd);
		if (found == std::wstring::npos)
			found = text.find(pattern);
		if (pattern.empty() || found == std::wstring::npos)
		{
			Log(sender, L"OnInvokeSearch", std::format(L"\"{}\" not found", pattern));
			return;
		}
		SetFocus(draft.GetHandle());
		SendMessageW(draft.GetHandle(), EM_SETSEL, found, found + pattern.size());
		SendMessageW(draft.GetHandle(), EM_SCROLLCARET, 0, 0);
		Log(sender, L"OnInvokeSearch", std::format(L"\"{}\" found at character {}", pattern, found + 1));
	}

private:
	struct TCommand
	{
		Dcl::Detail::TCommandGlyph Glyph;
		const wchar_t* Caption;
		std::function<void(TTextEdit&)> Run;
	};

	static std::function<void(TTextEdit&)> Send(UINT message)
	{
		return [message](TTextEdit& draft)
		{
			SendMessageW(draft.GetHandle(), message, 0, 0);
		};
	}

	// Splits the draft into lines, lets the change edit them and puts the caret at the start of the line it returns.
	static std::function<void(TTextEdit&)> ChangeLine(std::function<std::size_t(std::vector<std::wstring>&, std::size_t)> change)
	{
		return [change](TTextEdit& draft)
		{
			const auto text = draft.GetEditText();
			std::vector<std::wstring> lines;
			for (std::size_t start = 0;;)
			{
				const auto end = text.find(L"\r\n", start);
				lines.push_back(text.substr(start, end - start));
				if (end == std::wstring::npos)
					break;
				start = end + 2;
			}
			DWORD caret = 0;
			SendMessageW(draft.GetHandle(), EM_GETSEL, reinterpret_cast<WPARAM>(&caret), 0);
			const auto line = static_cast<std::size_t>(std::count(text.begin(), text.begin() + caret, L'\n'));
			const auto target = change(lines, line);
			std::wstring updated;
			std::size_t targetStart = 0;
			for (std::size_t index = 0; index < lines.size(); ++index)
			{
				if (index > 0)
					updated += L"\r\n";
				if (index == target)
					targetStart = updated.size();
				updated += lines[index];
			}
			draft.SetCaption(updated);
			SendMessageW(draft.GetHandle(), EM_SETSEL, targetStart, targetStart);
		};
	}

	std::wstring sampleText;

	void AddCommands(TToolBar& bar, std::string_view images, std::initializer_list<TCommand> commands)
	{
		std::vector<Dcl::Detail::TCommandGlyph> glyphs;
		for (const auto& command : commands)
			glyphs.push_back(command.Glyph);
		bar.SetImages(TComponentRef<TImageList>(Dcl::Detail::CreateCommandImages(*this, images, glyphs)));
		int index = 0;
		for (const auto& command : commands)
		{
			auto& item = bar.AddItem(TToolBarButtonStyle::Push);
			item.SetLocalCaption(command.Caption);
			item.SetLocalImageIndex(index++);
			item.SetLocalHint(command.Caption);
			item.GetOnClick().BindRuntime(*this,
				[this, command](TComponent& s)
				{
					auto& draft = Demo<TTextEdit>("Draft");
					command.Run(draft);
					const auto text = std::format(L"{}: the draft has {} characters", command.Caption, draft.GetEditText().size());
					Demo<TLabel>("Footer.Result").Caption = text;
					Log(s, L"OnClick", text);
				});
		}
	}
};
