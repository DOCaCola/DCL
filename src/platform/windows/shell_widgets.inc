// Private widget coordinators share the native session and association machinery.
namespace Detail
{
	void ValidateEditLimit(std::size_t Value)
	{
		if (Value > INT_MAX)
			throw std::out_of_range("Edit typing limit must be between 0 and INT_MAX UTF-16 units.");
	}

	// A single-line EDIT reports at most INT_MAX - 1 for EM_GETLIMITTEXT.
	LRESULT ExpectedEditLimit(std::size_t Maximum, bool Multiline) noexcept
	{
		if (!Maximum)
			return Multiline ? static_cast<LRESULT>(UINT_MAX) : INT_MAX - 1;
		return !Multiline && Maximum == INT_MAX ? INT_MAX - 1 : static_cast<LRESULT>(Maximum);
	}

	void ValidateEditCase(std::int64_t Value)
	{
		if (Value < 0 || Value > 2)
			throw std::out_of_range("Invalid CharCase.");
	}

	void SetEditCase(HWND Window, TEditCharCase Value)
	{
		const auto Style = GetWindowLongPtrW(Window, GWL_STYLE);
		auto Next = Style & ~(ES_LOWERCASE | ES_UPPERCASE);
		if (Value == TEditCharCase::UpperCase)
			Next |= ES_UPPERCASE;
		else if (Value == TEditCharCase::LowerCase)
			Next |= ES_LOWERCASE;
		if (Style != Next)
			SetWindowLongPtrW(Window, GWL_STYLE, Next);
	}

	// The native casing styles also convert WM_SETTEXT. A model projection must preserve the exact stored text or draft.
	BOOL WriteEditText(HWND Window, const wchar_t* Text)
	{
		const auto Case = GetWindowLongPtrW(Window, GWL_STYLE) & (ES_UPPERCASE | ES_LOWERCASE);
		if (!Case)
			return SetWindowTextW(Window, Text);
		SetEditCase(Window, TEditCharCase::Normal);
		const auto Written = SetWindowTextW(Window, Text);
		SetEditCase(Window, Case == ES_UPPERCASE ? TEditCharCase::UpperCase : TEditCharCase::LowerCase);
		return Written;
	}

	struct TButtonView;

	namespace
	{
		struct TWidgetMutation;
	}

	struct TWidgetState : TCommandViewConsumer
	{
		TWinControl* CommandControl() const noexcept override;
		bool UsesAction(TComponentId) const override;
		bool RelatedCommands(const std::shared_ptr<TFormCommands>&) const override;
		void ValidateActionList(const std::shared_ptr<TFormCommands>&, TActionList*) const override;
		void ValidateActionValue(TAction&, int, bool, std::span<const TComponentRef<TAction>>) const override;
		TCommandViewValues CommandValues() const override;
		const char* PreparationFailure() const noexcept override;
		void ReserveCommand(const TPreparedCommandInvalidation&) override;
		void PrepareCommandRetirement(const TPreparedCommandInvalidation&) override;
		void InvalidateCommand(const TPreparedCommandInvalidation&, bool) override;
		bool HasCommandProjection(const std::shared_ptr<TFormCommands>&) const override;
		void ProjectCommand(const std::shared_ptr<TFormCommands>&, TCommandViewProjection) override;
		void RetireCommandProjection(const TPreparedCommandInvalidation* Plan = nullptr) noexcept override;
		std::shared_ptr<TActionConsumerLink> ActionLink;
		TComponentRef<TWinControl> Self;
		std::wstring Draft = L"";
		TTextSelection Selection;
		HWND Editor = nullptr, Popup = nullptr, Header = nullptr;
		std::shared_ptr<const std::vector<HWND>> NestedInputWindows;
		TStringList Items;
		TIndexSet ListSelection;
		std::vector<TAccessiblePartId> ItemParts;
		std::optional<std::size_t> Selected;
		std::uint64_t Generation = 0, InputMeaning = 0;
		unsigned Suppression = 0, EditDepth = 0;
		wchar_t PasswordChar = 0;
		std::size_t MaxLength = 32767;
		bool Multiline = false, Composing = false, Limited = false, SkipSelectionCapture = false;
		bool ListSource = false, ButtonSource = false, SeparateInputMeaning = false, ButtonDirty = true, CommandRetired = false;
		const bool RuntimeSource, TextSource;
		TButtonModalResult ModalResult = TButtonModalResult::None;
		TButtonInstalledView InstalledButton;
		std::shared_ptr<TButtonView> PreparedButton;
		TComponentRef<TImageList> ButtonImages, RegisteredImages;
		std::uint64_t ButtonImageRevision = 0;
		int ButtonImageIndex = -1;
		std::shared_ptr<TImageProjection> ButtonProjection;
		std::uint64_t ButtonActionRevision = 0, ButtonHintRevision = 0, ButtonCheckRevision = 0;
		bool OperationLimited = false, CompositionLimited = false, CompositionChanged = false;
		std::uint64_t EditGeneration = 0;
		std::uint64_t ScrollRevision = 0;
		bool ScrollDirty = false, ScrollArranging = false, ScrollManaged = false;
		SIZE ScrollOuter{ -1, -1 };
		UINT ScrollDpi = 0;
		TWidgetMutation* Mutation = nullptr;

		TWidgetState(TWinControl& Control, bool Text)
			: Self(Control)
			, RuntimeSource(Control.GetMode() == TCreationMode::Runtime)
			, TextSource(Text)
		{
		}
	};

	namespace
	{
		thread_local TWidgetFault WidgetFault = TWidgetFault::None;
		thread_local int WidgetFaultAfter = 0;
		thread_local void (*WidgetRetrieveHook)() = nullptr;
		thread_local std::exception_ptr WidgetRetrieveFailure;

		void WidgetFail(TWidgetFault Kind)
		{
			if (WidgetFault != Kind)
			{
				return;
			}
			if (WidgetFaultAfter-- > 0)
			{
				return;
			}
			WidgetFault = TWidgetFault::None;
			throw std::system_error(ERROR_NOT_ENOUGH_MEMORY, std::system_category(), "injected widget native operation");
		}

		bool ValidWidgetText(std::wstring_view Text, bool Multiline = false, std::size_t Maximum = INT_MAX)
		{
			if (Text.size() > Maximum)
			{
				return false;
			}
			for (std::size_t Index = 0; Index < Text.size(); ++Index)
			{
				const auto C = Text[Index];
				if (!C || (!Multiline && (C == L'\r' || C == L'\n')))
				{
					return false;
				}
				if (C >= 0xd800 && C <= 0xdbff)
				{
					if (++Index == Text.size() || Text[Index] < 0xdc00 || Text[Index] > 0xdfff)
					{
						return false;
					}
				}
				else if (C >= 0xdc00 && C <= 0xdfff)
				{
					return false;
				}
			}
			return true;
		}

		bool ValidTextEditText(std::wstring_view Text)
		{
			return ValidWidgetText(Text, true, static_cast<std::size_t>((std::numeric_limits<int>::max)() - 1));
		}

		void ValidateWidgetText(std::wstring_view Text)
		{
			if (!ValidWidgetText(Text))
			{
				throw std::invalid_argument("Widget text requires bounded valid single-line UTF-16.");
			}
		}

		template<class T>
		void ValidateListItems(std::span<const T> Items)
		{
			if (Items.size() > INT_MAX)
				throw std::out_of_range("List size exceeds the native index range.");
			for (const auto& Item : Items)
				ValidateWidgetText(Item);
		}

		struct TListUpdate
		{
			TComponentRef<TWinControl> List;
			HWND Window;

			explicit TListUpdate(TWinControl& Owner)
				: List(Owner)
				, Window(Owner.GetHandle())
			{
				// WM_SETREDRAW(TRUE) would also show a hidden list.
				if (Window && (GetWindowLongPtrW(Window, GWL_STYLE) & WS_VISIBLE))
					SendMessageW(Window, WM_SETREDRAW, FALSE, 0);
				else
					Window = nullptr;
			}

			~TListUpdate()
			{
				if (Window && List && List.Get()->GetHandle() == Window)
				{
					SendMessageW(Window, WM_SETREDRAW, TRUE, 0);
					RedrawWindow(Window, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME);
				}
			}
		};

		std::optional<std::size_t> FixedListHit(HWND Window, POINT Point, std::size_t Count, RECT& Bounds)
		{
			// LB_ITEMFROMPOINT truncates the row to a WORD. These rows have a fixed height.
			RECT Client{};
			GetClientRect(Window, &Client);
			if (!PtInRect(&Client, Point))
				return {};
			const auto Height = SendMessageW(Window, LB_GETITEMHEIGHT, 0, 0);
			if (Height <= 0)
				throw std::runtime_error("Could not read list row height.");
			const auto Index = static_cast<std::size_t>(SendMessageW(Window, LB_GETTOPINDEX, 0, 0) + Point.y / Height);
			if (Index >= Count)
				return {};

			if (SendMessageW(Window, LB_GETITEMRECT, Index, reinterpret_cast<LPARAM>(&Bounds)) == LB_ERR)
				throw std::runtime_error("Could not read list row bounds.");
			if (!PtInRect(&Bounds, Point))
				return {};
			return Index;
		}

		// Reserve the native text heap once for a bulk refill. INITSTORAGE is an
		// allocation hint. The individual insertions still report any failure.
		void ReserveListStorage(HWND Window, UINT Message, const TStringList& Items)
		{
			if (!Items.GetCount())
				return;
			std::size_t Units = Items.GetCount();
			for (const auto& Item : Items.GetValues())
				Units += Item.size();
			SendMessageW(Window, Message, Items.GetCount(), (std::min)(Units * sizeof(wchar_t), static_cast<std::size_t>(INT_MAX)));
		}

		constexpr std::array<std::string_view, 3> ListMembers{ "Items", "SelectionMode", "SelectedIndices" };

		bool MultipleListSelection(TSelectionMode Mode)
		{
			return Mode == TSelectionMode::MultiSimple || Mode == TSelectionMode::MultiExtended;
		}

		std::optional<std::size_t> FirstListIndex(const TIndexSet& Values)
		{
			return Values.GetCount() ? std::optional<std::size_t>(Values.GetItem(0)) : std::nullopt;
		}

		TIndexSet SingletonListIndex(std::optional<std::size_t> Index)
		{
			return Index ? TIndexSet{ *Index } : TIndexSet{};
		}

		TIndexSet CoerceListSelection(const TIndexSet& Values, TSelectionMode Mode)
		{
			if (Mode == TSelectionMode::None)
				return {};
			return Mode == TSelectionMode::One ? SingletonListIndex(FirstListIndex(Values)) : Values;
		}

		void ValidateListSelection(const TStringList& Items, TSelectionMode Mode, const TIndexSet& Selection)
		{
			if (Mode < TSelectionMode::None || Mode > TSelectionMode::MultiExtended)
				throw std::invalid_argument("Unknown list selection mode.");
			if ((Mode == TSelectionMode::None && Selection.GetCount()) || (Mode == TSelectionMode::One && Selection.GetCount() > 1))
				throw std::invalid_argument("Selection does not fit the list selection mode.");
			if (Selection.GetCount() && Selection.GetItem(Selection.GetCount() - 1) >= Items.GetCount())
				throw std::out_of_range("List selection is outside its items.");
		}

		void ValidateListData(std::span<const TPropertyValue> Values)
		{
			const auto& Items = std::get<TStringList>(Values[0]);
			const auto Mode = std::get<std::int64_t>(Values[1]);
			if (Mode < 0 || Mode > 3)
				throw std::invalid_argument("Unknown list selection mode.");
			ValidateListItems(Items.GetValues());
			ValidateListSelection(Items, static_cast<TSelectionMode>(Mode), std::get<TIndexSet>(Values[2]));
		}

		void PrepareListPatch(std::span<const TPropertyValue> Old, std::span<TPropertyValue> Values, std::span<const std::string_view> Supplied)
		{
			const auto Has = [&](std::string_view Name)
			{
				return std::ranges::find(Supplied, Name) != Supplied.end();
			};
			if (Has("SelectedIndices"))
				return;
			if (Has("Items") && std::get<TStringList>(Values[0]) != std::get<TStringList>(Old[0]))
				Values[2] = TIndexSet{};
			else if (Has("SelectionMode"))
			{
				const auto Mode = std::get<std::int64_t>(Values[1]);
				if (Mode >= 0 && Mode <= 3)
					Values[2] = CoerceListSelection(std::get<TIndexSet>(Values[2]), static_cast<TSelectionMode>(Mode));
			}
		}

		struct TWidgetSuppression
		{
			std::shared_ptr<TWidgetState> State;

			explicit TWidgetSuppression(const std::shared_ptr<TWidgetState>& Value)
				: State(Value)
			{
				++State->Suppression;
			}

			~TWidgetSuppression()
			{
				--State->Suppression;
			}
		};

		struct TWidgetMutation
		{
			std::shared_ptr<TWidgetState> State;
			TWidgetMutation* Previous;
			bool Superseded = false;

			explicit TWidgetMutation(const std::shared_ptr<TWidgetState>& Value)
				: State(Value)
				, Previous(State->Mutation)
			{
				if (Previous)
					Previous->Superseded = true;
				State->Mutation = this;
			}

			~TWidgetMutation()
			{
				State->Mutation = Previous;
			}

			void Require(bool Complete) const
			{
				if (Superseded || (Complete && !State->Self))
					throw std::logic_error("Widget operation was superseded.");
			}
		};
	}

	struct TWidgetStamp
	{
		std::shared_ptr<TWidgetState> State;
		HWND Window;
		std::uint64_t Generation;
		bool IncludesChildren = false;
		std::shared_ptr<const std::vector<HWND>> Nested;
	};

