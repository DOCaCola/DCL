namespace Detail
{
	std::wstring JoinRichLines(const TStringList& Lines)
	{
		std::wstring Text;
		bool First = true;
		for (const auto& Line : Lines.GetValues())
		{
			TControl::ValidateCaption(Line);
			if (Line.find_first_of(L"\r\n") != Line.npos)
				throw std::invalid_argument("A rich edit line cannot contain a line break.");
			if (!First)
				Text += L'\r';
			First = false;
			Text += Line;
		}
		if (Text.size() > static_cast<std::size_t>(LONG_MAX))
			throw std::length_error("Rich edit text exceeds the native length range.");
		return Text;
	}

	TStringList SplitRichLines(std::wstring_view Text)
	{
		std::vector<std::wstring_view> Lines;
		if (!Text.empty())
		{
			std::size_t Start = 0;
			for (;;)
			{
				const auto End = Text.find_first_of(L"\r\n", Start);
				Lines.push_back(Text.substr(Start, End - Start));
				if (End == Text.npos)
					break;
				Start = End + 1;
				if (Text[End] == L'\r' && Start < Text.size() && Text[Start] == L'\n')
					++Start;
			}
		}
		return TStringList(Lines);
	}

	std::size_t RichTextLength(HWND Window)
	{
		GETTEXTLENGTHEX Length{ GTL_NUMCHARS | GTL_PRECISE, 1200 };
		const auto Count = SendMessageW(Window, EM_GETTEXTLENGTHEX, reinterpret_cast<WPARAM>(&Length), 0);
		if (Count < 0 || Count >= UINT_MAX / sizeof(wchar_t))
			throw std::length_error("Invalid native rich edit length.");
		return static_cast<std::size_t>(Count);
	}

	std::wstring ReadRichText(HWND Window, std::size_t Count)
	{
		std::wstring Text(Count + 1, wchar_t{});
		GETTEXTEX Request{ static_cast<DWORD>(Text.size() * sizeof(wchar_t)), GT_DEFAULT, 1200 };
		const auto Copied = SendMessageW(Window, EM_GETTEXTEX, reinterpret_cast<WPARAM>(&Request), reinterpret_cast<LPARAM>(Text.data()));
		Text.resize(static_cast<std::size_t>(Copied));
		return Text;
	}

	struct TRichTextInput
	{
		std::span<const std::byte> Bytes;

		static DWORD CALLBACK Read(DWORD_PTR Cookie, LPBYTE Buffer, LONG Capacity, LONG* Copied)
		{
			auto& Input = *reinterpret_cast<TRichTextInput*>(Cookie);
			*Copied = static_cast<LONG>((std::min)(Input.Bytes.size(), static_cast<std::size_t>(Capacity)));
			if (*Copied)
			{
				std::memcpy(Buffer, Input.Bytes.data(), *Copied);
				Input.Bytes = Input.Bytes.subspan(*Copied);
			}
			return 0;
		}
	};

	struct TTextControlAccess
	{
		template<auto Member>
		struct TWrite;

		struct TUpdating
		{
			explicit TUpdating(TRichEdit& C)
				: Flag(C.Updating_)
				, Previous(std::exchange(Flag, true))
			{
			}

			~TUpdating()
			{
				Flag = Previous;
			}

			bool& Flag;
			bool Previous;
		};

		static DWORD Style(const TRichEdit& C)
		{
			// Keep native text dragging unless the editor itself receives application drops.
			DWORD Bits = ES_MULTILINE | ES_WANTRETURN | ES_AUTOVSCROLL;
			if (C.GetAllowDrop())
				Bits |= ES_NOOLEDRAGDROP;
			if (!C.WordWrap_)
				Bits |= ES_AUTOHSCROLL;
			if (C.ReadOnly_)
				Bits |= ES_READONLY;
			if (C.ScrollBars_ == TScrollBars::Vertical || C.ScrollBars_ == TScrollBars::Both)
				Bits |= WS_VSCROLL;
			if (!C.WordWrap_ && (C.ScrollBars_ == TScrollBars::Horizontal || C.ScrollBars_ == TScrollBars::Both))
				Bits |= WS_HSCROLL;
			return Bits;
		}

		static void Layout(TRichEdit& C)
		{
			const auto Window = C.GetHandle();
			SendMessageW(Window, EM_SETTARGETDEVICE, 0, C.WordWrap_ ? 0 : 1);
			const auto Bits = Style(C);
			SendMessageW(Window, EM_SHOWSCROLLBAR, SB_HORZ, (Bits & WS_HSCROLL) != 0);
			SendMessageW(Window, EM_SHOWSCROLLBAR, SB_VERT, (Bits & WS_VSCROLL) != 0);
		}

		static void Limit(TRichEdit& C)
		{
			SendMessageW(C.GetHandle(), EM_EXLIMITTEXT, 0, C.MaxLength_ ? C.MaxLength_ : LONG_MAX);
		}

		static void Text(TRichEdit& C)
		{
			TUpdating Hold(C);
			const auto Text = JoinRichLines(C.Lines_);
			C.TextLength_ = Text.size();
			TRichTextInput Input{ std::as_bytes(std::span(Text)) };
			EDITSTREAM Stream{ reinterpret_cast<DWORD_PTR>(&Input), 0, TRichTextInput::Read };
			SendMessageW(C.GetHandle(), EM_STREAMIN, SF_TEXT | SF_UNICODE, reinterpret_cast<LPARAM>(&Stream));
			if (Stream.dwError)
				throw std::system_error(Stream.dwError, std::system_category(), "Set rich edit lines");
			CHARRANGE Range{};
			SendMessageW(C.GetHandle(), EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&Range));
			C.Selection_ = { static_cast<std::size_t>(Range.cpMin), static_cast<std::size_t>(Range.cpMax) };
		}

		static void ApplySelection(TRichEdit& C, TTextSelection Value)
		{
			CHARRANGE Range{ static_cast<LONG>(Value.Start), static_cast<LONG>(Value.End) };
			SendMessageW(C.GetHandle(), EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&Range));
			C.Selection_ = C.GetSelection();
		}

		static void LinkDetection(TRichEdit& C)
		{
			const auto Window = C.GetHandle();
			if (SendMessageW(Window, EM_AUTOURLDETECT, C.DetectUrls_, 0))
				throw std::runtime_error("Set rich edit URL detection.");
			if (C.DetectUrls_ || !GetWindowTextLengthW(Window))
				return;

			// Stopping detection leaves earlier CFE_LINK effects behind. Clear only that effect,
			// without adding a formatting operation to the document's undo history.
			TUpdating Hold(C);
			Microsoft::WRL::ComPtr<IUnknown> Editor;
			Microsoft::WRL::ComPtr<ITextDocument> Document;
			if (!SendMessageW(Window, EM_GETOLEINTERFACE, 0, reinterpret_cast<LPARAM>(Editor.GetAddressOf())) || FAILED(Editor.As(&Document)) ||
				FAILED(Document->Undo(tomSuspend, nullptr)))
				throw std::runtime_error("Suspend rich edit undo for URL detection.");
			const auto Modified = SendMessageW(Window, EM_GETMODIFY, 0, 0);
			CHARFORMAT2W Format{ sizeof(Format) };
			Format.dwMask = CFM_LINK;
			const auto Cleared = SendMessageW(Window, EM_SETCHARFORMAT, SCF_ALL, reinterpret_cast<LPARAM>(&Format));
			SendMessageW(Window, EM_SETMODIFY, Modified, 0);
			if (FAILED(Document->Undo(tomResume, nullptr)) || !Cleared)
				throw std::runtime_error("Clear rich edit URL detection.");
		}

		static void Mode(TRichEdit& C)
		{
			TUpdating Hold(C);
			(void)C.GetLines();
			const auto Selection = C.Selection_;
			const auto Window = C.GetHandle();
			SetWindowTextW(Window, L"");
			if (SendMessageW(Window, EM_SETTEXTMODE, C.PlainText_ ? TM_PLAINTEXT : TM_RICHTEXT, 0))
				throw std::runtime_error("Set rich edit text mode.");
			LinkDetection(C);
			Text(C);
			ApplySelection(C, Selection);
		}

		static void Created(TLinkLabel& Label)
		{
			++Label.LinkRevision_;
		}

		static void Retain(TRichEdit& C)
		{
			(void)C.GetLines();
			C.Selection_ = C.GetSelection();
			if (!C.PlainText_ && C.GetMode() == TCreationMode::Runtime)
			{
				std::ostringstream Stream;
				C.SaveToStream(Stream);
				C.SavedRtf_ = std::move(Stream).str();
			}
		}

		static void Created(TRichEdit& C)
		{
			TUpdating Hold(C);
			Limit(C);
			Mode(C);
			if (!C.SavedRtf_.empty() && !C.PlainText_)
			{
				const auto Selection = C.Selection_;
				std::istringstream Stream(std::move(C.SavedRtf_));
				C.LoadFromStream(Stream);
				ApplySelection(C, Selection);
			}
			Layout(C);
			SendMessageW(C.GetHandle(), EM_SETEVENTMASK, 0, ENM_CHANGE | ENM_SELCHANGE | ENM_LINK);
		}
	};
} // namespace Detail

