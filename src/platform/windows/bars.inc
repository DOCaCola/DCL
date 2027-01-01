namespace Detail
{
	using TToolbarImageDelivery = TNativeImageDeliveryToken<TBarState>;
#ifdef DCL_RUNTIME_INSTRUMENTED
	thread_local TToolbarFontObserver ToolbarFontObserver = nullptr;
#endif
	bool VerticalToolbar(TAlign Align)
	{
		return Align == TAlign::Left || Align == TAlign::Right;
	}

	// TB_SETSTATE replaces the layout bits too. A client-aligned bar's row
	// breaks belong to the native control and can move whenever it resizes.
	BYTE ToolbarButtonState(TAlign Align, BYTE State, HWND Window = nullptr, WORD Id = 0)
	{
		if (VerticalToolbar(Align))
			return State | TBSTATE_WRAP;
		if (Window && Align == TAlign::Client)
			return State | (CallbackSendMessage(Window, TB_GETSTATE, Id, 0) & TBSTATE_WRAP);
		return State;
	}

	struct TBarEntry
	{
		TComponentRef<TToolBarButton> Item;
		TComponentRef<TAction> Action;
		TComponentRef<TActionList> List;
		TComponentRef<TContextMenu> Popup;
		TActionId ActionId = 0;
		std::uint16_t Id = 0;
		TToolBarButtonStyle Kind = TToolBarButtonStyle::Separator;
		std::wstring Caption = L"", Tip = L"", AccessibleCaption = L"", Shortcut = L"";
		std::wstring HoverHint;
		std::size_t ShortHintLength = std::wstring::npos;
		int Image = I_IMAGENONE;
		BYTE Style = BTNS_SEP, State = 0;
	};

	struct TToolbarCompletingView
	{
		std::shared_ptr<const std::vector<TBarEntry>> Entries;
		std::shared_ptr<const TToolbarAccessibleMembers> Members;
		std::vector<RECT> Bounds;
		std::optional<std::size_t> Hot;
	};

	struct TToolbarView
	{
		std::shared_ptr<const std::vector<TBarEntry>> Entries;
		std::shared_ptr<const TToolbarAccessibleMembers> Members;
		std::vector<TBBUTTON> Native = std::vector<TBBUTTON>(0);
		std::shared_ptr<TImageProjection> Images;
		std::optional<std::uint64_t> ExpectedGeneration;
		std::shared_ptr<TFormCommands> Commands;
		TNativeCommandReservation Ids;
		std::vector<TBarEntry> Issued;
		std::uint64_t CommandRevision = 0;
	};

	std::atomic<std::uint64_t> StatusIconsCreated{ 0 }, StatusIconsDestroyed{ 0 };

	struct TStatusIcon
	{
		HICON Handle = nullptr;
		int Height = 0;

		~TStatusIcon()
		{
			if (Handle)
			{
				if (!DestroyIcon(Handle))
					FatalNativeCleanup();
				++StatusIconsDestroyed;
			}
		}
	};

	struct TStatusNativeView
	{
		TStatusBarPanelCollection Panels;
		std::vector<int> Edges;
		std::vector<HICON> Icons;
		TDpi Dpi;
		int ClientWidthPixels = 0;

		TStatusNativeView(const TStatusBarPanelCollection& Value, TDpi ValueDpi)
			: Panels(Value)
			, Dpi(ValueDpi)
		{
		}
	};

	struct TOverflowMenu;

	struct TBarState final
		: TNativeControlOwner
		, TNativeCommandIdentityOwner
		, TPopupTrackParticipant
	{
		struct TTrack
		{
			TBarEntry Entry;
			HWND Window;
			std::uint64_t CommandMeaning;
			bool Active = false, Ending = false;
		};

		TOverflowMenu* OverflowMenu = nullptr;
		const bool Toolbar;
		TPixelSize ContentSize{};
		const TCreationMode Mode;
		std::uint64_t CommandMeaning = 1;
		std::optional<TTrack> Track;
		std::shared_ptr<const TToolbarAccessibleMembers> ToolbarMembers;
		std::shared_ptr<const TToolbarAccessibleMembers> InstalledMembers;
		std::shared_ptr<const TStatusAccessibleMembers> StatusMembers;
		std::weak_ptr<TNativeSession> Session;
		TComponentRef<TForm> Form;
		HIMAGELIST Borrowed = nullptr;
		std::shared_ptr<TImageProjection> ImageLease;
		std::vector<std::unique_ptr<TStatusIcon>> StatusIcons = std::vector<std::unique_ptr<TStatusIcon>>(0);
		std::shared_ptr<const TStatusNativeView> StatusApplied;
		std::uint64_t StatusRevision = 0;
		bool Dirty = true, Failed = false, Tracking = false;
		bool GripUpdatePosted = false;
		bool WritingStatusText = false;
		using TRegionHandle = std::unique_ptr<std::remove_pointer_t<HRGN>, decltype(&DeleteObject)>;
		TRegionHandle StatusTextDamage{ nullptr, DeleteObject };
		bool OverflowHot = false, OverflowPressed = false;
		std::shared_ptr<TToolbarView> PreparedToolbar;
		std::shared_ptr<const TToolbarCompletingView> Completing;
		std::vector<TBBUTTON> NativeButtons = std::vector<TBBUTTON>(0);
		HFONT AddedFont = nullptr;
		std::optional<std::size_t> Hot, Clicked;
		std::shared_ptr<const std::vector<TBarEntry>> Entries = std::make_shared<const std::vector<TBarEntry>>(0);
		std::vector<TBarEntry> Issued = std::vector<TBarEntry>(0);

		explicit TBarState(TToolBar& Control)
			: TNativeControlOwner(Control)
			, Toolbar(true)
			, Mode(Control.GetMode())
			, ToolbarMembers(std::make_shared<const TToolbarAccessibleMembers>())
		{
		}

		explicit TBarState(TStatusBar& Control)
			: TNativeControlOwner(Control)
			, Toolbar(false)
			, Mode(Control.GetMode())
		{
			auto Members = std::make_shared<TStatusAccessibleMembers>();
			Members->Slots.push_back(TAccessibilityAccess::NewPartId(Control));
			StatusMembers = std::move(Members);
		}

		TToolBar* ToolbarControl() const
		{
			return Toolbar ? static_cast<TToolBar*>(Self.Get()) : nullptr;
		}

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
		const wchar_t* NativeClass() const noexcept override;
		DWORD NativeStyle() const noexcept override;
		void AlignmentChanged() override;
		void Created(TWinControl&) override;
		void Release(TWinControl&) override;
		void Destroyed(TWinControl&) override;
		bool Message(TWinControl&, HWND, UINT, WPARAM, LPARAM, LRESULT&, TNativeFontDelivery) override;
		bool NotifyParent(TWinControl&, UINT, WPARAM, LPARAM, LRESULT&) override;
		void ReserveInput(TWinControl&, unsigned, bool) override;
		void PrepareRetirement(TWinControl&) override;
		void Retire(TWinControl&, bool, bool) override;

		TForm* CommandForm() const noexcept override
		{
			return Toolbar ? Form.Get() : nullptr;
		}

		bool HasCommandView() const noexcept override
		{
			return Toolbar;
		}

		std::shared_ptr<TNativeCommandIdentityOwner> IdentityOwner() const override;
		bool IdentityCurrent(const TComponent&, const TComponent&, const void*) const noexcept override;
		bool IsMeasured(const TWinControl&) const override;

		std::optional<TControlHint> NativeHintAt(TPixelPoint Point) const override
		{
			if (!Toolbar)
				return {};
			POINT Client{ Point.X, Point.Y };
			const auto Index = SendMessageW(Window, TB_HITTEST, 0, reinterpret_cast<LPARAM>(&Client));
			const auto Items = Entries;
			if (Index < 0 || !Items || static_cast<std::size_t>(Index) >= Items->size())
				return {};
			const auto& Entry = (*Items)[Index];
			RECT Bounds{};
			if (Entry.Kind == TToolBarButtonStyle::Separator || !SendMessageW(Window, TB_GETITEMRECT, Index, reinterpret_cast<LPARAM>(&Bounds)) ||
				!PtInRect(&Bounds, Client))
				return {};
			return TControlHint{ Entry.HoverHint, { Bounds.left, Bounds.top, Bounds.right - Bounds.left, Bounds.bottom - Bounds.top } };
		}

		TPixelSize RequiredClientSize() const override
		{
			return ContentSize;
		}

		void VerifyBounds(TWinControl&, TPixelBounds) override;
		std::optional<RECT> PopupAnchor() const override;
		TComponentRef<TImageList> BoundImages() const override;
		void DetachImages(TImageList&) override;
		std::unique_ptr<TPreparedOwnerImageRemap> PrepareImageRemap() override;
		TNativeOwnerImageDelivery ObserveImageDelivery(TWinControl&, HWND, UINT, WPARAM, LPARAM) override;
		void MenuLoop(const std::shared_ptr<TFormCommands>&, bool) override;
	};

	struct TPreparedBarChange
	{
		std::shared_ptr<TBarState> Bar;
		TPreparedCommandInvalidation Commands;
		std::uint64_t Generation = 0;
		std::uint64_t InputMeaning = 0;
		std::shared_ptr<const TToolbarAccessibleMembers> Members;
		TComponentRef<TToolBarButton> AdoptionTarget;
		std::vector<TPreparedActionLink> Links;
		bool Meaning = false, Complete = false;

		bool IsCurrent() const
		{
			return Commands.IsCurrent() &&
				std::all_of(Links.begin(), Links.end(),
					[](const auto& L)
					{
						return L.Current();
					}) &&
				(!Bar || ((!Complete || Bar->Self) && Bar->Generation == Generation && Bar->InputMeaning == InputMeaning));
		}

		void CheckCurrent() const
		{
			Commands.CheckCurrent();
			for (const auto& L : Links)
				if (!L.Current())
					throw std::logic_error("Toolbar Action link preparation was superseded.");
			if (Bar && ((Complete && !Bar->Self) || Bar->Generation != Generation || Bar->InputMeaning != InputMeaning))
				throw std::logic_error("Bar mutation preparation was superseded.");
		}
	};

	namespace
	{
#ifdef DCL_RUNTIME_INSTRUMENTED
		thread_local TBarFault BarFault = TBarFault::None;
		thread_local unsigned BarFaultRemaining = 0;

		bool ConsumeBarFault(TBarFault Fault)
		{
			if (BarFault != Fault)
				return false;
			if (BarFaultRemaining)
			{
				--BarFaultRemaining;
				return false;
			}
			BarFault = TBarFault::None;
			return true;
		}

		void BarCall(TBarFault Fault)
		{
			if (ConsumeBarFault(Fault))
				throw std::runtime_error("Injected native bar operation failed.");
		}
#endif
		std::wstring BarCaption(std::wstring_view Caption)
		{
			std::wstring Result = L"";
			for (std::size_t I = 0; I < Caption.size(); ++I)
			{
				if (Caption[I] == L'&')
				{
					if (I + 1 < Caption.size() && Caption[I + 1] == L'&')
					{
						Result += L'&';
						++I;
					}
				}
				else
					Result += Caption[I];
			}
			return Result;
		}
	}

	void CompleteBarSize(TWinControl&);
	void ArrangeStatusChildren(TStatusBar&);
	TPixelBounds MeasuredBounds(const TControl&, TPixelBounds);

	struct TBarAccess
	{
		static std::shared_ptr<TBarState> State(const TWinControl& C)
		{
			return std::static_pointer_cast<TBarState>(C.NativeOwner_);
		}

		static TToolbarNativeStateObservation NativeState(HWND Window) noexcept
		{
			DWORD_PTR Data = 0;
			if (!GetWindowSubclass(Window, &TWinControl::SubclassProcedure, SubclassId, &Data))
				return {};
			const auto& Control = *reinterpret_cast<const TWinControl*>(Data);
			if (Control.Kind_ != TWinControl::TNativeKind::ToolBar)
				return {};
			const auto& State = *Detail::TBarAccess::State(Control);
			TToolbarNativeStateObservation Result{ true, State.Working, Control.Suppressed_ != 0, State.Window == Window };
			Result.PublishedEntries = State.Entries.get();
			if (const auto& View = State.PreparedToolbar)
			{
				Result.HasPreparedView = true;
				Result.PreparedCommandsKnown = static_cast<bool>(View->Commands);
				Result.PreparedCommandRevision = View->CommandRevision;
				Result.PreparedView = View.get();
				Result.PreparedEntries = View->Entries.get();
			}
			if (auto* Root = State.Form.Get())
				if (const auto Commands = TCommandAccess::State(*Root))
					Result.CurrentCommandRevision = Commands->Revision;
			return Result;
		}

		struct TProspectiveImages
		{
			std::size_t Count;
			std::function<int(const TToolBarButton&)> Index;
			std::vector<TBarEntry> Issued;
			TNativeCommandReservation Ids;
		};

		static TPreparedActionLink PrepareActionLink(TToolBarButton& I, TComponentRef<TAction> A, TToolBar* Bar)
		{
			return TPreparedActionLink(I, I.ActionLink_, Bar ? State(*Bar) : nullptr, A);
		}

		static void PublishRemapIndex(TToolBarButton& Item, int Index) noexcept
		{
			Item.ImageIndex_ = Index;
		}
		struct TWriteBasis;
		struct TItemWrite;
		struct TToolbarWrite;
		struct TImagesBinding;
		static TImagesBinding PrepareImagesBinding(TToolBar&, TComponentRef<TImageList>);
		static void ValidateLocal(TToolBarButton&, TToolBarButtonStyle, std::wstring_view, std::wstring_view, int, bool, bool);
		static void ValidateAction(TToolBarButton&, TComponentRef<TAction>);

		static void PublishLocal(
			TToolBarButton& I, TToolBarButtonStyle K, std::wstring& C, std::wstring& H, int Index, bool Enabled, bool Checked) noexcept
		{
			I.Kind_ = K;
			I.Caption_.swap(C);
			I.Hint_.swap(H);
			I.ImageIndex_ = Index;
			I.Enabled_ = Enabled;
			I.Checked_ = Checked;
		}

		static void PublishAction(TToolBarButton& I, TComponentRef<TAction> A) noexcept
		{
			I.Action_ = A;
		}

		static void PublishShowCaptions(TToolBar& B, bool V) noexcept
		{
			B.ShowCaptions_ = V;
		}

		static std::unique_ptr<TPreparedPropertyWrite> PrepareItemWrite(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		static std::unique_ptr<TPreparedPropertyWrite> PrepareActionWrite(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		static std::unique_ptr<TPreparedPropertyWrite> PrepareShowCaptionsWrite(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		struct TDrawingStyleWrite;
		static std::unique_ptr<TPreparedPropertyWrite> PrepareDrawingStyleWrite(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);

		// The overflow button of a flat toolbar its parent clipped, the leftmost
		// edge of the buttons behind it and their indexes.
		struct TOverflow
		{
			RECT Button;
			LONG HiddenLeft;
			std::vector<int> Hidden;
		};

		static std::optional<TOverflow> Overflow(TToolBar& Bar, std::optional<RECT> Chevron = {});
		static std::optional<COLORREF> OverflowBackground(const TToolBar& Bar);
		static void SetOverflowHot(TToolBar& Bar, HWND Window, bool Hot);
		static bool OverflowMessage(TToolBar& Bar, HWND Window, UINT Message, WPARAM W, LPARAM L, LRESULT& Result);
		static void ShowOverflow(TToolBar& Bar, HWND Window, const TOverflow& Overflow);

		static bool IsFlat(const TToolBar& Bar) noexcept
		{
			return Bar.DrawingStyle_ == TBarDrawingStyle::Flat;
		}

		// The flat style sets compact button padding when the window is created,
		// so a change of style recreates the window.
		static void DrawingStyleChanged(TToolBar& Bar)
		{
			if (Bar.Handle_)
				Bar.RecreateHandle();
		}

		// Captioned and drop-down buttons already include native vertical margins.
		static void ApplyFlatPadding(TToolBar& Bar, HWND Window)
		{
			if (!IsFlat(Bar))
				return;
			const TDpi Dpi(GetDpiForWindow(Window));
			CallbackSendMessage(Window, TB_SETPADDING, 0, MAKELPARAM(DockPixels(8, Dpi), 0));
		}

		static std::unique_ptr<TPreparedPropertyWrite> PrepareImagesWrite(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		struct TStatusWrite;
		static std::unique_ptr<TPreparedPropertyWrite> PrepareStatusWrite(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);

		static TStatusAccessibleRead AccessibleRead(TStatusBar& Bar)
		{
			const auto State = Detail::TBarAccess::State(Bar);
			return { TComponentRef<TStatusBar>(Bar), Bar.GetHandle(), TNativeAccessibilityAccess::Generation(Bar),
				TNativeAccessibilityAccess::Meaning(Bar), State->StatusRevision, State->Generation, State->StatusMembers, Bar.Panels_, State,
				State->StatusApplied, !State->Working && !State->Failed && State->StatusApplied && State->StatusApplied->Panels == Bar.Panels_ };
		}

		static bool AccessibleCurrent(const TStatusAccessibleRead& Read)
		{
			auto* Bar = Read.Owner.Get();
			if (!Bar)
				return false;
			const auto State = Detail::TBarAccess::State(*Bar);
			return State == Read.State && Bar->GetHandle() == Read.Window && State->Generation == Read.Generation &&
				State->StatusRevision == Read.Revision && State->StatusMembers == Read.Members && State->StatusApplied == Read.Installed &&
				TNativeAccessibilityAccess::Generation(*Bar) == Read.Native && TNativeAccessibilityAccess::Meaning(*Bar) == Read.Meaning &&
				(!Read.Window || (!State->Working && !State->Failed && State->StatusApplied && State->StatusApplied->Panels == Bar->Panels_));
		}

		static TPixelBounds AccessiblePanelRect(const TStatusAccessibleRead& Read, std::size_t Index)
		{
			RECT Rect{};
			if (!TStatusAccessibilityAccess::Query(Read, SB_GETRECT, Index, reinterpret_cast<LPARAM>(&Rect)))
			{
				const auto View = std::static_pointer_cast<const TStatusNativeView>(Read.Installed);
				const int Start = Index ? View->Edges[Index - 1] : 0;
				const int End = View->Edges[Index] == -1 ? View->ClientWidthPixels : View->Edges[Index];
				if (Start == End)
					return {};
				throw std::runtime_error("The native status panel rectangle is unavailable.");
			}
			return { Rect.left, Rect.top, Rect.right - Rect.left, Rect.bottom - Rect.top };
		}

		static TStatusViewObservation Observe(const TStatusBar& Bar)
		{
			const auto State = Detail::TBarAccess::State(Bar);
			return { State->Window, State->Generation, State->Failed, State->Dirty, State->Working, Bar.Session_->Error, State->StatusApplied.get() };
		}

		static std::uint64_t Generation(const TWinControl& Bar)
		{
			return Detail::TBarAccess::State(Bar)->Generation;
		}

		static void ApplyMeasuredBounds(TWinControl& Bar)
		{
			const auto State = Detail::TBarAccess::State(Bar);
			const auto Window = State->Window;
			const auto Generation = State->Generation;
			const auto Bounds = MeasuredBounds(Bar, ProjectControlGeometry(Bar, Bar.GetGeometry(), *Bar.GetWindowDpi()));
			Bar.ApplyNativePixelBounds(Bounds);
			Require(State, Window, Generation);
			VerifyBounds(Bar, Bounds);
			Bar.SynchronizeNativePixelBounds(Bounds);
		}

		static void VerifyBounds(TWinControl& Bar, TPixelBounds Expected)
		{
			const auto State = Detail::TBarAccess::State(Bar);
			const auto Window = State->Window;
			if (!Window)
				return;
			const auto Generation = State->Generation, NativeGeneration = Bar.NativeGeneration_;
			const auto Parent = Bar.Parent_ ? TComponentRef<TWinControl>(*Bar.Parent_) : TComponentRef<TWinControl>{};
			const auto ParentWindow = Parent ? Parent.Get()->Handle_ : nullptr;
			const auto ParentGeneration = Parent ? Parent.Get()->NativeGeneration_ : 0;
			const auto Current = [&]
			{
				Require(State, Window, Generation);
				if (Bar.NativeGeneration_ != NativeGeneration || Bar.Parent_ != Parent.Get() || !Parent || Parent.Get()->Handle_ != ParentWindow ||
					Parent.Get()->NativeGeneration_ != ParentGeneration || ::GetParent(Window) != ParentWindow)
					throw std::logic_error("Bar bounds publication was superseded.");
			};
			RECT Actual{};
			if (!GetWindowRect(Window, &Actual))
				NativeError("Bar published bounds");
			Current();
			SetLastError(0);
			if (!MapWindowPoints(HWND_DESKTOP, ParentWindow, reinterpret_cast<POINT*>(&Actual), 2) && GetLastError())
				NativeError("Bar bounds mapping");
			Current();
			const TPixelBounds ActualBounds{ Actual.left, Actual.top, Actual.right - Actual.left, Actual.bottom - Actual.top };
			NativeOperationResult(ActualBounds == Expected, "Published bar rectangle differs from its layout plan.");
		}

		static void Measure(TToolBar& Bar, TNativePresentationMode Mode)
		{
			const auto State = Detail::TBarAccess::State(Bar);
			if (!State->Window)
				return;
			const auto Window = State->Window;
			const auto Generation = State->Generation;
			const auto NativeGeneration = Bar.NativeGeneration_;
			SIZE Content{};
			const auto Current = [&]
			{
				const auto* C = State->Self.Get();
				const bool Current = C && Detail::TBarAccess::State(*C) == State && C->Handle_ == Window &&
					C->NativeGeneration_ == NativeGeneration && State->Window == Window && State->Generation == Generation;
				if (!Current && SupersededWorkingToolbar(State, Window, NativeGeneration, Generation))
					return false;
				return NativePresentationCurrent(Current, Mode, "Bar operation was superseded.");
			};
			// TB_GETMAXSIZE reflows a vertical toolbar and rewrites its wrap bits.
			// Measure the actual column, including separators, without changing its layout.
			if (VerticalToolbar(Bar.GetAlign()))
			{
				const auto Entries = State->Entries;
				for (size_t I = 0; Entries && I < Entries->size(); ++I)
				{
					RECT R{};
					const auto Visible = CallbackSendMessage(Window, TB_GETITEMRECT, I, reinterpret_cast<LPARAM>(&R));
					if (!Current())
						return;
					if (Visible)
					{
						Content.cx = std::max(Content.cx, R.right);
						Content.cy = std::max(Content.cy, R.bottom);
					}
				}
			}
			else
				NativeOperationResult(
					CallbackSendMessage(Window, TB_GETMAXSIZE, 0, reinterpret_cast<LPARAM>(&Content)) != 0, "TB_GETMAXSIZE failed.");
			if (!Current())
				return;
			NativeOperationResult(Content.cy >= 0 && (!Bar.GetItemCount() || Content.cy > 0), "Toolbar content height is invalid.");
			State->ContentSize = { Content.cx, Content.cy };
			CompleteBarSize(Bar);
			(void)Current();
		}

		static void ValidateItems(TToolBar& Bar, TToolBarButton* Override = nullptr, TToolBarButtonStyle Kind = TToolBarButtonStyle::Push,
			bool Checked = false, int Index = -1, TComponentRef<TAction> Action = {}, const TAction* ChangedAction = nullptr, int NewIndex = -1,
			bool NewChecked = false, bool Append = false, std::span<const TComponentRef<TAction>> Peers = {})
		{
			std::array<TToolbarGroupValue, 257> Values{};
			std::size_t Count = 0;
			for (std::size_t I = 0; I < Bar.GetItemCount() + (Append ? 1 : 0); ++I)
			{
				auto& Item = I < Bar.GetItemCount() ? Bar.GetItem(I) : *Override;
				const bool Replaced = &Item == Override;
				const auto K = Replaced ? Kind : Item.Kind_;
				const auto A = Replaced ? Action : Item.Action_;
				const auto LocalIndex = Replaced ? Index : Item.ImageIndex_;
				if (Replaced && A.GetIdentity() && (!A || !ValidControlAction(Bar, *A.Get())))
					throw std::invalid_argument("Toolbar action is outside the current action list.");
				const auto EffectiveIndex =
					A.GetIdentity() ? (A ? (A.Get() == ChangedAction ? NewIndex : A.Get()->GetImageIndex()) : -1) : LocalIndex;
				const bool EffectiveChecked = A.GetIdentity()
					? (A && (A.Get() == ChangedAction ? NewChecked : !ActionWillUncheck(Peers, A) && A.Get()->GetChecked()))
					: (Replaced ? Checked : Item.Checked_);
				if (Bar.Images_)
					for (const auto N : { LocalIndex, EffectiveIndex })
						if (N >= 0 && static_cast<std::size_t>(N) >= Bar.Images_.Get()->GetCount())
							throw std::out_of_range("Toolbar image index is outside its image list.");
				Values[Count++] = { K, EffectiveChecked };
			}
			ToolbarGroups(std::span(Values).first(Count), [](TToolbarGroupRange) {});
		}

		static std::shared_ptr<const TToolbarAccessibleMembers> PrepareMembers(TToolBar& Bar, TToolBarButton* Override = nullptr,
			std::optional<TToolBarButtonStyle> Kind = {}, std::optional<bool> Checked = {}, TToolBarButton* Added = nullptr,
			std::span<const TComponentRef<TComponent>> Removed = {})
		{
			const auto Previous = Detail::TBarAccess::State(Bar)->ToolbarMembers;
			if (!Added && Removed.empty() && Previous->Items.size() == Bar.GetItemCount())
			{
				bool Same = true;
				for (std::size_t I = 0; I < Previous->Items.size(); ++I)
				{
					auto& Item = Bar.GetItem(I);
					const auto K = &Item == Override && Kind ? *Kind : Item.Kind_;
					if (Previous->Items[I].Item.Get() != &Item || Previous->Items[I].Kind != K)
					{
						Same = false;
						break;
					}
				}
				if (Same)
					return Previous;
			}
			auto Members = std::make_shared<TToolbarAccessibleMembers>();
			Members->Items.reserve(Bar.GetItemCount() + (Added ? 1 : 0));
			std::array<TToolbarGroupValue, 257> Values{};
			std::size_t Count = 0;
			for (std::size_t I = 0; I < Bar.GetItemCount() + (Added ? 1 : 0); ++I)
			{
				auto& Item = I < Bar.GetItemCount() ? Bar.GetItem(I) : *Added;
				if (std::any_of(Removed.begin(), Removed.end(),
						[&](const auto& R)
						{
							return R.Get() == &Item;
						}))
					continue;
				const auto K = &Item == Override && Kind ? *Kind : Item.Kind_;
				const bool C = Item.Action_.GetIdentity() ? Item.Action_ && Item.Action_.Get()->GetChecked()
														  : (&Item == Override && Checked ? *Checked : Item.Checked_);
				Values[Count++] = { K, C };
				Members->Items.push_back({ TComponentRef<TToolBarButton>(Item), Item.AccessiblePart_, 0, K, {} });
			}
			ToolbarGroups(std::span(Values).first(Count),
				[&](TToolbarGroupRange Range)
				{
					const auto Anchor = Members->Items[Range.First].Item;
					TAccessiblePartId Part = 0;
					for (const auto& Old : Previous->Groups)
						if (Old.Anchor.GetIdentity() == Anchor.GetIdentity())
						{
							Part = Old.Part;
							break;
						}
					if (!Part)
						Part = TAccessibilityAccess::NewPartId(Bar);
					Members->Groups.push_back({ Part, Anchor, Range.First, Range.Count });
					Members->GroupParts.push_back(Part);
					for (std::size_t I = Range.First; I < Range.First + Range.Count; ++I)
						Members->Items[I].Group = Part;
				});
			for (auto& Item : Members->Items)
			{
				for (const auto& Old : Previous->Items)
					if (Old.Item.GetIdentity() == Item.Item.GetIdentity() && Old.Kind == Item.Kind && Old.Group == Item.Group)
					{
						Item.Identity = Old.Identity;
						break;
					}
				if (!Item.Identity)
					Item.Identity = std::make_shared<const TToolbarAccessibleItemIdentity>();
			}
			return Members;
		}

		static TBarCounterCapacity CounterCapacity(const TBarState& State)
		{
			return { State.Generation, State.InputMeaning, State.Toolbar, bool(State.Window), State.Track && State.Track->Active,
				State.CommandMeaning };
		}

		static TBarCounterCapacity CounterCapacity(const std::shared_ptr<TBarState>& State)
		{
			return CounterCapacity(*State);
		}

		static void ReserveAdvance(const std::shared_ptr<TBarState>& State, unsigned Count, bool Meaning = true)
		{
			CounterCapacity(State).Ordinary(Count, Meaning ? Count : 0u);
		}

		static void Advance(const std::shared_ptr<TBarState>& State, bool NativeRelease = false, bool Meaning = true)
		{
			if (NativeRelease)
				CounterCapacity(State).Release();
			else
				ReserveAdvance(State, 1, Meaning);
			std::optional<TCommandAccess::TInputRetirement> Input;
			if (NativeRelease && State->Toolbar && State->Mode == TCreationMode::Runtime && State->Form)
				Input.emplace(TCommandAccess::State(*State->Form.Get()), true, true);
			++State->Generation;
			if (Meaning)
			{
				++State->InputMeaning;
				++State->CommandMeaning;
				if (State->Track && State->Track->Active && !State->Track->Ending && State->Form)
				{
					State->Track->Ending = true;
					TCommandAccess::EndTracking(TCommandAccess::State(*State->Form.Get()));
				}
			}
		}

		static unsigned LocalMeaningAdvances(TWinControl& Control)
		{
			const auto State = Detail::TBarAccess::State(Control);
			if (!State->Window)
				return 1;
			if (Control.GetMode() == TCreationMode::Design)
				return 2;
			auto* Root = ParentForm(Control);
			const auto Commands = Root ? TCommandAccess::State(*Root) : nullptr;
			if (!Commands)
				return 1;
			const bool Related = State->Form && TFormAccess::CommandRoot(*State->Form.Get()) == Commands->Form.Get();
			return Related ? 3u : 2u;
		}

		static TBarCounterCapacity Counters(const TWinControl& C)
		{
			return CounterCapacity(Detail::TBarAccess::State(C));
		}

		static TToolbarInstalledObservation InstalledView(const TToolBar& C)
		{
			const auto State = Detail::TBarAccess::State(C);
			return { State->Window, TNativeAccessibilityAccess::Generation(C), State->Entries.get(), State->InstalledMembers.get(),
				State->ToolbarMembers.get(), State->Completing.get() };
		}

		static void AdvanceCountersForTesting(
			TWinControl& C, std::uint64_t Generation, std::uint64_t Meaning, std::optional<std::uint64_t> CommandMeaning = {})
		{
			C.GetContext().CheckThread();
			const auto State = Detail::TBarAccess::State(C);
			const auto Command = CommandMeaning.value_or(State->CommandMeaning);
			if (Generation < State->Generation || Meaning < State->InputMeaning || Command < State->CommandMeaning || Command > Meaning)
				throw std::invalid_argument("Bar test counters cannot move backwards.");
			if (State->Working || State->Track || State->PreparedToolbar || (State->Window && (State->Dirty || State->Failed)))
				throw std::logic_error("Bar test counters require a completed presentation.");
			TBarCounterCapacity Candidate{ Generation, Meaning, State->Toolbar, bool(State->Window), false, Command };
			Candidate.Ordinary(0);
			State->Generation = Generation;
			State->InputMeaning = Meaning;
			State->CommandMeaning = Command;
		}

		static void PublishMembers(TToolBar& Bar, const std::shared_ptr<const TToolbarAccessibleMembers>& Members) noexcept
		{
			Detail::TBarAccess::State(Bar)->ToolbarMembers = Members;
			TNativeAccessibilityAccess::RetireMissingParts(Bar, Members->GroupParts);
		}

		template<class T>
		static void Initialize(T& Control)
		{
			auto State = std::make_shared<TBarState>(Control);
			State->Session = Control.Session_;
			TPumpRegistration Registration(*Control.Session_, State);
			Control.NativeOwner_ = std::move(State);
			Registration.Commit();
		}

		static void Require(const std::shared_ptr<TBarState>& State, HWND Window, std::uint64_t Generation)
		{
			auto* Control = State->Self.Get();
			if (!Control || Detail::TBarAccess::State(*Control) != State || Control->Handle_ != Window || State->Window != Window ||
				State->Generation != Generation)
				throw std::logic_error("Bar operation was superseded.");
		}

		static void PrepareRetirement(const std::shared_ptr<TBarState>& State)
		{
			const auto Generation = State->Generation;
			const auto Window = State->Window;
			if (!Window)
				return;
			bool Quit = false;
			int QuitCode = 0;

			struct TQuit
			{
				bool& Pending;
				int& Code;

				~TQuit()
				{
					if (Pending)
						PostQuitMessage(Code);
				}
			} Preserve{ Quit, QuitCode };

			const auto Drain = [&](UINT First, UINT Last)
			{
				MSG M{};
				while (PeekMessageW(&M, Window, First, Last, PM_REMOVE))
				{
					if (M.message == WM_QUIT && !Quit)
					{
						Quit = true;
						QuitCode = static_cast<int>(M.wParam);
					}
				}
			};
			Drain(WM_KEYFIRST, WM_KEYLAST);
			Drain(WM_MOUSEFIRST, WM_MOUSELAST);
			Drain(WM_CONTEXTMENU, WM_CONTEXTMENU);
			Drain(WM_CAPTURECHANGED, WM_CAPTURECHANGED);
			Drain(WM_CANCELMODE, WM_CANCELMODE);
			if (State->Generation != Generation)
				throw std::logic_error("Bar retirement preparation was superseded.");
		}

		static void Retire(const std::shared_ptr<TBarState>& State, bool NativeRelease = false, bool Meaning = true)
		{
			if (NativeRelease)
				CounterCapacity(State).Release();
			else
				ReserveAdvance(State, 1, Meaning);
			if (Meaning)
				PrepareRetirement(State);
			Advance(State, NativeRelease, Meaning);
		}

		static void Detach(const std::shared_ptr<TBarState>& State)
		{
			if (State->Window && State->Borrowed)
			{
				const auto Lease = State->ImageLease;
				const auto Window = State->Window;
				auto* Initial = State->Self.Get();
				const auto NativeGeneration = Initial ? Initial->NativeGeneration_ : 0;
				const auto Current = [&]
				{
					const auto* C = State->Self.Get();
					return State->Window == Window && (!C || (C->Handle_ == Window && C->NativeGeneration_ == NativeGeneration));
				};
				std::optional<TToolbarImageDelivery> Delivery;
				if (Initial)
				{
					if (TToolbarImageDelivery::Pending(*Initial, Window, NativeGeneration, State, 0))
						return;
					Delivery.emplace(*Initial, Window, NativeGeneration, State, TB_SETIMAGELIST, 0, nullptr, std::shared_ptr<TImageProjection>{});
				}
				CallbackSendMessage(Window, TB_SETIMAGELIST, 0, 0);
				if (!Current())
					return;
				const auto Actual = reinterpret_cast<HIMAGELIST>(CallbackSendMessage(Window, TB_GETIMAGELIST, 0, 0));
				if (!Current())
					return;
				if (!Actual)
					State->ImageLease.reset();
				else if (Actual == (Lease ? Lease->Handle : nullptr))
					State->ImageLease = Lease;
				else
					NativeOperationResult(State->ImageLease && Actual == State->ImageLease->Handle, "Toolbar image detach owner differs.");
				State->Borrowed = Actual;
				++ImageDetaches;
			}
		}

		static void Release(TWinControl& Control)
		{
			const auto State = Detail::TBarAccess::State(Control);
			if (State->Window)
				Retire(State, true);
			Detach(State);
			if (Control.Kind_ == TWinControl::TNativeKind::StatusBar && State->Window)
			{
				std::erase_if(Control.Session_->StatusBars,
					[&](const auto& Ref)
					{
						return Ref.GetIdentity() == Control.GetIdentity();
					});
				{
					const auto Previous = State->Working;
					State->Working = true;

					struct TWork
					{
						std::shared_ptr<TBarState> State;
						bool Previous;

						~TWork()
						{
							State->Working = Previous;
						}
					} Work{ State, Previous };

					const auto Parts = CallbackSendMessage(State->Window, SB_GETPARTS, 0, 0);
					for (LRESULT I = 0; I < Parts; ++I)
						if (!CallbackSendMessage(State->Window, SB_SETICON, I, 0))
							FatalNativeCleanup();
				}
				State->GripUpdatePosted = false;
				State->StatusIcons.clear();
				State->StatusApplied.reset();
			}
			State->Window = nullptr;
			State->Form = {};
			State->Hot.reset();
			State->Clicked.reset();
			State->Entries.reset();
			State->InstalledMembers.reset();
			State->Completing.reset();
			State->NativeButtons = std::vector<TBBUTTON>(0);
			State->AddedFont = nullptr;
			State->Dirty = true;
		}

		static void Destroyed(TWinControl& Control)
		{
			auto State = Detail::TBarAccess::State(Control);
			if (State->Window)
				Release(Control);
		}

		using TPreparedChange = TPreparedBarChange;

		static TPreparedChange PrepareChange(TWinControl& Control, bool Meaning, bool CommandIdentity = false)
		{
			TPreparedChange Plan;
			Plan.Bar = Detail::TBarAccess::State(Control);
			Plan.Generation = Plan.Bar->Generation;
			Plan.InputMeaning = Plan.Bar->InputMeaning;
			Plan.Meaning = Meaning;
			Plan.Complete = Control.IsConstructionComplete();
			const auto Work = LocalMeaningAdvances(Control);
			CounterCapacity(Plan.Bar).Ordinary(Work, Meaning ? std::max(1u, Work - 1) : 0u);
			if (Plan.Bar->Toolbar)
				Plan.Members = PrepareMembers(static_cast<TToolBar&>(Control));
			if (Control.GetMode() == TCreationMode::Runtime)
				if (auto* Root = ParentForm(Control))
					Plan.Commands = TCommandAccess::PrepareInvalidation(
						TCommandAccess::State(*Root), CommandIdentity, {}, Meaning, TComponentRef<TWinControl>(Control));
			if (Meaning)
				PrepareRetirement(Plan.Bar);
			Plan.CheckCurrent();
			return Plan;
		}

		static TPreparedChange PrepareItemChange(TToolBarButton& Item, std::optional<TToolBarButtonStyle> Kind = {}, std::optional<bool> Checked = {},
			bool Meaning = true, bool CommandIdentity = false)
		{
			if (auto* Bar = Owner(Item))
			{
				auto Plan = PrepareChange(*Bar, Meaning, CommandIdentity);
				if (Kind)
					Plan.Members = PrepareMembers(*Bar, &Item, Kind, Checked);
				return Plan;
			}
			return {};
		}

		static void Changed(TWinControl& Control, const TPreparedChange& Plan) noexcept
		{
			const auto Retirement = TDeferredAccess::Capture(Control, TDeferredFailureSource::ToolBars);
			TProjectionFailureScope Projection(TDeferredFailureSource::ToolBars);
			if (Plan.Bar->Generation != Plan.Generation || Plan.Bar->InputMeaning != Plan.InputMeaning || (Plan.Complete && !Plan.Bar->Self))
				std::terminate();
			const auto Session = Control.Session_;
			TCommandAccess::Invalidate(
				Plan.Commands,
				[&]() noexcept
				{
					for (const auto& L : Plan.Links)
						L.Publish();
					Advance(Plan.Bar, false, Plan.Meaning);
					Plan.Bar->Dirty = true;
					Plan.Bar->Failed = false;
					if (Plan.Bar->Toolbar)
						PublishMembers(static_cast<TToolBar&>(Control), Plan.Members);
				},
				TCommandUpdateOrigin::StateChange);
			try
			{
				if (auto* Live = Plan.Bar->Self.Get())
				{
					if (Live->GetMode() == TCreationMode::Design)
					{
						if (auto* Bar = Plan.Bar->ToolbarControl(); Bar && Live->Handle_)
							ToolBar(*Bar, TNativePublicationPurpose::SourceChange, Detail::TNativePresentationMode::Live);
					}
					else if (Live->Handle_ && Plan.Commands.State)
						TCommandAccess::Complete(Plan.Commands);
				}
			}
			catch (...)
			{
				const auto Error = std::current_exception();
				RetireCommandViews(Plan.Commands);
				TDeferredAccess::Retire(Retirement);
				ReportCommandProjectionFailure(Session, Error, TProjectionContext::Reporting, TDeferredFailureSource::ToolBars);
			}
		}

		static TToolBar* Owner(const TToolBarButton& Item)
		{
			return static_cast<TToolBar*>(Item.GetOwner());
		}

		static void ItemChanged(TToolBarButton& Item, const TPreparedChange& Plan) noexcept
		{
			if (auto* Bar = Owner(Item))
				Changed(*Bar, Plan);
		}

		static void Refresh(TWinControl& Control, bool Meaning, bool CommandIdentity) noexcept
		{
			const auto Retirement = TDeferredAccess::Capture(Control, TDeferredFailureSource::ToolBars);
			TProjectionFailureScope Projection(TDeferredFailureSource::ToolBars);
			const auto Self = TComponentRef<TWinControl>(Control);
			const auto Session = Control.Session_;
			try
			{
				auto Plan = PrepareChange(Control, Meaning, CommandIdentity);
				Changed(Control, Plan);
			}
			catch (...)
			{
				const auto Error = std::current_exception();
				TDeferredAccess::Retire(Retirement);
				ReportCommandProjectionFailure(Session, Error, TProjectionContext::Reporting, TDeferredFailureSource::ToolBars);
			}
		}

		static bool Available(TToolBar& Bar, TAction& Action, bool RequireCurrent = false)
		{
			if (!Bar.ActionAvailability_)
				return true;
			const TComponentRef<TToolBar> Self(Bar);
			const TComponentRef<TAction> Ref(Action);
			const auto State = Detail::TBarAccess::State(Bar);
			const auto Generation = State->Generation;
			const auto Predicate = Bar.ActionAvailability_;
			const auto Result = ::Dcl::Detail::ApplicationCallback(
				[&]
				{
					return (*Predicate)(Action);
				});
			const bool Current = Self && Ref && State->Generation == Generation;
			if (RequireCurrent && !Current)
				throw std::logic_error("Toolbar availability preparation was superseded.");
			return Current && Result;
		}

		static std::optional<std::vector<TBarEntry>> Prepare(
			TToolBar& Bar, const std::shared_ptr<TFormCommands>& Commands, TNativePresentationMode Mode, TProspectiveImages* Prospective = nullptr)
		{
			ValidateItems(Bar);
			const TComponentRef<TToolBar> Self(Bar);
			const auto Revision = Commands ? Commands->Revision : 0;
			const auto State = Detail::TBarAccess::State(Bar);
			const auto Generation = State->Generation, NativeGeneration = Bar.NativeGeneration_;
			const auto Window = Bar.Handle_;
			const auto SourceCurrent = [&]
			{
				return Self && Detail::TBarAccess::State(Bar) == State && State->Generation == Generation && Bar.Handle_ == Window &&
					Bar.NativeGeneration_ == NativeGeneration && (!Commands || Commands->Revision == Revision);
			};
			std::vector<TComponentRef<TToolBarButton>> Items(0);
			Items.reserve(Bar.GetItemCount());
			for (std::size_t I = 0; I < Bar.GetItemCount(); ++I)
				Items.emplace_back(Bar.GetItem(I));
			std::vector<TBarEntry> Result(0);
			Result.reserve(Items.size());
			for (const auto& ItemRef : Items)
			{
				auto* Live = ItemRef.Get();
				if (!NativePresentationCurrent(SourceCurrent() && Live && Live->GetOwner() == &Bar, Mode, "Toolbar item preparation was superseded."))
					return {};
				auto& Item = *Live;
				TBarEntry E;
				E.Item = TComponentRef<TToolBarButton>(Item);
				E.Kind = Item.Kind_;
				switch (E.Kind)
				{
					case TToolBarButtonStyle::Push:
						E.Style = BTNS_BUTTON;
						break;
					case TToolBarButtonStyle::Separator:
						E.Style = BTNS_SEP;
						break;
					case TToolBarButtonStyle::Check:
						E.Style = BTNS_CHECK;
						break;
					case TToolBarButtonStyle::CheckGroup:
						E.Style = BTNS_CHECKGROUP;
						break;
					case TToolBarButtonStyle::DropDown:
						E.Style = BTNS_DROPDOWN;
						break;
				}
				if (E.Kind == TToolBarButtonStyle::Separator)
				{
					Result.push_back(std::move(E));
					continue;
				}
				E.Action = Item.Action_;
				E.Popup = Item.Popup_;
				auto* Action = E.Action.Get();
				if (Action && Action->GetActionList())
				{
					const auto List = Action->GetActionList();
					const bool InScope = Commands && IncludesActionList(*Commands->Form.Get(), Commands->Actions.Get(), List.Get());
					if ((Bar.GetMode() == TCreationMode::Runtime && List.Get()->Find(Action->GetActionId()).Get() != Action) ||
						(Commands && Commands->Actions && !InScope))
						throw std::invalid_argument("Toolbar action is outside the current form action list.");
					E.List = List;
					E.ActionId = Action->GetActionId();
					E.AccessibleCaption = Action->GetCaption();
					E.Caption = BarCaption(E.AccessibleCaption);
					const auto Hint = SplitHint(Action->GetHint());
					E.Tip = Hint.Short;
					E.HoverHint = Hint.Long;
					if (auto Shortcut = Action->GetShortcut())
					{
						E.Shortcut = TCommandAccess::ShortcutText(*Shortcut);
						E.ShortHintLength = E.Tip.size();
						E.Tip += L" (" + E.Shortcut + L")";
					}

					const bool Checked = Action->GetChecked();
					if (Checked)
						E.State |= TBSTATE_CHECKED;
					if (InScope && Action->GetEnabled() && Available(Bar, *Action, Mode == TNativePresentationMode::Strict) &&
						TCommandAccess::HasExecuteReceiver(*Action) && (E.Kind != TToolBarButtonStyle::DropDown || !E.Popup.GetIdentity() || E.Popup))
						E.State |= TBSTATE_ENABLED;
					if (!NativePresentationCurrent(SourceCurrent() && E.Action && ItemRef, Mode, "Toolbar command preparation was superseded."))
						return {};
					if (auto* Images = Bar.Images_.Get(); Images && Action->GetImageIndex() >= 0)
					{
						if (static_cast<std::size_t>(Action->GetImageIndex()) >= Images->GetCount())
							throw std::out_of_range("Toolbar image index is outside its image list.");
						E.Image = Action->GetImageIndex();
					}
				}
				if (!E.Action.GetIdentity())
				{
					E.AccessibleCaption = Item.Caption_;
					E.Caption = BarCaption(E.AccessibleCaption);
					const auto Hint = SplitHint(Item.Hint_);
					E.Tip = Hint.Short;
					E.HoverHint = Hint.Long;
					if (Item.Enabled_ && (E.Kind != TToolBarButtonStyle::DropDown || !E.Popup.GetIdentity() || E.Popup))
						E.State |= TBSTATE_ENABLED;
					if (Item.Checked_)
						E.State |= TBSTATE_CHECKED;
					if (Bar.Images_ && Item.ImageIndex_ >= 0)
						E.Image = Item.ImageIndex_;
				}
				if (Bar.GetMode() == TCreationMode::Design)
					E.State = static_cast<BYTE>((Item.GetEnabled() ? TBSTATE_ENABLED : 0) | (Item.GetChecked() ? TBSTATE_CHECKED : 0));
				if (Prospective && Prospective->Index)
				{
					const auto Index = Prospective->Index(Item);
					if (Index >= 0 && static_cast<std::size_t>(Index) >= Prospective->Count)
						throw std::out_of_range("Toolbar image index exceeds candidate count.");
					E.Image = Index < 0 ? I_IMAGENONE : Index;
				}

				if (Bar.ShowCaptions_)
					E.Style |= BTNS_SHOWTEXT | BTNS_AUTOSIZE;
				auto& IssuedEntries = Prospective->Issued;
				E.Id = Commands ? Prospective->Ids->Resolve(Item, Bar, TBarAccess::State(Bar)) : static_cast<std::uint16_t>(Result.size() + 1);
				const auto Old = std::find_if(IssuedEntries.begin(), IssuedEntries.end(),
					[&](const auto& V)
					{
						return V.Id == E.Id;
					});
				if (Old == IssuedEntries.end())
					IssuedEntries.push_back(E);
				else
					*Old = E;
				Result.push_back(std::move(E));
			}
			return Result;
		}

		static void Carry(TToolBar& B, const std::shared_ptr<TToolbarView>& V) noexcept
		{
			Detail::TBarAccess::State(B)->PreparedToolbar = V;
			TToolbarImageDelivery::Publish(B, B.Handle_, B.NativeGeneration_, Detail::TBarAccess::State(B), 0, V->Images);
		}

		static void SwapCarry(TToolBar& B, std::shared_ptr<TToolbarView>& V) noexcept
		{
			Detail::TBarAccess::State(B)->PreparedToolbar.swap(V);
			if (const auto& Current = Detail::TBarAccess::State(B)->PreparedToolbar)
				TToolbarImageDelivery::Publish(B, B.Handle_, B.NativeGeneration_, Detail::TBarAccess::State(B), 0, Current->Images);
		}

		static void SwapIssued(TToolBar& B, std::vector<TBarEntry>& V) noexcept
		{
			Detail::TBarAccess::State(B)->Issued.swap(V);
		}

		static std::shared_ptr<TToolbarView> PrepareView(TToolBar& Bar, const std::shared_ptr<TFormCommands>& Commands, TNativePresentationMode Mode,
			TProspectiveImages* Prospective = nullptr, std::optional<TDpi> Dpi = {})
		{
			auto View = std::make_shared<TToolbarView>();
			View->Commands = Commands;
			View->CommandRevision = Commands ? Commands->Revision : 0;
			if (!Dpi)
				Dpi = Bar.GetWindowDpi();
			if (Dpi && Bar.Images_)
				View->Images = TImageAccess::ToolbarImages(*Bar.Images_.Get(), *Dpi);
			TProspectiveImages Local{ 0, {}, Detail::TBarAccess::State(Bar)->Issued,
				Commands ? TCommandAccess::ReserveIds(Commands) : TNativeCommandReservation{} };
			if (!Prospective)
				Prospective = &Local;
			if (Commands)
				std::erase_if(Prospective->Issued,
					[&](const auto& E)
					{
						return !E.Item || !Prospective->Ids->Matches(E.Id, E.Item.GetIdentity());
					});
			auto Entries = Prepare(Bar, Bar.GetMode() == TCreationMode::Runtime ? Commands : nullptr, Mode, Prospective);
			if (!Entries)
				return {};
			View->Ids = Prospective->Ids;
			View->Issued = Prospective->Issued;
			if (Commands)
				TCommandAccess::ReserveEpoch(Commands, 0);
			View->Entries = std::make_shared<const std::vector<TBarEntry>>(std::move(*Entries));
			View->Members = Detail::TBarAccess::State(Bar)->ToolbarMembers;
			View->Native.resize(View->Entries->size());
			for (std::size_t I = 0; I < View->Entries->size(); ++I)
			{
				const auto& E = (*View->Entries)[I];
				auto& Button = View->Native[I];
				Button.iBitmap = E.Kind == TToolBarButtonStyle::Separator ? 8 : E.Image;
				Button.idCommand = E.Id;
				Button.fsState = ToolbarButtonState(Bar.GetAlign(), E.State);
				Button.fsStyle = E.Style;
				Button.iString = E.Kind == TToolBarButtonStyle::Separator ? 0 : reinterpret_cast<INT_PTR>(E.Caption.c_str());
			}
			return View;
		}
		enum class TToolbarPublication
		{
			Content,
			CaptionFont
		};

		static bool SupersededWorkingToolbar(
			const std::shared_ptr<TBarState>& State, HWND Window, std::uint64_t NativeGeneration, std::uint64_t Generation)
		{
			const auto* C = State->Self.Get();
			return C && State->Working && State->Dirty && !State->Failed && State->Generation > Generation && TBarAccess::State(*C) == State &&
				C->Handle_ == Window && State->Window == Window && C->NativeGeneration_ == NativeGeneration &&
				TCommandAccess::CompletionOwner(C->GetContext());
		}

		static void ToolBar(TToolBar& Bar, TNativePublicationPurpose Purpose, TNativePresentationMode Mode,
			TToolbarPublication Publication = TToolbarPublication::Content)
		{
			TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
			TCommandAccess::Publication(Bar.GetContext(),
				[&]
				{
					const auto State = Detail::TBarAccess::State(Bar);
					const auto Window = State->Window;
					const auto NativeGeneration = Bar.NativeGeneration_;
					if (!Window || (Publication == TToolbarPublication::Content && !State->Dirty) || State->Working || State->Failed)
						return;
					auto* Root = ParentForm(Bar);
					if (!Root || !Root->HandleAllocated())
						throw std::logic_error("Toolbar requires a realized Runtime form ancestor.");
					const auto Commands = Bar.GetMode() == TCreationMode::Design ? std::shared_ptr<TFormCommands>{} : TCommandAccess::State(*Root);
					State->Form = TComponentRef<TForm>(*Root);
					const auto BeforeHot = State->Hot;
					bool Completed = false;
					const auto CurrentWindow = [&]
					{
						const auto* Current = State->Self.Get();
						return Current && Detail::TBarAccess::State(*Current) == State && Current->Handle_ == Window &&
							Current->NativeGeneration_ == NativeGeneration && State->Window == Window;
					};
					if (!State->Completing && State->InstalledMembers && State->InstalledMembers == State->ToolbarMembers)
					{
						auto View = std::make_shared<TToolbarCompletingView>();
						View->Entries = State->Entries;
						View->Members = State->InstalledMembers;
						View->Bounds.resize(View->Entries->size());
						for (std::size_t I = 0; I < View->Bounds.size(); ++I)
						{
							NativeOperationResult(CallbackSendMessage(Window, TB_GETITEMRECT, I, reinterpret_cast<LPARAM>(&View->Bounds[I])) != FALSE,
								"Toolbar completion bounds capture failed.");
							if (!CurrentWindow())
								return;
						}
						const auto Hot = CallbackSendMessage(Window, TB_GETHOTITEM, 0, 0);
						if (!CurrentWindow())
							return;
						if (Hot >= 0 && static_cast<std::size_t>(Hot) < View->Entries->size() &&
							(*View->Entries)[static_cast<std::size_t>(Hot)].Kind != TToolBarButtonStyle::Separator)
							View->Hot = static_cast<std::size_t>(Hot);
						State->Completing = std::move(View);
					}
					State->Working = true;
					struct TWork
					{
						bool& Flag;
						~TWork()
						{
							Flag = false;
						}
					} Work{ State->Working };
					try
					{
						Completed = [&]
						{
							// Consume only this publication's request. A callback may request
							// newer content while Working; its Dirty bit belongs to completion.
							const bool ContentRequested = std::exchange(State->Dirty, false);
							std::shared_ptr<TToolbarView> View;
							std::shared_ptr<const std::vector<TBarEntry>> Prepared;
							std::shared_ptr<TImageProjection> Projection;
							std::vector<TBBUTTON> FontButtons(0);
							std::span<const TBBUTTON> Native;
							struct TFontRows
							{
								std::shared_ptr<TBarState> State;
								std::vector<TBBUTTON>& Buttons;
								std::shared_ptr<const std::vector<TBarEntry>>& Entries;
								HWND Window;
								~TFontRows()
								{
									if (!Buttons.empty() && State->Window == Window && State->Entries == Entries && State->NativeButtons.empty())
										State->NativeButtons = std::move(Buttons);
								}
							} FontRows{ State, FontButtons, Prepared, Window };
							const bool FontOnly = Publication == TToolbarPublication::CaptionFont &&
								(!ContentRequested ||
									(Purpose == TNativePublicationPurpose::Presentation && Mode == TNativePresentationMode::Live &&
										!State->PreparedToolbar));
							if (FontOnly)
							{
								if (ContentRequested)
									State->Dirty = true;
								Prepared = State->Entries;
								Projection = State->ImageLease;
								// Keep the published rows and their strings alive across native
								// callbacks, including disposal, without allocating a new plan.
								FontButtons = std::move(State->NativeButtons);
								Native = FontButtons;
							}
							else
							{
								View = std::exchange(State->PreparedToolbar, {});
								if (View && View->ExpectedGeneration &&
									(*View->ExpectedGeneration != State->Generation ||
										(View->Commands && View->Commands->Revision != View->CommandRevision)))
									View.reset();
								if (!View)
								{
									if (Purpose == TNativePublicationPurpose::Presentation && Mode == TNativePresentationMode::Live)
									{
										State->Dirty = ContentRequested;
										return false;
									}
									View = PrepareView(Bar, Commands, Mode);
									if (!View)
									{
										State->Dirty = true;
										return false;
									}
								}
								Prepared = View->Entries;
								Projection = View->Images;
								Native = View->Native;
							}
							auto Generation = State->Generation;
							const auto CommandRevision = View && View->Commands ? View->CommandRevision : Commands ? Commands->Revision : 0;
							const auto RequireCurrent = [&]
							{
								TCallbackFailureScope::Check();
								const auto* C = State->Self.Get();
								const bool Current = C && Detail::TBarAccess::State(*C) == State && C->Handle_ == Window &&
									C->NativeGeneration_ == NativeGeneration && State->Window == Window && State->Generation == Generation &&
									(Mode == TNativePresentationMode::Strict || !Commands || Commands->Revision == CommandRevision) &&
									(!View || !View->Ids || View->Ids->Current());
								if (!Current && SupersededWorkingToolbar(State, Window, NativeGeneration, Generation))
									return false;
								if (!NativePresentationCurrent(Current, Mode, "Bar operation was superseded."))
								{
									State->Dirty = true;
									return false;
								}
								return true;
							};
							const auto Images = Projection ? Projection->Handle : nullptr;
							if (!RequireCurrent())
								return false;
							if (TToolbarImageDelivery::Publish(Bar, Window, NativeGeneration, State, 0, Projection))
							{
								State->Dirty = true;
								return false;
							}
							const bool Same = Publication == TToolbarPublication::Content && State->Entries &&
								State->Entries->size() == Prepared->size() &&
								std::equal(Prepared->begin(), Prepared->end(), State->Entries->begin(),
									[](const auto& A, const auto& B)
									{
										return A.Id == B.Id && A.Kind == B.Kind && A.Caption == B.Caption && A.Image == B.Image && A.Style == B.Style;
									}) &&
								State->Borrowed == Images;
#ifdef DCL_RUNTIME_INSTRUMENTED
							BarCall(TBarFault::ToolBarPublish);
#endif
							if (Same)
							{
								for (std::size_t I = 0; I < Prepared->size(); ++I)
								{
									const auto& E = (*Prepared)[I];
									if (E.Kind == TToolBarButtonStyle::Separator || (*State->Entries)[I].State == E.State)
										continue;
									NativeOperationResult(CallbackSendMessage(Window, TB_SETSTATE, E.Id,
															  MAKELPARAM(ToolbarButtonState(Bar.GetAlign(), E.State, Window, E.Id), 0)) != 0,
										"TB_SETSTATE failed.");
									if (!RequireCurrent())
										return false;
								}
								State->Entries = std::move(Prepared);
								State->NativeButtons = std::move(View->Native);
							}
							else
							{
								if (Purpose == TNativePublicationPurpose::SourceChange)
									Retire(State, false, false);
								Generation = State->Generation;
								if (State->Borrowed != Images)
								{
									const auto Previous = State->ImageLease;
									Detach(State);
									if (!RequireCurrent())
										return false;
									TToolbarImageDelivery Delivery(Bar, Window, NativeGeneration, State, TB_SETIMAGELIST, 0, Images, Projection);
									CallbackSendMessage(Window, TB_SETIMAGELIST, 0, reinterpret_cast<LPARAM>(Images));
									const auto NativeCurrent = [&]
									{
										const auto* C = State->Self.Get();
										return C && C->Handle_ == Window && C->NativeGeneration_ == NativeGeneration && State->Window == Window;
									};
									if (!NativeCurrent())
									{
										if (!RequireCurrent())
											return false;
									}
									const auto Actual = reinterpret_cast<HIMAGELIST>(CallbackSendMessage(Window, TB_GETIMAGELIST, 0, 0));
									if (NativeCurrent())
									{
										if (Actual == Images)
											State->ImageLease = Projection;
										else if (Actual == (Previous ? Previous->Handle : nullptr))
											State->ImageLease = Previous;
										else
											NativeOperationResult(
												Actual == (State->ImageLease ? State->ImageLease->Handle : nullptr), "Toolbar image owner differs.");
										State->Borrowed = Actual;
									}
									if (!RequireCurrent())
										return false;
									NativeOperationResult(Actual == Images, "TB_SETIMAGELIST did not publish the borrowed image list.");
								}
								while (CallbackSendMessage(Window, TB_BUTTONCOUNT, 0, 0) > 0)
								{
									NativeOperationResult(CallbackSendMessage(Window, TB_DELETEBUTTON, 0, 0) != 0, "TB_DELETEBUTTON failed.");
									State->Hot.reset();
									if (!RequireCurrent())
										return false;
								}
								State->Entries = Prepared;
								// Existing native buttons retain the caption metrics they were
								// added with. WM_SETFONT does not remeasure them; publish the same
								// button set after applying its font. Native probe table:
								// artifacts/7w3-toolbar-font-native-repro/table.json (R0/V1-V4).
								const auto AddedFont = reinterpret_cast<HFONT>(CallbackSendMessage(Window, WM_GETFONT, 0, 0));
								if (!RequireCurrent())
									return false;
								if (!Native.empty())
									NativeOperationResult(
										CallbackSendMessage(Window, TB_ADDBUTTONSW, Native.size(), reinterpret_cast<LPARAM>(Native.data())) != 0,
										"TB_ADDBUTTONS failed.");
								if (!RequireCurrent())
									return false;
								// Keep the row compact when the native content already fits. Short
								// buttons still need a full click target, including image-only rows.
								if (IsFlat(Bar) && !Native.empty())
								{
									const auto Size = CallbackSendMessage(Window, TB_GETBUTTONSIZE, 0, 0);
									if (!RequireCurrent())
										return false;
									const int Minimum = DockPixels(22, TDpi(GetDpiForWindow(Window)));
									if (HIWORD(Size) < Minimum)
									{
										CallbackSendMessage(Window, TB_SETBUTTONSIZE, 0, MAKELPARAM(LOWORD(Size), Minimum));
										if (!RequireCurrent())
											return false;
									}
								}
								State->AddedFont = AddedFont;
								State->NativeButtons = View ? std::move(View->Native) : std::move(FontButtons);
								Measure(Bar, Mode);
								TCallbackFailureScope::Check();
								if (!RequireCurrent())
									return false;
							}
							if (View)
							{
								if (View->Ids)
									View->Ids->Publish();
								State->Issued.swap(View->Issued);
								State->InstalledMembers = View->Members;
							}
							if (Commands)
								Commands->InputRetired = false;
							return true;
						}();
						if (CurrentWindow())
						{
							std::optional<std::size_t> Hot;
							if (State->Self.Get()->GetMode() == TCreationMode::Runtime)
							{
								const auto Entries = State->Entries;
								const auto Index = CallbackSendMessage(Window, TB_GETHOTITEM, 0, 0);
								if (CurrentWindow() && Index >= 0)
								{
									TBBUTTON Button{};
									const auto Read = CallbackSendMessage(Window, TB_GETBUTTON, Index, reinterpret_cast<LPARAM>(&Button));
									if (CurrentWindow())
									{
										NativeOperationResult(Read != 0, "TB_GETBUTTON hot item failed.");
										for (std::size_t I = 0; I < Entries->size(); ++I)
											if ((*Entries)[I].Kind != TToolBarButtonStyle::Separator && (*Entries)[I].Id == Button.idCommand)
											{
												Hot = I;
												break;
											}
									}
								}
							}
							if (CurrentWindow())
								State->Hot = Hot;
						}
						State->Working = false;
						if (Completed)
							State->Completing.reset();
						if (Completed && (Mode == TNativePresentationMode::Strict || Purpose == TNativePublicationPurpose::SourceChange))
							CompleteToolbar(State, Window, Purpose, Mode);
					}
					catch (...)
					{
						State->Dirty = true;
						State->Failed = true;
						State->Completing.reset();
						if (auto* Current = State->Self.Get(); Current && Current->Handle_ == Window)
							Current->ReleaseHandle();
						throw;
					}
					if (CurrentWindow() && State->Self.Get()->GetMode() == TCreationMode::Runtime && State->Hot != BeforeHot)
						::Dcl::Detail::ApplicationCallback(
							[&]
							{
								static_cast<TToolBar&>(*State->Self.Get()).OnHotItemChange_.Invoke();
							});
					if (Completed && CurrentWindow())
						NotifyToolbar(State, TAccessibleChangeKind::Structure);
				});
		}

		static void CompleteToolbar(
			const std::shared_ptr<TBarState>& State, HWND Window, TNativePublicationPurpose Purpose, TNativePresentationMode Mode)
		{
			auto* Control = State->Self.Get();
			if (!Control || State->Window != Window || Control->Handle_ != Window || State->Failed || State->Working)
				return;
			auto& Bar = static_cast<TToolBar&>(*Control);
			bool CaptionFont = false;
			if (Bar.ShowCaptions_)
			{
				const auto Generation = State->Generation;
				const auto Font = reinterpret_cast<HFONT>(CallbackSendMessage(Window, WM_GETFONT, 0, 0));
				const auto* C = State->Self.Get();
				if (!NativePresentationCurrent(C && Detail::TBarAccess::State(*C) == State && C->Handle_ == Window && State->Window == Window &&
							State->Generation == Generation,
						Mode, "Bar operation was superseded."))
					return;
				CaptionFont = Font != State->AddedFont;
			}
			if (State->Dirty || CaptionFont)
				ToolBar(Bar, Purpose, Mode, CaptionFont ? TToolbarPublication::CaptionFont : TToolbarPublication::Content);
		}

		static std::unique_ptr<TStatusIcon> StatusIcon(TStatusBarPanelKind Kind, HWND Window)
		{
			LPCWSTR Resource = nullptr;
			switch (Kind)
			{
				case TStatusBarPanelKind::Normal:
					return {};
				case TStatusBarPanelKind::Information:
					Resource = IDI_INFORMATION;
					break;
				case TStatusBarPanelKind::Warning:
					Resource = IDI_WARNING;
					break;
				case TStatusBarPanelKind::Error:
					Resource = IDI_ERROR;
					break;
				default:
					throw std::invalid_argument("Unknown status panel kind.");
			}
			const auto Dpi = GetDpiForWindow(Window);
			auto Icon = std::make_unique<TStatusIcon>();
			const auto Result = LoadIconWithScaleDown(
				nullptr, Resource, GetSystemMetricsForDpi(SM_CXSMICON, Dpi), GetSystemMetricsForDpi(SM_CYSMICON, Dpi), &Icon->Handle);
			if (FAILED(Result))
				throw std::system_error(Result, std::system_category(), "Status system icon size");
			++StatusIconsCreated;
			ICONINFO Info{};
			if (!GetIconInfo(Icon->Handle, &Info))
				NativeError("Status icon bitmap metrics");

			struct TBitmaps
			{
				ICONINFO& Info;

				~TBitmaps()
				{
					if (Info.hbmColor)
						DeleteObject(Info.hbmColor);
					if (Info.hbmMask)
						DeleteObject(Info.hbmMask);
				}
			} Bitmaps{ Info };

			BITMAP Pixels{};
			if (!GetObjectW(Info.hbmColor ? Info.hbmColor : Info.hbmMask, sizeof(Pixels), &Pixels))
				NativeError("Status icon dimensions");
			Icon->Height = Info.hbmColor ? Pixels.bmHeight : Pixels.bmHeight / 2;
			return Icon;
		}

		static void Measure(TStatusBar& Bar, int TallestIcon, bool CompleteLayout)
		{
			const auto State = Detail::TBarAccess::State(Bar);
			const auto Window = State->Window;
			if (!Window)
				return;
			const auto Generation = State->Generation;
			std::array<int, 3> Borders{};
			NativeOperationResult(
				CallbackSendMessage(Window, SB_GETBORDERS, 0, reinterpret_cast<LPARAM>(Borders.data())) != 0, "SB_GETBORDERS failed.");
			Require(State, Window, Generation);
			const auto Dc = GetDC(Window);
			if (!Dc)
				NativeError("Status font DC");

			struct TDc
			{
				HWND Window;
				HDC Dc;

				~TDc()
				{
					if (!ReleaseDC(Window, Dc))
						FatalNativeCleanup();
				}
			} Restore{ Window, Dc };

			auto Font = TNativeFontAccess::Select(Bar, Dc);
			TEXTMETRICW Metrics{};
			if (!GetTextMetricsW(Dc, &Metrics))
				NativeError("Status font metrics");
			auto Height = std::max(Metrics.tmHeight, static_cast<LONG>(TallestIcon));
			for (const auto& Panel : Bar.Panels_.GetValues())
				if (auto* Child = Panel.Control.Get(); Child && Child->GetParent() == &Bar)
				{
					const auto Bounds = ProjectControlGeometry(*Child, Child->GetGeometry(), *Bar.GetWindowDpi());
					Height = std::max<LONG>(Height, Bounds.Height);
					if (const auto& Owner = Child->NativeOwner_; Owner && Owner->IsMeasured(*Child))
						Height = std::max<LONG>(Height, Owner->RequiredClientSize().Height);
				}
			const auto Required = static_cast<std::int64_t>(Height) + 2LL * Borders[1];
			NativeOperationResult(Required > 0 && Required <= INT_MAX, "Status required height is invalid.");
			const auto Changed = State->ContentSize.Height != Required;
			State->ContentSize.Height = static_cast<int>(Required);
			if (Changed || CompleteLayout)
				CompleteBarSize(Bar);
			Require(State, Window, Generation);
		}

		struct TStatusProjection
		{
			HWND Window = nullptr;
			std::shared_ptr<TStatusNativeView> View;
			std::shared_ptr<const TStatusNativeView> Applied;
			std::vector<bool> Text, Icon;
			std::vector<std::unique_ptr<TStatusIcon>> NewIcons, Slots;
			std::uint64_t NativeGeneration = 0;
			int TallestIcon = 0;
			std::optional<std::vector<TAccessibleChange>> TextChanges;
		};

		enum class TStatusUpdate
		{
			Panels,
			Layout,
			RefreshIcons
		};

		static TStatusProjection PrepareStatusProjection(
			TStatusBar& Bar, const TStatusBarPanelCollection& Panels, TStatusUpdate Update = TStatusUpdate::Panels)
		{
			const auto State = Detail::TBarAccess::State(Bar);
			const auto Window = State->Window;
			TStatusProjection Plan;
			Plan.Window = Window;
			if (!Window)
				return Plan;
			Plan.NativeGeneration = Bar.NativeGeneration_;
			const auto Generation = State->Generation;
			const auto Count = Panels.GetCount();
			const auto Applied = State->StatusApplied;
			Plan.Applied = Applied;
			Plan.Text.resize(Count);
			const auto SameLayout = [](const TStatusBarPanel& A, const TStatusBarPanel& B)
			{
				return A.Width == B.Width && A.Kind == B.Kind && A.Bevel == B.Bevel && A.Control.GetIdentity() == B.Control.GetIdentity();
			};
			if (Update == TStatusUpdate::Panels && Applied && Applied->Dpi == Bar.GetWindowDpi() &&
				std::ranges::equal(Applied->Panels.GetValues(), Panels.GetValues(), SameLayout))
			{
				Plan.View = std::make_shared<TStatusNativeView>(*Applied);
				Plan.View->Panels = Panels;
				Plan.TextChanges.emplace();
				for (std::size_t I = 0; I < Count; ++I)
					if (Applied->Panels.GetPanel(I).Text != Panels.GetPanel(I).Text)
					{
						Plan.Text[I] = true;
						Plan.TextChanges->push_back({ State->StatusMembers->Slots[I], TAccessibleChangeKind::Properties });
					}
				return Plan;
			}
			RECT Client{};
			if (!GetClientRect(Window, &Client))
				NativeError("Status GetClientRect");
			Require(State, Window, Generation);
			Plan.View = std::make_shared<TStatusNativeView>(Panels, *Bar.GetWindowDpi());
			Plan.View->ClientWidthPixels = Client.right;
			Plan.View->Edges = ProjectStatusBarPanelEdges(Panels, Plan.View->Dpi, Client.right);
			Plan.View->Icons.resize(Count);
			Plan.Icon.resize(Count);
			Plan.NewIcons.resize(Count);
			Plan.Slots.resize(std::max(Count, State->StatusIcons.size()));
			const bool Full = !Applied || Applied->Panels.GetCount() != Count;
			for (std::size_t I = 0; I < Count; ++I)
			{
				const auto& Panel = Panels.GetPanel(I);
				const bool Existing = Applied && I < Applied->Panels.GetCount();
				const bool KindChanged = Update == TStatusUpdate::RefreshIcons || !Existing || Applied->Panels.GetPanel(I).Kind != Panel.Kind;
				Plan.Text[I] =
					Full || KindChanged || Applied->Panels.GetPanel(I).Text != Panel.Text || Applied->Panels.GetPanel(I).Bevel != Panel.Bevel;
				Plan.Icon[I] = Full || KindChanged;
				if (KindChanged)
					Plan.NewIcons[I] = StatusIcon(Panel.Kind, Window);
				const auto* CandidateIcon = KindChanged ? Plan.NewIcons[I].get() : State->StatusIcons[I].get();
				if (CandidateIcon)
					Plan.TallestIcon = std::max(Plan.TallestIcon, CandidateIcon->Height);
				Plan.View->Icons[I] = KindChanged ? (Plan.NewIcons[I] ? Plan.NewIcons[I]->Handle : nullptr) : Applied->Icons[I];
				Require(State, Window, Generation);
			}
			return Plan;
		}

		struct TPreparedStatusChange
		{
			std::shared_ptr<TBarState> State;
			std::uint64_t Generation;
			bool Complete;
			TStatusProjection Projection;
			std::shared_ptr<const TStatusAccessibleMembers> Members;
			bool InputMeaning = false;

			bool Current() const
			{
				return State->Generation == Generation && State->Window == Projection.Window && State->StatusApplied == Projection.Applied &&
					(!Complete || State->Self);
			}

			void CheckCurrent() const
			{
				if (!Current())
					throw std::logic_error("Status change preparation was superseded.");
			}
		};

		static TPreparedStatusChange PrepareStatusChange(TStatusBar& Bar, const TStatusBarPanelCollection& Panels)
		{
			std::vector<TComponentId> Assigned;
			for (const auto& Panel : Panels.GetValues())
			{
				if (!Panel.Control.GetIdentity())
					continue;
				const auto* Child = Panel.Control.Get();
				if (!Child || Child->GetParent() != &Bar || std::ranges::find(Assigned, Child->GetIdentity()) != Assigned.end())
					throw std::invalid_argument("A status panel requires a distinct windowed child of its bar.");
				Assigned.push_back(Child->GetIdentity());
			}
			TPreparedStatusChange Plan{ Detail::TBarAccess::State(Bar), Detail::TBarAccess::State(Bar)->Generation, Bar.IsConstructionComplete(),
				PrepareStatusProjection(Bar, Panels), {} };
			Plan.InputMeaning = Panels.GetCount() != Plan.State->StatusMembers->Slots.size();
			ReserveAdvance(Plan.State, 1, Plan.InputMeaning);
			if (Panels.GetCount() == Plan.State->StatusMembers->Slots.size())
				Plan.Members = Plan.State->StatusMembers;
			else
			{
				auto Members = std::make_shared<TStatusAccessibleMembers>();
				Members->Slots.reserve(Panels.GetCount());
				for (std::size_t I = 0; I < Panels.GetCount(); ++I)
					Members->Slots.push_back(
						I < Plan.State->StatusMembers->Slots.size() ? Plan.State->StatusMembers->Slots[I] : TAccessibilityAccess::NewPartId(Bar));
				Plan.Members = std::move(Members);
			}
			if (Plan.InputMeaning)
				PrepareRetirement(Plan.State);
			Plan.CheckCurrent();
			return Plan;
		}

		static bool PrepareStatusLayout(
			TStatusBar& Bar, TStatusProjection& Plan, const std::shared_ptr<TBarState>& State, HWND Window, std::uint64_t Generation)
		{
			// Intrinsic height can finish parent layout and change the client width.
			Measure(Bar, Plan.TallestIcon, !Plan.Applied);
			TCallbackFailureScope::Check();
			Require(State, Window, Generation);
			if (Bar.NativeGeneration_ != Plan.NativeGeneration)
				throw std::logic_error("Status projection native presentation was superseded.");
			if (Bar.GetWindowDpi() != Plan.View->Dpi)
				return false;
			RECT Client{};
			if (!GetClientRect(Window, &Client))
				NativeError("Status projection client");
			if (Plan.View->ClientWidthPixels != Client.right)
			{
				Plan.View->ClientWidthPixels = Client.right;
				ProjectStatusBarPanelEdges(Plan.View->Panels, Plan.View->Dpi, Client.right, Plan.View->Edges);
			}
			for (std::size_t I = 0; I < State->StatusIcons.size(); ++I)
				Plan.Slots[I] = std::move(State->StatusIcons[I]);
			State->StatusIcons.swap(Plan.Slots);
			if (!Plan.Applied || Plan.View->Edges != Plan.Applied->Edges)
			{
#ifdef DCL_RUNTIME_INSTRUMENTED
				BarCall(TBarFault::StatusPublish);
#endif
				NativeOperationResult(
					CallbackSendMessage(Window, SB_SETPARTS, Plan.View->Edges.size(), reinterpret_cast<LPARAM>(Plan.View->Edges.data())) != 0,
					"SB_SETPARTS failed.");
				Require(State, Window, Generation);
			}
			return true;
		}

		static void SetNativeStatusText(TBarState& State, WPARAM Part, const std::wstring& Text, bool DeferPaint)
		{
			struct TFlushDamage
			{
				TBarState& State;
				HWND Window;
				bool Previous;

				~TFlushDamage()
				{
					State.WritingStatusText = Previous;
					if (!Previous && State.StatusTextDamage)
					{
						if (State.Window == Window)
							InvalidateRgn(Window, State.StatusTextDamage.get(), TRUE);
						State.StatusTextDamage.reset();
					}
				}
			} Flush{ State, State.Window, std::exchange(State.WritingStatusText, DeferPaint) };

			NativeOperationResult(
				CallbackSendMessage(State.Window, SB_SETTEXTW, Part, reinterpret_cast<LPARAM>(Text.c_str())) != FALSE, "SB_SETTEXT failed.");
		}

		static bool InstallStatus(
			TStatusBar& Bar, TStatusProjection& Plan, const std::shared_ptr<TBarState>& State, HWND Window, std::uint64_t Generation)
		{
			if (!Plan.TextChanges && !PrepareStatusLayout(Bar, Plan, State, Window, Generation))
				return false;
			for (std::size_t I = 0; I < Plan.View->Panels.GetCount(); ++I)
			{
				if (!Plan.TextChanges && Plan.Icon[I])
				{
#ifdef DCL_RUNTIME_INSTRUMENTED
					BarCall(TBarFault::StatusPublish);
#endif
					const auto Handle = Plan.View->Icons[I];
					NativeOperationResult(
						CallbackSendMessage(Window, SB_SETICON, I, reinterpret_cast<LPARAM>(Handle)) != FALSE, "SB_SETICON failed.");
					Require(State, Window, Generation);
					NativeOperationResult(
						reinterpret_cast<HICON>(CallbackSendMessage(Window, SB_GETICON, I, 0)) == Handle, "Status icon readback differs.");
					Require(State, Window, Generation);
					if (Plan.NewIcons[I] || (State->StatusIcons[I] && State->StatusIcons[I]->Handle != Handle))
						State->StatusIcons[I] = std::move(Plan.NewIcons[I]);
				}
				if (Plan.Text[I])
				{
#ifdef DCL_RUNTIME_INSTRUMENTED
					BarCall(TBarFault::StatusPublish);
#endif
					const auto& Panel = Plan.View->Panels.GetPanel(I);
					SetNativeStatusText(*State, I | BevelBits(Panel.Bevel), Panel.Text, Plan.TextChanges.has_value());
					Require(State, Window, Generation);
				}
			}
			State->StatusIcons.resize(Plan.View->Panels.GetCount());
			TCallbackFailureScope::Check();
			Require(State, Window, Generation);
			RECT Client{};
			if (!GetClientRect(Window, &Client))
				NativeError("Status published client");
			if (Bar.NativeGeneration_ != Plan.NativeGeneration)
				throw std::logic_error("Status projection native presentation was superseded.");
			if (Bar.GetWindowDpi() != Plan.View->Dpi)
				return false;
			if (Client.right != Plan.View->ClientWidthPixels)
				throw std::logic_error("Status projection client was superseded.");
			return true;
		}

		static void ProjectStatus(TStatusBar& Bar, TStatusProjection& Plan, TProjectionContext Context)
		{
			TCommandAccess::Publication(Bar.GetContext(),
				[&]
				{
					const auto Retirement = TDeferredAccess::Capture(Bar, TDeferredFailureSource::Status);
					TProjectionFailureScope Projection(TDeferredFailureSource::Status);
					TCallbackFailureScope Callbacks(Context);
					const auto State = Detail::TBarAccess::State(Bar);
					const auto Window = State->Window;
					if (!Window || State->Working || State->Failed)
						return;
					const auto Session = Bar.Session_;
					const bool HadError = static_cast<bool>(Session->Error);
					const auto Generation = State->Generation;
					State->Working = true;
					struct TWork
					{
						bool& Flag;
						~TWork()
						{
							Flag = false;
						}
					} Work{ State->Working };
					try
					{
						Require(State, Plan.Window, Generation);
						if (State->StatusApplied != Plan.Applied)
							throw std::logic_error("Status projection preparation was superseded.");
						// No applied snapshot survives a partial native install.
						State->StatusApplied.reset();
						while (!InstallStatus(Bar, Plan, State, Window, Generation))
						{
							// The native scale changed during measurement or panel installation.
							Plan = PrepareStatusProjection(Bar, Bar.Panels_, TStatusUpdate::RefreshIcons);
							Require(State, Window, Generation);
						}
						if (!HadError && Session->Error)
							std::rethrow_exception(Session->Error);
						State->StatusApplied = std::move(Plan.View);
						if (!Plan.TextChanges && Bar.GetControlCount())
							ArrangeStatusChildren(Bar);
						State->Dirty = false;
					}
					catch (...)
					{
						const auto Error = std::current_exception();
						State->StatusApplied.reset();
						State->Failed = true;
						State->Dirty = true;
						TDeferredAccess::Retire(Retirement);
						ReportCommandProjectionFailure(Session, Error, Context, TDeferredFailureSource::Status);
						if (Context == TProjectionContext::Throwing)
							throw;
					}
					if (State->Self && State->Window == Window && State->Generation == Generation && State->StatusApplied)
					{
						State->Working = false;
						if (Plan.TextChanges)
							TAccessibilityAccess::Changed(Bar, *Plan.TextChanges);
						else
							TNativeAccessibilityAccess::SourceChanged(Bar, TAccessibleChangeKind::Structure);
					}
				});
		}

		static void PublishStatusValue(TStatusBar& Bar, const TStatusBarPanelCollection& Panels, TPreparedStatusChange& Plan) noexcept
		{
			const auto State = Plan.State;
			if (State->Generation != Plan.Generation || (Plan.Complete && !State->Self))
				std::terminate();
			Bar.Panels_ = Panels;
			State->StatusMembers = std::move(Plan.Members);
			if (Plan.InputMeaning)
				TNativeAccessibilityAccess::RetireMissingParts(Bar, State->StatusMembers->Slots);
			++State->StatusRevision;
			Advance(State, false, Plan.InputMeaning);
			State->Clicked.reset();
			State->Dirty = true;
			State->Failed = false;
		}

		static void CompleteStatusChange(TStatusBar& Bar, TPreparedStatusChange& Plan) noexcept
		{
			const auto Retirement = TDeferredAccess::Capture(Bar, TDeferredFailureSource::Status);
			TProjectionFailureScope Projection(TDeferredFailureSource::Status);
			const auto Session = Bar.Session_;
			try
			{
				if (!Bar.HandleAllocated() && TDeferredAccess::PrepareRetry(Bar))
					return;
				ProjectStatus(Bar, Plan.Projection, TProjectionContext::Reporting);
			}
			catch (...)
			{
				const auto Error = std::current_exception();
				TDeferredAccess::Retire(Retirement);
				ReportCommandProjectionFailure(Session, Error, TProjectionContext::Reporting, TDeferredFailureSource::Status);
			}
		}

		static void PublishStatus(TStatusBar& Bar, const TStatusBarPanelCollection& Panels, TPreparedStatusChange& Plan) noexcept
		{
			PublishStatusValue(Bar, Panels, Plan);
			CompleteStatusChange(Bar, Plan);
		}

		static void Status(TStatusBar& Bar, TProjectionContext Context = TProjectionContext::Throwing, bool RefreshIcons = false)
		{
			const auto Retirement = TDeferredAccess::Capture(Bar, TDeferredFailureSource::Status);
			TProjectionFailureScope Projection(TDeferredFailureSource::Status);
			const auto State = Detail::TBarAccess::State(Bar);
			if (!State->Window || State->Working || State->Failed)
				return;
			const auto Session = Bar.Session_;
			try
			{
				auto Plan = PrepareStatusProjection(Bar, Bar.Panels_, RefreshIcons ? TStatusUpdate::RefreshIcons : TStatusUpdate::Layout);
				ProjectStatus(Bar, Plan, Context);
			}
			catch (...)
			{
				const auto Error = std::current_exception();
				State->StatusApplied.reset();
				State->Failed = true;
				State->Dirty = true;
				TDeferredAccess::Retire(Retirement);
				ReportCommandProjectionFailure(Session, Error, Context, TDeferredFailureSource::Status);
				if (Context == TProjectionContext::Throwing)
					throw;
			}
		}

		static UINT BevelBits(TStatusBarPanelBevel Value)
		{
			switch (Value)
			{
				case TStatusBarPanelBevel::Lowered:
					return 0;
				case TStatusBarPanelBevel::None:
					return SBT_NOBORDERS;
				case TStatusBarPanelBevel::Raised:
					return SBT_POPOUT;
			}
			throw std::invalid_argument("Unknown status panel bevel.");
		}

		static void ProjectSimpleValue(TComponent& C, bool TextOnly)
		{
			auto& Bar = static_cast<TStatusBar&>(C);
			const auto S = State(Bar);
			if (!S->Window)
				return;
			const auto Window = S->Window;
			const bool Switch = (CallbackSendMessage(Window, SB_ISSIMPLE, 0, 0) != FALSE) != Bar.SimplePanel_;
			{
				const bool Previous = std::exchange(S->Working, true);

				struct TRestore
				{
					bool& Slot;
					bool Value;

					~TRestore()
					{
						Slot = Value;
					}
				} Restore{ S->Working, Previous };

				SetNativeStatusText(*S, SB_SIMPLEID | BevelBits(Bar.SimpleBevel_), Bar.SimpleText_, TextOnly && !Switch);
				if (Switch && S->Window == Window)
					CallbackSendMessage(Window, SB_SIMPLE, Bar.SimplePanel_, 0);
			}
			if (Switch && S->Window == Window)
			{
				std::vector<TComponentRef<TWinControl>> Children;
				for (std::size_t I = 0; I < Bar.GetControlCount(); ++I)
					if (auto* Child = Bar.GetControl(I).WindowControl())
						Children.emplace_back(*Child);
				for (const auto& Ref : Children)
					if (auto* Child = Ref.Get(); Child && Child->GetParent() == &Bar)
						Child->ApplyVisible(Child->GetVisible());
				if (!Bar.SimplePanel_ && !Children.empty())
					ArrangeStatusChildren(Bar);
			}
			if (S->Self && S->Window == Window && (Switch || Bar.SimplePanel_))
				TNativeAccessibilityAccess::SourceChanged(Bar, Switch ? TAccessibleChangeKind::Structure : TAccessibleChangeKind::Properties);
		}

		static void ProjectSimple(TComponent& C)
		{
			ProjectSimpleValue(C, false);
		}

		static void ProjectSimpleText(TComponent& C)
		{
			ProjectSimpleValue(C, true);
		}

		static bool WantsGrip(TStatusBar& Bar, HWND Coordinates, POINT Corner)
		{
			auto* Form = TFormAccess::Physical(Bar);
			if (!Bar.SizeGrip_ || !Form || Form->GetBorderStyle() == TFormBorderStyle::Dialog)
				return false;
			const auto Root = Form->GetHandle();
			if (!Root || !(GetWindowLongPtrW(Root, GWL_STYLE) & WS_THICKFRAME) || IsZoomed(Root))
				return false;
			RECT Client{};
			GetClientRect(Root, &Client);
			MapWindowPoints(Coordinates, Root, &Corner, 1);
			return Corner.x == Client.right && Corner.y == Client.bottom;
		}

		static bool GripChanged(TStatusBar& Bar)
		{
			RECT Bounds{};
			const auto Window = Bar.GetHandle();
			if (!Window || !GetWindowRect(Window, &Bounds))
				return false;
			return WantsGrip(Bar, nullptr, { Bounds.right, Bounds.bottom }) != bool(GetWindowLongPtrW(Window, GWL_STYLE) & SBARS_SIZEGRIP);
		}

		static void ProjectGrip(TComponent& C)
		{
			auto& Bar = static_cast<TStatusBar&>(C);
			if (GripChanged(Bar))
				Bar.RecreateHandle();
		}

		// The status control creates its grip only at WM_CREATE. Reconcile after layout,
		// when the final corner is known and the old HWND has returned from SetWindowPos.
		static constexpr UINT StatusGripMessage = WM_APP + 0x4D4;

		static void ScheduleGrip(TStatusBar& Bar)
		{
			const auto S = State(Bar);
			if (!S->GripUpdatePosted && GripChanged(Bar))
			{
				if (!PostMessageW(S->Window, StatusGripMessage, 0, 0))
					NativeError("Post status grip update");
				S->GripUpdatePosted = true;
			}
		}

		static void UpdateGrips(TNativeSession& Session, HWND Changed)
		{
			for (const auto& Ref : Session.StatusBars)
			{
				auto* Bar = Ref.Get();
				if (Bar && (Bar->Handle_ == Changed || IsChild(Changed, Bar->Handle_)))
					ScheduleGrip(*Bar);
			}
		}

		static void Created(TWinControl& Control)
		{
			const auto State = Detail::TBarAccess::State(Control);
			CounterCapacity(State).Creation(State->Toolbar ? 1u : 0u);
			State->Window = Control.Handle_;
			State->Failed = false;
			State->Dirty = true;
			if (auto* Bar = State->ToolbarControl())
			{
				CallbackSendMessage(State->Window, TB_BUTTONSTRUCTSIZE, sizeof(TBBUTTON), 0);
				CallbackSendMessage(State->Window, TB_SETEXTENDEDSTYLE, 0, TBSTYLE_EX_DRAWDDARROWS | TBSTYLE_EX_MIXEDBUTTONS);
				ApplyFlatPadding(*Bar, State->Window);
				ToolBar(*Bar, TNativePublicationPurpose::SourceChange, Detail::TNativePresentationMode::Live);
			}
			else
			{
				auto& StatusBar = static_cast<TStatusBar&>(Control);
				Control.Session_->StatusBars.emplace_back(StatusBar);
				Status(StatusBar);
				if (StatusBar.SimplePanel_ || !StatusBar.SimpleText_.empty() || StatusBar.SimpleBevel_ != TStatusBarPanelBevel::Lowered)
					ProjectSimple(StatusBar);
				ScheduleGrip(StatusBar);
			}
		}

		static bool Current(TWinControl& Control, const TBarEntry& Entry)
		{
			const auto State = Detail::TBarAccess::State(Control);
			if (!State->Window || Control.Handle_ != State->Window || !State->Entries || !Control.GetEnabled() || !IsWindowEnabled(State->Window) ||
				!Control.IsApplicationReady() || !TCollectionAccess::InputActive(Control) || !TFormAccess::Input(Control))
				return false;
			auto* Bar = State->ToolbarControl();
			auto* Item = Entry.Item.Get();
			if (!Bar || !Item || Item->GetOwner() != Bar || Item->Kind_ != Entry.Kind || Item->Action_.GetIdentity() != Entry.Action.GetIdentity() ||
				Item->Popup_.GetIdentity() != Entry.Popup.GetIdentity() ||
				!std::any_of(State->Entries->begin(), State->Entries->end(),
					[&](const auto& E)
					{
						return E.Id == Entry.Id && E.Item.GetIdentity() == Entry.Item.GetIdentity() && E.Kind == Entry.Kind &&
							E.Action.GetIdentity() == Entry.Action.GetIdentity() && E.Popup.GetIdentity() == Entry.Popup.GetIdentity();
					}))
				return false;
			if (Entry.Kind == TToolBarButtonStyle::DropDown && Entry.Popup.GetIdentity() && !Entry.Popup)
				return false;
			if (!Entry.Action.GetIdentity())
				return Item->Enabled_;
			auto* Action = Entry.Action.Get();
			return Action && ValidControlAction(*Bar, *Action) && Action->GetEnabled() && Available(*Bar, *Action);
		}

		static void RestoreChecks(const std::shared_ptr<TBarState>& State)
		{
			if (!State->Window || !State->Entries)
				return;
			const auto Entries = State->Entries;
			const auto Window = State->Window;
			const auto Generation = State->Generation;
			for (const auto& E : *Entries)
				if (E.Kind != TToolBarButtonStyle::Separator)
				{
					auto* Bar = State->ToolbarControl();
					auto* Item = E.Item.Get();
					if (!Bar || !Item || Item->GetOwner() != Bar)
						return;
					bool Enabled = false, Checked = false;
					if (E.Action.GetIdentity())
					{
						if (auto* Action = E.Action.Get())
						{
							Checked = Action->GetChecked();
							Enabled = ValidControlAction(*Bar, *Action) && Action->GetEnabled() && TCommandAccess::HasExecuteReceiver(*Action) &&
								Available(*Bar, *Action);
						}
					}
					else
					{
						Enabled = Item->Enabled_;
						Checked = Item->Checked_;
					}
					if (!State->Self || !E.Item || State->Window != Window || State->Generation != Generation || State->Entries != Entries)
						return;
					if (E.Kind == TToolBarButtonStyle::DropDown && E.Popup.GetIdentity() && !E.Popup)
						Enabled = false;
					const auto Flags = static_cast<BYTE>((Enabled ? TBSTATE_ENABLED : 0) | (Checked ? TBSTATE_CHECKED : 0));
					NativeOperationResult(
						CallbackSendMessage(Window, TB_SETSTATE, E.Id, MAKELPARAM(ToolbarButtonState(Bar->GetAlign(), Flags, Window, E.Id), 0)) != 0,
						"Toolbar authoritative state restore failed.");
					if (!State->Self || State->Window != Window || State->Generation != Generation || State->Entries != Entries)
						return;
				}
		}

		static wchar_t MnemonicKey(std::wstring_view Caption, bool Shown)
		{
			return Shown ? TFormMnemonicAccess::NormalizeCaptionKey(ParseCaption(Caption).Mnemonic) : 0;
		}

		static wchar_t MnemonicKey(const TBarEntry& Entry)
		{
			return MnemonicKey(Entry.AccessibleCaption, (Entry.Style & BTNS_SHOWTEXT) != 0);
		}

		static bool MnemonicReady(TToolBar& Bar, const std::shared_ptr<TBarState>& State)
		{
			return Bar.GetMode() == TCreationMode::Runtime && State->Window && Bar.GetHandle() == State->Window && State->Entries &&
				State->InstalledMembers == State->ToolbarMembers && !State->Dirty && !State->Failed && !State->Working && !State->Completing &&
				!State->Tracking;
		}

		static std::optional<std::uint16_t> MatchMnemonic(TToolBar& Bar, wchar_t Key)
		{
			const auto State = TBarAccess::State(Bar);
			if (!MnemonicReady(Bar, State))
				return {};
			for (const auto& Entry : *State->Entries)
				if (Entry.Kind != TToolBarButtonStyle::Separator && (Entry.State & TBSTATE_ENABLED) && MnemonicKey(Entry) == Key)
					return Entry.Id;
			return {};
		}

		static void Request(TToolBar& Bar, std::uint16_t Id, bool Dropdown)
		{
			const auto State = Detail::TBarAccess::State(Bar);
			const auto Entries = State->Entries;
			if (Bar.GetMode() == TCreationMode::Design)
				return;
			std::optional<TBarEntry> Entry;
			for (const auto& E : State->Issued)
				if (E.Id == Id)
				{
					Entry = E;
					break;
				}
			auto* Root = ParentForm(Bar);
			if (!Root)
				return;
			const auto Origin = TCommandAccess::State(*Root);
			std::optional<TNativePopupScope> PopupActivity;
			if (Dropdown)
			{
				if (MenuPopupActive(Origin))
					return;
				PopupActivity.emplace(Origin);
			}
			if (!Entry)
			{
				if (auto* List = Origin ? Origin->Actions.Get() : nullptr)
					List->ExecuteRequest(0, false, Origin, Origin->Epoch, {}, {});
				return;
			}
			const auto E = *Entry;
			if (Dropdown && E.Kind == TToolBarButtonStyle::DropDown && !E.Popup.GetIdentity())
				return;
			auto* List = E.List.Get();
			const auto Window = State->Window;
			const bool WasCurrent = Current(Bar, E) && (!Dropdown || E.Kind == TToolBarButtonStyle::DropDown);
			const auto Meaning = State->CommandMeaning;
			const auto Native = TNativeAccessibilityAccess::Generation(Bar);
			const auto Valid = [State, E, Window, Meaning, Native]
			{
				auto* Control = State->Self.Get();
				return Control && State->Window == Window && State->CommandMeaning == Meaning &&
					TNativeAccessibilityAccess::Generation(*Control) == Native && Current(*Control, E);
			};
			const auto Open = [State, E, Window, Valid, Origin, &PopupActivity]
			{
				if (State->Tracking || !ValidPopup(State, E, Window))
					return false;
				CounterCapacity(State).EnterTrack();
				State->Track.emplace(TBarState::TTrack{ E, Window, State->CommandMeaning, false });
				State->Tracking = true;
				const auto Previous = Origin->PopupTrack;
				Origin->PopupTrack = State;
				struct TTrack
				{
					std::shared_ptr<TBarState> State;
					std::shared_ptr<TFormCommands> Commands;
					std::weak_ptr<TPopupTrackParticipant> Previous;
					~TTrack()
					{
						NotifyPopupTrack(Commands, false);
						if (Commands->PopupTrack.lock() == State)
							Commands->PopupTrack = Previous;
						State->Track.reset();
						State->Tracking = false;
						TBarAccess::NotifyToolbar(State, TAccessibleChangeKind::State);
					}
				} Track{ State, Origin, Previous };
				RECT Rect{};
				NativeOperationResult(CallbackSendMessage(Window, TB_GETRECT, E.Id, reinterpret_cast<LPARAM>(&Rect)) != 0, "TB_GETRECT failed.");
				POINT Anchor{ Rect.left, Rect.bottom };
				if (!ClientToScreen(Window, &Anchor))
					NativeError("Toolbar dropdown ClientToScreen");
				auto* Target = State->Form.Get();
				auto* Menu = E.Popup.Get();
				// The menu owns the activity scope from opening through native selection.
				PopupActivity.reset();
				return Target && Menu && State->Self && Menu->Track(*Target, *State->Self.Get(), Anchor, Valid);
			};
			if (Dropdown && WasCurrent && ValidPopup(State, E, Window))
				CounterCapacity(State).EnterTrack();
			bool Restoring = true;
			const bool Invoke = !Dropdown && (E.Kind == TToolBarButtonStyle::Push || E.Kind == TToolBarButtonStyle::DropDown);
			const auto Observed = Invoke && WasCurrent && Valid()
				? TNativeAccessibilityAccess::PrepareInvocationReference(Bar, { E.Item, 0 }, UiaClientsAreListening())
				: TNativeAccessibleObservedReference{};
			bool Invoked = false;
			try
			{
				RestoreChecks(State);
				Restoring = false;
				if (!E.Action.GetIdentity())
				{
					if (WasCurrent && Valid())
					{
						if (Dropdown)
							Open();
						else if (auto* Item = E.Item.Get())
						{
							::Dcl::Detail::ApplicationCallback(
								[&]
								{
									Item->OnClick_.Invoke();
								});
							Invoked = true;
						}
					}
				}
				else if (List)
					Invoked = List->ExecuteRequest(E.ActionId, WasCurrent, Origin, Origin->Epoch, Valid,
						Dropdown ? std::function<bool()>(Open) : std::function<bool()>{}, true, E.Item);
				Restoring = true;
				RestoreChecks(State);
				if (Invoke && Invoked)
					TNativeAccessibilityAccess::CompleteInvocation(Observed);
			}
			catch (...)
			{
				const auto Failure = std::current_exception();
				bool Refused = Restoring;
				if (!Restoring)
					try
					{
						RestoreChecks(State);
					}
					catch (...)
					{
						Refused = true;
					}
				if (Refused)
					if (auto* Current = State->Self.Get(); Current && Current->Handle_ == Window)
						try
						{
							Current->ReleaseHandle();
						}
						catch (...)
						{
							FatalNativeCleanup();
						}
				std::rethrow_exception(Failure);
			}
		}

		static bool ValidPopup(const std::shared_ptr<TBarState>& State, const TBarEntry& E, HWND Window)
		{
			auto* Control = State->Self.Get();
			return Control && State->Window == Window && E.Popup && Current(*Control, E);
		}

		static bool NotifyParent(TWinControl& Child, UINT Message, WPARAM W, LPARAM L, LRESULT& Result)
		{
			auto* Control = &Child;
			const auto State = TBarAccess::State(Child);
			auto* Bar = State->ToolbarControl();
			const bool CallbackAllowed =
				!State->Working && !Control->Suppressed_ && Control->IsApplicationReady() && TCollectionAccess::InputActive(*Control);
			if (Bar && Message == WM_NOTIFY)
			{
				const auto* Header = reinterpret_cast<NMHDR*>(L);
				if (Header->idFrom != Control->ControlId_)
					return false;
				if (Header->code == TBN_HOTITEMCHANGE)
				{
					if (Control->GetMode() == TCreationMode::Design)
					{
						Result = 0;
						return true;
					}
					const auto* Hot = reinterpret_cast<NMTBHOTITEM*>(L);
					State->Hot.reset();
					if (!(Hot->dwFlags & HICF_LEAVING))
						for (std::size_t I = 0; I < State->Entries->size(); ++I)
							if ((*State->Entries)[I].Kind != TToolBarButtonStyle::Separator && (*State->Entries)[I].Id == Hot->idNew)
							{
								State->Hot = I;
								break;
							}

					struct TPublication
					{
						std::shared_ptr<TBarState> State;

						~TPublication()
						{
							TBarAccess::NotifyToolbar(State, TAccessibleChangeKind::State);
						}
					} Publication{ State };

					if (CallbackAllowed)
						::Dcl::Detail::ApplicationCallback(
							[&]
							{
								Bar->OnHotItemChange_.Invoke();
							});
					Result = 0;
					return true;
				}
			}
			if (!CallbackAllowed)
				return false;
			if (Control->GetMode() == TCreationMode::Design)
			{
				Result = 0;
				return true;
			}
			if (Bar)
			{
				if (Message == WM_COMMAND)
				{
					Request(*Bar, LOWORD(W), false);
					Result = 0;
					return true;
				}
				auto* Header = reinterpret_cast<NMHDR*>(L);
				if (Header->idFrom != Control->ControlId_)
					return false;
				if (Header->code == TBN_DROPDOWN)
				{
					Request(*Bar, static_cast<std::uint16_t>(reinterpret_cast<NMTOOLBARW*>(L)->iItem), true);
					Result = TBDDRET_DEFAULT;
					return true;
				}
				if (Header->code == TBN_GETINFOTIPW)
				{
					auto* Info = reinterpret_cast<NMTBGETINFOTIPW*>(L);
					for (const auto& E : *State->Entries)
						if (E.Id == Info->iItem)
						{
							if (Info->cchTextMax > 0)
							{
								const auto Length = Control->Session_->HintShortCuts ? E.Tip.size() : std::min(E.ShortHintLength, E.Tip.size());
								CopyHint({ Info->pszText, static_cast<std::size_t>(Info->cchTextMax) }, std::wstring_view(E.Tip).substr(0, Length));
							}
							break;
						}
					Result = 0;
					return true;
				}
			}
			else if (Message == WM_NOTIFY)
			{
				auto* Header = reinterpret_cast<NMHDR*>(L);
				if (Header->idFrom != Control->ControlId_)
					return false;
				if (Header->code == NM_DBLCLK)
				{
					auto& StatusBar = static_cast<TStatusBar&>(*Control);
					const auto Index = reinterpret_cast<NMMOUSE*>(L)->dwItemSpec;
					State->Clicked.reset();
					if (!StatusBar.SimplePanel_ && Control->GetEnabled() && IsWindowEnabled(State->Window) && Index < StatusBar.Panels_.GetCount())
						State->Clicked = Index;
					const auto Clicked = State->Clicked;
					const TComponentRef<TWinControl> InputSource(*Control);
					const auto InputMeaning = State->InputMeaning;
					if (!TControlInputAccess::NativeDoubleClick(*Control))
					{
						Result = 0;
						return true;
					}
					if (!InputSource || State->InputMeaning != InputMeaning || State->Clicked != Clicked)
					{
						Result = 0;
						return true;
					}
					if (Clicked)
						::Dcl::Detail::ApplicationCallback(
							[&]
							{
								StatusBar.OnPanelDoubleClick_.Invoke();
							});
					Result = 0;
					return true;
				}
			}
			return false;
		}

		static bool Message(TWinControl& Control, HWND Window, UINT Message, WPARAM W, LPARAM L, LRESULT& Result, TNativeFontDelivery FontDelivery)
		{
			if (Control.Kind_ == TWinControl::TNativeKind::StatusBar)
			{
				const auto S = State(Control);
				if (Message == WM_PAINT && !W && S->WritingStatusText && S->Window == Window)
				{
					// comctl32 calls UpdateWindow during SB_SETTEXT. Return its exact damage to the pump after the write.
					TBarState::TRegionHandle Region{ CreateRectRgn(0, 0, 0, 0), DeleteObject };
					if (!Region || GetUpdateRgn(Window, Region.get(), FALSE) == ERROR)
						NativeError("Read status text damage");
					if (S->StatusTextDamage && CombineRgn(S->StatusTextDamage.get(), S->StatusTextDamage.get(), Region.get(), RGN_OR) == ERROR)
						NativeError("Merge status text damage");
					if (!ValidateRgn(Window, Region.get()))
						NativeError("Validate status text damage");
					if (!S->StatusTextDamage)
						S->StatusTextDamage = std::move(Region);
					Result = 0;
					return true;
				}
				if (DarkModeEnabled() && PaintDarkStatusBar(Window, Message, W, L, Result))
					return true;
			}
			if (Control.Kind_ == TWinControl::TNativeKind::StatusBar && Message == StatusGripMessage)
			{
				const auto S = State(Control);
				if (S->Window == Window && std::exchange(S->GripUpdatePosted, false))
					ProjectGrip(Control);
				Result = 0;
				return true;
			}
			if (Control.Kind_ == TWinControl::TNativeKind::ToolBar && Detail::TBarAccess::State(Control)->Window == Window &&
				OverflowMessage(static_cast<TToolBar&>(Control), Window, Message, W, L, Result))
				return true;
			if (Control.Kind_ == TWinControl::TNativeKind::ToolBar && (Message == WM_SETFONT || Message == WM_DPICHANGED_AFTERPARENT) &&
				Detail::TBarAccess::State(Control)->Window == Window)
			{
				auto& Bar = static_cast<TToolBar&>(Control);
				const auto Purpose = Message == WM_SETFONT ? FontDelivery.Purpose : TNativePublicationPurpose::Presentation;
				const auto Mode = Message == WM_SETFONT ? FontDelivery.Mode : TNativePresentationMode::Strict;
				const auto State = Detail::TBarAccess::State(Control);
				const bool Previous = State->Working;
				// The outer publication owns caption reconciliation. Invalidate
				// neither its generation nor its prepared rows for a nested font.
				if (Message == WM_SETFONT && Previous)
				{
					Result = TNativeFontAccess::Default(Control, Window, Message, W, L, true, FontDelivery);
					return true;
				}
				const auto NativeGeneration = Control.NativeGeneration_;
				if (Message == WM_DPICHANGED_AFTERPARENT)
					ApplyFlatPadding(Bar, Window);
				TCommandAccess::Publication(Control.GetContext(),
					[&]
					{
						const bool CaptionFont = Message == WM_SETFONT && Bar.ShowCaptions_ && !Previous;
						{
							State->Working = true;
							struct TWork
							{
								std::shared_ptr<TBarState> State;
								bool Previous;
								~TWork()
								{
									State->Working = Previous;
								}
							} Work{ State, Previous };
							if (Purpose == TNativePublicationPurpose::SourceChange)
								Retire(State, false, false);
							const auto Generation = State->Generation;
							Result = TNativeFontAccess::Default(Control, Window, Message, W, L, true, FontDelivery);
							TCallbackFailureScope::Check();
							const auto* C = State->Self.Get();
							const bool Current = C && Detail::TBarAccess::State(*C) == State && C->Handle_ == Window &&
								C->NativeGeneration_ == NativeGeneration && State->Window == Window && State->Generation == Generation;
							if (!Current && SupersededWorkingToolbar(State, Window, NativeGeneration, Generation))
								return;
							if (!NativePresentationCurrent(Current, Mode, "Bar operation was superseded."))
								return;
							if (!CaptionFont)
								Measure(Bar, Mode);
						}
						if (!Previous)
							CompleteToolbar(State, Window, Purpose, Mode);
					});
#ifdef DCL_RUNTIME_INSTRUMENTED
				const auto* Current = State->Self.Get();
				if (Message == WM_SETFONT && ToolbarFontObserver && Current && TBarAccess::State(*Current) == State && Current->Handle_ == Window &&
					Current->NativeGeneration_ == NativeGeneration && State->Window == Window)
				{
					TToolbarFontObservation Observation{};
					Observation.Window = Window;
					Observation.Requested = reinterpret_cast<HFONT>(W);
					Observation.Native = reinterpret_cast<HFONT>(DefSubclassProc(Window, WM_GETFONT, 0, 0));
					Observation.FontBytes = GetObjectW(Observation.Native, sizeof(Observation.Font), &Observation.Font);
					Observation.MaximumResult = DefSubclassProc(Window, TB_GETMAXSIZE, 0, reinterpret_cast<LPARAM>(&Observation.Maximum));
					Observation.ButtonSize = DefSubclassProc(Window, TB_GETBUTTONSIZE, 0, 0);
					ToolbarFontObserver(Observation);
				}
#endif
				return true;
			}
			if (Control.Kind_ == TWinControl::TNativeKind::StatusBar && Detail::TBarAccess::State(Control)->Window == Window &&
				(Message == WM_SIZE || Message == WM_SETFONT || Message == WM_THEMECHANGED || Message == WM_DPICHANGED_AFTERPARENT))
			{
				const auto State = Detail::TBarAccess::State(Control);
				const auto Previous = State->Working;
				State->Working = true;

				struct TWork
				{
					std::shared_ptr<TBarState> State;
					bool Previous;

					~TWork()
					{
						State->Working = Previous;
					}
				} Work{ State, Previous };

				const auto Generation = State->Generation;
				Result = TNativeFontAccess::Default(Control, Window, Message, W, L, true, FontDelivery);
				if (!Previous)
				{
					Require(State, Window, Generation);
					State->Working = false;
					Status(static_cast<TStatusBar&>(Control), TProjectionContext::Reporting,
						Message == WM_THEMECHANGED || Message == WM_DPICHANGED_AFTERPARENT);
				}
				return true;
			}
			return false;
		}

		static TNativeOwnerImageDelivery ObserveImageDelivery(TWinControl& C, HWND Window, UINT M, WPARAM W, LPARAM L)
		{
			if (M != TB_SETIMAGELIST || W != 0 || C.Kind_ != TWinControl::TNativeKind::ToolBar)
				return {};
			auto* Token = TToolbarImageDelivery::Consume(C, Window, C.NativeGeneration_, State(C), M, W, L);
			return { Token,
				+[](void* Value, TWinControl& Control, HWND H, UINT Message, WPARAM Selector, LPARAM Requested, bool Subclass)
				{
					auto* Delivery = static_cast<TToolbarImageDelivery*>(Value);
					const auto Owner = State(Control);
					return TCollectionAccess::ForwardImageDelivery(Delivery, Control, H, Message, Selector, Requested, Subclass, Owner,
						Delivery->Desired, Owner->ImageLease, TB_GETIMAGELIST, &Owner->Borrowed, false);
				} };
		}

		static std::optional<RECT> PopupAnchor(TWinControl& Control)
		{
			const auto Source = TComponentRef<TWinControl>(Control);
			const auto Handle = Control.Handle_;
			const auto Native = Source.Get()->NativeGeneration_;
			const auto Current = [&]
			{
				return Source && Source.Get()->GetHandle() == Handle && Source.Get()->NativeGeneration_ == Native;
			};
			const auto Index = SendMessageW(Handle, TB_GETHOTITEM, 0, 0);
			if (!Current())
				return {};
			if (Index < 0)
				return {};
			RECT Selection{};
			const auto Found = SendMessageW(Handle, TB_GETITEMRECT, Index, reinterpret_cast<LPARAM>(&Selection));
			if (!Current() || !Found)
				return {};
			return Selection;
		}

#include "toolbar_accessibility_access.inc"
	};

	TBarCounterCapacity TBarTestAccess::Counters(const TWinControl& C)
	{
		return TBarAccess::Counters(C);
	}

	TToolbarInstalledObservation TBarTestAccess::InstalledView(const TToolBar& C)
	{
		return TBarAccess::InstalledView(C);
	}

	void TBarTestAccess::AdvanceCountersForTesting(TWinControl& C, std::uint64_t G, std::uint64_t M, std::optional<std::uint64_t> Command)
	{
		TBarAccess::AdvanceCountersForTesting(C, G, M, Command);
	}
#ifdef DCL_RUNTIME_INSTRUMENTED
	void TBarTestAccess::Fail(TBarFault Fault)
	{
		FailAfter(Fault, 0);
	}

	void TBarTestAccess::FailAfter(TBarFault Fault, unsigned SuccessfulCalls)
	{
		ImageFault = Fault == TBarFault::ImageCreate ? TImageFault::Create : Fault == TBarFault::ImageAdd ? TImageFault::Add : TImageFault::None;
		ImageFaultRemaining = SuccessfulCalls;
		BarFault = ImageFault == TImageFault::None ? Fault : TBarFault::None;
		BarFaultRemaining = SuccessfulCalls;
	}
#endif
	TBarCounts TBarTestAccess::Counts()
	{
		return { ImageHandlesCreated.load(), ImageHandlesDestroyed.load(), ImageDetaches.load(), StatusIconsCreated.load(),
			StatusIconsDestroyed.load() };
	}

	TStatusViewObservation TBarTestAccess::View(const TStatusBar& Bar)
	{
		return TBarAccess::Observe(Bar);
	}

	void TBarTestAccess::BeforeImageDestroy(void (*Callback)(HIMAGELIST))
	{
		ImageHandleDestroyHook = Callback;
	}

	std::exception_ptr TBarTestAccess::TakeRetrievedFailure() noexcept
	{
		return std::exchange(NativeOwnerRetrieveFailure, {});
	}

	void TBarTestAccess::Retrieved(void (*Callback)(HWND, UINT))
	{
		NativeOwnerRetrieveHook = Callback;
	}
#ifdef DCL_RUNTIME_INSTRUMENTED
	TDpi TBarTestAccess::InstallStaleStatus(TStatusBar& Bar, TDpi Dpi)
	{
		auto Plan = TBarAccess::PrepareStatusProjection(Bar, Bar.GetPanels(), TBarAccess::TStatusUpdate::RefreshIcons);
		Plan.View->Dpi = Dpi;
		TBarAccess::ProjectStatus(Bar, Plan, TProjectionContext::Throwing);
		return TBarAccess::State(Bar)->StatusApplied->Dpi;
	}

	TToolbarFontObserver TBarTestAccess::ObserveFonts(TToolbarFontObserver Observer)
	{
		return std::exchange(ToolbarFontObserver, Observer);
	}
#endif
	TToolbarNativeStateObservation TBarTestAccess::NativeState(HWND Window) noexcept
	{
		return TBarAccess::NativeState(Window);
	}
}

namespace Detail
{
	TStatusAccessibleRead TStatusAccessibilityAccess::Capture(TStatusBar& Bar)
	{
		Bar.GetContext().CheckThread();
		return TBarAccess::AccessibleRead(Bar);
	}

	TPixelBounds TStatusAccessibilityAccess::PanelRect(const TStatusAccessibleRead& Read, std::size_t Index)
	{
		return TBarAccess::AccessiblePanelRect(Read, Index);
	}

	bool TStatusAccessibilityAccess::Current(const TStatusAccessibleRead& Read)
	{
		return TBarAccess::AccessibleCurrent(Read);
	}

	LRESULT TStatusAccessibilityAccess::Query(const TStatusAccessibleRead& Read, UINT Message, WPARAM W, LPARAM L)
	{
		if (!Current(Read))
			throw std::out_of_range("The accessible status view is unavailable.");
		TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
		const auto Result = CallbackSendMessage(Read.Window, Message, W, L);
		if (!Current(Read))
			throw std::out_of_range("The accessible status view was superseded.");
		return Result;
	}
}

namespace Detail
{
	TToolbarAccessibleRead TToolbarAccessibilityAccess::Capture(TToolBar& Bar)
	{
		Bar.GetContext().CheckThread();
		return TBarAccess::ToolbarRead(Bar);
	}

	bool TToolbarAccessibilityAccess::Current(const TToolbarAccessibleRead& R)
	{
		return TBarAccess::ToolbarCurrent(R);
	}

	TToolbarAccessibleItem TToolbarAccessibilityAccess::Item(const TToolbarAccessibleRead& R, std::size_t I)
	{
		return TBarAccess::ToolbarItem(R, I);
	}

	TPixelBounds TToolbarAccessibilityAccess::Bounds(const TToolbarAccessibleRead& R, std::size_t I)
	{
		return TBarAccess::ToolbarBounds(R, I);
	}

	std::optional<std::size_t> TToolbarAccessibilityAccess::Hot(const TToolbarAccessibleRead& R)
	{
		return TBarAccess::ToolbarHot(R);
	}

	std::optional<std::size_t> TToolbarAccessibilityAccess::Hit(const TToolbarAccessibleRead& R, TPixelPoint P)
	{
		return TBarAccess::ToolbarHit(R, P);
	}

	void TToolbarAccessibilityAccess::Execute(TToolBar& B, TToolBarButton& I, TAccessibleOperation O)
	{
		TBarAccess::ExecuteToolbar(B, I, O);
	}
}

bool TStatusBar::NativeQuery(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	switch (Message)
	{
		case SB_ISSIMPLE:
		case SB_GETPARTS:
		case SB_GETBORDERS:
		case SB_GETRECT:
		case SB_GETICON:
		case SB_GETTEXTLENGTHA:
		case SB_GETTEXTLENGTHW:
		case SB_GETTEXTA:
		case SB_GETTEXTW:
			Result = DefSubclassProc(Window, Message, WParam, LParam);
			return true;
	}
	return false;
}