	struct TWidgetMessageFrame
	{
		TNativeSession& Session;
		const std::vector<TWidgetStamp>* Previous;
		const MSG* PreviousMessage;
		const std::vector<TControlMouseStamp>* PreviousMouse;

		TWidgetMessageFrame(
			TNativeSession& Value, const std::vector<TWidgetStamp>& Stamps, const std::vector<TControlMouseStamp>& Mouse, const MSG& Message)
			: Session(Value)
			, Previous(Value.PendingWidgets)
			, PreviousMessage(Value.PendingMessage)
			, PreviousMouse(Value.PendingMouse)
		{
			Session.PendingMouse = &Mouse;
			Session.PendingWidgets = &Stamps;
			Session.PendingMessage = &Message;
		}

		~TWidgetMessageFrame()
		{
			Session.PendingMouse = PreviousMouse;
			Session.PendingWidgets = Previous;
			Session.PendingMessage = PreviousMessage;
		}
	};

	namespace
	{
		bool WidgetUserInput(UINT Message)
		{
			return Keyboard(Message) || Pointer(Message) || Message == WM_CONTEXTMENU || Message == EM_REPLACESEL ||
				(Message >= WM_CUT && Message <= WM_UNDO) || (Message >= WM_IME_STARTCOMPOSITION && Message <= WM_IME_COMPOSITION) ||
				Message == WM_IME_CHAR || Message == WM_IME_KEYDOWN || Message == WM_IME_KEYUP;
		}

		bool WidgetInput(UINT Message)
		{
			return WidgetUserInput(Message) || Message == WM_CAPTURECHANGED || Message == WM_CANCELMODE || Message == WM_KILLFOCUS;
		}
	}

	struct TWidgetAccess
	{
		struct TTextWrite;
		static std::unique_ptr<TPreparedPropertyWrite> PrepareTextWrite(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		static void PrepareTextScroll(TTextEdit&, bool Force = false);
		static void RequestTextScroll(TTextEdit&);
		static void ArrangeTextScroll(TTextEdit&);
		static bool TextScrollActive(const TTextEdit&);
		static bool ClientDependentIntrinsic(const TTextEdit&);

		static std::shared_ptr<TWidgetState> State(const TWinControl& Control)
		{
			Control.GetContext().CheckThread();
			return Control.Widget_;
		}

		static void Reserve(const TWidgetState& State, std::uint64_t Content, std::uint64_t Meaning, bool Cleanup = false)
		{
			const unsigned Terminal = !Cleanup && State.SeparateInputMeaning && State.Self && State.Self.Get()->HandleAllocated() ? 2u : 0u;
			if (Content > UINT64_MAX - Terminal || State.Generation > UINT64_MAX - Content - Terminal ||
				(State.SeparateInputMeaning && (Meaning > UINT64_MAX - Terminal || State.InputMeaning > UINT64_MAX - Meaning - Terminal)))
				throw std::overflow_error("Widget counter capacity exhausted.");
		}

		static void ReserveCreation(const TWidgetState& State, unsigned Work)
		{
			if (State.SeparateInputMeaning && (State.Generation > UINT64_MAX - Work - 2 || State.InputMeaning > UINT64_MAX - Work - 2))
				throw std::overflow_error("Widget creation capacity exhausted.");
		}

		static void Commit(TWidgetState& State, bool Meaning = true) noexcept
		{
			if (State.Generation == UINT64_MAX || (Meaning && State.SeparateInputMeaning && State.InputMeaning == UINT64_MAX))
				std::terminate();
			++State.Generation;
			if (Meaning && State.SeparateInputMeaning)
				++State.InputMeaning;
		}

		static void AdvanceContent(TWidgetState& State)
		{
			Reserve(State, 1, 0);
			Commit(State, false);
		}

		static void Advance(TWidgetState& State, bool Cleanup = false)
		{
			if (State.Generation == UINT64_MAX)
			{
				if (Cleanup && !State.SeparateInputMeaning)
				{
					return;
				}
				throw std::overflow_error("Widget generation exhausted.");
			}
			Reserve(State, 1, State.SeparateInputMeaning ? 1u : 0u, Cleanup);
			Commit(State);
		}

		static void Require(const std::shared_ptr<TWidgetState>& State, std::uint64_t Generation, HWND Window)
		{
			auto* Control = State->Self.Get();
			if (!Control || Control->Widget_ != State || State->Generation != Generation ||
				(Window && Control->Handle_ != Window && State->Editor != Window && State->Popup != Window && State->Header != Window))
			{
				throw std::logic_error("Widget operation was superseded.");
			}
		}

		static TTextEditStatus Status(const TWidgetState& State)
		{
			if (State.Composing)
			{
				return TTextEditStatus::Composing;
			}
			if (State.Limited)
			{
				return TTextEditStatus::InputLimited;
			}
			if (!ValidDraft(State, State.Draft))
			{
				return TTextEditStatus::Invalid;
			}
			return TTextEditStatus::Ready;
		}

		static bool ValidDraft(const TWidgetState& State, std::wstring_view Text)
		{
			return State.TextSource ? ValidTextEditText(Text) : ValidWidgetText(Text, State.Multiline, State.MaxLength);
		}

		static void Purge(const std::shared_ptr<TWidgetState>& State, HWND Window, std::uint64_t Generation, bool Unavailable = false)
		{
			if (!Window || (State->ButtonSource && !State->RuntimeSource))
			{
				return;
			}

			struct TQuit
			{
				bool Pending = false;
				int Code = 0;

				~TQuit()
				{
					if (Pending)
					{
						PostQuitMessage(Code);
					}
				}
			} Quit;

			const auto Drain = [&](UINT First, UINT Last)
			{
				MSG Message{};
				for (;;)
				{
					const bool Found = PeekMessageW(&Message, Window, First, Last, PM_REMOVE) != 0;
					if (Found && Message.message == WM_QUIT)
					{
						if (!Quit.Pending)
						{
							Quit.Pending = true;
							Quit.Code = static_cast<int>(Message.wParam);
						}
					}
					if (!Unavailable)
					{
						Require(State, Generation, Window);
					}
					else if (State->Generation != Generation)
					{
						throw std::logic_error("Retired widget changed during cleanup.");
					}
					if (!Found)
					{
						break;
					}
				}
			};
			Drain(WM_KEYFIRST, WM_KEYLAST);
			Drain(WM_MOUSEFIRST, WM_MOUSELAST);
			Drain(WM_NCMOUSEMOVE, WM_NCXBUTTONDBLCLK);
			Drain(WM_CONTEXTMENU, WM_CONTEXTMENU);
			Drain(WM_CAPTURECHANGED, WM_CAPTURECHANGED);
			Drain(WM_CANCELMODE, WM_CANCELMODE);
			Drain(WM_KILLFOCUS, WM_KILLFOCUS);
			Drain(EM_REPLACESEL, EM_REPLACESEL);
			Drain(WM_CUT, WM_UNDO);
			Drain(WM_IME_STARTCOMPOSITION, WM_IME_COMPOSITION);
			Drain(WM_IME_CHAR, WM_IME_CHAR);
			Drain(WM_IME_KEYDOWN, WM_IME_KEYUP);
			if (State->ButtonSource)
				Drain(BM_CLICK, BM_CLICK);
			if (State->ListSource)
				for (const UINT Code :
					{ LB_SETCURSEL, LB_SELECTSTRING, LB_SETSEL, LB_SELITEMRANGE, LB_SELITEMRANGEEX, LB_SETCARETINDEX, LB_SETANCHORINDEX })
					Drain(Code, Code);
		}

		static TTextSelection NativeSelection(const std::shared_ptr<TWidgetState>& State, HWND Window)
		{
			return NativeSelection(State, Window, State->Draft);
		}

		static TTextSelection NativeSelection(const std::shared_ptr<TWidgetState>& State, HWND Window, const std::wstring& Draft)
		{
			const auto Generation = State->Generation;
			DWORD Start = MAXDWORD, End = MAXDWORD;
			SendMessageW(Window, EM_GETSEL, reinterpret_cast<WPARAM>(&Start), reinterpret_cast<LPARAM>(&End));
			Require(State, Generation, Window);
			if (Start > End || End > Draft.size())
			{
				throw std::runtime_error("Native edit selection is inconsistent.");
			}
			return { Start, End };
		}

		static std::wstring Read(const std::shared_ptr<TWidgetState>& State, HWND Window)
		{
			WidgetFail(TWidgetFault::ReadText);
			const auto Generation = State->Generation;
			SetLastError(0);
			const int Length = GetWindowTextLengthW(Window);
			const DWORD Error = GetLastError();
			Require(State, Generation, Window);
			const auto Maximum = State->TextSource ? static_cast<std::size_t>((std::numeric_limits<int>::max)() - 1) : State->MaxLength;
			if (Error || Length < 0 || static_cast<std::size_t>(Length) > Maximum)
			{
				throw std::runtime_error("Native edit text length failed or exceeded storage range.");
			}
			std::wstring Text(static_cast<std::size_t>(Length) + 1, L'\0');
			SetLastError(0);
			const int Copied = GetWindowTextW(Window, Text.data(), Length + 1);
			const DWORD ReadError = GetLastError();
			Require(State, Generation, Window);
			if (ReadError || Copied != Length)
			{
				throw std::runtime_error("Native edit text read failed.");
			}
			Text.resize(static_cast<std::size_t>(Copied));
			return Text;
		}

		static void RemoveInconsistent(const std::shared_ptr<TWidgetState>& State, std::uint64_t Generation)
		{
			if (auto* Control = State->Self.Get(); Control && State->Generation == Generation)
			{
				State->SkipSelectionCapture = true;
				try
				{
					Control->ReleaseHandle();
				}
				catch (...)
				{
					FatalNativeCleanup();
				}
				State->SkipSelectionCapture = false;
			}
		}

		static void EditChanged(TWinControl& Control, bool RetireAssociate = true)
		{
			if (RetireAssociate)
				TRangeAccess::DraftChanged(Control);
			if (Control.Kind_ == TWinControl::TNativeKind::ComboBox)
				::Dcl::Detail::ApplicationCallback(
					[&]
					{
						static_cast<TComboBox&>(Control).GetOnEditChange().Invoke();
					});
			else
				::Dcl::Detail::ApplicationCallback(
					[&]
					{
						static_cast<TTextEdit&>(Control).GetOnEditChange().Invoke();
					});
		}

		static void Sample(TWinControl& Control, bool NotifyChange, bool StatusChanged = false, bool CompletedComposition = false)
		{
			const auto State = Control.Widget_;
			if (!Control.Handle_)
			{
				return;
			}
			const auto Generation = State->Generation;
			const auto Before = Status(*State);
			try
			{
				auto Text = Read(State, State->Editor ? State->Editor : Control.Handle_);
				const bool Changed = Text != State->Draft;
				if (Changed && Control.Kind_ == TWinControl::TNativeKind::TextEdit)
					PrepareTextScroll(static_cast<TTextEdit&>(Control));
				if (Changed && State->Composing)
				{
					State->CompositionChanged = true;
				}
				// A warning belongs to the retained draft until a successful edit replaces it.
				const bool SuccessfulEdit = Changed && State->EditDepth && !State->OperationLimited && !State->Composing;
				const bool SuccessfulComposition = CompletedComposition && State->CompositionChanged && !State->CompositionLimited;
				if ((SuccessfulEdit || SuccessfulComposition) && ValidDraft(*State, Text))
				{
					State->Limited = false;
				}
				if (CompletedComposition)
				{
					State->CompositionChanged = false;
					State->CompositionLimited = false;
				}
				if (Changed && Control.Kind_ == TWinControl::TNativeKind::ComboBox)
					TCollectionAccess::ComboCurrentChanging(static_cast<TComboBox&>(Control));
				State->Draft.swap(Text);
				State->Selection = NativeSelection(State, State->Editor ? State->Editor : Control.Handle_);
				if (Changed && Control.Kind_ == TWinControl::TNativeKind::TextEdit)
				{
					auto& Edit = static_cast<TTextEdit&>(Control);
					RequestTextScroll(Edit);
					ArrangeTextScroll(Edit);
					Require(State, Generation, Control.Handle_);
				}
				if (NotifyChange && (Changed || StatusChanged || Before != Status(*State)))
				{
					if (Control.Kind_ == TWinControl::TNativeKind::ComboBox && Changed)
					{
						if (State->Selected && State->Draft != State->Items.GetItem(*State->Selected))
							State->Selected.reset();
					}
					TAccessibilityAccess::Changed(Control, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Properties } });
					EditChanged(Control);
					return;
				}
			}
			catch (...)
			{
				RemoveInconsistent(State, Generation);
				throw;
			}
		}

		static void PublishTextContent(TWinControl& Control, std::wstring& Caption, std::wstring& Draft) noexcept
		{
			const auto State = Control.Widget_;
			Control.Caption_.swap(Caption);
			State->Draft.swap(Draft);
			State->Selection = {};
			State->Composing = false;
			State->Limited = false;
			State->OperationLimited = false;
			State->CompositionLimited = false;
			State->CompositionChanged = false;
		}

		static void ProjectTextContent(TWinControl& Control, const std::wstring& Caption, std::wstring& Verify)
		{
			const auto State = Control.Widget_;
			const auto Generation = State->Generation;
			const auto Window = Control.Handle_;
			WidgetFail(TWidgetFault::ApplyText);
			if (!CallbackNative(
					[&]
					{
						return WriteEditText(Window, Caption.c_str());
					}))
				NativeError("SetWindowTextW edit");
			Require(State, Generation, Window);
			WidgetFail(TWidgetFault::ReadText);
			SetLastError(0);
			DWORD Error = 0;
			const int Count = CallbackNative(
				[&]
				{
					const auto Result = GetWindowTextW(Window, Verify.data(), static_cast<int>(Verify.size()));
					Error = GetLastError();
					return Result;
				});
			Require(State, Generation, Window);
			if (Error || Count != static_cast<int>(Caption.size()) || std::wstring_view(Verify.data(), Caption.size()) != Caption)
				throw std::runtime_error("Native edit text did not match population.");
			CallbackSendMessage(Window, EM_SETSEL, 0, 0);
			Require(State, Generation, Window);
		}