TLinkLabel::TLinkLabel(TConstructionKey Key)
	: TWinControl(Key, TNativeKind::LinkLabel, TConstructionModes::RuntimeAndDesign)
	, LinkClick_(*this)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 140, 24 });
	SetCaption(L"<a>Link</a>");
	SetBackgroundColor(TParentColor{});
}

std::optional<TContentColorDefaults> TLinkLabel::GetContentColorDefaults() const
{
	return TContentColorDefaults{};
}

TEvent<const std::wstring&, TSysLinkType>& TLinkLabel::GetOnLinkClick() noexcept
{
	return LinkClick_;
}

void TLinkLabel::ApplyCaption(const std::wstring& Text)
{
	TWinControl::ApplyCaption(Text);
	++LinkRevision_;
	if (GetHandle() && Detail::DarkModeEnabled())
		Detail::SetLinkAppearance(GetHandle(), true);
	if (GetHandle())
		Detail::TAccessibilityAccess::Changed(*this, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Structure } });
}

void TLinkLabel::ActivateLink(int Index)
{
	TDispatchScope Scope(GetContext());
	LITEM Item{};
	Item.mask = LIF_ITEMINDEX | LIF_ITEMID | LIF_URL | LIF_STATE;
	Item.stateMask = LIS_ENABLED;
	Item.iLink = Index;
	if (!GetHandle() || !SendMessageW(GetHandle(), LM_GETITEM, 0, reinterpret_cast<LPARAM>(&Item)) || !(Item.state & LIS_ENABLED))
		return;
	const bool HasId = Item.szID[0] != 0;
	const std::wstring Target = HasId ? Item.szID : Item.szUrl;
	Detail::ApplicationCallback(
		[&]
		{
			LinkClick_.Invoke(Target, HasId ? TSysLinkType::ID : TSysLinkType::URL);
		});
}