		struct TEditLines
		{
			bool Multiline, VerticalScroll, WordWrap, HorizontalScroll, AutoHide;

			DWORD Style() const noexcept
			{
				if (!Multiline)
					return ES_AUTOHSCROLL;
				DWORD Bits = ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN;
				if (!WordWrap)
					Bits |= ES_AUTOHSCROLL | (HorizontalScroll ? WS_HSCROLL : 0);
				if (VerticalScroll)
					Bits |= WS_VSCROLL;
				return Bits;
			}
		};

		static TEditLines EditLines(const TTextEdit& C) noexcept
		{
			return { C.Multiline_, C.VerticalScroll_, C.WordWrap_, C.HorizontalScroll_, C.AutoHideVerticalScroll_ };
		}

		static void SetText(TTextEdit& Control, std::wstring_view Value, bool Populate, TEditLines Lines)
		{
			if (!ValidTextEditText(Value))
				throw std::invalid_argument("Edit text requires valid UTF-16 within the native storage range.");
			PrepareTextScroll(Control, Lines.AutoHide);
			std::wstring Caption(Populate ? Value : std::wstring_view{}), Draft(Caption);
			const auto State = Control.Widget_;
			bool Notify = Populate && (State->Draft != Value || Status(*State) != TTextEditStatus::Ready);
			const bool Complete = Control.IsConstructionComplete();
			const HWND Window = Control.Handle_;
			std::wstring Verify(Window && Populate ? Value.size() + 1 : 0, L'\0');
			{
				TWidgetMutation Mutation(State);
				if (Populate)
					Advance(*State);
				const auto Generation = State->Generation;
				TWidgetSuppression Suppress(State);
				try
				{
					if (Populate)
						Purge(State, Window, Generation);
					if (Window && Populate)
					{
						ProjectTextContent(Control, Caption, Verify);
					}
					Mutation.Require(Complete);
					if (Complete)
					{
						Require(State, Generation, Window);
					}
					if (Populate)
					{
						PublishTextContent(Control, Caption, Draft);
					}
					Control.AutoHideVerticalScroll_ = Lines.AutoHide;
					Control.WordWrap_ = Lines.WordWrap;
					Control.HorizontalScroll_ = Lines.HorizontalScroll;
					RequestTextScroll(Control);
					ArrangeTextScroll(Control);
				}
				catch (...)
				{
					if (!Mutation.Superseded)
						RemoveInconsistent(State, Generation);
					throw;
				}
				Notify = Notify && !Mutation.Superseded;
			}
			if (auto* Live = State->Self.Get(); Notify && Live)
				EditChanged(*Live);
		}

		static void MaxLength(TTextEdit& Control, std::size_t Value)
		{
			Control.CheckMutable();
			ValidateEditLimit(Value);
			const auto State = Control.Widget_;
			if (Control.MaxLength_ == Value)
				return;
			const bool Complete = Control.IsConstructionComplete();
			const auto Window = Control.Handle_;
			TWidgetMutation Mutation(State);
			Advance(*State);
			const auto Generation = State->Generation;
			TWidgetSuppression Suppress(State);
			try
			{
				Purge(State, Window, Generation);
				if (Window)
				{
					SendMessageW(Window, EM_LIMITTEXT, Value, 0);
					Require(State, Generation, Window);
					if (SendMessageW(Window, EM_GETLIMITTEXT, 0, 0) != ExpectedEditLimit(Value, State->Multiline))
						throw std::runtime_error("Native edit capacity differs.");
					Require(State, Generation, Window);
				}
				Mutation.Require(Complete);
				Control.MaxLength_ = State->MaxLength = Value;
			}
			catch (...)
			{
				if (!Mutation.Superseded)
					RemoveInconsistent(State, Generation);
				throw;
			}
		}

		static wchar_t PasswordMask(const TPropertyValue& Value)
		{
			const auto& Text = std::get<std::wstring>(Value);
			if (Text.empty())
				return 0;
			if (Text.size() != 1 || !Text.front() || (Text.front() >= 0xd800 && Text.front() <= 0xdfff))
				throw std::invalid_argument("PasswordChar must be empty or a single UTF-16 character.");
			return Text.front();
		}

		static void PublishTextStyle(TTextEdit& Control, std::wstring& Caption, std::wstring& Draft, bool CaptionChanged, TEditLines Lines,
			bool ReadOnly, bool Border, std::size_t Maximum) noexcept
		{
			Control.Multiline_ = Control.Widget_->Multiline = Lines.Multiline;
			Control.ReadOnly_ = ReadOnly;
			Control.VerticalScroll_ = Lines.VerticalScroll;
			Control.WordWrap_ = Lines.WordWrap;
			Control.HorizontalScroll_ = Lines.HorizontalScroll;
			Control.Border_ = Border;
			Control.AutoHideVerticalScroll_ = Lines.AutoHide;
			Control.MaxLength_ = Control.Widget_->MaxLength = Maximum;
			if (CaptionChanged)
				PublishTextContent(Control, Caption, Draft);
		}

		// The native edit switches its read-only state in place and repaints once.
		static void ApplyReadOnly(TTextEdit& Control, bool Value)
		{
			const auto State = Control.Widget_;
			const bool Complete = Control.IsConstructionComplete();
			const auto Window = Control.Handle_;
			{
				TWidgetMutation Mutation(State);
				Advance(*State);
				const auto Generation = State->Generation;
				TWidgetSuppression Suppress(State);
				try
				{
					Purge(State, Window, Generation);
					if (Window)
					{
						if (!CallbackSendMessage(Window, EM_SETREADONLY, Value))
							throw std::runtime_error("Native edit read-only state was not applied.");
						Require(State, Generation, Window);
					}
					Mutation.Require(Complete);
					Control.ReadOnly_ = Value;
				}
				catch (...)
				{
					if (!Mutation.Superseded)
						RemoveInconsistent(State, Generation);
					throw;
				}
			}
			if (auto* Live = State->Self.Get())
				TRangeAccess::EligibilityChanged(*Live);
		}

		static void ApplyTextStyle(TTextEdit& Control, std::wstring_view Caption, TEditLines Lines, bool ReadOnly, bool Border, std::size_t Maximum)
		{
			Control.CheckMutable();
			TRangeAccess::ValidateEditStyle(Control, Lines.Multiline);
			if (Maximum > INT_MAX || !ValidTextEditText(Caption) || ((Lines.VerticalScroll || Lines.HorizontalScroll) && !Lines.Multiline))
				throw std::invalid_argument("Edit text and styles require a valid complete tuple.");
			const auto State = Control.Widget_;
			const bool CaptionChanged = Caption != Control.GetCaption();
			const bool StyleChanged = Lines.Style() != EditLines(Control).Style() || Border != Control.Border_;
			if (!StyleChanged && ReadOnly != Control.ReadOnly_)
				ApplyReadOnly(Control, ReadOnly);
			if (!StyleChanged && !CaptionChanged)
			{
				if (Maximum != Control.MaxLength_)
					MaxLength(Control, Maximum);
				if (Lines.AutoHide != Control.AutoHideVerticalScroll_)
					SetText(Control, Caption, false, Lines);
				else
				{
					Control.WordWrap_ = Lines.WordWrap;
					Control.HorizontalScroll_ = Lines.HorizontalScroll;
				}
				return;
			}
			if (!StyleChanged && Maximum == Control.MaxLength_)
			{
				SetText(Control, Caption, true, Lines);
				return;
			}
			bool Notify = CaptionChanged && (State->Draft != Caption || Status(*State) != TTextEditStatus::Ready);
			std::wstring PreparedCaption(Caption);
			std::wstring PreparedDraft(CaptionChanged ? Caption : std::wstring_view{});
			const bool Complete = Control.IsConstructionComplete(), Realized = Control.Handle_ != nullptr;
			{
				TWidgetMutation Mutation(State);
				Advance(*State);
				bool Released = !Realized;
				const auto Publish = [&]
				{
					Released = true;
					Mutation.Require(Complete);
					Control.CheckMutable();
					PublishTextStyle(Control, PreparedCaption, PreparedDraft, CaptionChanged, Lines, ReadOnly, Border, Maximum);
				};
				try
				{
					if (Realized)
						TControlAccess::RecreateHandle(Control, Publish);
					else
						Publish();
				}
				catch (...)
				{
					if (!Released && !Mutation.Superseded)
						RemoveInconsistent(State, State->Generation);
					throw;
				}
				Notify = Notify && !Mutation.Superseded;
			}
			if (auto* Live = State->Self.Get(); Notify && Live)
				EditChanged(*Live);
		}

		static std::optional<std::vector<TAccessiblePartId>> PrepareListParts(TListBox& Control, const TStringList& Items)
		{
			if (Control.Items_ == Items)
				return {};
			std::vector<TAccessiblePartId> Parts;
			Parts.reserve(Items.GetCount());
			for (std::size_t I = 0; I < Items.GetCount(); ++I)
				Parts.push_back(TAccessibilityAccess::NewPartId(Control));
			return Parts;
		}

		struct TListPosition
		{
			int Caret = -1, Anchor = -1, Top = 0;
		};

		static TListPosition ListPosition(TListBox& C)
		{
			TListPosition P;
			if (!C.Handle_)
				return P;
			const auto State = C.Widget_;
			const auto Generation = State->Generation;
			const auto Window = C.Handle_;
			const auto Read = [&](UINT Message)
			{
				const auto V = SendMessageW(Window, Message, 0, 0);
				Require(State, Generation, Window);
				return static_cast<int>(V);
			};
			P.Top = Read(LB_GETTOPINDEX);
			P.Caret = Read(LB_GETCARETINDEX);
			if (MultipleListSelection(C.SelectionMode_))
				P.Anchor = Read(LB_GETANCHORINDEX);
			if (P.Top < 0 || (!C.Items_.GetCount() && P.Top != 0) || (C.Items_.GetCount() && static_cast<std::size_t>(P.Top) >= C.Items_.GetCount()))
				throw std::runtime_error("Native list top index is invalid.");
			if (P.Caret < 0 || static_cast<std::size_t>(P.Caret) >= C.Items_.GetCount())
				P.Caret = -1;
			if (P.Anchor < 0 || static_cast<std::size_t>(P.Anchor) >= C.Items_.GetCount())
				P.Anchor = -1;
			return P;
		}

		static TIndexSet ReadListSelection(const TListBox& C)
		{
			const auto State = C.Widget_;
			const auto Generation = State->Generation;
			const auto Window = C.Handle_;
			const auto Send = [&](UINT Message, WPARAM W = 0, LPARAM L = 0)
			{
				const auto V = SendMessageW(Window, Message, W, L);
				Require(State, Generation, Window);
				return V;
			};
			if (C.SelectionMode_ == TSelectionMode::None)
				return {};
			if (C.SelectionMode_ == TSelectionMode::One)
			{
				const auto Index = Send(LB_GETCURSEL);
				if (Index == LB_ERR)
					return {};
				if (Index < 0 || static_cast<std::size_t>(Index) >= State->Items.GetCount())
					throw std::runtime_error("Native list selection is invalid.");
				return TIndexSet{ static_cast<std::size_t>(Index) };
			}
			const auto Count = Send(LB_GETSELCOUNT);
			if (Count < 0 || static_cast<std::size_t>(Count) > State->Items.GetCount())
				throw std::runtime_error("Native list selection count is invalid.");
			std::vector<int> Native(static_cast<std::size_t>(Count));
			if (Count && Send(LB_GETSELITEMS, Count, reinterpret_cast<LPARAM>(Native.data())) != Count)
				throw std::runtime_error("Native list selection read failed.");
			std::vector<std::size_t> Indices;
			Indices.reserve(Native.size());
			for (const auto Index : Native)
			{
				if (Index < 0 || static_cast<std::size_t>(Index) >= State->Items.GetCount() ||
					(!Indices.empty() && static_cast<std::size_t>(Index) <= Indices.back()))
					throw std::runtime_error("Native list selection indices are invalid.");
				Indices.push_back(static_cast<std::size_t>(Index));
			}
			return TIndexSet(Indices);
		}

		static void RestoreListPosition(TListBox& C, TListPosition P, bool RowsChanged = false)
		{
			const auto State = C.Widget_;
			const auto Generation = State->Generation;
			const auto Window = C.Handle_;
			const auto Send = [&](UINT Message, WPARAM W)
			{
				const auto R = SendMessageW(Window, Message, W, 0);
				Require(State, Generation, Window);
				return R;
			};
			if (C.SelectionMode_ != TSelectionMode::One || !State->ListSelection.GetCount())
			{
				if (P.Caret >= 0 && Send(LB_SETCARETINDEX, P.Caret) == LB_ERR)
					throw std::runtime_error("Native list caret restore failed.");
				if (MultipleListSelection(C.SelectionMode_) && P.Anchor >= 0 && Send(LB_SETANCHORINDEX, P.Anchor) == LB_ERR)
					throw std::runtime_error("Native list anchor restore failed.");
			}
			if (C.Items_.GetCount() && Send(LB_SETTOPINDEX, P.Top) == LB_ERR)
				throw std::runtime_error("Native list scroll restore failed.");
			const auto Actual = ListPosition(C);
			if ((P.Caret >= 0 && Actual.Caret != P.Caret) ||
				(MultipleListSelection(C.SelectionMode_) && P.Anchor >= 0 && Actual.Anchor != P.Anchor) || (!RowsChanged && Actual.Top != P.Top))
				throw std::runtime_error("Native list position restore did not match.");
		}

		static void PublishListData(TListBox& Control, const TStringList& Items, TSelectionMode Mode, const TIndexSet& Selected,
			const TIndexSet& Current, std::optional<std::vector<TAccessiblePartId>>& Parts) noexcept
		{
			Control.Items_ = Items;
			Control.SelectionMode_ = Mode;
			Control.SelectedIndices_ = Selected;
			Control.Widget_->Items = Items;
			Control.Widget_->ListSelection = Current;
			if (Parts)
			{
				Control.Widget_->ItemParts.swap(*Parts);
				TNativeAccessibilityAccess::RetireMissingParts(Control, Control.Widget_->ItemParts);
			}
		}

		static void ProjectListData(TListBox& Control)
		{
			if (Control.RowsWindow_ != Control.Handle_ || Control.NativeItems_ != Control.Items_)
				ProjectList(Control);
			else
				SelectList(Control);
		}

		struct TListRowChange
		{
			std::optional<std::size_t> Remove, Insert;
		};

		struct TListEdit
		{
			const TCheckedItemDraft& Draft;
			TListRowChange Change;
		};

		struct TSelectionWrite final : TPreparedPropertyWrite
		{
			TPropertyReceiver<TListBox> Target;
			std::shared_ptr<TWidgetState> State;
			std::uint64_t Generation;
			HWND Window;
			TStringList Items;
			TSelectionMode Mode;
			TIndexSet Selected, Current, PreviousCurrent;
			std::optional<std::vector<TAccessiblePartId>> Parts;
			TListPosition Position;
			std::optional<TListRowChange> Change;
			bool ModeChanged;

			TSelectionWrite(TListBox& C, std::span<const TPropertyValue> V, bool Reset = false, const TListEdit* Edit = nullptr)
				: Target(C)
				, State(C.Widget_)
				, Generation(State->Generation)
				, Window(C.Handle_)
				, Items(std::get<TStringList>(V[0]))
				, Mode(static_cast<TSelectionMode>(std::get<std::int64_t>(V[1])))
				, Selected(std::get<TIndexSet>(V[2]))
				, Current(!Reset && Items == C.Items_ && Mode != C.SelectionMode_ && Selected == CoerceListSelection(C.SelectedIndices_, Mode)
						  ? CoerceListSelection(State->ListSelection, Mode)
						  : Selected)
				, PreviousCurrent(State->ListSelection)
				, ModeChanged(Mode != C.SelectionMode_)
			{
				ValidateListData(V);
				Reserve(*State, ModeChanged && Window ? 5u : 3u, 0);
				if (Edit)
				{
					const auto& Draft = Edit->Draft;
					TListPosition Before;
					if (Window && C.RowsWindow_ == Window && C.NativeItems_ == C.Items_)
					{
						Change = Edit->Change;
						Before = ListPosition(C);
						Position.Top = std::min(Before.Top, std::max(0, static_cast<int>(Draft.Count()) - 1));
					}
					Parts.emplace();
					Parts->reserve(Draft.Count());
					std::vector<std::size_t> RetainedCurrent;
					for (std::size_t I = 0; I < Draft.Count(); ++I)
					{
						const auto Source = Draft.Row(I).OriginalIndex;
						if (Source && Change)
						{
							const auto Old = static_cast<int>(*Source);
							if (Old == Before.Caret)
								Position.Caret = static_cast<int>(I);
							if (Old == Before.Anchor)
								Position.Anchor = static_cast<int>(I);
							if (Old == Before.Top)
								Position.Top = static_cast<int>(I);
						}
						Parts->push_back(Source ? State->ItemParts.at(*Source) : TAccessibilityAccess::NewPartId(C));
						if (Source && PreviousCurrent.Contains(*Source))
							RetainedCurrent.push_back(I);
					}
					Current = TIndexSet(RetainedCurrent);
				}
				else
					Parts = PrepareListParts(C, Items);
				if (ModeChanged && Window && Items == C.Items_)
				{
					Position = ListPosition(C);
					if (Mode == TSelectionMode::One && Current.GetCount())
						Position.Caret = Position.Anchor = static_cast<int>(Current.GetItem(0));
				}
			}

			bool IsCurrent() const override
			{
				const auto* C = Target.Model();
				return C && C->Widget_ == State && C->Handle_ == Window && State->Generation == Generation && State->ListSelection == PreviousCurrent;
			}

			void Publish() noexcept override
			{
				Commit(*State);
				PublishListData(*Target.Model(), Items, Mode, Selected, Current, Parts);
			}

			void Complete() override
			{
				if (!Target)
					return;
				const auto Owner = Target;
				{
					auto& C = *Owner.Get();
					TWidgetMutation Mutation(State);
					TWidgetSuppression Suppress(State);
					const auto PublishedGeneration = State->Generation;
					try
					{
						Purge(State, Window, PublishedGeneration);
						Mutation.Require(C.IsConstructionComplete());
						C.CheckMutable();
						if (Window)
						{
							if (ModeChanged)
							{
								TControlAccess::RecreateHandle(C,
									[&]
									{
										Mutation.Require(C.IsConstructionComplete());
									});
								Mutation.Require(C.IsConstructionComplete());
								RestoreListPosition(C, Position);
							}
							else if (Change)
							{
								ProjectList(C, &*Change);
								RestoreListPosition(C, Position, true);
							}
							else
								ProjectListData(C);
						}
					}
					catch (...)
					{
						if (!Mutation.Superseded)
							RemoveInconsistent(State, State->Generation);
						throw;
					}
				}
				if (auto* C = Owner.Get())
					TAccessibilityAccess::Changed(
						*C, std::array{ TAccessibleChange{ 0, Parts ? TAccessibleChangeKind::Structure : TAccessibleChangeKind::Selection } });
			}
		};