TRichEdit::TRichEdit(TConstructionKey Key)
	: TWinControl(Key, TNativeKind::RichEdit, TConstructionModes::RuntimeAndDesign)
	, Change_(*this)
	, SelectionChange_(*this)
	, LinkClick_(*this)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 220, 100 });
}

const wchar_t* TRichEdit::NativeCreationText() const
{
	return L"";
}

const TStringList& TRichEdit::GetLines() const
{
	GetContext().CheckThread();
	if (LinesDirty_)
	{
		Lines_ = Detail::SplitRichLines(Detail::ReadRichText(GetHandle(), TextLength_));
		LinesDirty_ = false;
	}
	return Lines_;
}

void TRichEdit::SetLines(const TStringList& Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (GetLines() == Value)
		return;
	(void)Detail::JoinRichLines(Value);
	SavedRtf_.clear();
	Lines_ = Value;
	Selection_ = {};
	if (GetHandle())
		Detail::TTextControlAccess::Text(*this);
	Detail::TAccessibilityAccess::Changed(*this, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Properties } });
	if (IsApplicationReady())
		Detail::ApplicationCallback(
			[&]
			{
				Change_.Invoke();
			});
}

TTextSelection TRichEdit::GetSelection() const
{
	GetContext().CheckThread();
	if (!GetHandle())
		return Selection_;
	CHARRANGE Range{};
	SendMessageW(GetHandle(), EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&Range));
	return { static_cast<std::size_t>(Range.cpMin), static_cast<std::size_t>(Range.cpMax) };
}