		static std::unique_ptr<TPreparedPropertyWrite> PrepareSelectionWrite(
			TComponent& Target, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
		{
			return std::make_unique<TSelectionWrite>(DescriptorReceiver<TListBox>(Target), Values);
		}

		static void ApplyListData(TListBox& C, const TStringList& Items, TSelectionMode Mode, const TIndexSet& Selected, bool Reset)
		{
			C.CheckMutable();
			ValidateListItems(Items.GetValues());
			ValidateListSelection(Items, Mode, Selected);
			if (C.Items_ == Items && C.SelectionMode_ == Mode && C.SelectedIndices_ == Selected && (!Reset || C.Widget_->ListSelection == Selected))
				return;
			const std::array<TPropertyValue, 3> Values{ Items, static_cast<std::int64_t>(Mode), Selected };
			TSelectionWrite Write(C, Values, Reset);
			if (!Write.IsCurrent())
				throw std::logic_error("List preparation was superseded.");
			TAccessiblePublicationBatch Accessibility(C.GetContext());
			Write.Publish();
			Write.Complete();
		}

		static void PublishListCurrent(TListBox& Control, bool NativeClick = false)
		{
			const TComponentRef<TListBox> Self(Control);
			const auto Window = Control.Handle_;
			const auto Native = Control.NativeGeneration_;
			const auto InputRevision = Control.Input_->Revision, InputEpoch = Control.Input_->Epoch;
			const auto InputFocus = GetFocus();
			const auto State = Control.Widget_;
			const auto Generation = State->Generation;
			auto Selected = ReadListSelection(Control);
			if (Selected != State->ListSelection)
			{
				State->ListSelection = std::move(Selected);
				TAccessibilityAccess::Changed(Control, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Selection } });
				Control.SelectionChanged();
				if (Self)
					ApplicationCallback(
						[&]
						{
							Control.GetOnSelectionChange().Invoke();
						});
			}
			if (NativeClick && Self && Control.Input_->Revision == InputRevision && Control.Input_->Epoch == InputEpoch && GetFocus() == InputFocus &&
				Control.Widget_ == State && State->Generation == Generation && Control.Handle_ == Window && Control.NativeGeneration_ == Native)
				TControlInputAccess::Click(Control);
		}

		static void SelectListInput(TListBox& Control, const TIndexSet& Selection)
		{
			Control.CheckMutable();
			ValidateListSelection(Control.Items_, Control.SelectionMode_, Selection);
			const auto State = Control.Widget_;
			const auto Generation = State->Generation;
			{
				TWidgetMutation Mutation(State);
				try
				{
					SelectList(Control, Selection);
					Mutation.Require(Control.IsConstructionComplete());
				}
				catch (...)
				{
					if (!Mutation.Superseded)
						RemoveInconsistent(State, Generation);
					throw;
				}
			}
			PublishListCurrent(Control);
		}

		static void FocusListInput(TListBox& Control, std::size_t Index)
		{
			if (Control.SelectionMode_ == TSelectionMode::One)
			{
				SelectListInput(Control, TIndexSet{ Index });
				return;
			}
			auto Position = ListPosition(Control);
			Position.Caret = static_cast<int>(Index);
			RestoreListPosition(Control, Position);
			TAccessibilityAccess::Changed(Control, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::State } });
		}

		static void ScrollListInput(TListBox& Control, int Index)
		{
			Control.CheckMutable();
			const auto State = Control.Widget_;
			const auto Generation = State->Generation;
			const auto Window = Control.Handle_;
			{
				TWidgetMutation Mutation(State);
				try
				{
					WidgetFail(TWidgetFault::ScrollTop);
					const auto Result = SendMessageW(Window, LB_SETTOPINDEX, Index, 0);
					Require(State, Generation, Window);
					Mutation.Require(Control.IsConstructionComplete());
					if (Result == LB_ERR)
						throw std::runtime_error("Native list scrolling failed.");
					const auto Actual = SendMessageW(Window, LB_GETTOPINDEX, 0, 0);
					Require(State, Generation, Window);
					Mutation.Require(Control.IsConstructionComplete());
					if (Actual != Index)
						throw std::runtime_error("Native list scroll position did not match.");
				}
				catch (...)
				{
					if (!Mutation.Superseded)
						RemoveInconsistent(State, Generation);
					throw;
				}
			}
			TAccessibilityAccess::Changed(Control, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::State } });
		}

		static void SelectList(TWinControl& Control)
		{
			SelectList(Control, Control.Widget_->ListSelection);
		}

		static void SelectList(TWinControl& Control, const TIndexSet& Selected)
		{
			auto& List = static_cast<TListBox&>(Control);
			const auto State = Control.Widget_;
			const auto Generation = State->Generation;
			const auto Window = Control.Handle_;
			WidgetFail(TWidgetFault::SelectRow);
			const auto Send = [&](UINT Message, WPARAM W, LPARAM L = 0)
			{
				const auto R = SendMessageW(Window, Message, W, L);
				Require(State, Generation, Window);
				return R;
			};
			if (MultipleListSelection(List.SelectionMode_))
			{
				if (Send(LB_SETSEL, FALSE, -1) == LB_ERR)
					throw std::runtime_error("Native list selection clear failed.");
				for (const auto Index : Selected.GetValues())
					if (Send(LB_SETSEL, TRUE, Index) == LB_ERR)
						throw std::runtime_error("Native list selection failed.");
				if (Selected.GetCount())
				{
					Send(LB_SETCARETINDEX, Selected.GetItem(0));
					Send(LB_SETANCHORINDEX, Selected.GetItem(0));
				}
			}
			else if (List.SelectionMode_ == TSelectionMode::One)
			{
				const auto Index = FirstListIndex(Selected);
				const auto R = Send(LB_SETCURSEL, Index ? static_cast<WPARAM>(*Index) : static_cast<WPARAM>(-1));
				if (Index && R == LB_ERR)
					throw std::runtime_error("Native list selection failed.");
			}
			if (ReadListSelection(List) != Selected)
				throw std::runtime_error("Native list selection did not match.");
		}

		static void ProjectList(TWinControl& Control, const TListRowChange* Change = nullptr)
		{
			const auto State = Control.Widget_;
			const auto Generation = State->Generation;
			const auto Items = State->Items;
			const HWND Window = Control.Handle_;
			if (!Window)
			{
				return;
			}
			auto& List = static_cast<TListBox&>(Control);
			List.RowsWindow_ = nullptr;
			TWidgetSuppression Suppress(State);
			try
			{
				TNativeAccessibilityAccess::Projecting(Control);
				std::optional<TListUpdate> Batch;
				if (!Change)
				{
					Batch.emplace(List);
					Require(State, Generation, Window);
				}
				if (Change && Change->Remove)
				{
					const auto Remaining = SendMessageW(Window, LB_DELETESTRING, *Change->Remove, 0);
					Require(State, Generation, Window);
					if (Remaining == LB_ERR)
						throw std::runtime_error("Native list deletion failed.");
				}
				const auto Add = [&](std::size_t Index)
				{
					WidgetFail(TWidgetFault::AddRow);
					const auto Added = SendMessageW(Window, Change ? LB_INSERTSTRING : LB_ADDSTRING, Change ? Index : 0,
						reinterpret_cast<LPARAM>(Items.GetValues()[Index].c_str()));
					Require(State, Generation, Window);
					if (Added != static_cast<LRESULT>(Index))
						throw std::runtime_error("Native list population failed.");
				};
				if (!Change)
				{
					SendMessageW(Window, LB_RESETCONTENT, 0, 0);
					Require(State, Generation, Window);
					if (GetWindowLongPtrW(Window, GWL_STYLE) & LBS_NODATA)
					{
						const auto Result = SendMessageW(Window, LB_SETCOUNT, Items.GetCount(), 0);
						Require(State, Generation, Window);
						if (Result == LB_ERR || Result == LB_ERRSPACE)
							throw std::runtime_error("Could not set the virtual list count.");
					}
					else
					{
						ReserveListStorage(Window, LB_INITSTORAGE, Items);
						Require(State, Generation, Window);
						for (std::size_t Index = 0; Index < Items.GetCount(); ++Index)
							Add(Index);
					}
					if (List.HorizontalExtent_)
					{
						TListBox::ProjectHorizontalExtent(List);
						Require(State, Generation, Window);
					}
				}
				else if (Change->Insert)
					Add(*Change->Insert);
				const auto Count = SendMessageW(Window, LB_GETCOUNT, 0, 0);
				Require(State, Generation, Window);
				if (Count != static_cast<LRESULT>(Items.GetCount()))
				{
					throw std::runtime_error("Native list item count differs.");
				}
				List.NativeItems_ = Items;
				List.RowsWindow_ = Window;
				// Inserting before a single selection shifts the selection but leaves the native caret at its old index.
				if (!Change || (List.SelectionMode_ == TSelectionMode::One && State->ListSelection.GetCount()) ||
					ReadListSelection(List) != State->ListSelection)
					SelectList(Control);
			}
			catch (...)
			{
				RemoveInconsistent(State, Generation);
				throw;
			}
		}

		static void Created(TWinControl& Control)
		{
			const auto State = Control.Widget_;
			Advance(*State);
			if (Control.Kind_ != TWinControl::TNativeKind::TextEdit && Control.Kind_ != TWinControl::TNativeKind::ListBox)
				return;
			TWidgetSuppression Suppress(State);
			if (Control.Kind_ == TWinControl::TNativeKind::ListBox)
			{
				ProjectList(Control);
				return;
			}
			// Capture becomes reliable only after the retained range is projected.
			State->SkipSelectionCapture = true;
			const auto Generation = State->Generation;
			const HWND Window = Control.Handle_;
			if (State->PasswordChar && !State->Multiline)
			{
				SendMessageW(Window, EM_SETPASSWORDCHAR, State->PasswordChar, 0);
				Require(State, Generation, Window);
			}

			SendMessageW(Window, EM_LIMITTEXT, State->MaxLength, 0);
			Require(State, Generation, Window);
			if (SendMessageW(Window, EM_GETLIMITTEXT, 0, 0) != ExpectedEditLimit(State->MaxLength, State->Multiline))
			{
				throw std::runtime_error("Native edit limit failed.");
			}
			Require(State, Generation, Window);
			if (!SetWindowTextW(Window, State->Draft.c_str()))
			{
				NativeError("SetWindowTextW edit creation");
			}
			Require(State, Generation, Window);
			if (Read(State, Window) != State->Draft)
			{
				throw std::runtime_error("Native edit recreation text differs.");
			}
			SendMessageW(Window, EM_SETSEL, State->Selection.Start, State->Selection.End);
			Require(State, Generation, Window);
			State->Selection = NativeSelection(State, Window);
			State->SkipSelectionCapture = false;
			PrepareTextScroll(static_cast<TTextEdit&>(Control));
			TTextEdit::ProjectInput(Control);
			Require(State, Generation, Window);
			RequestTextScroll(static_cast<TTextEdit&>(Control));
		}

		static void Release(TWinControl& Control)
		{
			const auto State = Control.Widget_;
			if (Control.Kind_ == TWinControl::TNativeKind::ListBox)
				static_cast<TListBox&>(Control).RowsWindow_ = nullptr;
			if (Control.Kind_ == TWinControl::TNativeKind::TextEdit && !State->SkipSelectionCapture && State->Self)
			{
				State->Selection = NativeSelection(State, State->Editor ? State->Editor : Control.Handle_);
			}
			Advance(*State, true);
			Purge(State, Control.Handle_, State->Generation, !State->Self);
			State->Composing = false;
			State->SkipSelectionCapture = false;
		}

		static bool EditNotification(TTextEdit& Control, UINT Code)
		{
			const auto State = Control.Widget_;
			if (Code == EN_ERRSPACE)
			{
				throw std::runtime_error("Native edit ran out of buffer space.");
			}
			if (Code == EN_MAXTEXT)
			{
				const auto Before = Status(*State);
				State->Limited = true;
				State->OperationLimited = true;
				if (State->Composing)
				{
					State->CompositionLimited = true;
				}
				Sample(Control, true, Before != Status(*State));
				return true;
			}
			if (Code == EN_CHANGE)
			{
				Sample(Control, true);
				return true;
			}
			return false;
		}

		static bool ListMessage(TListBox& Control, UINT Message, WPARAM WParam, LRESULT& Result)
		{
			if (Control.GetMode() != TCreationMode::Design || Control.Widget_->Suppression)
				return false;
			if (ListSelectionInput(Message))
			{
				Result = LB_ERR;
				return true;
			}
			if (Control.Design_ &&
				(Message == WM_RBUTTONUP || Message == WM_NCRBUTTONUP || (Keyboard(Message) && (WParam == VK_APPS || WParam == VK_F10))))
				return false;
			if (WidgetInput(Message) || Message == WM_GETDLGCODE || Message == WM_COMMAND)
			{
				Result = 0;
				return true;
			}
			return false;
		}

		static bool EditMessage(TWinControl& Control, TTextEdit* Edit, HWND Window, UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
		{
			const auto State = Control.Widget_;
			if (Edit && (Message == WM_SETFONT || Message == WM_DPICHANGED_AFTERPARENT))
			{
				PrepareTextScroll(*Edit);
				const auto Generation = State->Generation;
				Result = DefSubclassProc(Window, Message, WParam, LParam);
				if (State->Self && State->Generation == Generation && Edit->GetHandle() == Window)
				{
					RequestTextScroll(*Edit);
					ArrangeTextScroll(*Edit);
				}
				return true;
			}
			if (Control.GetMode() == TCreationMode::Design)
			{
				if (Control.Design_ &&
					(Message == WM_RBUTTONUP || Message == WM_NCRBUTTONUP ||
						((Message == WM_KEYDOWN || Message == WM_SYSKEYDOWN) && (WParam == VK_APPS || WParam == VK_F10))))
					return false;
				if (WidgetInput(Message) || Message == WM_GETDLGCODE || Message == WM_CONTEXTMENU)
				{
					Result = 0;
					return true;
				}
				return false;
			}
			const auto Default = [&]
			{
				return DefSubclassProc(Window, Message, WParam, LParam);
			};
			if (Edit && !State->Multiline && (WParam == VK_RETURN || WParam == VK_ESCAPE))
			{
				const auto LocalKey = [&]
				{
					return (WParam == VK_RETURN ? Edit->GetOnAccept() : Edit->GetOnCancel()).GetReceiver();
				};
				if (Message == WM_GETDLGCODE)
				{
					const auto* Key = reinterpret_cast<const MSG*>(LParam);
					// A local handler can clear its binding while the key is held.
					const bool Repeat = Key && (Key->lParam & (static_cast<LPARAM>(1) << 30));
					if (!State->Composing && !Repeat && !LocalKey())
						return false;
					Result = Default() | DLGC_WANTMESSAGE;
					return true;
				}
				if (!State->Composing && Message == WM_KEYDOWN && !State->Suppression && Control.IsApplicationReady())
				{
					if (!(LParam & (static_cast<LPARAM>(1) << 30)) && LocalKey())
					{
						if (WParam == VK_RETURN)
							Edit->RequestAccept();
						else
							Edit->CancelEdit();
					}
					Result = 0;
					return true;
				}
				if (!State->Composing && (Message == WM_CHAR || Message == WM_KEYUP))
				{
					Result = 0;
					return true;
				}
			}
			if (State->Suppression)
			{
				return false;
			}
			// Native edit windows can omit the change notification for WM_SETTEXT. Sampling
			// the draft after the write also handles notifications already delivered inline.
			const bool ReplaceText = Message == WM_SETTEXT;
			const bool ComposeStart = Message == WM_IME_STARTCOMPOSITION;
			const bool ComposeEnd = Message == WM_IME_ENDCOMPOSITION;
			const bool EditOperation = ReplaceText || Message == EM_REPLACESEL || Message == WM_CUT || Message == WM_PASTE || Message == WM_CLEAR ||
				Message == WM_UNDO || Message == WM_IME_COMPOSITION ||
				(Message == WM_CHAR && (WParam >= L' ' || WParam == VK_BACK || (State->Multiline && WParam == VK_RETURN))) ||
				(Message == WM_KEYDOWN && (WParam == VK_DELETE || WParam == VK_BACK));
			if (!EditOperation && !ComposeStart && !ComposeEnd && !Keyboard(Message) && !Pointer(Message))
			{
				return false;
			}
			const auto Generation = State->Generation;
			if (EditOperation && (!State->EditDepth || State->EditGeneration != Generation))
			{
				State->OperationLimited = false;
				State->EditGeneration = Generation;
			}
			if (ComposeStart)
			{
				State->Composing = true;
				State->CompositionLimited = false;
				State->CompositionChanged = false;
			}
			if (EditOperation)
			{
				++State->EditDepth;
			}

			struct TDepth
			{
				std::shared_ptr<TWidgetState> State;
				bool Active;

				~TDepth()
				{
					if (Active)
					{
						--State->EditDepth;
					}
				}
			} Depth{ State, EditOperation };

			Result = Default();
			auto* Live = State->Self.Get();
			if (!Live || State->Generation != Generation || (Live->Handle_ != Window && State->Editor != Window))
			{
				return true;
			}
			if (ReplaceText)
			{
				Sample(*Live, true);
				return true;
			}
			if (ComposeEnd)
			{
				State->Composing = false;
				Sample(*Live, true, true, true);
				return true;
			}
			if (ComposeStart)
			{
				EditChanged(*Live);
				return true;
			}
			State->Selection = NativeSelection(State, Window);
			return true;
		}

		static void Capture(TNativeSession& Session, std::vector<TWidgetStamp>& Result) noexcept
		{
			Result.clear();
			for (const auto& Weak : Session.Widgets)
				if (auto State = Weak.lock())
				{
					if (auto* Control = State->Self.Get(); Control && (!State->ButtonSource || State->RuntimeSource))
					{
						const auto Meaning = State->SeparateInputMeaning ? State->InputMeaning : State->Generation;
						if (!Control->Handle_)
							Result.push_back({ State, nullptr, Meaning, false });
						const HWND Handles[] = { Control->Handle_, State->Editor, State->Popup, State->Header };
						static_assert(std::size(Handles) == WidgetCaptureHandleCount);
						for (std::size_t I = 0; I < std::size(Handles); ++I)
							if (Handles[I])
								Result.push_back({ State, Handles[I], Meaning,
									I == static_cast<std::size_t>(TWidgetHandleKind::Control) && Control->Sheet_ != nullptr,
									I == static_cast<std::size_t>(TWidgetHandleKind::Control) ? State->NestedInputWindows : nullptr });
					}
				}
		}

		static bool Stale(const std::vector<TWidgetStamp>& Stamps, const MSG& Message)
		{
			const bool GenericInput = WidgetInput(Message.message);
			const bool Notification = Message.message == WM_COMMAND || Message.message == WM_NOTIFY;
			for (const auto& Stamp : Stamps)
			{
				if (!Stamp.Window)
					continue;
				const bool Nested = Stamp.Nested && std::ranges::find(*Stamp.Nested, Message.hwnd) != Stamp.Nested->end();
				const bool NestedCommand = Stamp.Nested && Notification && Message.message == WM_COMMAND &&
					std::ranges::find(*Stamp.Nested, reinterpret_cast<HWND>(Message.lParam)) != Stamp.Nested->end();
				const bool Input = GenericInput || (Nested && Message.message == BM_CLICK) ||
					(Stamp.State->ButtonSource && Message.message == BM_CLICK && Stamp.Window == Message.hwnd) ||
					(Stamp.State->ListSource && Stamp.Window == Message.hwnd && ListSelectionInput(Message.message));
				if (!Input && !Notification)
					continue;
				if ((Input || NestedCommand || Stamp.IncludesChildren ||
						(Stamp.State->ButtonSource && Notification && Message.message == WM_COMMAND &&
							reinterpret_cast<HWND>(Message.lParam) == Stamp.Window)) &&
					(Nested || NestedCommand || Stamp.Window == Message.hwnd ||
						(Stamp.State->ButtonSource && Message.message == WM_COMMAND && reinterpret_cast<HWND>(Message.lParam) == Stamp.Window) ||
						(Stamp.IncludesChildren && IsChild(Stamp.Window, Message.hwnd))))
				{
					auto* Control = Stamp.State->Self.Get();
					return !Control ||
						(Control->Handle_ != Stamp.Window && Stamp.State->Editor != Stamp.Window && Stamp.State->Popup != Stamp.Window &&
							Stamp.State->Header != Stamp.Window) ||
						(Stamp.State->SeparateInputMeaning ? Stamp.State->InputMeaning : Stamp.State->Generation) != Stamp.Generation;
				}
			}
			return false;
		}

		// A combo list is a top-level window outside the window tree of its control.
		static HWND PopupHost(const std::vector<TWidgetStamp>& Stamps, HWND Window) noexcept
		{
			for (const auto& Stamp : Stamps)
			{
				if (Stamp.Window != Window || Stamp.State->Popup != Window)
					continue;
				if (auto* Control = Stamp.State->Self.Get())
					return Control->Handle_;
			}
			return nullptr;
		}

		static bool DispatchStale(TNativeSession& Session, HWND Window, UINT Message, WPARAM WParam, LPARAM LParam)
		{
			// Dialog translation can dispatch the retrieved input after reentrant population.
			// Its generation does not govern distinct synchronous input from that callback.
			if (!Session.PendingWidgets || !Session.PendingMessage || Session.PendingMessage->hwnd != Window ||
				Session.PendingMessage->message != Message || Session.PendingMessage->wParam != WParam || Session.PendingMessage->lParam != LParam)
			{
				return false;
			}
			MSG Input{};
			Input.hwnd = Window;
			Input.message = Message;
			Input.wParam = WParam;
			Input.lParam = LParam;
			return Stale(*Session.PendingWidgets, Input) || TControlInputAccess::Stale(*Session.PendingMouse, Input);
		}

		static void RetrievedHook(const std::vector<TWidgetStamp>& Stamps, const MSG& Message, const std::vector<TControlMouseStamp>& Mouse) noexcept
		{
			for (const auto& Stamp : Stamps)
			{
				if (!Stamp.Window)
					continue;
				const bool Nested = Stamp.Nested && std::ranges::find(*Stamp.Nested, Message.hwnd) != Stamp.Nested->end();
				if (!WidgetInput(Message.message) && !(Nested && Message.message == BM_CLICK) &&
					!(Stamp.State->ButtonSource && Stamp.Window == Message.hwnd && Message.message == BM_CLICK) &&
					!(Stamp.State->ListSource && Stamp.Window == Message.hwnd && ListSelectionInput(Message.message)))
					continue;
				if (Nested || Stamp.Window == Message.hwnd || (Stamp.IncludesChildren && IsChild(Stamp.Window, Message.hwnd)))
				{
					auto Once = WidgetRetrieveHook;
					WidgetRetrieveHook = nullptr;
					if (Once)
						try
						{
							Once();
						}
						catch (...)
						{
							if (!WidgetRetrieveFailure)
								WidgetRetrieveFailure = std::current_exception();
						}
					return;
				}
			}
			for (const auto& Stamp : Mouse)
				if (Pointer(Message.message) && Stamp.Window == Message.hwnd)
				{
					auto Once = WidgetRetrieveHook;
					WidgetRetrieveHook = nullptr;
					if (Once)
						try
						{
							Once();
						}
						catch (...)
						{
							if (!WidgetRetrieveFailure)
								WidgetRetrieveFailure = std::current_exception();
						}
					return;
				}
		}
	};

#include "widget_property_writes.inc"
#ifdef DCL_RUNTIME_INSTRUMENTED
	std::uint64_t TWidgetTestAccess::ListGeneration(const TListBox& C)
	{
		return TWidgetAccess::State(C)->Generation;
	}

	void TWidgetTestAccess::SetListGeneration(TListBox& C, std::uint64_t Value)
	{
		TWidgetAccess::State(C)->Generation = Value;
	}
#endif
	void TWidgetTestAccess::Fail(TWidgetFault Fault, int After)
	{
		WidgetFault = Fault;
		WidgetFaultAfter = After;
	}

	std::exception_ptr TWidgetTestAccess::TakeRetrievedFailure() noexcept
	{
		return std::exchange(WidgetRetrieveFailure, {});
	}

	void TWidgetTestAccess::AfterRetrieve(void (*Hook)())
	{
		WidgetRetrieveHook = Hook;
	}
}

const wchar_t* TTextEdit::NativeCreationText() const
{
	return L"";
}

void TTextEdit::WriteLocalCaption(std::wstring_view Value)
{
	Detail::TWidgetAccess::SetText(*this, Value, true, Detail::TWidgetAccess::EditLines(*this));
}

TTextEdit::TTextEdit(TConstructionKey Key)
	: TWinControl(Key, TNativeKind::TextEdit, TConstructionModes::RuntimeAndDesign)
	, OnEditChange_(*this)
	, OnAccept_(*this)
	, OnCancel_(*this)
{
}

void TTextEdit::SizeNativeIntrinsic()
{
	Detail::TWidgetAccess::ArrangeTextScroll(*this);
}

void TTextEdit::ProjectNativeIntrinsic()
{
	Detail::TWidgetAccess::ArrangeTextScroll(*this);
}

bool TTextEdit::NativeIntrinsicLayoutActive() const
{
	return Detail::TWidgetAccess::TextScrollActive(*this);
}

bool TTextEdit::NativeIntrinsicClientDependent() const
{
	return Detail::TWidgetAccess::ClientDependentIntrinsic(*this);
}

bool TTextEdit::GetMultiline() const
{
	GetContext().CheckThread();
	return Multiline_;
}

void TTextEdit::SetMultiline(bool Value)
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	if (Multiline_ == Value)
		return;
	auto Lines = Detail::TWidgetAccess::EditLines(*this);
	Lines.Multiline = Value;
	Detail::TWidgetAccess::ApplyTextStyle(*this, GetCaption(), Lines, ReadOnly_, Border_, MaxLength_);
}

wchar_t TTextEdit::GetPasswordChar() const
{
	GetContext().CheckThread();
	return Detail::TWidgetAccess::State(*this)->PasswordChar;
}

void TTextEdit::SetPasswordChar(wchar_t Value)
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	if (Value >= 0xd800 && Value <= 0xdfff)
		throw std::invalid_argument("PasswordChar must be a single UTF-16 character.");
	const auto State = Detail::TWidgetAccess::State(*this);
	if (State->PasswordChar == Value)
		return;
	Detail::TAccessiblePublicationBatch Batch(GetContext());
	Detail::TWidgetAccess::Advance(*State);
	State->PasswordChar = Value;
	Detail::TAccessibilityAccess::Changed(*this, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Properties } });
	if (HandleAllocated() && !Multiline_)
		Detail::CallbackSendMessage(GetHandle(), EM_SETPASSWORDCHAR, Value);
}

bool TTextEdit::GetReadOnly() const
{
	GetContext().CheckThread();
	return ReadOnly_;
}

void TTextEdit::SetReadOnly(bool Value)
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	if (ReadOnly_ == Value)
		return;
	Detail::TWidgetAccess::ApplyTextStyle(*this, GetCaption(), Detail::TWidgetAccess::EditLines(*this), Value, Border_, MaxLength_);
}

bool TTextEdit::GetWordWrap() const
{
	GetContext().CheckThread();
	return WordWrap_;
}

void TTextEdit::SetWordWrap(bool Value)
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	if (WordWrap_ == Value)
		return;
	auto Lines = Detail::TWidgetAccess::EditLines(*this);
	Lines.WordWrap = Value;
	Detail::TWidgetAccess::ApplyTextStyle(*this, GetCaption(), Lines, ReadOnly_, Border_, MaxLength_);
}

bool TTextEdit::GetHorizontalScroll() const
{
	GetContext().CheckThread();
	return HorizontalScroll_;
}

void TTextEdit::SetHorizontalScroll(bool Value)
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	if (HorizontalScroll_ == Value)
		return;
	auto Lines = Detail::TWidgetAccess::EditLines(*this);
	Lines.HorizontalScroll = Value;
	Detail::TWidgetAccess::ApplyTextStyle(*this, GetCaption(), Lines, ReadOnly_, Border_, MaxLength_);
}

bool TTextEdit::GetVerticalScroll() const
{
	GetContext().CheckThread();
	return VerticalScroll_;
}

void TTextEdit::SetVerticalScroll(bool Value)
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	if (VerticalScroll_ == Value)
		return;
	auto Lines = Detail::TWidgetAccess::EditLines(*this);
	Lines.VerticalScroll = Value;
	Detail::TWidgetAccess::ApplyTextStyle(*this, GetCaption(), Lines, ReadOnly_, Border_, MaxLength_);
}

bool TTextEdit::GetAutoHideVerticalScroll() const
{
	GetContext().CheckThread();
	return AutoHideVerticalScroll_;
}

void TTextEdit::SetAutoHideVerticalScroll(bool Value)
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	if (AutoHideVerticalScroll_ == Value)
		return;
	auto Lines = Detail::TWidgetAccess::EditLines(*this);
	Lines.AutoHide = Value;
	Detail::TWidgetAccess::ApplyTextStyle(*this, GetCaption(), Lines, ReadOnly_, Border_, MaxLength_);
}

bool TTextEdit::GetBorder() const
{
	GetContext().CheckThread();
	return Border_;
}

void TTextEdit::SetBorder(bool Value)
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	if (Border_ == Value)
		return;
	Detail::TWidgetAccess::ApplyTextStyle(*this, GetCaption(), Detail::TWidgetAccess::EditLines(*this), ReadOnly_, Value, MaxLength_);
}

std::optional<TContentColorDefaults> TTextEdit::GetContentColorDefaults() const
{
	return ColorDefaults_;
}

std::wstring_view TTextEdit::GetText() const
{
	return GetCaption();
}

void TTextEdit::SetText(std::wstring_view Text)
{
	SetCaption(Text);
}

std::wstring TTextEdit::GetEditText() const
{
	return Detail::TWidgetAccess::State(*this)->Draft;
}

void TTextEdit::ProjectInput(TComponent& Owner)
{
	auto& Edit = static_cast<TTextEdit&>(Owner);
	if (!Edit.HandleAllocated())
		return;
	const auto Window = Edit.GetHandle();
	Detail::SetEditCase(Window, Edit.CharCase_);
	if (!Edit.Multiline_ && !SendMessageW(Window, EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>(Edit.TextHint_.c_str())))
		NativeError("Set edit text hint");
	InvalidateRect(Window, nullptr, TRUE);
}

TEditCharCase TTextEdit::GetCharCase() const
{
	GetContext().CheckThread();
	return CharCase_;
}

void TTextEdit::SetCharCase(TEditCharCase Value)
{
	CheckMutable();
	Detail::ValidateEditCase(static_cast<std::int64_t>(Value));
	if (CharCase_ == Value)
		return;
	CharCase_ = Value;
	ProjectInput(*this);
}

std::wstring_view TTextEdit::GetTextHint() const
{
	GetContext().CheckThread();
	return TextHint_;
}

void TTextEdit::SetTextHint(std::wstring_view Value)
{
	CheckMutable();
	Detail::TEditAccess::ValidateTextHint(Value);
	if (TextHint_ == Value)
		return;
	TextHint_ = Value;
	ProjectInput(*this);
}

std::size_t TTextEdit::GetMaxLength() const
{
	GetContext().CheckThread();
	return MaxLength_;
}

void TTextEdit::SetMaxLength(std::size_t Value)
{
	TDispatchScope Scope(GetContext());
	Detail::TWidgetAccess::MaxLength(*this, Value);
}

TTextEditStatus TTextEdit::GetEditStatus() const
{
	return Detail::TWidgetAccess::Status(*Detail::TWidgetAccess::State(*this));
}

bool TTextEdit::IsEditModified() const
{
	return Detail::TWidgetAccess::State(*this)->Draft != GetCaption();
}

TTextSelection TTextEdit::GetSelection() const
{
	TDispatchScope Dispatch(GetContext());
	const auto State = Detail::TWidgetAccess::State(*this);
	if (GetHandle())
	{
		State->Selection = Detail::TWidgetAccess::NativeSelection(State, GetHandle());
	}
	return State->Selection;
}

void TTextEdit::SetSelection(TTextSelection Selection)
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	const auto State = Detail::TWidgetAccess::State(*this);
	if (Selection.Start > Selection.End || Selection.End > State->Draft.size())
	{
		throw std::out_of_range("Text selection requires sorted offsets within edit text.");
	}
	if (GetHandle())
	{
		const auto Generation = State->Generation;
		SendMessageW(GetHandle(), EM_SETSEL, Selection.Start, Selection.End);
		Detail::TWidgetAccess::Require(State, Generation, GetHandle());
		if (Detail::TWidgetAccess::NativeSelection(State, GetHandle()) != Selection)
		{
			throw std::runtime_error("Native edit selection did not match.");
		}
	}
	State->Selection = Selection;
}

void TTextEdit::SelectAll()
{
	SetSelection({ 0, Detail::TWidgetAccess::State(*this)->Draft.size() });
}

void TTextEdit::RequestAccept()
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	const auto State = Detail::TWidgetAccess::State(*this);
	if (Detail::TWidgetAccess::Status(*State) != TTextEditStatus::Ready)
	{
		return;
	}
	Detail::TWidgetAccess::Sample(*this, false);
	if (Detail::TWidgetAccess::Status(*State) == TTextEditStatus::Ready)
	{
		::Dcl::Detail::ApplicationCallback(
			[&]
			{
				OnAccept_.Invoke();
			});
	}
}

void TTextEdit::CancelEdit()
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	TComponentRef<TTextEdit> Self(*this);
	SetText(GetCaption());
	if (Self)
	{
		::Dcl::Detail::ApplicationCallback(
			[&]
			{
				OnCancel_.Invoke();
			});
	}
}

TEvent<>& TTextEdit::GetOnEditChange() noexcept
{
	return OnEditChange_;
}

TEvent<>& TTextEdit::GetOnAccept() noexcept
{
	return OnAccept_;
}

TEvent<>& TTextEdit::GetOnCancel() noexcept
{
	return OnCancel_;
}

const Dcl::TClassIdentity& TTextEdit::StaticIdentity()
{
	static const Dcl::TClassIdentity Identity("TTextEdit", &TWinControl::StaticIdentity(),
		[]
		{
			auto Traits = TWinControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Layout = { 63, true, true, true, false };
			Traits.TabStop = true;
			Traits.InputEvents |= Dcl::Detail::InputClick | Dcl::Detail::InputDoubleClick | Dcl::Detail::InputMouseDown | Dcl::Detail::InputMouseUp |
				Dcl::Detail::InputMouseMove | Dcl::Detail::InputMouseEnter | Dcl::Detail::InputMouseLeave | Dcl::Detail::InputEnter |
				Dcl::Detail::InputExit | Dcl::Detail::InputKeyDown | Dcl::Detail::InputKeyPress | Dcl::Detail::InputKeyUp;
			return Traits;
		}());
	return Identity;
}

void TCompiledFormWrites::TextStyle(TTextEdit& Control, const std::wstring& Caption, bool Multiline, bool ReadOnly, bool VerticalScroll, bool Border,
	bool AutoHideVerticalScroll, std::int64_t MaxLength, const std::wstring& PasswordChar, bool WordWrap, bool HorizontalScroll)
{
	Detail::TWidgetAccess::ApplyTextStyle(Control, Caption, { Multiline, VerticalScroll, WordWrap, HorizontalScroll, AutoHideVerticalScroll },
		ReadOnly, Border, static_cast<std::size_t>(MaxLength));
	Control.SetPasswordChar(Detail::TWidgetAccess::PasswordMask(PasswordChar));
}