void TRichEdit::SetSelection(TTextSelection Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Value.Start > Value.End || Value.End > (GetHandle() ? TextLength_ : Detail::JoinRichLines(Lines_).size()))
		throw std::out_of_range("Selection is outside the rich edit text.");
	Selection_ = Value;
	if (GetHandle())
		Detail::TTextControlAccess::ApplySelection(*this, Value);
}

TEvent<>& TRichEdit::GetOnChange() noexcept
{
	return Change_;
}

TEvent<>& TRichEdit::GetOnSelectionChange() noexcept
{
	return SelectionChange_;
}

namespace Detail
{

} // namespace Detail

TEvent<const TRichEditLink&>& TRichEdit::GetOnLinkClick() noexcept
{
	return LinkClick_;
}

bool TRichEdit::GetDetectUrls() const
{
	GetContext().CheckThread();
	return DetectUrls_;
}

void TRichEdit::SetDetectUrls(bool Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Value == DetectUrls_)
		return;
	DetectUrls_ = Value;
	if (HandleAllocated())
		Detail::TTextControlAccess::LinkDetection(*this);
}

bool TRichEdit::GetReadOnly() const
{
	GetContext().CheckThread();
	return ReadOnly_;
}

void TRichEdit::SetReadOnly(bool Value)
{
	CheckMutable();
	if (ReadOnly_ == Value)
		return;
	ReadOnly_ = Value;
	if (GetHandle())
		SendMessageW(GetHandle(), EM_SETREADONLY, Value, 0);
	Detail::TAccessibilityAccess::Changed(*this, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Properties } });
}

bool TRichEdit::GetWordWrap() const
{
	GetContext().CheckThread();
	return WordWrap_;
}

void TRichEdit::SetWordWrap(bool Value)
{
	CheckMutable();
	if (WordWrap_ == Value)
		return;
	WordWrap_ = Value;
	if (GetHandle())
		Detail::TTextControlAccess::Layout(*this);
}

TScrollBars TRichEdit::GetScrollBars() const
{
	GetContext().CheckThread();
	return ScrollBars_;
}

void TRichEdit::SetScrollBars(TScrollBars Value)
{
	CheckMutable();
	if (Value < TScrollBars::None || Value > TScrollBars::Both)
		throw std::invalid_argument("Unknown scroll bar selection.");
	if (ScrollBars_ == Value)
		return;
	ScrollBars_ = Value;
	if (GetHandle())
		Detail::TTextControlAccess::Layout(*this);
}

int TRichEdit::GetMaxLength() const
{
	GetContext().CheckThread();
	return MaxLength_;
}

void TRichEdit::SetMaxLength(int Value)
{
	CheckMutable();
	if (Value < 0)
		throw std::out_of_range("MaxLength must be nonnegative.");
	if (MaxLength_ == Value)
		return;
	MaxLength_ = Value;
	if (GetHandle())
		Detail::TTextControlAccess::Limit(*this);
}

bool TRichEdit::GetPlainText() const
{
	GetContext().CheckThread();
	return PlainText_;
}