namespace Detail
{
	template<class C, auto Field, auto Project>
	TPropertyDescriptor EditCaseProperty()
	{
		const TPropertyChoice Cases[]{ { std::int64_t{ 0 }, L"Normal" }, { std::int64_t{ 1 }, L"UpperCase" }, { std::int64_t{ 2 }, L"LowerCase" } };
		return TPropertyDescriptor(
			"CharCase", TValueKind::Integer,
			[](const TComponent& Owner) -> TPropertyValue
			{
				return static_cast<std::int64_t>(DescriptorReceiver<C>(Owner).GetCharCase());
			},
			[](TComponent& Owner, const TPropertyValue& Value)
			{
				DescriptorReceiver<C>(Owner).SetCharCase(static_cast<TEditCharCase>(std::get<std::int64_t>(Value)));
			},
			nullptr, TPropertyRole::PersistentValue,
			[](const TPropertyValue& Value)
			{
				ValidateEditCase(std::get<std::int64_t>(Value));
			},
			nullptr,
			[](TComponent& Owner)
			{
				(void)DescriptorReceiver<C>(Owner);
			},
			L"Uppercase or lowercase conversion for user input.", Cases, TReferenceLoadPhase::References, nullptr,
			[](TComponent& Owner, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values) -> std::unique_ptr<TPreparedPropertyWrite>
			{
				auto& Edit = DescriptorReceiver<C>(Owner);
				return std::make_unique<TPreparedStoredField<TEditCharCase, Project>>(
					Edit, Edit.*Field, static_cast<TEditCharCase>(std::get<std::int64_t>(Values.front())));
			})
			.WithCategory(TPropertyCategory::Behavior);
	}
}

const TClassDescriptor& TTextEdit::StaticClass()
{
	static const Dcl::TClassDescriptor Type = []
	{
		const std::array Events{ MakeEvent<TTextEdit, &TTextEdit::GetOnEditChange>("OnEditChange", L"The live edit text or edit status changed.")
									 .WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TTextEdit, &TTextEdit::GetOnAccept>("OnAccept", L"The application is asked to accept the ready edit draft.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TTextEdit, &TTextEdit::GetOnCancel>("OnCancel", L"The edit draft was restored to Caption.")
				.WithCategory(TPropertyCategory::Behavior) };
		const std::array OwnProperties{ Detail::EditCaseProperty<TTextEdit, &TTextEdit::CharCase_, &TTextEdit::ProjectInput>(),
			MakeProperty<TTextEdit, std::wstring, &TTextEdit::GetTextHint, &TTextEdit::SetTextHint>(
				"TextHint", nullptr, TPropertyRole::PersistentValue,
				[](const TPropertyValue& V)
				{
					Detail::TEditAccess::ValidateTextHint(std::get<std::wstring>(V));
				},
				L"Gray text shown while the field is empty and unfocused.", {},
				[](TComponent& Owner, std::span<const TPropertyValue>,
					std::span<const TPropertyValue> Values) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					auto& Edit = Detail::DescriptorReceiver<TTextEdit>(Owner);
					return std::make_unique<Detail::TPreparedStoredField<std::wstring, &TTextEdit::ProjectInput>>(
						Edit, Edit.TextHint_, std::get<std::wstring>(Values.front()));
				})
				.WithCategory(TPropertyCategory::Appearance),
			TPropertyDescriptor(
				"PasswordChar", TValueKind::Utf16String,
				+[](const TComponent& C) -> TPropertyValue
				{
					const auto Mask = Detail::DescriptorReceiver<TTextEdit>(C).GetPasswordChar();
					return Mask ? std::wstring(1, Mask) : std::wstring{};
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					Detail::DescriptorReceiver<TTextEdit>(C).SetPasswordChar(Detail::TWidgetAccess::PasswordMask(V));
				},
				nullptr, TPropertyRole::PersistentValue,
				+[](const TPropertyValue& V)
				{
					(void)Detail::TWidgetAccess::PasswordMask(V);
				},
				nullptr,
				+[](TComponent& C)
				{
					(void)Detail::DescriptorReceiver<TTextEdit>(C);
				},
				L"Mask character for single-line editing. Leave empty to display the text.")
				.WithCompiledRead("Dcl::TCompiledFormReads::PasswordChar")
				.WithCategory(TPropertyCategory::Appearance),
			MakeProperty<TTextEdit, std::int64_t, &TTextEdit::GetMaxLength, &TTextEdit::SetMaxLength>(
				"MaxLength", nullptr, TPropertyRole::PersistentValue,
				[](const TPropertyValue& V)
				{
					const auto N = std::get<std::int64_t>(V);
					if (N < 0 || N > INT_MAX)
						throw std::out_of_range("Edit typing limit is outside its range.");
				},
				L"Typing limit in UTF-16 units. Zero allows the native maximum. Existing text is preserved.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TTextEdit, bool, &TTextEdit::GetMultiline, &TTextEdit::SetMultiline>("Multiline", nullptr, TPropertyRole::PersistentValue,
				nullptr, L"Display and edit multiple lines; programmatic line endings are preserved in either mode.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TTextEdit, bool, &TTextEdit::GetReadOnly, &TTextEdit::SetReadOnly>(
				"ReadOnly", nullptr, TPropertyRole::PersistentValue, nullptr, L"Prevent native user text changes at run time.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TTextEdit, bool, &TTextEdit::GetWordWrap, &TTextEdit::SetWordWrap>(
				"WordWrap", nullptr, TPropertyRole::PersistentValue, nullptr, L"Wrap long lines to the width of a multiline edit.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TTextEdit, bool, &TTextEdit::GetHorizontalScroll, &TTextEdit::SetHorizontalScroll>("HorizontalScroll", nullptr,
				TPropertyRole::PersistentValue, nullptr, L"Show a horizontal scrollbar when Multiline is enabled and WordWrap is off.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TTextEdit, bool, &TTextEdit::GetVerticalScroll, &TTextEdit::SetVerticalScroll>(
				"VerticalScroll", nullptr, TPropertyRole::PersistentValue, nullptr, L"Show a vertical scrollbar; requires Multiline.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TTextEdit, bool, &TTextEdit::GetBorder, &TTextEdit::SetBorder>(
				"Border", nullptr, TPropertyRole::PersistentValue, nullptr, L"Display the native edit client edge.")
				.WithCategory(TPropertyCategory::Appearance),
			MakeProperty<TTextEdit, bool, &TTextEdit::GetAutoHideVerticalScroll, &TTextEdit::SetAutoHideVerticalScroll>("AutoHideVerticalScroll",
				nullptr, TPropertyRole::PersistentValue, nullptr, L"Hide the enabled multiline scrollbar while all wrapped text fits.")
				.WithCategory(TPropertyCategory::Behavior) };
		const std::array<TPropertyAssignment, 12> OwnDefaults{ { { "CharCase", std::int64_t{ 0 } }, { "TextHint", std::wstring{} },
			{ "WordWrap", true }, { "HorizontalScroll", false }, { "PasswordChar", std::wstring{} }, { "TabStop", true }, { "Multiline", false },
			{ "ReadOnly", false }, { "VerticalScroll", false }, { "Border", true }, { "AutoHideVerticalScroll", false },
			{ "MaxLength", std::int64_t{ 32767 } } } };
		const std::array<std::string_view, 10> Members{ "Caption", "Multiline", "ReadOnly", "VerticalScroll", "Border", "AutoHideVerticalScroll",
			"MaxLength", "PasswordChar", "WordWrap", "HorizontalScroll" };
		const std::array Groups{ TPropertyGroupDescriptor(
			"TextStyle", Members,
			[](std::span<const TPropertyValue> Values)
			{
				const auto Maximum = std::get<std::int64_t>(Values[6]);
				if (Maximum < 0 || Maximum > INT_MAX || !Detail::ValidTextEditText(std::get<std::wstring>(Values[0])) ||
					((std::get<bool>(Values[3]) || std::get<bool>(Values[9])) && !std::get<bool>(Values[1])))
					throw std::invalid_argument("Edit text and styles require a valid complete tuple.");
			},
			[](TComponent& Component, std::span<const TPropertyValue> Values)
			{
				TCompiledFormWrites::TextStyle(Detail::DescriptorReceiver<TTextEdit>(Component), std::get<std::wstring>(Values[0]),
					std::get<bool>(Values[1]), std::get<bool>(Values[2]), std::get<bool>(Values[3]), std::get<bool>(Values[4]),
					std::get<bool>(Values[5]), std::get<std::int64_t>(Values[6]), std::get<std::wstring>(Values[7]), std::get<bool>(Values[8]),
					std::get<bool>(Values[9]));
			},
			[](TComponent& Component)
			{
				(void)Detail::DescriptorReceiver<TTextEdit>(Component);
			},
			nullptr, TPropertyGroupLoadPhase::Ordinary, Detail::TWidgetAccess::PrepareTextWrite) };
		const auto Properties = Detail::WithLayoutProperties<63>(OwnProperties);
		const auto Defaults = Detail::WithLayoutDefaults<63>(OwnDefaults);

		auto Colors = MakeContentColorMetadata(ColorDefaults_);
		for (const auto& Property : Properties)
			Colors.Properties.push_back(Property);
		Colors.Defaults.insert(Colors.Defaults.end(), Defaults.begin(), Defaults.end());
		for (const auto& Group : Groups)
			Colors.Groups.push_back(Group);
		return TClassDescriptor(StaticIdentity(), &TWinControl::StaticClass(), std::move(Colors.Properties),
			Detail::ControlInputEvents<TTextEdit,
				Detail::InputClick | Detail::InputDoubleClick | Detail::InputMouseDown | Detail::InputMouseUp | Detail::InputMouseMove |
					Detail::InputMouseEnter | Detail::InputMouseLeave | Detail::InputEnter | Detail::InputExit | Detail::InputKeyDown |
					Detail::InputKeyPress | Detail::InputKeyUp>(Events),
			Dcl::TClassConstruction::Concrete, std::move(Colors.Defaults), std::move(Colors.Groups), TVisualCapabilities{ true, false, false },
			nullptr, nullptr, nullptr, {}, Detail::OrdinaryLayout);
	}();
	return Type;
}

const TClassIdentity& TTextEdit::GetClassIdentity() const
{
	return StaticIdentity();
}

TListBox::TListBox(TConstructionKey Key)
	: TWinControl(Key, TNativeKind::ListBox, TConstructionModes::RuntimeAndDesign)
	, OnSelectionChange_(*this)
{
	Detail::TControlInputAccess::Route(*this, Detail::TControlClickRoute::Selection);
	SetGeometry(TChildGeometry{ { 0, 0 }, 120, 96 });
}

TStringList TListBox::GetItems() const
{
	GetContext().CheckThread();
	return Items_;
}

int TListBox::GetHorizontalExtent() const
{
	GetContext().CheckThread();
	return HorizontalExtent_;
}

void TListBox::ProjectHorizontalExtent(TComponent& Owner)
{
	auto& List = static_cast<TListBox&>(Owner);
	if (const auto Dpi = List.GetWindowDpi())
	{
		const int Width = LogicalToPixels(TLogicalSize{ List.HorizontalExtent_, 0 }, *Dpi).Width;
		SendMessageW(List.GetHandle(), LB_SETHORIZONTALEXTENT, Width, 0);
	}
}

void TListBox::SetHorizontalExtent(int Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Value < 0)
		throw std::out_of_range("HorizontalExtent cannot be negative.");
	if (HorizontalExtent_ == Value)
		return;
	HorizontalExtent_ = Value;
	ProjectHorizontalExtent(*this);
}

void TListBox::PresentationChanged(const TPresentationChange& Change)
{
	TWinControl::PresentationChanged(Change);
	if (HorizontalExtent_ && (Change.Flags & TPresentationChangeFlags::Dpi) != TPresentationChangeFlags::None)
		ProjectHorizontalExtent(*this);
}

TSelectionMode TListBox::GetSelectionMode() const
{
	GetContext().CheckThread();
	return SelectionMode_;
}

void TListBox::SetSelectionMode(TSelectionMode Value)
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	if (Value < TSelectionMode::None || Value > TSelectionMode::MultiExtended)
		throw std::invalid_argument("Unknown list selection mode.");
	if (Value == SelectionMode_)
		return;
	Detail::TWidgetAccess::ApplyListData(*this, Items_, Value, Detail::CoerceListSelection(SelectedIndices_, Value), false);
}

TIndexSet TListBox::GetSelectedIndices() const
{
	GetContext().CheckThread();
	return SelectedIndices_;
}

void TListBox::SetSelectedIndices(const TIndexSet& Values)
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	Detail::TWidgetAccess::ApplyListData(*this, Items_, SelectionMode_, Values, true);
}

std::size_t TListBox::GetSelectedCount() const
{
	return GetSelectedIndices().GetCount();
}

bool TListBox::IsSelected(std::size_t Index) const
{
	GetContext().CheckThread();
	if (Index >= Items_.GetCount())
		throw std::out_of_range("Invalid list item index.");
	return SelectedIndices_.Contains(Index);
}

void TListBox::SetSelected(std::size_t Index, bool Value)
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	if (Index >= Items_.GetCount())
		throw std::out_of_range("Invalid list item index.");
	if (Value && SelectionMode_ == TSelectionMode::One)
	{
		SetSelectedIndex(Index);
		return;
	}
	std::vector<std::size_t> Next(SelectedIndices_.GetValues().begin(), SelectedIndices_.GetValues().end());
	std::erase(Next, Index);
	if (Value)
		Next.push_back(Index);
	SetSelectedIndices(TIndexSet(Next));
}

TIndexSet TListBox::GetCurrentIndices() const
{
	const auto State = Detail::TWidgetAccess::State(*this);
	if (GetHandle() && GetCapture() == GetHandle() && !State->Suppression)
		return Detail::TWidgetAccess::ReadListSelection(*this);
	return State->ListSelection;
}

std::size_t TListBox::GetCurrentSelectedCount() const
{
	return GetCurrentIndices().GetCount();
}

bool TListBox::IsCurrentSelected(std::size_t Index) const
{
	GetContext().CheckThread();
	if (Index >= Items_.GetCount())
		throw std::out_of_range("Invalid list item index.");
	return GetCurrentIndices().Contains(Index);
}

void TListBox::SetItems(std::span<const std::wstring_view> Labels, const TIndexSet& Selection)
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	Detail::ValidateListItems(Labels);
	Detail::TWidgetAccess::ApplyListData(*this, TStringList(Labels), SelectionMode_, Selection, true);
}

void TListBox::SetItems(std::span<const std::wstring_view> Labels, std::optional<std::size_t> Selection)
{
	SetItems(Labels, Detail::SingletonListIndex(Selection));
}

std::size_t TListBox::GetItemCount() const
{
	GetContext().CheckThread();
	return Items_.GetCount();
}

std::wstring_view TListBox::GetItem(std::size_t Index) const
{
	GetContext().CheckThread();
	return Items_.GetItem(Index);
}

std::optional<std::size_t> TListBox::GetSelectedIndex() const
{
	return Detail::FirstListIndex(GetSelectedIndices());
}

std::optional<std::size_t> TListBox::GetCurrentIndex() const
{
	return Detail::FirstListIndex(GetCurrentIndices());
}

void TListBox::SetSelectedIndex(std::optional<std::size_t> Index)
{
	SetSelectedIndices(Detail::SingletonListIndex(Index));
}

TEvent<>& TListBox::GetOnSelectionChange() noexcept
{
	return OnSelectionChange_;
}

const Dcl::TClassIdentity& TListBox::StaticIdentity()
{
	static const Dcl::TClassIdentity Identity("TListBox", &TWinControl::StaticIdentity(),
		[]
		{
			auto Traits = TWinControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Layout = { 63, true, true, true, false };
			Traits.TabStop = true;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 120, 96 };
			Traits.InputEvents |= Dcl::Detail::InputClick | Dcl::Detail::InputDoubleClick | Dcl::Detail::InputMouseDown | Dcl::Detail::InputMouseUp |
				Dcl::Detail::InputMouseMove | Dcl::Detail::InputMouseEnter | Dcl::Detail::InputMouseLeave | Dcl::Detail::InputEnter |
				Dcl::Detail::InputExit | Dcl::Detail::InputKeyDown | Dcl::Detail::InputKeyPress | Dcl::Detail::InputKeyUp;
			return Traits;
		}());
	return Identity;
}

void TCompiledFormWrites::ListData(TListBox& Control, const TStringList& Items, std::int64_t Mode, const TIndexSet& Selected)
{
	Detail::TWidgetAccess::ApplyListData(Control, Items, static_cast<TSelectionMode>(Mode), Selected, false);
}

const TClassDescriptor& TListBox::StaticClass()
{
	static const Dcl::TClassDescriptor Type = []
	{
		const auto Receiver = +[](TComponent& C)
		{
			(void)Detail::DescriptorReceiver<TListBox>(C);
		};
		const std::array Choices{ TPropertyChoice{ std::int64_t{ 0 }, L"None" }, TPropertyChoice{ std::int64_t{ 1 }, L"One" },
			TPropertyChoice{ std::int64_t{ 2 }, L"SimpleMultiple", L"Simple multiple" },
			TPropertyChoice{ std::int64_t{ 3 }, L"ExtendedMultiple", L"Extended multiple" } };
		const std::array OwnProperties{ ClientBorderProperty(+[](TComponent& C)
											{
												(void)Detail::DescriptorReceiver<TListBox>(C);
											}),
			TPropertyDescriptor(
				"Items", TValueKind::Utf16StringList,
				[](const TComponent& C) -> TPropertyValue
				{
					return Detail::DescriptorReceiver<TListBox>(C).GetItems();
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					const auto& Items = std::get<TStringList>(V);
					std::vector<std::wstring_view> Views;
					Views.reserve(Items.GetCount());
					for (const auto& Item : Items.GetValues())
						Views.push_back(Item);
					Detail::DescriptorReceiver<TListBox>(C).SetItems(Views);
				},
				nullptr, TPropertyRole::PersistentValue, nullptr, nullptr, Receiver)
				.WithCategory(TPropertyCategory::Data)
				.WithPresentation(Detail::CheckedItemsPresentation()),
			TPropertyDescriptor(
				"SelectionMode", TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TListBox>(C).GetSelectionMode());
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					const auto I = std::get<std::int64_t>(V);
					if (I < 0 || I > 3)
						throw std::out_of_range("Unknown list selection mode.");
					Detail::DescriptorReceiver<TListBox>(C).SetSelectionMode(static_cast<TSelectionMode>(I));
				},
				nullptr, TPropertyRole::PersistentValue, nullptr, nullptr, Receiver, L"Allowed native selection behavior.", Choices)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TListBox, std::int64_t, &TListBox::GetHorizontalExtent, &TListBox::SetHorizontalExtent>(
				"HorizontalExtent", nullptr, TPropertyRole::PersistentValue,
				[](const TPropertyValue& V)
				{
					const auto Width = std::get<std::int64_t>(V);
					if (Width < 0 || Width > INT_MAX)
						throw std::out_of_range("HorizontalExtent is outside the native range.");
				},
				L"Scrollable row width in logical pixels. Zero disables horizontal scrolling.", {},
				[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					auto& List = Detail::DescriptorReceiver<TListBox>(O);
					return std::make_unique<Detail::TPreparedStoredField<int, &TListBox::ProjectHorizontalExtent>>(
						List, List.HorizontalExtent_, static_cast<int>(std::get<std::int64_t>(V.front())));
				})
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TListBox, TIndexSet, &TListBox::GetSelectedIndices, &TListBox::SetSelectedIndices>(
				"SelectedIndices", nullptr, TPropertyRole::PersistentValue)
				.WithCategory(TPropertyCategory::Behavior)
				.WithPresentation(Detail::CheckedItemsPresentation()),
			TPropertyDescriptor(
				"SelectedIndex", TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					const auto I = Detail::DescriptorReceiver<TListBox>(C).GetSelectedIndex();
					return I ? static_cast<std::int64_t>(*I) : std::int64_t{ -1 };
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					const auto I = std::get<std::int64_t>(V);
					if (I < -1 || (I >= 0 && !std::in_range<std::size_t>(I)))
						throw std::out_of_range("Invalid configured list index.");
					Detail::DescriptorReceiver<TListBox>(C).SetSelectedIndex(
						I < 0 ? std::nullopt : std::optional<std::size_t>(static_cast<std::size_t>(I)));
				},
				nullptr, TPropertyRole::RuntimeOnly, nullptr, nullptr, Receiver)
				.WithCategory(TPropertyCategory::Behavior) };
		const std::array<TPropertyAssignment, 7> OwnDefaults{ { { "TabStop", true }, { "BorderStyle", std::int64_t{ 1 } }, { "Items", TStringList{} },
			{ "HorizontalExtent", std::int64_t{ 0 } }, { "SelectionMode", std::int64_t{ 1 } }, { "SelectedIndices", TIndexSet{} },
			{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 120, 96 } } } } };
		const std::array Groups{ TPropertyGroupDescriptor(
			"ListData", Detail::ListMembers, &Detail::ValidateListData,
			[](TComponent& C, std::span<const TPropertyValue> V)
			{
				TCompiledFormWrites::ListData(
					Detail::DescriptorReceiver<TListBox>(C), std::get<TStringList>(V[0]), std::get<std::int64_t>(V[1]), std::get<TIndexSet>(V[2]));
			},
			Receiver, &Detail::PrepareListPatch, TPropertyGroupLoadPhase::Ordinary, Detail::TWidgetAccess::PrepareSelectionWrite) };
		const std::array Events{ MakeEvent<TListBox, &TListBox::GetOnSelectionChange>("OnSelectionChange",
			L"After native user or UIA selection-set changes. Read GetCurrentIndices; configured selection is unchanged. Programmatic setters are quiet.")
				.WithCategory(TPropertyCategory::Behavior) };
		const auto Properties = Detail::WithLayoutProperties<63>(OwnProperties);
		const auto Defaults = Detail::WithLayoutDefaults<63>(OwnDefaults);

		auto Colors = MakeContentColorMetadata(ColorDefaults_);
		for (const auto& Property : Properties)
			Colors.Properties.push_back(Property);
		Colors.Defaults.insert(Colors.Defaults.end(), Defaults.begin(), Defaults.end());
		for (const auto& Group : Groups)
			Colors.Groups.push_back(Group);
		return TClassDescriptor(StaticIdentity(), &TWinControl::StaticClass(), std::move(Colors.Properties),
			Detail::ControlInputEvents<TListBox,
				Detail::InputClick | Detail::InputDoubleClick | Detail::InputMouseDown | Detail::InputMouseUp | Detail::InputMouseMove |
					Detail::InputMouseEnter | Detail::InputMouseLeave | Detail::InputEnter | Detail::InputExit | Detail::InputKeyDown |
					Detail::InputKeyPress | Detail::InputKeyUp>(Events),
			Dcl::TClassConstruction::Concrete, std::move(Colors.Defaults), std::move(Colors.Groups), TVisualCapabilities{ true, false, false },
			nullptr, nullptr, nullptr, {}, Detail::OrdinaryLayout);
	}();
	return Type;
}

const TClassIdentity& TListBox::GetClassIdentity() const
{
	return StaticIdentity();
}

bool TTextEdit::NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Multiline_ && !TextHint_.empty())
	{
		const auto Window = GetHandle();
		if (Message == WM_KILLFOCUS || Message == WM_SETFOCUS)
			InvalidateRect(Window, nullptr, TRUE);
		if ((Message == WM_PAINT || Message == WM_PRINTCLIENT) && GetFocus() != Window && GetWindowTextLengthW(Window) == 0)
		{
			// Multiline EDIT ignores EM_SETCUEBANNER. Leave the frame and background to the native edit.
			if (Message == WM_PAINT)
				InvalidateRect(Window, nullptr, TRUE);
			Result = DefSubclassProc(Window, Message, WParam, LParam);
			if (GetHandle() != Window || GetFocus() == Window || GetWindowTextLengthW(Window) != 0)
				return true;
			RECT R{};
			SendMessageW(Window, EM_GETRECT, 0, reinterpret_cast<LPARAM>(&R));
			HDC DC = Message == WM_PRINTCLIENT ? reinterpret_cast<HDC>(WParam) : GetDC(Window);
			if (DC)
			{
				const int Saved = SaveDC(DC);
				SelectObject(DC, reinterpret_cast<HFONT>(SendMessageW(Window, WM_GETFONT, 0, 0)));
				::SetTextColor(DC, ::Dcl::SystemColor(COLOR_GRAYTEXT));
				SetBkMode(DC, TRANSPARENT);
				DrawTextW(DC, TextHint_.c_str(), -1, &R, DT_NOPREFIX | (WordWrap_ ? DT_WORDBREAK : DT_SINGLELINE));
				RestoreDC(DC, Saved);
				if (Message == WM_PAINT)
					ReleaseDC(Window, DC);
			}
			return true;
		}
	}
	if (Detail::TWidgetAccess::EditMessage(*this, this, GetHandle(), Message, WParam, LParam, Result))
		return true;
	return TWinControl::NativeMessage(Message, WParam, LParam, Result);
}

bool TTextEdit::ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_COMMAND && Detail::TWidgetAccess::EditNotification(*this, HIWORD(WParam)))
	{
		Result = 0;
		return true;
	}
	return TWinControl::ReflectedMessage(Message, WParam, LParam, Result);
}

bool TListBox::NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	// WM_VSCROLL carries only the low word of the thumb position.
	if (Message == WM_VSCROLL && (LOWORD(WParam) == SB_THUMBTRACK || LOWORD(WParam) == SB_THUMBPOSITION) && GetItemCount() > USHRT_MAX)
	{
		SCROLLINFO Info{ sizeof(Info), SIF_TRACKPOS };
		if (!GetScrollInfo(GetHandle(), SB_VERT, &Info))
			NativeError("Read list thumb position");
		Result = SendMessageW(GetHandle(), LB_SETTOPINDEX, Info.nTrackPos, 0);
		return true;
	}
	if (Detail::TWidgetAccess::ListMessage(*this, Message, WParam, Result))
		return true;
	return TWinControl::NativeMessage(Message, WParam, LParam, Result);
}

bool TListBox::ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_COMMAND)
	{
		Result = 0;
		const auto Code = HIWORD(WParam);
		if (Code == LBN_DBLCLK)
			return Detail::TControlInputAccess::NativeDoubleClick(*this);
		if (Code == static_cast<WORD>(LBN_ERRSPACE))
			throw std::runtime_error("Native list ran out of buffer space.");
		if (Code == LBN_SELCHANGE || Code == LBN_SELCANCEL)
		{
			Detail::TWidgetAccess::PublishListCurrent(*this, Code == LBN_SELCHANGE);
			return true;
		}
	}
	return TWinControl::ReflectedMessage(Message, WParam, LParam, Result);
}

std::wstring TCompiledFormReads::PasswordChar(const TTextEdit& C)
{
	const auto Mask = C.GetPasswordChar();
	return Mask ? std::wstring(1, Mask) : std::wstring{};
}