void TRichEdit::SetPlainText(bool Value)
{
	CheckMutable();
	if (PlainText_ == Value)
		return;
	SavedRtf_.clear();
	PlainText_ = Value;
	if (GetHandle())
		Detail::TTextControlAccess::Mode(*this);
}

bool TLinkLabel::ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_NOTIFY)
	{
		const auto& Link = *reinterpret_cast<const NMLINK*>(LParam);
		if ((Link.hdr.code == NM_CLICK || Link.hdr.code == NM_RETURN) && NativeNotificationsEnabled())
		{
			if (GetEnabled() && Detail::TFormAccess::Input(*this))
				ActivateLink(Link.item.iLink);
			Result = 0;
			return true;
		}
	}

	return TWinControl::ReflectedMessage(Message, WParam, LParam, Result);
}

bool TRichEdit::NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	// Replacing text can notify even if its contents did not change. Preserve the previous
	// value for comparison when a replacement follows edits nobody has read yet.
	if (LinesDirty_ && !Updating_)
	{
		const bool ReplaceSelection = Selection_.Start != Selection_.End && (Message == WM_CHAR || Message == EM_REPLACESEL || Message == WM_PASTE);
		if (ReplaceSelection || Message == WM_SETTEXT || Message == EM_SETTEXTEX || Message == EM_STREAMIN || Message == WM_UNDO ||
			Message == EM_UNDO || Message == EM_REDO)
		{
			(void)GetLines();
		}
	}
	return TWinControl::NativeMessage(Message, WParam, LParam, Result);
}

bool TRichEdit::ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (NativeNotificationsEnabled() && !Updating_)
	{
		Result = 0;
		if (Message == WM_COMMAND && HIWORD(WParam) == EN_CHANGE)
		{
			const auto Length = Detail::RichTextLength(GetHandle());
			if (Length == TextLength_ && !LinesDirty_)
			{
				auto Next = Detail::SplitRichLines(Detail::ReadRichText(GetHandle(), Length));
				if (Next == Lines_)
					return true;
				Lines_ = std::move(Next);
			}
			else
			{
				TextLength_ = Length;
				LinesDirty_ = true;
			}
			Selection_ = GetSelection();
			Detail::TAccessibilityAccess::Changed(*this, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Properties } });
			Detail::ApplicationCallback(
				[&]
				{
					Change_.Invoke();
				});
			return true;
		}
		if (Message == WM_NOTIFY && reinterpret_cast<const NMHDR*>(LParam)->code == EN_LINK)
		{
			const auto& Link = *reinterpret_cast<const ENLINK*>(LParam);
			if (!DetectUrls_ || (Link.msg != WM_LBUTTONUP && Link.msg != WM_RBUTTONUP))
				return true;
			const auto [Start, End] = Link.chrg;
			if (Start < 0 || End <= Start || static_cast<std::size_t>(End) > TextLength_)
				return true;
			TRichEditLink Click{ std::wstring(static_cast<std::size_t>(End - Start) + 1, L'\0'),
				{ static_cast<std::size_t>(Start), static_cast<std::size_t>(End) },
				Link.msg == WM_LBUTTONUP ? TMouseButton::Left : TMouseButton::Right };
			TEXTRANGEW Range{ Link.chrg, Click.Text.data() };
			const auto Count = SendMessageW(GetHandle(), EM_GETTEXTRANGE, 0, reinterpret_cast<LPARAM>(&Range));
			if (Count > 0)
			{
				Click.Text.resize(static_cast<std::size_t>(Count));
				Detail::ApplicationCallback(
					[&]
					{
						LinkClick_.Invoke(Click);
					});
			}
			return true;
		}
		if (Message == WM_NOTIFY && reinterpret_cast<const NMHDR*>(LParam)->code == EN_SELCHANGE)
		{
			Selection_ = GetSelection();
			Detail::ApplicationCallback(
				[&]
				{
					SelectionChange_.Invoke();
				});
			return true;
		}
	}
	return TWinControl::ReflectedMessage(Message, WParam, LParam, Result);
}
