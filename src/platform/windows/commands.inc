// Command components and their Runtime native form projections.
namespace Detail
{
	void BeginMenuHelp(TForm& Form);
	void EndMenuHelp(TForm& Form);
	void SelectMenuHelp(TNativeSession& Session, std::wstring_view Text);

	void ReportCommandProjectionFailure(
		const std::shared_ptr<TNativeSession>& Session, std::exception_ptr Error, TProjectionContext Context, TDeferredFailureSource Source) noexcept
	{
		if (Context != TProjectionContext::Reporting || !Session)
			return;
		// A nested boundary can consume the live caller's application-error slot.
		if (TProjectionFailureScope::WasReported() && !TApplicationFailureScope::CurrentError())
			return;
		TProjectionFailureScope::Reported();
		Session->ReportDeferred(std::move(Error), TProjectionFailureScope::CurrentSource(Source));
	}

	thread_local TCommandCounts CommandCounts{};
	thread_local TNativeCommandDrain NativeCommandDrain;
#ifdef DCL_RUNTIME_INSTRUMENTED
	thread_local TCommandTestAccess::TMenuPresentationCounts MenuPresentationCounts{};
	thread_local TCommandTestAccess::TMenuStructureWorkCounts MenuStructureCounts{};
#define DCL_MENU_STRUCTURE_COUNT(Field) (++MenuStructureCounts.Field)
	thread_local TCommandTestAccess::TMenuLifetimeObserver MenuLifetimeObserver = nullptr;

	void ObserveMenuLifetime(const char* Event, HMENU Menu, HMENU Parent, const void* Owner) noexcept
	{
		if (MenuLifetimeObserver)
			MenuLifetimeObserver({ Event, Menu, Parent, Owner });
	}

#define DCL_MENU_LIFETIME(...) ObserveMenuLifetime(__VA_ARGS__)

#define DCL_MENU_PRESENT_COUNT(Field) (++MenuPresentationCounts.Field)
#else
#define DCL_MENU_LIFETIME(...) ((void)0)
#define DCL_MENU_PRESENT_COUNT(Field) ((void)0)
#define DCL_MENU_STRUCTURE_COUNT(Field) ((void)0)
#endif
	thread_local TCommandFault CommandFault = TCommandFault::None;
	thread_local unsigned CommandFaultAfter = 0;

	void CommandCall(TCommandFault Fault)
	{
		if (CommandFault != Fault)
		{
			return;
		}
		if (CommandFaultAfter)
		{
			--CommandFaultAfter;
			return;
		}
		CommandFault = TCommandFault::None;
		SetLastError(ERROR_NOT_ENOUGH_MEMORY);
		NativeError("Injected command projection failure");
	}

#include "menu_annotations.inc"

	struct TAccelerators
	{
		HACCEL Handle = nullptr;
		std::vector<ACCEL> Entries = std::vector<ACCEL>(0);

		~TAccelerators() noexcept
		{
			if (Handle)
			{
				if (!DestroyAcceleratorTable(Handle))
				{
					FatalNativeCleanup();
				}
				++CommandCounts.TablesDestroyed;
			}
		}
	};

	struct TMenuFrameBasis
	{
		HWND Window, Parent;
		LONG_PTR Style, Extended;
		int Width, Height;
		LOGFONTW MenuFont;
		TNativeThemeEnvironment Theme;

		static TMenuFrameBasis Read(HWND Window)
		{
			RECT Client{};
			if (!GetClientRect(Window, &Client))
				NativeError("Menu presentation client basis");
			NONCLIENTMETRICSW Metrics{};
			Metrics.cbSize = sizeof(Metrics);
			if (!SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(Metrics), &Metrics, 0))
				NativeError("Menu presentation font basis");
			return { Window, GetParent(Window), GetWindowLongPtrW(Window, GWL_STYLE), GetWindowLongPtrW(Window, GWL_EXSTYLE),
				Client.right - Client.left, Client.bottom - Client.top, Metrics.lfMenuFont, ReadNativeThemeEnvironment() };
		}

		bool operator==(const TMenuFrameBasis& Other) const noexcept
		{
			return Window == Other.Window && Parent == Other.Parent && Style == Other.Style && Extended == Other.Extended && Width == Other.Width &&
				Height == Other.Height && Theme == Other.Theme && std::memcmp(&MenuFont, &Other.MenuFont, sizeof(MenuFont)) == 0;
		}
	};

	struct TMenuNativeRow
	{
		std::wstring Caption;
		UINT State;
		UINT Type;
	};

	struct TMenuNativeMember
	{
		TComponentRef<TMenuItem> Item;
		TMenuItemKind Kind;
		std::uint16_t Id;
		HMENU Submenu;
		UINT SeparatorType = MFT_SEPARATOR;
	};

	struct TMenuNativeBranch
	{
		TComponentRef<TComponent> Source;
		HMENU Handle, Parent;
		std::vector<TMenuNativeMember> Members;
	};

	static void ApplyMenuDefault(const TMenuNativeBranch& Branch)
	{
		const auto Item = std::ranges::find_if(Branch.Members,
			[](const auto& Member)
			{
				return Member.Item && Member.Item.Get()->GetDefault();
			});
		const UINT Position = Item == Branch.Members.end() ? UINT(-1) : static_cast<UINT>(Item - Branch.Members.begin());
		if (Position == UINT(-1) && GetMenuDefaultItem(Branch.Handle, TRUE, GMDI_USEDISABLED) == UINT(-1))
			return;
		if (!SetMenuDefaultItem(Branch.Handle, Position, TRUE))
			NativeError("SetMenuDefaultItem");
	}

	// Native parents own attached submenus. A detached subtree keeps its own owner
	// until it is attached elsewhere or destroyed after annotation retirement.
	class TNativeMenuStorage
	{
		HMENU Handle_;
		const void* AnnotationOwner_;
		std::vector<std::unique_ptr<TNativeMenuStorage>> Children_;

		void ForgetDestroyed() noexcept
		{
			if (Handle_)
			{
				Handle_ = nullptr;
				++CommandCounts.MenusDestroyed;
			}
			for (auto& Child : Children_)
				Child->ForgetDestroyed();
			Children_.clear();
		}

	public:
		TNativeMenuStorage(bool Main, const void* AnnotationOwner)
			: AnnotationOwner_(AnnotationOwner)
		{
			CommandCall(TCommandFault::MenuCreate);
			Handle_ = Main ? CreateMenu() : CreatePopupMenu();
			if (!Handle_)
				NativeError("Create menu");
			MENUINFO Style{ sizeof(Style) };
			Style.fMask = MIM_STYLE;
			Style.dwStyle = MNS_CHECKORBMP;
			if (!SetMenuInfo(Handle_, &Style))
			{
				const auto Error = GetLastError();
				DestroyMenu(Handle_);
				throw std::system_error(Error, std::system_category(), "SetMenuInfo");
			}
			++CommandCounts.MenusCreated;
			DCL_MENU_LIFETIME("create", Handle_, nullptr, AnnotationOwner_);
		}

		~TNativeMenuStorage() noexcept
		{
			Reset();
		}

		TNativeMenuStorage(const TNativeMenuStorage&) = delete;
		TNativeMenuStorage& operator=(const TNativeMenuStorage&) = delete;

		HMENU Handle() const noexcept
		{
			return Handle_;
		}

		void ReserveChildren(std::size_t Additional)
		{
			ReserveAppendCapacity(Children_, Additional);
		}

		void Attach(std::unique_ptr<TNativeMenuStorage> Child) noexcept
		{
			Children_.push_back(std::move(Child));
			DCL_MENU_LIFETIME("attach-child", Children_.back()->Handle(), Handle_, AnnotationOwner_);
		}

		std::unique_ptr<TNativeMenuStorage> Detach(HMENU Child) noexcept
		{
			const auto At = std::find_if(Children_.begin(), Children_.end(),
				[&](const auto& Entry)
				{
					return Entry->Handle() == Child;
				});
			if (At == Children_.end())
				std::terminate();
			auto Result = std::move(*At);
			Children_.erase(At);
			DCL_MENU_LIFETIME("detach-child", Child, Handle_, AnnotationOwner_);
			return Result;
		}

		TNativeMenuStorage* Find(HMENU Value) noexcept
		{
			if (Handle_ == Value)
				return this;
			for (auto& Child : Children_)
				if (auto* Result = Child->Find(Value))
					return Result;
			return nullptr;
		}

		void SetAnnotationOwner(const void* Value) noexcept
		{
			if (AnnotationOwner_ == Value)
				return;
			AnnotationOwner_ = Value;
			DCL_MENU_LIFETIME("annotation-owner", Handle_, nullptr, AnnotationOwner_);
			for (auto& Child : Children_)
				Child->SetAnnotationOwner(Value);
		}

		void WindowDestroyed() noexcept
		{
			DCL_MENU_LIFETIME("window-destroyed", Handle_, nullptr, AnnotationOwner_);
			ForgetDestroyed();
		}

		void Reset() noexcept
		{
			if (!Handle_)
				return;
			DCL_MENU_LIFETIME("destroy-before", Handle_, nullptr, AnnotationOwner_);
			if (!DestroyMenu(Handle_))
				FatalNativeCleanup();
			DCL_MENU_LIFETIME("destroy-after", Handle_, nullptr, AnnotationOwner_);
			ForgetDestroyed();
		}
	};

	struct TNativeMenu
	{
		std::unique_ptr<TNativeMenuStorage> Root;
		std::vector<std::shared_ptr<const TMenuImage>> Images;
		TMenuAnnotations Annotations;
		std::vector<TMenuNativeRow> Rows;
		std::vector<TMenuNativeBranch> Branches;
		std::optional<TDpi> Dpi;
		std::optional<TMenuFrameBasis> Basis;

		HMENU Handle() const noexcept
		{
			return Root ? Root->Handle() : nullptr;
		}

		bool ImagesCurrent() const noexcept
		{
			return std::all_of(Images.begin(), Images.end(),
				[](const auto& Image)
				{
					return !Image || Image->Current();
				});
		}

		void WindowDestroyed() noexcept
		{
			if (!Annotations.Empty())
				FatalNativeCleanup();
			if (Root)
				Root->WindowDestroyed();
		}

		~TNativeMenu() noexcept
		{
			Annotations.Clear();
			// Native rows must release their bitmap references before the image leases.
			Root.reset();
		}
	};

	struct TMenuInputIdentity
	{
	};

	struct TMenuInputChange
	{
		TComponentRef<TMenuItem> Item;
		std::shared_ptr<const TMenuInputIdentity> Before, After;

		explicit TMenuInputChange(TMenuItem& Value)
			: Item(Value)
			, Before(Value.InputMeaning_)
			, After(std::make_shared<TMenuInputIdentity>())
		{
		}

		bool Current() const noexcept
		{
			return Item && Item.Get()->InputMeaning_ == Before;
		}

		void Publish() const noexcept
		{
			Item.Get()->InputMeaning_ = After;
		}
	};

	struct TMenuEntry
	{
		std::uint16_t Id;
		TComponentRef<TMenuItem> Item;
		TComponentRef<TAction> Action;
		HMENU Parent;
		UINT Position;
		std::size_t AnnotationSlot;
		std::shared_ptr<const TMenuInputIdentity> Lifetime;
	};

	struct TMenuPresentationIdentity
	{
		std::uint16_t Id;
		TComponentRef<TMenuItem> Item;
		TComponentRef<TAction> Action;
		std::shared_ptr<const TMenuInputIdentity> Lifetime;
	};

	struct TMenuActionRetirement
	{
		TComponentId Action;
		std::wstring Caption;
		bool Checked;
	};
	struct TMenuStructureWork;

	struct TMenuState : TNativeCommandIdentityOwner
	{
		TComponentRef<TImageList> Images;
		TComponentRef<TComponent> Source;
		TComponentRef<TForm> Form;
		std::shared_ptr<TNativeSession> Session;
		std::shared_ptr<const TPopupConsumers> Consumers;
		std::uint64_t Meaning = 1;
		std::shared_ptr<TNativeMenu> Native;
		std::vector<TMenuEntry> Entries = std::vector<TMenuEntry>(0);
		bool Dirty = true, StateDirty = true, Failed = false, Unavailable = false;
		std::weak_ptr<TMenuStructureWork> ContentPending;
		bool StructureRecovery = false;
		std::uint64_t StructureRecoveryTurn = 0;

		explicit TMenuState(TComponent& Value)
			: Source(Value)
		{
		}

		bool IdentityCurrent(const TComponent&, const TComponent&, const void*) const noexcept override;
	};

	struct TIssuedMenuCommand
	{
		TMenuEntry Entry;
		std::weak_ptr<TMenuState> Menu;
		TComponentRef<TActionList> List;
		TActionId ActionId;
	};

	struct TTranslatedCommand
	{
		TActionId Id;
		std::uint64_t Epoch, Context;
		HWND Window;
		bool Delivered = false;
		std::shared_ptr<TAccelerators> Table;
		const TMenuCommandRequest* Menu;
	};

	using TNativeCommandReservation = std::shared_ptr<TNativeCommandIds::TReservation>;

	struct TMenuStructureWork
	{
		virtual ~TMenuStructureWork() = default;
		virtual bool Run() = 0;
		virtual bool Current() const noexcept = 0;
		virtual void RetireShared() noexcept = 0;
		virtual void Retire() noexcept = 0;
	};

	struct TFormCommands
	{
		bool RecoveryAllowed = true;
		std::uint64_t RecoveryTurn = 0;
		std::weak_ptr<TNativeSession> Session;
		TComponentRef<TForm> Form;
		TComponentRef<TActionList> Actions;
		std::shared_ptr<TMenuState> Main;
		std::shared_ptr<TAccelerators> Accelerators;
		std::vector<std::weak_ptr<TMenuState>> Popups = std::vector<std::weak_ptr<TMenuState>>(0);
		std::vector<TIssuedMenuCommand> Issued = std::vector<TIssuedMenuCommand>(0);
		TTranslatedCommand* Translating = nullptr;
		HWND Window = nullptr;
		std::uint64_t Epoch = 1;
		std::uint64_t CommandContext = 1;
		std::uint64_t Revision = 1;
		TNativeCommandIds Ids{ this, NativeCommandDrain.Sequence() };
		bool RetiringInput = false, InputRetired = false;
		bool Pending = true, AcceleratorsDirty = true, WakeQueued = false, Working = false, Failed = false;
		bool GlobalExecuteAvailable = false;
		bool Tracking = false, PreparingPopup = false;
		unsigned PopupWorkDepth = 0;
		bool NativeMenuLoop = false;
		HMENU ActiveMenu = nullptr;
		std::optional<TNativeCommandDrain::TNativeLoop> NativeLoopDrain;
		std::weak_ptr<TMenuStructureWork> StructurePending;
		std::shared_ptr<TNativeMenu> TrackingMenu;
		std::weak_ptr<TPopupTrackParticipant> PopupTrack;
	};

	bool MenuPopupActive(const std::shared_ptr<TFormCommands>& Commands)
	{
		return Commands && (Commands->PopupWorkDepth || Commands->NativeMenuLoop);
	}

	struct TNativePopupScope
	{
		std::shared_ptr<TFormCommands> State;

		explicit TNativePopupScope(std::shared_ptr<TFormCommands> Value)
			: State(std::move(Value))
		{
			++State->PopupWorkDepth;
		}

		~TNativePopupScope()
		{
			--State->PopupWorkDepth;
		}
	};

	void NotifyPopupTrack(const std::shared_ptr<TFormCommands>& C, bool Enter)
	{
		if (const auto Owner = C->PopupTrack.lock())
			Owner->MenuLoop(C, Enter);
	}

	void CheckPreparedViews(const TPreparedCommandInvalidation&);
	bool PreparedViewsCurrent(const TPreparedCommandInvalidation&);

	struct TPreparedCommandInvalidation
	{
		// A module publishes one logical write to independent form projections.
		std::vector<TPreparedCommandInvalidation> Roots;
		std::shared_ptr<TAccelerators> PreparedTable;
		std::shared_ptr<TFormCommands> State;
		std::shared_ptr<TMenuStructureWork> Structure;
		TComponentRef<TAction> ChangedAction;
		std::vector<TComponentRef<TAction>> UncheckedActions;
		std::vector<TComponentRef<TAction>> DepartingActions;
		std::vector<TMenuInputChange> MenuInput;
		TComponentRef<TControl> LocalOwner;
		TCommandViewSnapshot CompoundViews, SingleViews;
		std::uint64_t Revision = 0, Epoch = 0;
		bool Meaning = false, InputMeaning = false, BindingMeaning = false, FormAvailable = false, Cleanup = false;
		TComponentRef<TActionList> DesignActions;
		std::vector<TCommandViewClaim> Claims;
		std::shared_ptr<const TPopupConsumers> PopupConsumers;
		std::shared_ptr<TMenuState> Menu;
		std::uint64_t MenuMeaning = 0;

		bool Affects(const TCommandViewConsumer& View) const
		{
			const auto* Control = View.CommandControl();
			if (!Control)
				return false;
			if (LocalOwner.GetIdentity())
				return LocalOwner.GetIdentity() == Control->GetIdentity();
			if (!DepartingActions.empty())
				return std::any_of(DepartingActions.begin(), DepartingActions.end(),
					[&](const auto& A)
					{
						return View.UsesAction(A.GetIdentity());
					});
			const auto Identity = ChangedAction.GetIdentity();
			return !Identity || View.UsesAction(Identity) ||
				std::ranges::any_of(UncheckedActions,
					[&](const auto& Ref)
					{
						return View.UsesAction(Ref.GetIdentity());
					});
		}

		bool IsCurrent() const
		{
			return std::ranges::all_of(Roots, &TPreparedCommandInvalidation::IsCurrent) &&
				(!State || (static_cast<bool>(State->Form) == FormAvailable && State->Revision == Revision && State->Epoch == Epoch)) &&
				(!Menu || (Menu->Source && Menu->Meaning == MenuMeaning)) &&
				std::all_of(MenuInput.begin(), MenuInput.end(),
					[](const auto& Change)
					{
						return Change.Current();
					}) &&
				PreparedViewsCurrent(*this);
		}

		void CheckCurrent() const
		{
			for (const auto& Root : Roots)
				Root.CheckCurrent();
			if (State && (static_cast<bool>(State->Form) != FormAvailable || State->Revision != Revision || State->Epoch != Epoch))
				throw std::logic_error("Command mutation preparation was superseded.");
			if (Menu && (!Menu->Source || Menu->Meaning != MenuMeaning))
				throw std::logic_error("Menu mutation preparation was superseded.");
			if (!std::all_of(MenuInput.begin(), MenuInput.end(),
					[](const auto& Change)
					{
						return Change.Current();
					}))
				throw std::logic_error("Menu input preparation was superseded.");
			CheckPreparedViews(*this);
		}
	};
	struct TCommandCompletion;
	thread_local TCommandCompletion* ActiveCommandCompletion = nullptr;

	struct TCommandCompletion
	{
		struct TEntry
		{
			TPreparedCommandInvalidation Plan;
			std::uint64_t CompletedRevision = 0;
		};

		const void* Context;
		TCommandCompletion* Previous = ActiveCommandCompletion;
		std::vector<TEntry> Pending;
		std::size_t Next = 0;
		bool Failed = false, SharedFailure = false;

		explicit TCommandCompletion(const void* Value)
			: Context(Value)
		{
			ActiveCommandCompletion = this;
		}

		~TCommandCompletion()
		{
			ActiveCommandCompletion = Previous;
		}

		void Add(const TPreparedCommandInvalidation& Plan)
		{
			for (std::size_t I = Next; I < Pending.size(); ++I)
				if (!Plan.Structure && !Pending[I].Plan.Structure && Pending[I].Plan.State == Plan.State &&
					Pending[I].Plan.DesignActions.GetIdentity() == Plan.DesignActions.GetIdentity())
				{
					const bool Meaning = Pending[I].Plan.Meaning || Plan.Meaning;
					const bool InputMeaning = Pending[I].Plan.InputMeaning || Plan.InputMeaning;
					const bool BindingMeaning = Pending[I].Plan.BindingMeaning || Plan.BindingMeaning;
					Pending[I].Plan = Plan;
					Pending[I].Plan.Meaning = Meaning;
					Pending[I].Plan.InputMeaning = InputMeaning;
					Pending[I].Plan.BindingMeaning = BindingMeaning;
					return;
				}
			if (Plan.Structure)
				for (std::size_t I = Next; I < Pending.size(); ++I)
				{
					const auto& Waiting = Pending[I].Plan;
					if (!Waiting.Structure && Waiting.State && Waiting.State->StructurePending.lock() == Plan.Structure)
					{
						Pending.insert(Pending.begin() + I, { Plan });
						return;
					}
				}
			Pending.push_back({ Plan });
		}
	};

	void RetireCommandViews(const TPreparedCommandInvalidation&) noexcept;
	void RetireCommandViews(const std::shared_ptr<TFormCommands>&) noexcept;
	void ProjectPreparedButtons(const TPreparedCommandInvalidation&) noexcept;

	void RefreshCommandViews(TComponent& Source) noexcept
	{
		if (auto Session = ExistingSession(Source.GetContext()))
			for (std::size_t I = 0, Count = Session->SingleCommandViews.size(); I < Count && I < Session->SingleCommandViews.size(); ++I)
				if (auto View = Session->SingleCommandViews[I].lock())
					View->SourceChanged(Source);
	}

	void PrepareCommandInvalidation(TPreparedCommandInvalidation&, TCommandViewStage);
	void PrepareCommandRetirement(const TPreparedCommandInvalidation&, TCommandViewStage);
	void InvalidateCommandViews(const TPreparedCommandInvalidation&, TCommandViewStage) noexcept;
	void ValidateCommandActions(const std::shared_ptr<TFormCommands>&, TActionList*, TCommandViewStage);
	void ProjectCommandViews(const std::shared_ptr<TFormCommands>&, TCommandViewStage);

	struct TCommandStamp
	{
		std::shared_ptr<TFormCommands> State;
		std::uint64_t Epoch, Revision, Context;
		HWND Window;
		std::shared_ptr<TAccelerators> Table;
		TComponentRef<TActionList> Actions;
	};

	struct TMenuCommandRequest
	{
		std::shared_ptr<TFormCommands> Commands;
		std::shared_ptr<TFormEndpoint> Physical;
		HWND Window = nullptr, PhysicalWindow = nullptr;
		std::uint64_t Context = 0, Native = 0, Input = 0;
		std::optional<TIssuedMenuCommand> Issued;
		std::shared_ptr<const TMenuInputIdentity> Meaning;
	};

	struct TMenuMessageFrame
	{
		TNativeSession& Session;
		const TMenuCommandRequest* Previous;
		const MSG* PreviousMessage;

		TMenuMessageFrame(TNativeSession& S, const TMenuCommandRequest& Request, const MSG& Message)
			: Session(S)
			, Previous(S.PendingMenuCommand)
			, PreviousMessage(S.PendingMenuMessage)
		{
			S.PendingMenuCommand = &Request;
			S.PendingMenuMessage = &Message;
		}

		~TMenuMessageFrame()
		{
			Session.PendingMenuCommand = Previous;
			Session.PendingMenuMessage = PreviousMessage;
		}
	};

	struct TQueuedShortcut
	{
		TCommandStamp Stamp;
		TComponentRef<TAction> Action;
		std::optional<TMenuCommandRequest> Menu;
	};
	enum class TCommandUpdateOrigin
	{
		StateChange,
		Recovery
	};

	struct TCommandAccess
	{
		static std::shared_ptr<TCommandViewConsumer> Consumer(const TWinControl& C)
		{
			if (const auto& Owner = TNativeControlOwnerAccess::State(C))
				return Owner;
			const auto Widget = TWidgetAccess::State(C);
			return Widget && Widget->ButtonSource ? Widget : nullptr;
		}

		static std::shared_ptr<TNativeCommandIdentityOwner> IdentityOwner(TComponent& Root)
		{
			if (Root.GetClassIdentity().IsA(TWinControl::StaticIdentity()))
			{
				const auto& Owner = TNativeControlOwnerAccess::State(static_cast<TWinControl&>(Root));
				return Owner ? Owner->IdentityOwner() : nullptr;
			}
			return MenuState(Root);
		}

		static TNativeCommandReservation ReserveIds(const std::shared_ptr<TFormCommands>& C)
		{
			return std::make_shared<TNativeCommandIds::TReservation>(C->Ids);
		}

		static std::uint64_t EpochTail(const std::shared_ptr<TFormCommands>& C)
		{
			const auto Session = C->Session.lock();
			return TNativeCommandIds::Count + 2 + (Session ? Session->NativeOwners.size() + Session->ContextMenus.size() : 0);
		}

		static void ReserveEpoch(const std::shared_ptr<TFormCommands>& C, unsigned Count = 1, bool Cleanup = false)
		{
			if (!C || C->RetiringInput)
				return;
			const auto Tail = Cleanup ? 0 : EpochTail(C);
			if (Tail > UINT64_MAX - Count || C->Epoch > UINT64_MAX - Count - Tail)
				throw std::overflow_error("Command input epoch exhausted.");
		}

		static bool CanAdvanceRevision(const std::shared_ptr<TFormCommands>& Commands, unsigned Count = 1, bool Cleanup = false) noexcept
		{
			if (!Commands)
				return true;
			// The attached main menu and ActionList each need one terminal invalidation.
			constexpr std::uint64_t DisposalTail = 2;
			const auto Needed = static_cast<std::uint64_t>(Count) + (Cleanup ? 0 : DisposalTail);
			return Commands->Revision <= UINT64_MAX - Needed;
		}

		static void ReserveRevision(const std::shared_ptr<TFormCommands>& Commands, unsigned Count = 1, bool Cleanup = false)
		{
			if (!CanAdvanceRevision(Commands, Count, Cleanup))
				throw std::overflow_error("Command generation exhausted.");
		}

		static unsigned InvalidationAdvances(const std::shared_ptr<TFormCommands>& Commands)
		{
			return Commands && !Commands->StructurePending.expired() ? 2u : 1u;
		}

		struct TInputRetirement
		{
			std::shared_ptr<TFormCommands> Commands;
			bool Outer = false;

			TInputRetirement(std::shared_ptr<TFormCommands> C, bool Enabled = true, bool Cleanup = false, bool Advance = true)
				: Commands(std::move(C))
			{
				if (!Commands || !Enabled || Commands->RetiringInput)
					return;
				if (Advance)
					ReserveEpoch(Commands, 1, Cleanup);
				Outer = true;
				Commands->RetiringInput = true;
				if (Advance)
				{
					++Commands->Epoch;
					Commands->InputRetired = true;
				}
			}

			~TInputRetirement()
			{
				if (Outer)
					Commands->RetiringInput = false;
			}
		};

		static void ReleaseIdentityTree(const std::shared_ptr<TFormCommands>& C, TComponent& Item) noexcept
		{
			for (std::size_t I = 0; I < Item.GetComponentCount(); ++I)
				ReleaseIdentityTree(C, Item.GetComponent(I));
			C->Ids.Release(Item.GetIdentity());
		}
		struct TFormBinding;
		static void ValidateFormActions(TForm&, TComponentRef<TActionList>);
		static void ValidateFormMenu(TForm&, TComponentRef<TMainMenu>);
		static void SetFormActions(TForm&, TComponentRef<TActionList>);
		static void SetFormMenu(TForm&, TComponentRef<TMainMenu>);
		static std::unique_ptr<TPreparedPropertyWrite> PrepareFormActions(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		static std::unique_ptr<TPreparedPropertyWrite> PrepareFormMenu(TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		static std::unique_ptr<TPreparedPropertyWrite> PrepareListImages(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		struct TMenuWrite;
		static bool CompleteMenuRefresh(const std::shared_ptr<TFormCommands>&) noexcept;
		static void RecoverMenuStructure(const std::shared_ptr<TFormCommands>&) noexcept;
		static void ValidateMenuLocal(TMenuItem&, TMenuItemKind, std::wstring_view, bool, bool);
		static void ValidateMenuAction(TMenuItem&, TComponentRef<TAction>);

		static void PublishMenuLocal(TMenuItem& Item, TMenuItemKind Kind, std::wstring& Caption, bool Enabled, bool Checked, bool Visible) noexcept
		{
			Item.Kind_ = Kind;
			Item.Caption_.swap(Caption);
			Item.Enabled_ = Enabled;
			Item.Checked_ = Checked;
			Item.Visible_ = Visible;
		}

		static void SetMenuLocal(TMenuItem&, TMenuItemKind, std::wstring_view, bool, bool, bool, bool, std::int64_t);

		static void PublishMenuAction(TMenuItem& Item, TComponentRef<TAction> Action) noexcept
		{
			Item.Action_ = Action;
			Item.RetiredAction_.reset();
		}

		static std::unique_ptr<TPreparedPropertyWrite> PrepareMenuWrite(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		static std::unique_ptr<TPreparedPropertyWrite> PrepareMenuActionWrite(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		enum class TActionProperty
		{
			Caption,
			Hint,
			Enabled,
			Checked,
			ImageIndex,
			Shortcut
		};

		static void CheckActionGroup(std::int64_t Group)
		{
			if (Group < INT_MIN || Group > INT_MAX)
				throw std::out_of_range("Action group index is outside the integer range.");
		}
		struct TActionWrite;
		static void SetActionCheck(TAction&, bool, std::int64_t);
		static std::unique_ptr<TPreparedPropertyWrite> PrepareActionCheck(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		struct TListImagesWrite;
		static void SetListImages(TActionList&, TComponentRef<TImageList>);
		template<TActionProperty Kind>
		static std::unique_ptr<TPreparedPropertyWrite> PrepareActionWrite(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);

		static void PublishActionText(TAction& A, bool Hint, std::wstring& Value) noexcept
		{
			(Hint ? A.Hint_ : A.Caption_).swap(Value);
		}

		static void PublishActionScalar(TAction& A, TActionProperty Kind, std::int64_t Value) noexcept
		{
			switch (Kind)
			{
				case TActionProperty::Enabled:
					A.Enabled_ = Value != 0;
					break;
				case TActionProperty::Checked:
					A.Checked_ = Value != 0;
					break;
				case TActionProperty::ImageIndex:
					A.ImageIndex_ = static_cast<int>(Value);
					break;
				default:
					std::terminate();
			}
		}

		static void PublishActionShortcut(TAction& A, std::optional<TShortcut> Value) noexcept
		{
			A.Shortcut_ = Value;
		}

		static void Advance(std::uint64_t& Value)
		{
			if (Value == UINT64_MAX)
			{
				throw std::overflow_error("Command generation exhausted.");
			}
			++Value;
		}

		static void Runtime(TComponent& Value)
		{
			if (Value.GetMode() != TCreationMode::Runtime)
			{
				throw std::invalid_argument("Command components require Runtime construction.");
			}
		}

		static void Text(std::wstring_view Value, bool Caption)
		{
			TControl::ValidateCaption(Value);
			if (Caption && Value.find_first_of(L"\r\n\t") != Value.npos)
			{
				throw std::invalid_argument("Command text exceeds its presentation range.");
			}
		}

		static void Shortcut(const std::optional<TShortcut>& Value)
		{
			if (!Value)
			{
				return;
			}
			const auto& S = *Value;
			if (KeyName(S.Key).empty() ||
				((!S.Control && !S.Shift && !S.Alt) && (S.Key == VK_RETURN || S.Key == VK_ESCAPE || S.Key == VK_TAB || S.Key == VK_F10)) ||
				(S.Key == VK_F4 && S.Alt))
			{
				throw std::invalid_argument("Invalid or reserved action shortcut.");
			}
		}

		// Shortcut keys and their display names are one fixed table, so menu text does
		// not depend on the active keyboard layout. Keys without a name are rejected.
		static std::wstring KeyName(std::uint16_t Key)
		{
			if ((Key >= '0' && Key <= '9') || (Key >= 'A' && Key <= 'Z'))
			{
				return std::wstring(1, static_cast<wchar_t>(Key));
			}
			if (Key >= VK_F1 && Key <= VK_F24)
			{
				return L"F" + std::to_wstring(Key - VK_F1 + 1);
			}
			if (Key >= VK_NUMPAD0 && Key <= VK_NUMPAD9)
			{
				return L"Num " + std::to_wstring(Key - VK_NUMPAD0);
			}
			switch (Key)
			{
				case VK_BACK:
					return L"Backspace";
				case VK_TAB:
					return L"Tab";
				case VK_RETURN:
					return L"Enter";
				case VK_ESCAPE:
					return L"Esc";
				case VK_SPACE:
					return L"Space";
				case VK_PRIOR:
					return L"PgUp";
				case VK_NEXT:
					return L"PgDn";
				case VK_END:
					return L"End";
				case VK_HOME:
					return L"Home";
				case VK_LEFT:
					return L"Left";
				case VK_UP:
					return L"Up";
				case VK_RIGHT:
					return L"Right";
				case VK_DOWN:
					return L"Down";
				case VK_INSERT:
					return L"Ins";
				case VK_DELETE:
					return L"Del";
				case VK_MULTIPLY:
					return L"Num *";
				case VK_ADD:
					return L"Num +";
				case VK_SUBTRACT:
					return L"Num -";
				case VK_DECIMAL:
					return L"Num .";
				case VK_DIVIDE:
					return L"Num /";
				default:
					return {};
			}
		}

		static std::optional<TShortcut> ParseShortcut(std::wstring_view Text)
		{
			if (Text.empty())
				return {};
			const auto Original = Text;
			TShortcut Value{};
			for (const auto& Prefix : std::array<std::pair<std::wstring_view, bool*>, 3>{
					 { { L"Ctrl+", &Value.Control }, { L"Shift+", &Value.Shift }, { L"Alt+", &Value.Alt } } })
				if (Text.starts_with(Prefix.first))
				{
					*Prefix.second = true;
					Text.remove_prefix(Prefix.first.size());
				}
			for (std::uint16_t Key = 1; Key <= 255; ++Key)
				if (KeyName(Key) == Text)
				{
					Value.Key = Key;
					Shortcut(Value);
					if (ShortcutText(Value) != Original)
						break;
					return Value;
				}
			throw std::invalid_argument("Shortcut requires exact Ctrl+/Shift+/Alt+ order and a supported key name.");
		}

		static BYTE ShortcutModifiers(const TShortcut& S)
		{
			return static_cast<BYTE>((S.Control ? FCONTROL : 0) | (S.Shift ? FSHIFT : 0) | (S.Alt ? FALT : 0));
		}

		struct TShortcutSet
		{
			// One bit for each combination of Ctrl, Shift and Alt per virtual key.
			std::array<BYTE, 256> Used{};

			void Add(const TShortcut& S)
			{
				const auto Mask = (S.Control ? 1u : 0u) | (S.Shift ? 2u : 0u) | (S.Alt ? 4u : 0u);
				const auto Bit = static_cast<BYTE>(1u << Mask);
				if (Used[S.Key] & Bit)
					throw std::invalid_argument("Duplicate action shortcut.");
				Used[S.Key] |= Bit;
			}
		};

		static std::vector<ACCEL> ValidateShortcuts(TActionList& List, TAction* Override = nullptr, const std::optional<TShortcut>& Value = {})
		{
#ifdef DCL_RUNTIME_INSTRUMENTED
			++CommandCounts.ShortcutValidations;
#endif
			TShortcutSet Chords;
			std::vector<ACCEL> Entries;
			for (const auto& Ref : List.Actions_)
			{
				const auto* Action = Ref.Get();
				if (!Action || Action->GetOwner() != &List)
					continue;
				const auto& S = Action == Override ? Value : Action->Shortcut_;
				if (!S)
					continue;
				Shortcut(S);
				Chords.Add(*S);
				Entries.push_back({ static_cast<BYTE>(FVIRTKEY | FNOINVERT | ShortcutModifiers(*S)), S->Key, Action->Id_ });
			}
			return Entries;
		}

		static bool UsesList(const std::shared_ptr<TFormCommands>& Commands, TActionList& List)
		{
			if (Commands->Actions.GetIdentity() == List.GetIdentity())
				return true;
			// During disposal the references have already expired, but each owned action
			// still has the links that identify the command roots to retire.
			for (std::size_t I = 0; I < List.GetComponentCount(); ++I)
				if (auto& Child = List.GetComponent(I); Child.GetClassIdentity().IsA(TAction::StaticIdentity()))
					for (auto* Link = TCommandLinkAccess::First(static_cast<TAction&>(Child)); Link; Link = Link->ActionNext)
					{
						if (auto View = Link->Owner.lock(); View && View->RelatedCommands(Commands))
							return true;
						if (auto* Item = MenuItem(Link->Binding.Get()))
							if (auto Menu = MenuState(*Item); Menu && Menu->Form.Get() == Commands->Form.Get())
								return true;
					}
			return false;
		}

		static std::vector<std::shared_ptr<TFormCommands>> ListRoots(TActionList& List)
		{
			std::vector<std::shared_ptr<TFormCommands>> Result;
			if (List.GetMode() != TCreationMode::Runtime)
				return Result;
			if (const auto Session = ExistingSession(List.GetContext()))
				for (const auto& Weak : Session->Presentations)
					if (auto P = Weak.lock(); P && P->Root)
						if (auto C = P->Root.Get()->Commands_; C && UsesList(C, List))
							Result.push_back(std::move(C));
			return Result;
		}

		// Prepare every affected table before changing the shortcut, so one failed
		// native allocation cannot leave forms using different bindings.
		static void PrepareShortcutTables(TPreparedCommandInvalidation& Plan, TActionList& List, std::vector<ACCEL> Entries)
		{
			if (Plan.State && Plan.State->Window && Plan.State->Actions.Get() == &List)
				Plan.PreparedTable = BuildAccelerators(std::move(Entries));
			for (auto& Root : Plan.Roots)
				if (Root.State->Window && Root.State->Actions.Get() == &List)
					Root.PreparedTable = BuildAccelerators(Entries);
		}

		static std::unique_ptr<TActionList::TPreparedOwnershipChange> PrepareActionMembership(TActionList&, const TActionList::TOwnershipChange&);

		static bool MenuAvailable(TComponent& Owner, const TMenuActionScope& Scope)
		{
			for (std::size_t I = 0; I < Owner.GetComponentCount(); ++I)
			{
				auto& Node = Item(Owner, I);
				if (Node.Action_.GetIdentity() && !Node.RetiredAction_)
				{
					const auto* Action = Node.Action_.Get();
					if (!Action || !Scope.Includes(Action->GetActionList().Get()))
						return false;
				}
				if (!MenuAvailable(Node, Scope))
					return false;
			}
			return true;
		}

		static void RetireUnavailableCommands(TComponentRef<TForm> Form, TActionList& List)
		{
			auto* Live = Form.Get();
			if (!Live)
				return;
			const auto Commands = Live->Commands_;
			if (!Commands)
				return;
			const auto Assigned = Live->ActionList_.GetIdentity();
			const bool LostTable = Assigned == List.GetIdentity();
			auto Plan = PrepareInvalidation(Commands, LostTable, {}, true, {}, true);
			Plan.BindingMeaning = true;
			ReserveEpoch(Commands, 1, true);
			Invalidate(Plan);
			const auto Epoch = Commands->Epoch;
			Commands->Pending = true;
			if (LostTable)
			{
				Commands->Accelerators.reset();
				Commands->AcceleratorsDirty = true;
			}
			EndTracking(Commands);
			const auto Current = [&]
			{
				return Form && Commands->Epoch == Epoch && Form.Get()->ActionList_.GetIdentity() == Assigned;
			};
			if (!Current())
				return;
			const auto Refused = [&](const std::shared_ptr<TMenuState>& Menu)
			{
				auto* Source = Menu->Source.Get();
				return !Source || !MenuAvailable(*Source, { Form.Get()->ActionList_.Get(), Source, Form.Get() });
			};
			if (const auto Menu = Commands->Main; Menu && Refused(Menu))
			{
				Menu->Unavailable = true;
				Menu->Failed = true;
				ReleaseMenu(Menu);
				if (!Current())
					return;
			}
			for (std::size_t I = 0; I < Commands->Popups.size(); ++I)
				if (auto Menu = Commands->Popups[I].lock(); Menu && Menu->Form.Get() == Form.Get() && Refused(Menu))
				{
					Menu->Unavailable = true;
					Menu->Failed = true;
					ReleaseMenu(Menu);
					if (!Current())
						return;
				}
			ProjectPreparedButtons(Plan);
		}

		static void RetireDisposedList(TActionList& List)
		{
			if (ModuleCommand(List))
			{
				for (const auto& Root : ListRoots(List))
					RetireUnavailableCommands(Root->Form, List);
				return;
			}
			const auto Form = List.Form_;
			List.Form_ = {};
			if (Form && Form.Get()->ActionList_.GetIdentity() == List.GetIdentity())
				RetireUnavailableCommands(Form, List);
		}

		static void RetireDisposedMain(TMainMenu& Menu)
		{
			const auto Form = Menu.State_->Form;
			auto* Live = Form.Get();
			if (!Live)
			{
				ReleaseMenu(Menu.State_);
				Menu.State_->Form = {};
				return;
			}
			if (Live->MainMenu_.GetIdentity() != Menu.GetIdentity())
			{
				Menu.State_->Form = {};
				ReleaseMenu(Menu.State_);
				return;
			}
			const auto Commands = Live->Commands_;
			if (Commands)
			{
				TInputRetirement Input(Commands, true, true);
				ReserveRevision(Commands, 1, true);
				++Commands->Revision;
				ReleaseIdentityTree(Commands, Menu);
				const auto Epoch = Commands->Epoch;
				Commands->Pending = true;
				EndTracking(Commands);
				if (!Form || Commands->Epoch != Epoch || Form.Get()->MainMenu_.GetIdentity() != Menu.GetIdentity())
					return;
				Menu.State_->Unavailable = true;
				Menu.State_->Failed = true;
				ReleaseMenu(Menu.State_);
				if (!Form || Commands->Epoch != Epoch || Form.Get()->MainMenu_.GetIdentity() != Menu.GetIdentity())
					return;
				if (Commands->Main == Menu.State_)
					Commands->Main.reset();
			}
			Menu.State_->Form = {};
		}

		static std::shared_ptr<TFormCommands> State(TForm& Form)
		{
			auto* Root = TFormAccess::CommandRoot(Form);
			return Root ? Root->Commands_ : nullptr;
		}

		static void Initialize(TForm& Form, const std::shared_ptr<TNativeSession>& Session)
		{
			if (Form.GetMode() == TCreationMode::Runtime)
			{
				Form.Commands_ = std::make_shared<TFormCommands>();
				Form.Commands_->Session = Session;
				Form.Commands_->Form = TComponentRef<TForm>(Form);
			}
		}

		static TPreparedCommandInvalidation PrepareInvalidation(const std::shared_ptr<TFormCommands>& State, bool Meaning,
			TComponentRef<TAction> ChangedAction = {}, bool InputMeaning = false, TComponentRef<TControl> LocalOwner = {}, bool Cleanup = false,
			std::span<const TComponentRef<TAction>> Unchecked = {})
		{
			TPreparedCommandInvalidation Plan;
			Plan.UncheckedActions.assign(Unchecked.begin(), Unchecked.end());
			Plan.State = State;
			Plan.ChangedAction = ChangedAction;
			Plan.LocalOwner = LocalOwner;
			Plan.Meaning = Meaning;
			Plan.InputMeaning = Meaning || InputMeaning;
			Plan.Cleanup = Cleanup;
			if (!State)
				return Plan;
			Plan.Revision = State->Revision;
			Plan.Epoch = State->Epoch;
			Plan.FormAvailable = static_cast<bool>(State->Form);
			ReserveRevision(State, Cleanup ? 1u : InvalidationAdvances(State), Cleanup);
			PrepareCommandInvalidation(Plan, TCommandViewStage::Compound);
			PrepareCommandInvalidation(Plan, TCommandViewStage::Single);
			PrepareCommandRetirement(Plan, TCommandViewStage::Compound);
			PrepareCommandRetirement(Plan, TCommandViewStage::Single);
			Plan.CheckCurrent();
			return Plan;
		}

		template<class F>
		static void Invalidate(const TPreparedCommandInvalidation& Plan, F&& PublishLocal, TCommandUpdateOrigin Origin) noexcept
		{
			InvalidateCore(
				Plan, &PublishLocal,
				[](void* Data) noexcept
				{
					(*static_cast<std::remove_reference_t<F>*>(Data))();
				},
				Origin);
		}

		static void InvalidateCore(
			const TPreparedCommandInvalidation& Plan, void* Data, void (*PublishLocal)(void*) noexcept, TCommandUpdateOrigin Origin) noexcept
		{
			const auto& State = Plan.State;
			if (!State)
			{
				for (const auto& Change : Plan.MenuInput)
					Change.Publish();
				PublishLocal(Data);
				for (const auto& Root : Plan.Roots)
					Invalidate(Root, Origin);
				return;
			}
			if (auto Session = State->Session.lock(); Session && Session->DeferredRecoveryDepth)
				Origin = TCommandUpdateOrigin::Recovery;
			if (State->Revision != Plan.Revision || State->Epoch != Plan.Epoch || static_cast<bool>(State->Form) != Plan.FormAvailable)
				std::terminate();
			TInputRetirement Input(State, Plan.BindingMeaning, Plan.Cleanup);
			++State->Revision;
			const auto Revision = State->Revision;
			for (const auto& Change : Plan.MenuInput)
				Change.Publish();
			if (Plan.PreparedTable)
			{
				State->Accelerators = Plan.PreparedTable;
				State->AcceleratorsDirty = false;
			}
			else if (Plan.Meaning)
				State->AcceleratorsDirty = true;
			// Local and related owners share this checked command retirement.
			PublishLocal(Data);
			if (State->Revision != Revision || (Plan.FormAvailable && !State->Form))
				return;
			State->Pending = true;
			State->Failed = false;
			if (!Plan.DesignActions)
			{
				InvalidateCommandViews(Plan, TCommandViewStage::Compound);
				InvalidateCommandViews(Plan, TCommandViewStage::Single);
			}
			if (State->Revision != Revision || (Plan.FormAvailable && !State->Form))
				return;
			const auto Affected = [&](const std::shared_ptr<TMenuState>& Menu)
			{
				if (Plan.LocalOwner.GetIdentity())
					return false;
				return !Plan.ChangedAction.GetIdentity() ||
					(Menu->Source &&
						(MenuUsesAction(*Menu->Source.Get(), Plan.ChangedAction.GetIdentity()) ||
							std::ranges::any_of(Plan.UncheckedActions,
								[&](const auto& Ref)
								{
									return MenuUsesAction(*Menu->Source.Get(), Ref.GetIdentity());
								})));
			};
			if (State->Main && Affected(State->Main))
			{
				State->Main->StateDirty = true;
				if (!State->Main->Unavailable)
					State->Main->Failed = false;
			}
			for (const auto& Weak : State->Popups)
				if (auto Popup = Weak.lock(); Popup && Popup->Form.Get() == State->Form.Get() && Affected(Popup))
				{
					Popup->StateDirty = true;
					if (!Popup->Unavailable)
						Popup->Failed = false;
				}
			if (Origin == TCommandUpdateOrigin::StateChange && !State->WakeQueued)
			{
				State->WakeQueued = true;
				if (auto Session = State->Session.lock())
					Session->Wake();
			}
		}

		static void Invalidate(const TPreparedCommandInvalidation& Plan, TCommandUpdateOrigin Origin = TCommandUpdateOrigin::StateChange) noexcept
		{
			Invalidate(Plan, []() noexcept {}, Origin);
		}

		static bool MenuUsesAction(TComponent& Owner, TComponentId Identity)
		{
			for (std::size_t I = 0; I < Owner.GetComponentCount(); ++I)
			{
				auto& Node = Item(Owner, I);
				if (Node.GetAction().GetIdentity() == Identity || MenuUsesAction(Node, Identity))
					return true;
			}
			return false;
		}

		static TPreparedCommandInvalidation PrepareListInvalidation(TActionList& List, bool Meaning, TComponentRef<TAction> ChangedAction = {},
			bool InputMeaning = false, std::span<const TComponentRef<TAction>> Unchecked = {})
		{
			const auto Form = List.GetForm();
			auto* Root = Form.Get();
			if (!Root && List.GetMode() == TCreationMode::Runtime)
				Root = FrameCommandRoot(List);
			auto Plan = PrepareInvalidation(Root ? State(*Root) : nullptr, Meaning, ChangedAction, InputMeaning, {}, false, Unchecked);
			if (const auto* Design = TDesignConstruction::For(List))
				Design->Prepare(Plan, List);
			else if (ModuleCommand(List))
				for (const auto& Commands : ListRoots(List))
					Plan.Roots.push_back(PrepareInvalidation(Commands, Meaning, ChangedAction, InputMeaning, {}, false, Unchecked));
			return Plan;
		}

		static void ImageSourceChanged(TActionList& List) noexcept
		{
			if (List.GetMode() != TCreationMode::Runtime)
				return;
			if (ModuleCommand(List))
			{
				if (const auto Session = ExistingSession(List.GetContext()))
					for (const auto& Weak : Session->Presentations)
						if (auto P = Weak.lock(); P && P->Root)
							if (auto C = P->Root.Get()->Commands_; C && UsesList(C, List))
								DirtyImages(C);
			}
			else if (auto* Form = List.GetForm().Get())
				DirtyImages(State(*Form));
		}

		static void DirtyImages(const std::shared_ptr<TFormCommands>& Commands) noexcept
		{
			Commands->Pending = true;
			Commands->Failed = false;
			const auto Dirty = [](const std::shared_ptr<TMenuState>& Menu)
			{
				Menu->StateDirty = true;
				if (!Menu->Unavailable)
					Menu->Failed = false;
			};
			if (Commands->Main)
				Dirty(Commands->Main);
			for (const auto& Weak : Commands->Popups)
				if (auto Menu = Weak.lock(); Menu && Menu->Form.Get() == Commands->Form.Get())
					Dirty(Menu);
			if (!Commands->WakeQueued)
			{
				Commands->WakeQueued = true;
				if (auto Session = Commands->Session.lock())
					Session->Wake();
			}
		}

		static TButtonControl* ActionButton(TComponent* Component)
		{
			return Component && Component->GetClassIdentity().IsA(TButtonControl::StaticIdentity()) ? static_cast<TButtonControl*>(Component)
																									: nullptr;
		}

		static TMenuItem* MenuItem(TComponent* Component)
		{
			return Component && Component->GetClassIdentity().IsA(TMenuItem::StaticIdentity()) ? static_cast<TMenuItem*>(Component) : nullptr;
		}

		static const TComponent* MenuRoot(const TComponent& Component)
		{
			const auto* Root = &Component;
			while (Root && Root->GetClassIdentity().IsA(TMenuItem::StaticIdentity()))
				Root = Root->GetOwner();
			return Root;
		}

		static TPreparedCommandInvalidation PrepareActionInvalidation(TAction& Action, bool Meaning, bool InputMeaning = false)
		{
			const auto List = Action.GetActionList();
			auto Plan =
				List ? PrepareListInvalidation(*List.Get(), Meaning, TComponentRef<TAction>(Action), InputMeaning) : TPreparedCommandInvalidation{};
			if (Plan.InputMeaning)
				for (auto* Link = TCommandLinkAccess::First(Action); Link; Link = Link->ActionNext)
					if (auto* Item = MenuItem(Link->Binding.Get()); Item && Item->Action_.GetIdentity() == Action.GetIdentity())
						Plan.MenuInput.emplace_back(*Item);
			return Plan;
		}

		static int& LocalImageSlot(TMenuItem& Item)
		{
			return Item.ImageIndex_;
		}

		static std::shared_ptr<TMenuState> MenuState(TComponent& Value)
		{
			const auto* Root = MenuRoot(Value);
			if (!Root)
				return {};
			const auto& Type = Root->GetClassIdentity();
			if (Type.IsA(TMainMenu::StaticIdentity()))
				return static_cast<const TMainMenu&>(*Root).State_;
			if (Type.IsA(TContextMenu::StaticIdentity()))
				return static_cast<const TContextMenu&>(*Root).State_;
			throw std::logic_error("Menu item has an incompatible owner.");
		}

		static TPreparedCommandInvalidation PrepareMenuInvalidation(TComponent& Value, bool Meaning, bool InputMeaning = false)
		{
			const auto Menu = MenuState(Value);
			auto* Form = Menu ? Menu->Form.Get() : nullptr;
			if (Menu && Menu->Meaning == UINT64_MAX)
				throw std::overflow_error("Menu meaning exhausted.");
			auto Plan = PrepareInvalidation(Form ? State(*Form) : nullptr, Meaning);
			Plan.Menu = Menu;
			Plan.MenuMeaning = Menu ? Menu->Meaning : 0;
			if (Meaning || InputMeaning)
				Plan.PopupConsumers = TPopupAccess::PrepareMeaning(Menu);
			Plan.CheckCurrent();
			return Plan;
		}

		static void MenuChanged(TComponent& Value, const TPreparedCommandInvalidation& Plan) noexcept
		{
			if (Value.GetMode() == TCreationMode::Design)
				return;
			if (auto Menu = MenuState(Value))
			{
				Invalidate(
					Plan,
					[&]() noexcept
					{
						TPopupAccess::PublishMeaning(Plan.PopupConsumers);
						++Menu->Meaning;
						Menu->Dirty = true;
						Menu->StateDirty = true;
						if (auto* Form = Menu->Form.Get(); Form && Menu->Source)
							Menu->Unavailable = !MenuAvailable(*Menu->Source.Get(), { Form->ActionList_.Get(), Menu->Source.Get(), Form });
						if (!Menu->Unavailable)
							Menu->Failed = false;
					},
					TCommandUpdateOrigin::StateChange);
			}
		}

		static TComponentRef<TMainMenu> MainMenu(const std::shared_ptr<TFormCommands>& State)
		{
			if (auto* Form = State->Form.Get())
				return Form->MainMenu_;
			return {};
		}

		static TMenuItem* DefaultChild(TComponent* Owner)
		{
			if (Owner)
				for (std::size_t I = 0; I < Owner->GetComponentCount(); ++I)
				{
					auto& Child = Item(*Owner, I);
					if (Child.Default_)
						return &Child;
				}
			return nullptr;
		}

		struct TMenuDefaultWrite final : TPreparedPropertyWrite
		{
			TComponentRef<TMenuItem> Target, Previous;
			TComponentRef<TComponent> Owner;
			TPreparedCommandInvalidation Plan;
			bool Before, Value;

			TMenuDefaultWrite(TMenuItem& Item, bool Value)
				: Target(Item)
				, Plan(PrepareMenuInvalidation(Item, false))
				, Before(Item.Default_)
				, Value(Value)
			{
				if (auto* Parent = Item.GetOwner())
					Owner = TComponentRef<TComponent>(*Parent);
				if (auto* Prior = DefaultChild(Owner.Get()))
					Previous = TComponentRef<TMenuItem>(*Prior);
			}

			bool IsCurrent() const override
			{
				return Target && Target.Get()->Default_ == Before && Target.Get()->GetOwner() == Owner.Get() &&
					Previous.Get() == DefaultChild(Owner.Get()) && Plan.IsCurrent();
			}

			void Publish() noexcept override
			{
				if (Before == Value)
					return;
				if (Value && Previous)
					Previous.Get()->Default_ = false;
				Target.Get()->Default_ = Value;
				Invalidate(Plan);
			}

			void Complete() override
			{
				if (Before == Value || !Plan.Menu || !Plan.Menu->Native)
					return;
				const auto Native = Plan.Menu->Native;
				for (const auto& Branch : Native->Branches)
				{
					if (Branch.Source.Get() != Owner.Get())
						continue;
					auto* Form = Plan.Menu->Form.Get();
					const bool MenuBar = Form && Form->HandleAllocated() && GetMenu(Form->GetHandle()) == Branch.Handle;
					std::optional<TFormAccess::TClientFrameUpdate> Frame;
					if (MenuBar)
						Frame.emplace(*Form);
					ApplyMenuDefault(Branch);
					if (MenuBar)
					{
						if (!::Dcl::Detail::CallbackNative(
								[&]
								{
									return DrawMenuBar(Form->GetHandle());
								}))
							NativeError("Redraw default menu item");
						Frame->Complete();
					}
					break;
				}
			}
		};

		static void PrepareMenuMembership(TComponent& Owner, TComponent& Child)
		{
			if (!Child.GetClassIdentity().IsA(TMenuItem::StaticIdentity()))
				throw std::invalid_argument("Menus own only menu items.");
			auto& Added = static_cast<TMenuItem&>(Child);
			if (Added.RadioItem_ && Added.Checked_)
			{
				for (std::size_t I = 0; I < Owner.GetComponentCount(); ++I)
				{
					const auto& Peer = Item(Owner, I);
					if (&Peer != &Added && Peer.RadioItem_ && Peer.Checked_ && Peer.GroupIndex_ == Added.GroupIndex_)
						throw std::invalid_argument("Two checked radio items belong to the same menu group.");
				}
			}
			if (Added.Default_)
			{
				auto* Prior = DefaultChild(&Owner);
				if (Prior && Prior != &Child)
					throw std::invalid_argument("A menu level can have only one default item.");
			}
			if (const auto Menu = MenuState(Owner))
			{
				TPopupAccess::ValidateAddition(*Menu, Added);
				if (auto* Form = Menu->Form.Get())
					ValidateMenuChild(Added, { Form->ActionList_.Get(), Menu->Source.Get(), Form });
			}
		}

		static TMenuItem& Item(TComponent& Owner, std::size_t Index)
		{
			auto* Result = MenuItem(&Owner.GetComponent(Index));
			if (!Result)
			{
				throw std::logic_error("Menu ownership admits only menu items.");
			}
			return *Result;
		}

		static TMenuItem& AddItem(TComponent& Owner, TMenuItemKind Kind)
		{
			auto& Result = Owner.Create<TMenuItem>(Kind);
			return Result;
		}

		static void CollectPopupActionLists(TComponent& Owner, TActionList* FormActions, std::vector<TComponentRef<TActionList>>& Lists)
		{
			for (std::size_t I = 0; I < Owner.GetComponentCount(); ++I)
			{
				auto& Node = Item(Owner, I);
				if (const auto Action = Node.GetAction())
				{
					const auto List = Action.Get()->GetActionList();
					if (List && List.Get() != FormActions &&
						std::ranges::find(Lists, List.GetIdentity(), &TComponentRef<TActionList>::GetIdentity) == Lists.end())
						Lists.push_back(List);
				}
				CollectPopupActionLists(Node, FormActions, Lists);
			}
		}

		static void ValidateMenuChild(TMenuItem& Node, const TMenuActionScope& Scope)
		{
			if (Node.Action_.GetIdentity())
			{
				auto* Action = Node.Action_.Get();
				if (!Action || !Scope.Includes(Action->GetActionList().Get()))
					throw std::invalid_argument("Menu action is outside the bound action list.");
			}
			ValidateMenu(Node, Scope);
		}

		static void ValidateMenu(TComponent& Owner, const TMenuActionScope& Scope)
		{
			for (std::size_t I = 0; I < Owner.GetComponentCount(); ++I)
				ValidateMenuChild(Item(Owner, I), Scope);
		}

		static std::shared_ptr<TAccelerators> BuildAccelerators(std::vector<ACCEL> Entries)
		{
			auto Result = std::make_shared<TAccelerators>();
			if (!Entries.empty())
			{
				CommandCall(TCommandFault::AcceleratorCreate);
				Result->Handle = CreateAcceleratorTableW(Entries.data(), static_cast<int>(Entries.size()));
				if (!Result->Handle)
				{
					NativeError("CreateAcceleratorTableW");
				}
				++CommandCounts.TablesCreated;
			}
			Result->Entries.swap(Entries);
			return Result;
		}

		static std::wstring ShortcutText(const TShortcut& S)
		{
			std::wstring Result(L"");
			if (S.Control)
			{
				Result += L"Ctrl+";
			}
			if (S.Shift)
			{
				Result += L"Shift+";
			}
			if (S.Alt)
			{
				Result += L"Alt+";
			}
			return Result + KeyName(S.Key);
		}

		static void EndTracking(const std::shared_ptr<TFormCommands>& State) noexcept
		{
			if (State->Tracking && !EndMenu())
			{
				FatalNativeCleanup();
			}
		}

		static void ReleaseMenu(const std::shared_ptr<TMenuState>& Menu)
		{
			if (!Menu)
			{
				return;
			}
			const auto Native = Menu->Native;
			const auto Pending = Menu->ContentPending.lock();
			Menu->StructureRecovery = false;
			if (auto* Form = Menu->Form.Get())
			{
				const auto Commands = State(*Form);
				if (Commands->TrackingMenu == Native)
					EndTracking(Commands);
				if (Commands->Main == Menu && Commands->Window)
					if (auto* Embedded = TEmbeddedFrame::Get(Commands->Window))
						Embedded->ReleaseMenu();
				if (Commands->Main == Menu && Commands->Window && Menu->Native)
				{
					TFormAccess::TClientFrameUpdate Frame(*Form);
					Form->ReleaseMainMenu(Commands->Window, Native.get(), false);
					if (Menu->Native != Native)
						return;
					Frame.Complete();
					if (Menu->Native != Native)
						return;
				}
			}
			if (Menu->ContentPending.lock() == Pending)
				Menu->ContentPending.reset();
			Menu->Native.reset();
			Menu->Entries.clear();
			Menu->Dirty = true;
		}

#include "menu_annotation_owner.inc"

		struct TMenuOverride
		{
			TMenuItem* Item;
			TMenuItemKind Kind;
			std::wstring_view Caption;
			bool Enabled, Checked;
			TComponentRef<TAction> Action;
			bool Visible;
			std::shared_ptr<const TMenuActionRetirement> Retirement;
			bool ClearRetirement = false;
			std::optional<bool> RadioItem{};
		};

		static UINT MenuItemType(const TMenuItem& Item, const TMenuOverride* Value = nullptr)
		{
			const bool Radio = Value && Value->RadioItem ? *Value->RadioItem : Item.RadioItem_;
			return Radio ? MFT_RADIOCHECK : MFT_STRING;
		}

		static TMenuPresentation MenuPresentation(TMenuItem& Node, const TMenuActionScope& Scope, const TMenuOverride* Override = nullptr)
		{
			const auto Action = Override ? Override->Action : Node.Action_;
			const auto Retired = Override && Override->ClearRetirement ? nullptr
				: Override && Override->Retirement                     ? Override->Retirement
																	   : Node.RetiredAction_;
			const auto* Bound = Action.Get();
			if (Action.GetIdentity())
			{
				if (Retired && Retired->Action == Action.GetIdentity())
					return { Action, Retired->Caption, false, Retired->Checked, false, {} };
				if (!Bound || !Scope.Includes(Bound->GetActionList().Get()))
					throw std::logic_error("Menu action is outside the bound action list.");
				std::wstring Shortcut;
				if (const auto Key = Bound->GetShortcut())
					Shortcut = ShortcutText(*Key);
				return { Action, Bound->GetCaption(), Bound->GetEnabled(), Bound->GetChecked(), true, std::move(Shortcut) };
			}
			return { {}, Override ? Override->Caption : std::wstring_view(Node.Caption_), Override ? Override->Enabled : Node.Enabled_,
				Override ? Override->Checked : Node.Checked_, false, {} };
		}

		struct TPreparedMenu
		{
			std::shared_ptr<TFormCommands> Commands;
			std::shared_ptr<TMenuState> Menu;
			std::shared_ptr<TNativeMenu> Native;
			std::vector<TMenuEntry> Entries = std::vector<TMenuEntry>(0);
			std::vector<TIssuedMenuCommand> Issued = std::vector<TIssuedMenuCommand>(0);
			TNativeCommandReservation Ids;
			std::uint64_t Epoch, Revision;
			HWND Window;
		};

		static TPreparedMenu PrepareMenu(TForm& Form, const std::shared_ptr<TMenuState>& Menu, bool Main, const TMenuOverride* Override = nullptr,
			std::optional<TDpi> TargetDpi = {}, const TMenuImageResolver* Images = nullptr, TNativeCommandReservation Ids = {},
			bool Presentation = false)
		{
			const auto Commands = State(Form);
			const auto Source = Menu->Source;
			const auto Self = TComponentRef<TForm>(Form);
			TPreparedMenu Prepared{ Commands, Menu, nullptr, {}, {}, Ids ? std::move(Ids) : ReserveIds(Commands), Commands->Epoch, Commands->Revision,
				Commands->Window };
			const auto Dpi = TargetDpi ? *TargetDpi : Form.GetWindowDpi().value();
			// Own the identities before native preparation can reenter the menu owner.
			std::vector<TMenuPresentationIdentity> Identities;
			if (Presentation)
			{
				Identities.reserve(Menu->Entries.size());
				for (const auto& Entry : Menu->Entries)
					if (Entry.Id)
						Identities.push_back({ Entry.Id, Entry.Item, Entry.Action, Entry.Lifetime });
			}
			Prepared.Native = BuildItems(*Source.Get(), { Form.ActionList_.Get(), Source.Get(), &Form }, Commands, Prepared.Entries, *Prepared.Ids,
				Menu, Dpi, Main, Override, Images, nullptr, Identities);
			ReserveEpoch(Commands, 0);
			Prepared.Issued = Commands->Issued;
			std::erase_if(Prepared.Issued,
				[&](const auto& V)
				{
					return !V.Entry.Item || !Prepared.Ids->Matches(V.Entry.Id, V.Entry.Item.GetIdentity());
				});
			for (const auto& Entry : Prepared.Entries)
			{
				if (!Entry.Id)
					continue;
				const auto* Action = Entry.Action.Get();
				TIssuedMenuCommand Value{ Entry, Menu, Action ? Action->GetActionList() : TComponentRef<TActionList>{},
					Action ? Action->GetActionId() : TActionId{ 0 } };
				const auto I = std::find_if(Prepared.Issued.begin(), Prepared.Issued.end(),
					[&](const auto& V)
					{
						return V.Entry.Id == Entry.Id;
					});
				if (I == Prepared.Issued.end())
					Prepared.Issued.push_back(std::move(Value));
				else
					*I = std::move(Value);
			}
			if (!Self || !Source || !Prepared.Ids->Current() || Prepared.Epoch != Commands->Epoch || Prepared.Revision != Commands->Revision ||
				Prepared.Window != Commands->Window || (!Images && !Prepared.Native->ImagesCurrent()))
				throw std::logic_error("Menu preparation was superseded.");
			return Prepared;
		}

		// Before publication the HWND owns its attached menu during native teardown.
		struct TCreationMenu
		{
			std::optional<TPreparedMenu> Prepared;
			HWND Window = nullptr;

			void Prepare(TForm& Form, TDpi Dpi)
			{
				if (Form.HasDirectMainMenu() && !Form.UseOwnerCommands_ && Form.MainMenu_)
					Prepared.emplace(PrepareMenu(Form, Form.MainMenu_.Get()->State_, true, nullptr, Dpi));
			}

			HMENU Handle() const
			{
				return Prepared ? Prepared->Native->Handle() : nullptr;
			}

			void Publish()
			{
				if (!Prepared)
					return;
				Prepared->Commands->Window = Window;
				Prepared->Window = Window;
				InstallMenu(std::move(*Prepared), true, Prepared->Epoch, TProjectionContext::Throwing);
				if (Prepared->Menu->Native != Prepared->Native)
					throw std::logic_error("Initial menu publication was superseded.");
				if (Prepared->Native->Dpi != TDpi(GetDpiForWindow(Window)))
					Prepared->Menu->Dirty = true;
				Prepared.reset();
			}

			~TCreationMenu()
			{
				if (!Prepared)
					return;
				TForm::DiscardCreationMenu(Window, *Prepared->Native);
			}
		};

		struct TMenuPublication
		{
			TPreparedMenu Value;
			bool Main;
		};

		static std::vector<TMenuPublication> PrepareMenuCohort(
			TForm& Form, TDpi Dpi, const TMenuImageResolver* Images = nullptr, TNativeCommandReservation Ids = {})
		{
			if (Form.GetMode() == TCreationMode::Design)
				return {};
			const auto Commands = State(Form);
			std::vector<TMenuPublication> Result;
			if (!Ids)
				Ids = ReserveIds(Commands);
			const auto Add = [&](const std::shared_ptr<TMenuState>& Menu, bool Main)
			{
				if (Menu && Menu->Source && Menu->Native && Menu->Form.Get() == &Form)
					Result.push_back({ PrepareMenu(Form, Menu, Main, nullptr, Dpi, Images, Ids, true), Main });
			};
			Add(Commands->Main, true);
			for (const auto& Weak : Commands->Popups)
				if (auto Menu = Weak.lock())
					Add(Menu, false);
			auto Issued = Commands->Issued;
			std::erase_if(Issued,
				[&](const auto& V)
				{
					return !V.Entry.Item || !Ids->Matches(V.Entry.Id, V.Entry.Item.GetIdentity());
				});
			for (const auto& P : Result)
				for (const auto& Entry : P.Value.Issued)
				{
					const auto I = std::find_if(Issued.begin(), Issued.end(),
						[&](const auto& Old)
						{
							return Old.Entry.Id == Entry.Entry.Id;
						});
					if (I == Issued.end())
						Issued.push_back(Entry);
					else
						*I = Entry;
				}
			for (auto& P : Result)
				P.Value.Issued = Issued;
			return Result;
		}

		static bool MenuCohortCurrent(const TMenuPublication& P)
		{
			const auto& V = P.Value;
			if (V.Commands->Form && V.Commands->Form.Get()->GetMode() == TCreationMode::Design)
				return false;
			return V.Commands->Form && V.Menu->Source && V.Menu->Form.Get() == V.Commands->Form.Get() && V.Commands->Window == V.Window &&
				V.Ids->Current() && V.Commands->Revision == V.Revision && V.Commands->Epoch == V.Epoch && V.Native->ImagesCurrent();
		}

		static void InstallMenu(TPreparedMenu&& Prepared, bool Main, std::uint64_t Epoch, TProjectionContext Context, bool Published = false)
		{
			TProjectionFailureScope Projection(TDeferredFailureSource::Menus);
			const auto Commands = Prepared.Commands;
			const auto Menu = Prepared.Menu;
			if (Commands->Form && Commands->Form.Get()->GetMode() == TCreationMode::Design)
				return;
			const auto Revision = Prepared.Revision + (Published ? 1u : 0u);
			const auto BeforeNative = Menu->Native, Native = Prepared.Native;
			const auto Pending = Menu->ContentPending.lock();
			const auto BeforeMain = Commands->Main;
			const bool Attach = Main && Commands->Form && Commands->Form.Get()->NeedsMainMenuAttachment(Prepared.Window, Native->Handle());
			bool Staged = false, Installed = false;
			const auto Current = [&]
			{
				return Menu->Native == (Staged ? Native : BeforeNative) && (!Main || Commands->Main == (Staged ? Menu : BeforeMain)) &&
					Prepared.Ids->Current() && Commands->Epoch == Epoch && Commands->Revision == Revision && Prepared.Native->ImagesCurrent() &&
					Commands->Window == Prepared.Window && Commands->Form && Menu->Source && Menu->Form.Get() == Commands->Form.Get() &&
					(!Main || MainMenu(Commands).GetIdentity() == Menu->Source.GetIdentity());
			};
			if (!Current())
				return;
			Publication(Commands->Form.Get()->GetContext(),
				[&]
				{
					if (Commands->TrackingMenu &&
						(Commands->TrackingMenu == BeforeNative || (Main && BeforeMain && Commands->TrackingMenu == BeforeMain->Native)))
						EndTracking(Commands);
					if (!Current())
						return;
					const auto Previous = Main ? Commands->Main : Menu;
					const auto Old = Previous ? Previous->Native : nullptr;

					try
					{
						TCallbackFailureScope Callbacks(Context);
						if (!Annotate(Native, Commands, Current))
							return;
						if (Attach)
							CommandCall(TCommandFault::MenuAttach);
						if (!Current())
							return;
						std::optional<TFormAccess::TClientFrameUpdate> Frame;
						if (Attach)
						{
							if (auto* Embedded = TEmbeddedFrame::Get(Prepared.Window))
								Embedded->ReleaseMenu();
							if (!Current())
								return;
							Frame.emplace(*Commands->Form.Get());
						}
						if (Main)
							Commands->Main = Menu;
						Menu->Native = Native;
						Menu->Entries.swap(Prepared.Entries);
						Commands->Issued.swap(Prepared.Issued);
						Prepared.Ids->Publish();
						Staged = true;
						if (Main)
							Commands->Form.Get()->InstallMainMenu(Prepared.Window, Native->Handle());
						Installed = true;
						if (!Current() || Menu->Native != Native)
							return;
						Menu->Dirty = false;
						Menu->StateDirty = false;
						Menu->Failed = false;
						Menu->Unavailable = false;
						Menu->StructureRecovery = false;
						Commands->InputRetired = false;
						if (Attach)
						{
							CommandCall(TCommandFault::MenuDraw);
							if (!::Dcl::Detail::CallbackNative(
									[&]
									{
										return DrawMenuBar(Prepared.Window);
									}))
								NativeError("DrawMenuBar");
						}
						if (Frame)
							Frame->Complete();
						if (Current())
						{
							Native->Basis = TMenuFrameBasis::Read(Prepared.Window);
							if (Menu->ContentPending.lock() == Pending)
								Menu->ContentPending.reset();
						}
					}
					catch (...)
					{
						if (!Published && !Installed && Current() &&
							(!Main || !Commands->Form.Get()->NeedsMainMenuAttachment(Prepared.Window, Old ? Old->Handle() : nullptr)))
						{
							if (Staged)
							{
								Menu->Native = Old;
								Menu->Entries.swap(Prepared.Entries);
								Commands->Issued.swap(Prepared.Issued);
								if (Main)
									Commands->Main = Previous;
							}
							throw;
						}
						const auto Error = std::current_exception();
						const auto Session = Commands->Session.lock();
						const bool FailedCurrent = Current();
						TInputRetirement Input(Commands, true, true, !Commands->InputRetired);
						if (FailedCurrent)
							Epoch = Commands->Epoch;
						ReportCommandProjectionFailure(Session, Error, Context, TDeferredFailureSource::Menus);
						if (Current() && (Menu->Native == Native || (Published && Menu->Native == Old) || (Main && Commands->Main == Previous)))
						{
							if (Main && Commands->Form)
							{
								if (Old)
									Commands->Form.Get()->ReleaseMainMenu(Prepared.Window, Old.get(), false);
								if (Native != Old)
									Commands->Form.Get()->ReleaseMainMenu(Prepared.Window, Native.get(), false);
							}
							if (!Current())
								throw;
							if (Previous && Previous != Menu)
							{
								Previous->Native.reset();
								Previous->Entries.clear();
								Previous->Dirty = true;
							}
							Menu->Native.reset();
							Menu->Entries.clear();
							Menu->Dirty = true;
							if (Main)
								Commands->Main = Menu;
							Menu->Failed = true;
							Commands->Accelerators.reset();
							Commands->AcceleratorsDirty = true;
							Commands->Failed = true;
						}
						Commands->RecoveryAllowed = !Session->DeferredRecoveryDepth && Session->AutomaticRecovery();
						if (Context == TProjectionContext::Throwing)
							throw;
					}
				});
		}

		static void InstallPublishedMenu(TPreparedMenu&& Prepared, bool Main, std::uint64_t Epoch) noexcept
		{
			const auto Commands = Prepared.Commands;
			try
			{
				InstallMenu(std::move(Prepared), Main, Epoch, TProjectionContext::Reporting, true);
			}
			catch (...)
			{
				ReportCommandProjectionFailure(
					Commands->Session.lock(), std::current_exception(), TProjectionContext::Reporting, TDeferredFailureSource::Menus);
			}
		}

		static std::shared_ptr<TNativeMenu> BuildItems(TComponent& Owner, const TMenuActionScope& Scope,
			const std::shared_ptr<TFormCommands>& Commands, std::vector<TMenuEntry>& Entries, TNativeCommandIds::TReservation& Ids,
			const std::shared_ptr<TMenuState>& IdentityMenu, TDpi Dpi, bool Main = false, const TMenuOverride* Override = nullptr,
			const TMenuImageResolver* Images = nullptr, std::vector<TMenuAnnotationSlot>* Slots = nullptr,
			std::span<const TMenuPresentationIdentity> Identities = {})
		{
			auto Native = std::make_shared<TNativeMenu>();
			Native->Dpi = Dpi;
			if (!Slots)
				Slots = &Native->Annotations.Slots;
			Native->Root = std::make_unique<TNativeMenuStorage>(Main, Slots);
			Native->Branches.push_back({ TComponentRef<TComponent>(Owner), Native->Handle(), nullptr, {} });
			for (std::size_t Index = 0; Index < Owner.GetComponentCount(); ++Index)
			{
				auto& Node = Item(Owner, Index);
				const bool Changed = Override && Override->Item == &Node;
				if (!(Changed ? Override->Visible : Node.Visible_))
					continue;
				const auto Position = Native->Branches.front().Members.size();
				ReserveAppendCapacity(Native->Branches.front().Members);
				const auto Kind = Changed ? Override->Kind : Node.Kind_;
				const auto View = MenuPresentation(Node, Scope, Changed ? Override : nullptr);
				const auto Action = View.Action;
				const auto CaptionValue = View.Caption;
				const bool Enabled = View.Enabled, Checked = View.Checked;
				auto Shortcut = View.Shortcut;
				const auto AnnotationSlot = Slots->size();
				Slots->push_back({ Native->Handle(), static_cast<DWORD>(Position) + 1, TComponentRef<TMenuItem>(Node), Kind,
					ParseCaption(CaptionValue).Text, std::move(Shortcut), {}, 0 });
				Slots->back().NativeRole = Kind == TMenuItemKind::Separator && !Main ? ROLE_SYSTEM_SEPARATOR : ROLE_SYSTEM_MENUITEM;
				MENUITEMINFOW Info{};
				Info.cbSize = sizeof(Info);
				Info.fMask = MIIM_FTYPE | MIIM_STATE;
				if (Kind == TMenuItemKind::Separator)
				{
					Info.fType = MFT_SEPARATOR | MenuItemType(Node, Changed ? Override : nullptr);
				}
				else
				{
					Info.fType = MenuItemType(Node, Changed ? Override : nullptr);
					Info.fMask |= MIIM_STRING;
					std::wstring Caption(CaptionValue);
					if (!(*Slots)[AnnotationSlot].Shortcut.empty())
						Caption += L"	" + (*Slots)[AnnotationSlot].Shortcut;
					Info.dwTypeData = Caption.data();
					Info.fState = (Enabled ? MFS_ENABLED : MFS_DISABLED) | (Checked ? MFS_CHECKED : MFS_UNCHECKED);
					std::shared_ptr<TNativeMenu> Child;
					std::uint16_t NativeId = 0;
					if (Kind == TMenuItemKind::Submenu)
					{
						Child = BuildItems(Node, Scope, Commands, Entries, Ids, IdentityMenu, Dpi, false, Override, Images, Slots, Identities);
						Info.fMask |= MIIM_SUBMENU;
						Info.hSubMenu = Child->Handle();
						ReserveAppendCapacity(Native->Branches, Child->Branches.size());
						Native->Root->ReserveChildren(1);
					}
					else
					{
						const auto Id = Ids.Resolve(Node, *IdentityMenu->Source.Get(), IdentityMenu);
						NativeId = Id;
						const auto Prior = std::find_if(Identities.begin(), Identities.end(),
							[&](const auto& Entry)
							{
								return Entry.Id == Id && Entry.Item.Get() == &Node && Entry.Action.GetIdentity() == Action.GetIdentity();
							});
						const auto Lifetime = Prior != Identities.end() ? Prior->Lifetime : std::make_shared<TMenuInputIdentity>();
						Entries.push_back(
							{ Id, TComponentRef<TMenuItem>(Node), Action, Native->Handle(), static_cast<UINT>(Position), AnnotationSlot, Lifetime });
						Info.fMask |= MIIM_ID;
						Info.wID = Id;
					}
					if (Kind == TMenuItemKind::Submenu)
					{
						Entries.push_back({ 0, TComponentRef<TMenuItem>(Node), {}, Native->Handle(), static_cast<UINT>(Position), AnnotationSlot });
					}
					if (Child)
					{
						Native->Images.insert(Native->Images.end(), Child->Images.begin(), Child->Images.end());
						Native->Rows.insert(
							Native->Rows.end(), std::make_move_iterator(Child->Rows.begin()), std::make_move_iterator(Child->Rows.end()));
					}
					Native->Rows.push_back({ std::move(Caption), Info.fState, Info.fType });
					Info.dwTypeData = Native->Rows.back().Caption.data();
					const auto Request = MenuImageRequest(IdentityMenu->Images, Node, View);
					auto Image = Images ? (*Images)(Request, Dpi) : PrepareMenuImage(Request, Dpi);
					Native->Images.push_back(Image);
					Info.fMask |= MIIM_BITMAP | MIIM_CHECKMARKS;
					Info.hbmpItem = Image ? Image->Bitmap : nullptr;
					Info.hbmpChecked = Info.hbmpItem;
					CommandCall(TCommandFault::MenuInsert);
					if (!InsertMenuItemW(Native->Handle(), static_cast<UINT>(Position), TRUE, &Info))
					{
						NativeError("InsertMenuItemW");
					}
					if (Child)
					{
						Child->Branches.front().Parent = Native->Handle();
						Native->Branches.insert(
							Native->Branches.end(), std::make_move_iterator(Child->Branches.begin()), std::make_move_iterator(Child->Branches.end()));
						Native->Root->Attach(std::move(Child->Root));
					}
					Native->Branches.front().Members.push_back({ TComponentRef<TMenuItem>(Node), Kind, NativeId, Info.hSubMenu });
					continue;
				}
				CommandCall(TCommandFault::MenuInsert);
				if (!InsertMenuItemW(Native->Handle(), static_cast<UINT>(Position), TRUE, &Info))
				{
					NativeError("InsertMenuItemW");
				}
				Native->Branches.front().Members.push_back({ TComponentRef<TMenuItem>(Node), Kind, 0, nullptr, Info.fType });
			}
			ApplyMenuDefault(Native->Branches.front());
			return Native;
		}

#include "menu_structure.inc"
		static TActionId PreparedActionId(const TActionList& List) noexcept;
		static bool PendingRetiredCommand(const TActionList& List, TActionId Id) noexcept;
#include "action_membership.inc"

		static void RebuildMenu(const std::shared_ptr<TMenuState>& Menu, bool Main, TProjectionContext Context)
		{
			auto* Form = Menu->Form.Get();
			if (!Form || !Menu->Source || !Form->HandleAllocated())
				throw std::logic_error("Menu requires a realized bound form.");
			auto Prepared = PrepareMenu(*Form, Menu, Main);
			const auto Epoch = Prepared.Epoch;
			InstallMenu(std::move(Prepared), Main, Epoch, Context);
		}

		static void PresentMenu(const std::shared_ptr<TMenuState>& Menu)
		{
			if (Menu->Failed || Menu->Unavailable || !Menu->ContentPending.expired() || !Menu->Native || !Menu->StateDirty)
				return;
			Publication(Menu->Form.Get()->GetContext(),
				[&]
				{
					const auto Entries = Menu->Entries;
					const auto Native = Menu->Native;
					const auto Commands = State(*Menu->Form.Get());
					const auto Revision = Commands->Revision, Epoch = Commands->Epoch;
					const auto Window = Commands->Window;
					const auto Form = Menu->Form;
					const bool Main = Commands->Main == Menu;
					const auto Dpi = Form.Get()->GetWindowDpi().value();
					std::vector<std::shared_ptr<const TMenuImage>> Images;
					Images.reserve(Entries.size());
					std::vector<TMenuNativeRow> Rows;
					Rows.reserve(Entries.size());
					std::vector<std::pair<std::wstring, std::wstring>> Captions;
					Captions.reserve(Entries.size());
					for (std::size_t I = 0; I < Entries.size(); ++I)
					{
						const auto& E = Entries[I];
						auto* Node = E.Item.Get();
						if (!Node)
							throw std::logic_error("Native menu item retired.");
						const auto View = MenuPresentation(*Node, { Commands->Actions.Get(), Menu->Source.Get(), Form.Get() });
						Images.push_back(PrepareMenuImage(MenuImageRequest(Menu->Images, *Node, View), Dpi, Native->Images.at(I)));
						std::wstring Caption(View.Caption);
						auto Parsed = ParseCaption(Caption).Text;
						auto Shortcut = View.Shortcut;
						if (!Shortcut.empty())
							Caption += L"	" + Shortcut;
						Rows.push_back({ std::move(Caption),
							static_cast<UINT>((View.Enabled ? MFS_ENABLED : MFS_DISABLED) | (View.Checked ? MFS_CHECKED : MFS_UNCHECKED)),
							MenuItemType(*Node) });
						Captions.emplace_back(std::move(Parsed), std::move(Shortcut));
					}
					bool Superseded = false;
					const auto Current = [&]
					{
						const bool Value = Form && Form.Get()->GetHandle() == Window && Menu->Form.Get() == Form.Get() &&
							Commands->Window == Window && Commands->Epoch == Epoch && (!Main || Commands->Main == Menu) && Menu->Native == Native &&
							Menu->Source && Commands->Revision == Revision &&
							std::all_of(Images.begin(), Images.end(),
								[](const auto& Image)
								{
									return !Image || Image->Current();
								});
						if (!Value && !Superseded)
						{
							DCL_MENU_PRESENT_COUNT(Superseded);
							Superseded = true;
						}
						return Value;
					};
					if (!Current())
						throw TImageError(TImageErrorCode::Superseded, "Menu presentation preparation was superseded.");
					const auto Basis = TMenuFrameBasis::Read(Window);
					if (!Current())
						return;
					if (Main)
						Form.Get()->VerifyMainMenu(Window, Native->Handle());
					const auto SameImage = [](const auto& A, const auto& B)
					{
						return (!A && !B) ||
							(A && B && A->Bitmap == B->Bitmap && A->Source.GetIdentity() == B->Source.GetIdentity() && A->Revision == B->Revision &&
								A->Index == B->Index && A->Dpi == B->Dpi);
					};
					const bool NativeEqual = Native->Dpi == Dpi && Rows.size() == Native->Rows.size() &&
						std::equal(Rows.begin(), Rows.end(), Native->Rows.begin(),
							[](const auto& A, const auto& B)
							{
								return A.Caption == B.Caption && A.State == B.State && A.Type == B.Type;
							}) &&
						std::equal(Images.begin(), Images.end(), Native->Images.begin(), SameImage);
					const bool Equal = NativeEqual && (!Main || Native->Basis == Basis);
					std::optional<TFormAccess::TClientFrameUpdate> Frame;
					if (!Equal && Main)
					{
						DCL_MENU_PRESENT_COUNT(Frames);
						Frame.emplace(*Form.Get());
					}
					if (!NativeEqual)
					{
						for (std::size_t I = 0; I < Entries.size(); ++I)
						{
							const auto& E = Entries[I];
							auto& Row = Rows[I];
							const auto& Installed = Native->Rows.at(I);
							MENUITEMINFOW Info{};
							Info.cbSize = sizeof(Info);
							if (Row.Caption != Installed.Caption)
								Info.fMask |= MIIM_STRING;
							if (Row.Type != Installed.Type)
							{
								Info.fMask |= MIIM_FTYPE;
								Info.fType = Row.Type;
							}
							if (Row.State != Installed.State)
								Info.fMask |= MIIM_STATE;
							if (!SameImage(Images[I], Native->Images.at(I)))
								Info.fMask |= MIIM_BITMAP | MIIM_CHECKMARKS;
							if (!Info.fMask)
								continue;
							Info.dwTypeData = Row.Caption.data();
							Info.fState = Row.State;
							Info.hbmpItem = Images[I] ? Images[I]->Bitmap : nullptr;
							Info.hbmpChecked = Info.hbmpItem;
							CommandCall(TCommandFault::MenuPresent);
							DCL_MENU_PRESENT_COUNT(Writes);
							if (!SetMenuItemInfoW(E.Parent, E.Position, TRUE, &Info))
								NativeError("SetMenuItemInfoW");
							if (Main && E.Parent == Native->Handle())
								if (auto* Embedded = TEmbeddedFrame::Get(Window))
									Embedded->UpdateMenuItem(E.Parent, E.Position, Info);
							if (!Current())
								return;
						}
					}
					for (std::size_t I = 0; I < Entries.size(); ++I)
					{
						auto& Slot = Native->Annotations.Slots[Entries[I].AnnotationSlot];
						auto& Caption = Captions[I];
						if (Slot.Caption != Caption.first)
							Slot.Caption.swap(Caption.first);
						if (Slot.Shortcut != Caption.second)
							Slot.Shortcut.swap(Caption.second);
					}
					bool AnnotationChanged = false;
					if (!Annotate(Native, Commands, Current, &AnnotationChanged))
						return;
					if (!Equal && Main)
					{
						CommandCall(TCommandFault::MenuDraw);
						if (!Current())
							return;
						DCL_MENU_PRESENT_COUNT(Draws);
						if (!::Dcl::Detail::CallbackNative(
								[&]
								{
									return DrawMenuBar(Window);
								}))
							NativeError("DrawMenuBar presentation");
						if (!Current())
							return;
						Frame->Complete();
						if (!Current())
							return;
					}
					const auto CompletedBasis = TMenuFrameBasis::Read(Window);
					if (!Current())
						return;
					Native->Rows = std::move(Rows);
					Native->Images = std::move(Images);
					Native->Dpi = Dpi;
					Native->Basis = CompletedBasis;
					if (!Equal)
						DCL_MENU_PRESENT_COUNT(Changed);
					else if (AnnotationChanged)
						DCL_MENU_PRESENT_COUNT(AnnotationOnly);
					else
						DCL_MENU_PRESENT_COUNT(Equal);
					Menu->StateDirty = false;
					if (Main && !Equal)
						Form.Get()->RefreshMainMenu();
				});
		}

		static void RebuildAccelerators(TActionList& List, const std::shared_ptr<TFormCommands>& Commands)
		{
			if (!Commands->Window || Commands->Actions.Get() != &List)
				return;
			const auto Revision = Commands->Revision;
			auto New = BuildAccelerators(ValidateShortcuts(List));
			if (Commands->Revision != Revision || !Commands->Form)
				return;
			Commands->Accelerators = std::move(New);
			Commands->AcceleratorsDirty = false;
		}

		static void RetireCommandState(
			const std::shared_ptr<TFormCommands>& Commands, const std::shared_ptr<TNativeSession>& Session, TProjectionContext Context)
		{
			TInputRetirement Input(Commands, true, true, !Commands->InputRetired);
			std::optional<TDeferredRetirementScope> Retirement;
			if (Session)
				Retirement.emplace(*Session);
			if (Commands)
			{
				Commands->RecoveryAllowed = !Session || (!Session->DeferredRecoveryDepth && Session->AutomaticRecovery());
				Commands->Failed = true;
				Commands->Pending = false;
				Commands->Accelerators.reset();
				Commands->AcceleratorsDirty = true;
			}
			RetireCommandViews(Commands);
			if (Commands)
			{
				if (const auto Main = Commands->Main)
				{
					Main->Failed = true;
					ReleaseMenu(Main);
				}
				const auto Count = Commands->Popups.size();
				for (std::size_t I = 0; I < Count && I < Commands->Popups.size(); ++I)
					if (const auto Menu = Commands->Popups[I].lock(); Menu && Menu->Form.Get() == Commands->Form.Get())
					{
						Menu->Failed = true;
						ReleaseMenu(Menu);
					}
				if (Context == TProjectionContext::Throwing && !Commands->WakeQueued)
				{
					Commands->WakeQueued = true;
					if (Session)
						Session->Wake();
				}
			}
		}

		static void RetireCompletionViews(const TPreparedCommandInvalidation& Plan, bool Shared = false) noexcept
		{
			if (Plan.Structure)
			{
				if (Shared)
					Plan.Structure->RetireShared();
				else
					Plan.Structure->Retire();
				return;
			}
			if (Plan.DesignActions)
			{
				RetireCommandViews(Plan);
				return;
			}
			try
			{
				RetireCommandState(Plan.State, Plan.State ? Plan.State->Session.lock() : nullptr, TProjectionContext::Reporting);
			}
			catch (...)
			{
				FatalNativeCleanup();
			}
		}

		static void ProjectionFailure(const std::shared_ptr<TFormCommands>& Commands, const std::shared_ptr<TNativeSession>& Session,
			std::exception_ptr Error, TProjectionContext Context)
		{
			ReportCommandProjectionFailure(Session, Error, Context, TDeferredFailureSource::CommandViews);
			RetireCommandState(Commands, Session, Context);
		}

		static void ProjectNoThrow(const std::shared_ptr<TFormCommands>& Commands, const TPreparedCommandInvalidation& Plan) noexcept
		{
			try
			{
				Project(Commands, TProjectionContext::Reporting);
			}
			catch (...)
			{
				const auto Error = std::current_exception();
				ReportCommandProjectionFailure(Commands->Session.lock(), Error, TProjectionContext::Reporting, TDeferredFailureSource::CommandViews);
				RetireCompletionViews(Plan);
			}
		}

		static TCommandCompletion* CompletionOwner(const TUiContext& Context) noexcept
		{
			for (auto* Owner = ActiveCommandCompletion; Owner; Owner = Owner->Previous)
				if (Owner->Context == &Context)
					return Owner;
			return nullptr;
		}

		static void Drain(TCommandCompletion& Owner)
		{
			while (Owner.Next < Owner.Pending.size() && !Owner.Failed)
			{
				const auto Index = Owner.Next++;
				const auto State = Owner.Pending[Index].Plan.State;
				const auto DesignActions = Owner.Pending[Index].Plan.DesignActions;
				const auto Session = State ? State->Session.lock() : DesignActions ? ExistingSession(DesignActions.Get()->GetContext()) : nullptr;
				const auto Source = Owner.Pending[Index].Plan.Structure ? TDeferredFailureSource::Menus
					: DesignActions                                     ? TDeferredFailureSource::EditorPreview
																		: TDeferredFailureSource::CommandViews;
				TProjectionFailureScope Projection(Source);
				try
				{
					const auto Current = Owner.Pending[Index].Plan;
					if (Current.Structure)
					{
						if (!Current.Structure->Run())
							Owner.Failed = true;
					}
					else if (auto* List = Current.DesignActions.Get())
					{
						const auto Revision = Current.State ? Current.State->Revision : 0;
						if (!TDesignConstruction::For(*List)->Project(*List, Current))
						{
							Owner.Failed = true;
							break;
						}
						Owner.Pending[Index].CompletedRevision = Revision;
					}
					else if (Current.State && Current.State->Form)
					{
						if (Current.BindingMeaning)
							EndTracking(Current.State);
						ProjectNoThrow(Current.State, Current);
						if (Current.State->Failed)
							Owner.Failed = true;
					}
				}
				catch (...)
				{
					Owner.Failed = true;
					ReportCommandProjectionFailure(Session, std::current_exception(), TProjectionContext::Reporting, Source);
				}
			}
			if (Owner.Failed)
			{
				for (const auto& Entry : Owner.Pending)
					RetireCompletionViews(Entry.Plan, Owner.SharedFailure);
			}
			else
				for (const auto& Entry : Owner.Pending)
					if (Entry.Plan.DesignActions && Entry.Plan.State && Entry.CompletedRevision &&
						Entry.Plan.State->Revision == Entry.CompletedRevision)
						Entry.Plan.State->Pending = false;
		}

		template<class F>
		static void Publication(TUiContext& Context, F&& Work)
		{
			PublicationCore(Context, &Work,
				[](void* Data)
				{
					(*static_cast<std::remove_reference_t<F>*>(Data))();
				});
		}

		static void PublicationCore(TUiContext& Context, void* Data, void (*Work)(void*))
		{
			if (CompletionOwner(Context))
			{
				Work(Data);
				return;
			}
			TAccessiblePublicationBatch Accessibility(Context);
			TCommandCompletion Owner(&Context);
			try
			{
				Work(Data);
				Drain(Owner);
				TCallbackFailureScope::Check();
			}
			catch (...)
			{
				Owner.Failed = true;
				Owner.SharedFailure = true;
				for (const auto& Entry : Owner.Pending)
					RetireCompletionViews(Entry.Plan, Owner.SharedFailure);
				throw;
			}
		}

		static void Complete(const TPreparedCommandInvalidation& Plan) noexcept
		{
			for (const auto& Root : Plan.Roots)
				Complete(Root);
			auto* List = Plan.DesignActions.Get();
			auto* Form = Plan.State ? Plan.State->Form.Get() : nullptr;
			if (!List && !Form)
				return;
			auto& Context = List ? List->GetContext() : Form->GetContext();
			const auto Session = ExistingSession(Context);
			const auto Source = List ? TDeferredFailureSource::EditorPreview : TDeferredFailureSource::CommandViews;
			TProjectionFailureScope Projection(Source);
			if (!Plan.Structure && Plan.State && !Plan.State->StructurePending.expired())
				if (!CompleteMenuRefresh(Plan.State))
				{
					RetireCompletionViews(Plan, true);
					return;
				}
			if (auto* Owner = CompletionOwner(Context))
			{
				if (Owner->Failed)
				{
					RetireCompletionViews(Plan, true);
					return;
				}
				try
				{
					Owner->Add(Plan);
				}
				catch (...)
				{
					Owner->Failed = true;
					Owner->SharedFailure = true;
					ReportCommandProjectionFailure(Session, std::current_exception(), TProjectionContext::Reporting, Source);
					RetireCompletionViews(Plan, true);
				}
				return;
			}
			try
			{
				Publication(Context,
					[&]
					{
						CompletionOwner(Context)->Add(Plan);
					});
			}
			catch (...)
			{
				ReportCommandProjectionFailure(Session, std::current_exception(), TProjectionContext::Reporting, Source);
				RetireCompletionViews(Plan, true);
			}
		}

		static void Project(const std::shared_ptr<TFormCommands>& Commands, TProjectionContext Context)
		{
			TProjectionFailureScope Projection(TDeferredFailureSource::CommandViews);
			if (!Commands || !Commands->Form || !Commands->Window || Commands->Working || Commands->Failed || !Commands->Pending)
			{
				return;
			}
			const auto Session = Commands->Session.lock();
			for (const auto& Weak : Session->Presentations)
				if (const auto Presentation = Weak.lock())
					if (auto* Form = Presentation->Root.Get();
						Form && TFormAccess::CommandRoot(*Form) == Commands->Form.Get() && TFormAccess::PresentationDeliveryHeld(*Form))
						return;
			Publication(Commands->Form.Get()->GetContext(),
				[&]
				{
					Commands->Working = true;
					struct TWork
					{
						bool& Flag;
						~TWork()
						{
							Flag = false;
						}
					} Work{ Commands->Working };
					try
					{
						TCallbackFailureScope Callbacks(Context);
						while (Commands->Form && Commands->Window && Commands->Pending && !Commands->Failed)
						{
							if (!Commands->StructurePending.expired())
							{
								TPreparedCommandInvalidation Plan;
								Plan.State = Commands;
								Complete(Plan);
								return;
							}
							const auto Revision = Commands->Revision;
							if (Commands->AcceleratorsDirty)
							{
								if (auto* List = Commands->Actions.Get())
								{
									ProjectionSource(TDeferredFailureSource::Accelerators,
										[&]
										{
											RebuildAccelerators(*List, Commands);
										});
								}
								else
								{
									Commands->Accelerators.reset();
								}
								if (Commands->Revision != Revision)
									continue;
								Commands->AcceleratorsDirty = false;
							}
							if (const auto Menu = Commands->Main; Menu && !Menu->Failed && !Menu->Unavailable)
							{
								ProjectionSource(TDeferredFailureSource::Menus,
									[&]
									{
										if (Menu->Dirty)
											RebuildMenu(Menu, true, Context);
										else
											PresentMenu(Menu);
									});
							}
							if (Commands->Revision != Revision)
								continue;
							const auto Popups = Commands->Popups;
							for (const auto& Weak : Popups)
							{
								if (!Commands->Form || Commands->Revision != Revision)
									break;
								if (auto Menu = Weak.lock();
									Menu && Menu->Native && !Menu->Failed && !Menu->Unavailable && Menu->Form.Get() == Commands->Form.Get())
									ProjectionSource(TDeferredFailureSource::Menus,
										[&]
										{
											if (Menu->Dirty)
												RebuildMenu(Menu, false, Context);
											else
												PresentMenu(Menu);
										});
							}
							if (Commands->Revision != Revision)
								continue;
							ProjectionSource(TDeferredFailureSource::ToolBars,
								[&]
								{
									ProjectCommandViews(Commands, TCommandViewStage::Compound);
								});
							if (Commands->Revision != Revision)
								continue;
							ProjectionSource(TDeferredFailureSource::Buttons,
								[&]
								{
									ProjectCommandViews(Commands, TCommandViewStage::Single);
								});
							TCallbackFailureScope::Check();
							Commands->Pending = Commands->Revision != Revision;
							if (!Commands->Pending)
								Commands->InputRetired = false;
						}
					}
					catch (...)
					{
						ProjectionFailure(Commands, Commands->Session.lock(), std::current_exception(), Context);
						if (Context == TProjectionContext::Throwing)
							throw;
					}
				});
		}

		static void UpdateActions(TActionList& List, TProjectionContext Context);

		using TUpdatedLists = std::vector<TComponentRef<TActionList>>;
		static void UpdateShared(const std::shared_ptr<TFormCommands>& Commands, TUpdatedLists& Updated, TProjectionContext Context);

		static void Update(const std::shared_ptr<TFormCommands>& Commands, TProjectionContext Context = TProjectionContext::Reporting,
			TUpdatedLists* Updated = nullptr)
		{
			TProjectionFailureScope Projection(TDeferredFailureSource::CommandViews);
			try
			{
				if (!Commands || Commands->Working)
				{
					return;
				}
				const auto Session = Commands->Session.lock();
				const bool Recovery = Commands->Failed;
				if (Recovery && (!Commands->RecoveryAllowed || (Session->DeferredTurn && Commands->RecoveryTurn == Session->DeferredTurn)))
					return;
				if (Recovery)
				{
					Commands->RecoveryAllowed = false;
					Commands->RecoveryTurn = Session->DeferredTurn;
					++Session->DeferredRecoveryDepth;
				}

				struct TRecovery
				{
					TNativeSession& S;
					bool Active;

					~TRecovery()
					{
						if (Active)
							--S.DeferredRecoveryDepth;
					}
				} Recovering{ *Session, Recovery };

				Commands->WakeQueued = false;
				if (Commands->Failed)
				{
					auto Plan = PrepareInvalidation(Commands, false);
					Plan.CheckCurrent();
					Invalidate(Plan, TCommandUpdateOrigin::Recovery);
				}
				if (auto* List = Commands->Actions.Get(); List && (!Updated || !ModuleCommand(*List)))
					UpdateActions(*List, Context);
				if (Updated && Commands->Form)
					UpdateShared(Commands, *Updated, Context);
				Project(Commands, Context);
			}
			catch (...)
			{
				ProjectionFailure(Commands, Commands->Session.lock(), std::current_exception(), Context);
				if (Context == TProjectionContext::Throwing)
					throw;
			}
		}

		static void Realized(TForm& Form)
		{
			if (Form.UseOwnerCommands_)
				return;
			const auto Commands = Form.Commands_;
			if (!Commands)
			{
				return;
			}
			Commands->Failed = false;
			Commands->Window = Form.GetHandle();
			Commands->Pending = true;
			Commands->AcceleratorsDirty = true;
			Project(Commands, TProjectionContext::Throwing);
		}

		static void Release(TForm& Form, bool Destroyed = false)
		{
			if (Form.UseOwnerCommands_)
				return;
			const auto Commands = Form.Commands_;
			TInputRetirement Input(Commands, true, true);
			if (!Commands)
			{
				return;
			}
			if (Commands->Window)
				if (auto* Embedded = TEmbeddedFrame::Get(Commands->Window))
					Embedded->ReleaseMenu();
			if (Commands->Main && Commands->Main->Native && !Destroyed)
				EndTracking(Commands);
			Form.ReleaseMainMenu(Commands->Window, Commands->Main ? Commands->Main->Native.get() : nullptr, Destroyed);
			if (Commands->Main)
			{
				Commands->Main->Native.reset();
				Commands->Main->Entries.clear();
				Commands->Main->Dirty = true;
				Commands->Main->StructureRecovery = false;
				Commands->Main->ContentPending.reset();
			}
			EndTracking(Commands);
			for (const auto& Weak : Commands->Popups)
				if (auto Popup = Weak.lock(); Popup && Popup->Form.GetIdentity() == Commands->Form.GetIdentity())
				{
					Popup->Native.reset();
					Popup->Entries.clear();
					Popup->Dirty = true;
					Popup->StructureRecovery = false;
					Popup->ContentPending.reset();
				}
			Commands->Accelerators.reset();
			Commands->Window = nullptr;
			Commands->Tracking = false;
			Commands->TrackingMenu.reset();
			Commands->NativeMenuLoop = false;
			Commands->NativeLoopDrain.reset();
		}

		static bool RawMenuCommand(const MSG& Message) noexcept
		{
			return Message.message == WM_COMMAND && !Message.lParam && !HIWORD(Message.wParam) &&
				LOWORD(Message.wParam) >= TNativeCommandIds::First && LOWORD(Message.wParam) < TNativeCommandIds::First + TNativeCommandIds::Count;
		}

		static bool MenuRequestCurrent(const TMenuCommandRequest& Request)
		{
			const auto& Commands = Request.Commands;
			const auto& Physical = Request.Physical;
			if (!Commands || !Request.Issued || !Physical || !Physical->Self || Physical->Window != Request.PhysicalWindow ||
				Physical->Generation != Request.Native || Physical->InputGeneration != Request.Input ||
				!TFormAccess::Eligible(*Physical->Self.Get()) || State(*Physical->Self.Get()) != Commands || !Commands->Form ||
				Commands->Window != Request.Window || Commands->CommandContext != Request.Context || Commands->RetiringInput)
				return false;
			const auto& Issued = *Request.Issued;
			const auto& Entry = Issued.Entry;
			auto* Item = Entry.Item.Get();
			if (!Item || Item->InputMeaning_ != Request.Meaning || Item->Kind_ != TMenuItemKind::Command ||
				Item->Action_.GetIdentity() != Entry.Action.GetIdentity() || Item->RetiredAction_)
				return false;
			const auto Menu = MenuState(*Item);
			if (!Menu || Menu->Form.Get() != Commands->Form.Get() || !Menu->Native || Menu->Dirty || !Menu->ContentPending.expired() ||
				Menu->Failed || Menu->Unavailable || !Commands->Ids.Matches(Entry.Id, Item->GetIdentity()))
				return false;
			const auto Installed = std::find_if(Menu->Entries.begin(), Menu->Entries.end(),
				[&](const auto& E)
				{
					return E.Id == Entry.Id && E.Item.GetIdentity() == Item->GetIdentity() && E.Lifetime == Entry.Lifetime;
				});
			if (Installed == Menu->Entries.end() || (Menu->Native->Rows[Installed - Menu->Entries.begin()].State & MFS_DISABLED))
				return false;
			if (Entry.Action.GetIdentity() &&
				(!Entry.Action || !Issued.List ||
					!TMenuActionScope{ Commands->Actions.Get(), Menu->Source.Get(), Commands->Form.Get() }.Includes(Issued.List.Get()) ||
					Entry.Action.Get()->GetActionList().Get() != Issued.List.Get() || Entry.Action.Get()->GetActionId() != Issued.ActionId))
				return false;
			for (auto* Node = Item; Node; Node = MenuItem(Node->GetOwner()))
				if (!Node->Visible_ || !Node->GetEnabled())
					return false;
			return true;
		}

		static TMenuCommandRequest CaptureMenu(TForm& Physical, std::uint16_t Id)
		{
			TMenuCommandRequest Request;
			Request.Commands = State(Physical);
			Request.Physical = Physical.Endpoint_;
			Request.PhysicalWindow = Physical.GetHandle();
			Request.Native = Request.Physical->Generation;
			Request.Input = Request.Physical->InputGeneration;
			if (const auto Commands = Request.Commands)
			{
				Request.Window = Commands->Window;
				Request.Context = Commands->CommandContext;
				const auto At = std::find_if(Commands->Issued.begin(), Commands->Issued.end(),
					[&](const auto& E)
					{
						return E.Entry.Id == Id;
					});
				if (At != Commands->Issued.end())
				{
					Request.Issued = *At;
					if (const auto* Item = At->Entry.Item.Get())
						Request.Meaning = Item->InputMeaning_;
				}
			}
			return Request;
		}

		static bool ExecuteLinked(TAction& Action, TComponent& Source)
		{
			const auto List = Action.GetActionList();
			if (!List)
				return false;
			const auto Form = List.Get()->Form_;
			const auto Origin = Form ? State(*Form.Get()) : nullptr;
			return List.Get()->ExecuteRequest(
				Action.GetActionId(), true, Origin, Origin ? Origin->Epoch : 0, {}, {}, true, TComponentRef<TComponent>(Source));
		}

		static bool ExecuteMenu(const TMenuCommandRequest& Request)
		{
			if (!MenuRequestCurrent(Request))
				return false;
			const auto& Issued = *Request.Issued;
			const auto& Entry = Issued.Entry;
			if (Entry.Action.GetIdentity())
				return Issued.List.Get()->ExecuteRequest(
					Issued.ActionId, true, Issued.List.Get() == Request.Commands->Actions.Get() ? Request.Commands : nullptr, Request.Commands->Epoch,
					[&]
					{
						return MenuRequestCurrent(Request);
					},
					{}, false, Entry.Item);
			auto* Item = Entry.Item.Get();
			if (Item->OnClick_.GetBindingKind() != TEventBindingKind::Empty && Item->OnClick_.GetReceiver())
			{
				::Dcl::Detail::ApplicationCallback(
					[&]
					{
						Item->OnClick_.Invoke();
					});
				return true;
			}
			return false;
		}

		static bool Message(TForm& Form, UINT Message, WPARAM W, LPARAM L)
		{
			const auto Commands = State(Form);
			if (!Commands)
			{
				return false;
			}
			if (Message == WM_COMMAND && (Commands->RetiringInput || !TFormAccess::Eligible(Form)))
				return true;
			if (Form.UseOwnerCommands_ && Message != WM_COMMAND)
				return false;
			if (Message == WM_ENTERMENULOOP)
			{
				struct TBoundary
				{
					TUiContext& Context;

					~TBoundary()
					{
						TAccessibilityAccess::Checkpoint(Context);
					}
				} Boundary{ Form.GetContext() };

				if (!Commands->NativeLoopDrain)
					Commands->NativeLoopDrain.emplace(NativeCommandDrain);
				Commands->NativeMenuLoop = true;
				TComponentRef<TForm> Live(Form);
				BeginMenuHelp(Form);
				if (!Live)
					return false;
				if (Commands->Tracking)
				{
					NotifyPopupTrack(Commands, true);
					return false;
				}
				Commands->Tracking = true;
				Commands->TrackingMenu = Commands->Main ? Commands->Main->Native : nullptr;
				Commands->ActiveMenu = Commands->TrackingMenu ? Commands->TrackingMenu->Handle() : nullptr;
				if (auto* Menu = MainMenu(Commands).Get())
				{
					::Dcl::Detail::ApplicationCallback(
						[&]
						{
							Menu->OnOpening_.Invoke();
						});
				}
				return false;
			}
			if (Message == WM_EXITMENULOOP)
			{
				struct TBoundary
				{
					TUiContext& Context;

					~TBoundary()
					{
						TAccessibilityAccess::Checkpoint(Context);
					}
				} Boundary{ Form.GetContext() };

				NotifyPopupTrack(Commands, false);
				Commands->NativeMenuLoop = false;
				Commands->ActiveMenu = nullptr;
				Commands->NativeLoopDrain.reset();
				if (!Commands->PopupWorkDepth)
				{
					Commands->Tracking = false;
					Commands->TrackingMenu.reset();
				}
				EndMenuHelp(Form);
				return false;
			}
			if (Message == WM_MENUSELECT && Commands->NativeMenuLoop)
			{
				TMenuItem* Selected = nullptr;
				const auto Flags = HIWORD(W);
				if (L && !(Flags & (MF_SEPARATOR | MF_SYSMENU)) && Commands->TrackingMenu)
				{
					for (const auto& Branch : Commands->TrackingMenu->Branches)
					{
						if (Branch.Handle != reinterpret_cast<HMENU>(L))
							continue;
						if (Flags & MF_POPUP)
						{
							if (LOWORD(W) < Branch.Members.size())
								Selected = Branch.Members[LOWORD(W)].Item.Get();
						}
						else
						{
							for (const auto& Member : Branch.Members)
								if (Member.Id == LOWORD(W))
								{
									Selected = Member.Item.Get();
									break;
								}
						}
						break;
					}
				}
				SelectMenuHelp(*ExistingSession(Form.GetContext()), Selected ? Selected->GetHint() : std::wstring_view{});
			}
			if (Message == WM_UNINITMENUPOPUP && Commands->ActiveMenu == reinterpret_cast<HMENU>(W))
			{
				Commands->ActiveMenu = nullptr;
				if (const auto Native = Commands->TrackingMenu)
					for (const auto& B : Native->Branches)
						if (B.Handle == reinterpret_cast<HMENU>(W))
						{
							Commands->ActiveMenu = B.Parent;
							break;
						}
			}
			if (Message == WM_INITMENU || Message == WM_INITMENUPOPUP)
			{
				Commands->ActiveMenu = reinterpret_cast<HMENU>(W);
				Update(Commands);
				return false;
			}
			if (Message == WM_COMMAND && !L)
			{
				if (HIWORD(W) == 1 && LOWORD(W) >= 0x1000 && LOWORD(W) <= 0x7fff)
				{
					auto* Frame = Commands->Translating;
					const bool Translated = Frame && !Frame->Delivered && Frame->Id == LOWORD(W);
					if (Translated)
					{
						Frame->Delivered = true;
					}
					if (Translated && Frame->Context != Commands->CommandContext)
						return true;
					if (auto* List = Commands->Actions.Get())
					{
						// An accelerator translation carries its own table identity. A queued
						// WM_COMMAND carries only the number, which may have been recycled.
						if (!Translated && PendingRetiredCommand(*List, LOWORD(W)))
							return true;
						const bool Current = !Translated ||
							(Frame->Window == Commands->Window && Frame->Epoch == Commands->Epoch && Frame->Table == Commands->Accelerators);
						if (Current && Translated && Frame->Menu)
						{
							ExecuteMenu(*Frame->Menu);
							return true;
						}
						List->ExecuteRequest(LOWORD(W), Current, Commands, Translated ? Frame->Epoch : Commands->Epoch,
							[Commands, Table = Translated ? Frame->Table : nullptr, Source = Form.Endpoint_, Window = Form.GetHandle(),
								Generation = Form.Endpoint_->Generation, InputGeneration = Form.Endpoint_->InputGeneration]
							{
								return (!Table || Commands->Accelerators == Table) && Source->Self && Source->Window == Window &&
									Source->Generation == Generation && Source->InputGeneration == InputGeneration &&
									TFormAccess::Eligible(*Source->Self.Get());
							},
							{});
					}
					return true;
				}
				if (RawMenuCommand(MSG{ Form.GetHandle(), Message, W, L }))
				{
					const auto Session = Commands->Session.lock();
					const auto* Pending = Session->PendingMenuMessage;
					if (Session->PendingMenuCommand && Pending && Pending->hwnd == Form.GetHandle() && Pending->message == Message &&
						Pending->wParam == W && Pending->lParam == L)
						ExecuteMenu(*Session->PendingMenuCommand);
					else
						ExecuteMenu(CaptureMenu(Form, LOWORD(W)));
					return true;
				}
			}
			return false;
		}

		static TCommandStamp Capture(TForm& Form)
		{
			const auto Commands = State(Form);
			return { Commands, Commands ? Commands->Epoch : 0, Commands ? Commands->Revision : 0, Commands ? Commands->CommandContext : 0,
				Commands ? Commands->Window : nullptr, Commands ? Commands->Accelerators : nullptr,
				Commands ? Commands->Actions : TComponentRef<TActionList>{} };
		}

		static bool Stale(const TCommandStamp& Stamp, const MSG& Message)
		{
			if (!Stamp.State || (!Keyboard(Message.message) && Message.message != WM_COMMAND))
			{
				return false;
			}
			return (!Stamp.State->Form || Stamp.State->Window != Stamp.Window || Stamp.State->Epoch != Stamp.Epoch);
		}

		static bool SemanticCurrent(TForm& Physical, const TCommandStamp& Stamp)
		{
			const auto Commands = State(Physical);
			return Commands == Stamp.State && (!Commands || Commands->CommandContext == Stamp.Context);
		}

		struct TShortcutInput
		{
			const MSG& Message;
			std::array<BYTE, 256> Keys;
			TShortcut Chord;

			explicit TShortcutInput(const MSG& M)
				: Message(M)
			{
				if (!GetKeyboardState(Keys.data()))
					NativeError("Read keyboard state for command input");
				Chord = { static_cast<std::uint16_t>(M.wParam), Down(VK_CONTROL), Down(VK_SHIFT), Down(VK_MENU) };
			}

			bool Down(UINT Key) const
			{
				return (Keys[Key] & 0x80) != 0;
			}

			bool KeyDown() const
			{
				return Message.message == WM_KEYDOWN || Message.message == WM_SYSKEYDOWN;
			}

			bool AltGrText() const
			{
				if (!KeyDown() || !Down(VK_RMENU) || !Chord.Control)
					return false;
				// Probe the active layout without consuming a pending dead key before TranslateMessage.
				constexpr UINT PreserveKeyboardState = 4;
				wchar_t Text[8]{};
				const int Count = ToUnicodeEx(static_cast<UINT>(Message.wParam), LOBYTE(HIWORD(Message.lParam)), Keys.data(), Text,
					static_cast<int>(std::size(Text)), PreserveKeyboardState, GetKeyboardLayout(0));
				return Count < 0 || (Count > 0 && Text[0] >= L' ' && Text[0] != 127);
			}

			bool TextInputKey() const
			{
				if (AltGrText())
					return true;
				const HWND Focus = GetFocus();
				std::array<wchar_t, 64> Class{};
				if (!Focus || !GetClassNameW(Focus, Class.data(), static_cast<int>(Class.size())) || _wcsicmp(Class.data(), L"EDIT") != 0)
					return false;
				const auto Key = Message.wParam;
				return Key == VK_RETURN || Key == VK_ESCAPE || Key == VK_TAB || Key == VK_DELETE || Key == VK_BACK ||
					(Chord.Control && (Key == 'Z' || Key == 'Y' || Key == 'X' || Key == 'C' || Key == 'V' || Key == 'A'));
			}

			const ACCEL* Match(const std::shared_ptr<TAccelerators>& Table) const
			{
				if (!Table || !KeyDown())
					return nullptr;
				const auto Modifiers = ShortcutModifiers(Chord);
				for (const auto& Entry : Table->Entries)
				{
					if (Entry.key == Message.wParam && (Entry.fVirt & (FCONTROL | FSHIFT | FALT)) == Modifiers)
						return &Entry;
				}
				return nullptr;
			}
		};

		static bool InstalledMenuMnemonic(const std::shared_ptr<TFormCommands>& Commands, wchar_t Key)
		{
			const auto Menu = Commands->Main;
			if (!Menu || !Menu->Native || Menu->Dirty || Menu->Failed || Menu->Unavailable || !Menu->ContentPending.expired())
				return false;
			CharUpperBuffW(&Key, 1);
			for (std::size_t I = 0; I < Menu->Entries.size(); ++I)
				if (Menu->Entries[I].Parent == Menu->Native->Handle())
				{
					wchar_t Mnemonic = ParseCaption(Menu->Native->Rows[I].Caption, true).Mnemonic;
					if (Mnemonic)
					{
						CharUpperBuffW(&Mnemonic, 1);
						if (Mnemonic == Key)
							return true;
					}
				}
			return false;
		}

		static bool MenuMnemonic(const std::shared_ptr<TFormCommands>& Commands, const TShortcutInput& Input)
		{
			const auto& Message = Input.Message;
			if (!MainMenu(Commands) || (Message.message != WM_SYSKEYDOWN && Message.message != WM_SYSCHAR) || !Input.Chord.Alt ||
				Input.Chord.Control || Input.Chord.Shift)
				return false;
			const wchar_t Key = Message.message == WM_SYSCHAR
				? static_cast<wchar_t>(Message.wParam)
				: static_cast<wchar_t>(MapVirtualKeyW(static_cast<UINT>(Message.wParam), MAPVK_VK_TO_CHAR));
			return InstalledMenuMnemonic(Commands, Key);
		}

		static std::optional<TMenuCommandRequest> MenuShortcut(TForm& Physical, const std::shared_ptr<TFormCommands>& C, const TShortcutInput& Input)
		{
			if (!C->Main || !Input.KeyDown() || MenuMnemonic(C, Input))
				return {};
			for (const auto& Entry : C->Main->Entries)
				if (Entry.Action && Entry.Action.Get()->Shortcut_ == Input.Chord)
				{
					auto Request = CaptureMenu(Physical, Entry.Id);
					if (MenuRequestCurrent(Request))
						return Request;
				}
			return {};
		}

		static TQueuedShortcut CaptureShortcut(TForm& Physical, const TCommandStamp& Stamp, const MSG& Message)
		{
			const auto Commands = State(Physical);
			if (!Commands || Commands != Stamp.State || Stale(Stamp, Message) || !TFormAccess::Eligible(Physical) || Physical.GetNativePopupActive())
				return {};
			const TShortcutInput Input(Message);
			if (Input.TextInputKey() || MenuMnemonic(Commands, Input))
				return {};
			if (const auto Session = Commands->Session.lock(); Session && Composing(*Session))
				return {};
			if (auto Menu = MenuShortcut(Physical, Commands, Input))
				return { Stamp, Menu->Issued->Entry.Action, std::move(Menu) };
			if (!Stamp.Actions)
				return {};
			const auto* At = Input.Match(Stamp.Table);
			if (!At)
				return {};
			const auto Action = Stamp.Actions.Get()->Find(At->cmd);
			if (!Action || !Action.Get()->GetEnabled())
				return {};
			return { Stamp, Action, {} };
		}

		static bool ShortcutCurrent(TForm& Physical, const TQueuedShortcut& Request)
		{
			const auto& Stamp = Request.Stamp;
			const auto Commands = State(Physical);
			return Commands && Commands == Stamp.State && Commands->Form && Commands->Window == Stamp.Window && Commands->Epoch == Stamp.Epoch &&
				Commands->Revision == Stamp.Revision && Commands->CommandContext == Stamp.Context && Commands->Accelerators == Stamp.Table &&
				Commands->Actions.GetIdentity() == Stamp.Actions.GetIdentity() && Request.Action &&
				(Request.Menu ? MenuRequestCurrent(*Request.Menu) : Stamp.Actions && Request.Action.Get()->GetOwner() == Stamp.Actions.Get()) &&
				TFormAccess::Eligible(Physical) && !Physical.GetNativePopupActive();
		}

		static void DispatchShortcut(TForm& Physical, const TQueuedShortcut& Request, const std::function<bool()>& Current)
		{
			const auto Valid = [&]
			{
				return Current() && ShortcutCurrent(Physical, Request);
			};
			if (!Valid())
				return;
			if (Request.Menu)
			{
				ExecuteMenu(*Request.Menu);
				return;
			}
			Request.Stamp.Actions.Get()->ExecuteRequest(
				Request.Action.Get()->GetActionId(), true, Request.Stamp.State, Request.Stamp.Epoch, Valid, {});
		}

		static bool Composing(const TNativeSession& Session)
		{
			const auto Focus = GetFocus();
			for (const auto& Weak : Session.Widgets)
				if (auto Widget = Weak.lock(); Widget && Widget->Composing)
				{
					if (auto* Control = Widget->Self.Get();
						Control && Control->HandleAllocated() && (Control->GetHandle() == Focus || Widget->Editor == Focus))
						return true;
				}
			return false;
		}

		static std::optional<TShortcut> ApplicationShortcut(TNativeSession& Session, TForm& Form, const MSG& Message)
		{
			if ((Message.message != WM_KEYDOWN && Message.message != WM_SYSKEYDOWN) || Message.wParam > 0xff || Form.GetNativePopupActive() ||
				Composing(Session))
				return {};
			const TShortcutInput Input(Message);
			const auto Commands = State(Form);
			if (Input.TextInputKey() || (Commands && MenuMnemonic(Commands, Input)))
				return {};
			const auto& Chord = Input.Chord;
			if (Chord.Key == VK_SHIFT || Chord.Key == VK_CONTROL || Chord.Key == VK_MENU || (Chord.Key == VK_F10 && Chord.Shift))
				return {};
			return Chord;
		}

		static bool HasExecuteReceiver(TAction& Action)
		{
			if (Action.GetOnExecute().GetReceiver())
				return true;
			const auto Session = ExistingSession(Action.GetContext());
			return Session && Session->ApplicationEvents.HasListener(&TApplicationEvents::GetOnActionExecute);
		}

		static bool Translate(TForm& Form, MSG& Message, const TCommandStamp& Stamp)
		{
			const auto Commands = State(Form);
			if (!Commands || !Commands->Window || (!MainMenu(Commands) && !Commands->Actions) || !Keyboard(Message.message))
			{
				return false;
			}
			if (!TFormAccess::Eligible(Form) || (Message.hwnd != Form.GetHandle() && !IsChild(Form.GetHandle(), Message.hwnd)))
			{
				return false;
			}
			const TShortcutInput Input(Message);
			if (Input.TextInputKey())
			{
				return false;
			}
			if (const auto Session = Commands->Session.lock(); Session && Composing(*Session))
				return false;
			const bool Retired = Commands != Stamp.State || Stale(Stamp, Message) || Commands->Accelerators != Stamp.Table;
			const auto Table = Commands->Accelerators;
			const auto* Captured = Input.Match(Stamp.Table);
			const auto* Entry = Table == Stamp.Table ? Captured : Input.Match(Table);
			if (!SemanticCurrent(Form, Stamp) && (Captured || Entry))
				return true;
			if (Retired && Captured)
			{
				if (auto* List = Stamp.Actions.Get())
					List->ExecuteRequest(Captured->cmd, false, Stamp.State, Stamp.Epoch, {}, {});
				return true;
			}
			if (Retired && Entry)
				return true;
			// A menu item for the same action still goes through native accelerator translation.
			// The translated command carries the item so it can validate both bindings at delivery.
			const auto Menu = MenuShortcut(Form, Commands, Input);
			if (Menu)
			{
				if (Retired || !SemanticCurrent(Form, Stamp) || Commands->Revision != Stamp.Revision)
					return true;
				if (!Entry || Menu->Issued->List.Get() != Commands->Actions.Get() || Menu->Issued->ActionId != Entry->cmd)
				{
					ExecuteMenu(*Menu);
					return true;
				}
			}
			if (Entry && !MenuMnemonic(Commands, Input))
			{
				TTranslatedCommand Frame{ Entry->cmd, Commands->Epoch, Commands->CommandContext, Commands->Window, false, Table,
					Menu ? &*Menu : nullptr };
				auto* Previous = std::exchange(Commands->Translating, &Frame);

				struct TRestore
				{
					TFormCommands& State;
					TTranslatedCommand* Previous;

					~TRestore()
					{
						State.Translating = Previous;
					}
				} Restore{ *Commands, Previous };

				return TranslateAcceleratorW(Form.GetHandle(), Table->Handle, &Message) != 0;
			}
			if (Message.wParam == VK_F10 && Input.Chord.Shift &&
				(Message.message == WM_KEYDOWN || Message.message == WM_KEYUP || Message.message == WM_SYSKEYDOWN || Message.message == WM_SYSKEYUP))
				return false;
			const bool MenuKey = Message.message == WM_SYSKEYDOWN || Message.message == WM_SYSKEYUP ||
				((Message.message == WM_KEYDOWN || Message.message == WM_KEYUP) && Message.wParam == VK_F10);
			if (MenuKey && !Input.Chord.Control)
			{
				TranslateMessage(&Message);
				DefWindowProcW(Commands->Window, Message.message, Message.wParam, Message.lParam);
				return true;
			}
			return false;
		}
	};

	std::unique_ptr<TActionList::TPreparedOwnershipChange> TCommandAccess::PrepareActionMembership(
		TActionList& List, const TActionList::TOwnershipChange& Change)
	{
		return std::make_unique<TActionMembershipPlan>(List, Change);
	}

	bool TCommandAccess::CompleteMenuRefresh(const std::shared_ptr<TFormCommands>& Commands) noexcept
	{
		if (const auto Pending = Commands->StructurePending.lock(); Pending && Pending->Current())
			return true;
		TProjectionFailureScope Projection(TDeferredFailureSource::Menus);
		try
		{
			TMenuOwnershipPlan Refresh(TMenuItem::TOwnershipChange{ nullptr, nullptr, {}, 0 }, nullptr, Commands);
			Refresh.Publish();
			Refresh.Complete();
			return true;
		}
		catch (...)
		{
			ReportCommandProjectionFailure(
				Commands->Session.lock(), std::current_exception(), TProjectionContext::Reporting, TDeferredFailureSource::Menus);
			if (const auto Pending = Commands->StructurePending.lock())
				Pending->Retire();
			return false;
		}
	}

	void TCommandAccess::RecoverMenuStructure(const std::shared_ptr<TFormCommands>& Commands) noexcept
	{
		if (!Commands || Commands->Working || Commands->Failed || !Commands->StructurePending.expired())
			return;
		const auto Session = Commands->Session.lock();
		bool Pending = false;
		const auto Observe = [&](const std::shared_ptr<TMenuState>& Menu)
		{
			if (Menu && Menu->StructureRecovery && Menu->Form.Get() == Commands->Form.Get() && Menu->StructureRecoveryTurn != Session->DeferredTurn)
			{
				Menu->StructureRecoveryTurn = Session->DeferredTurn;
				Pending = true;
			}
		};
		Observe(Commands->Main);
		for (const auto& Weak : Commands->Popups)
			Observe(Weak.lock());
		if (!Pending)
			return;
		TProjectionFailureScope Projection(TDeferredFailureSource::Menus);
		try
		{
			TMenuOwnershipPlan Recovery(TMenuItem::TOwnershipChange{ nullptr, nullptr, {}, 0 }, nullptr, Commands, true);
			Recovery.Publish();
			Recovery.Complete();
		}
		catch (...)
		{
			ReportCommandProjectionFailure(Session, std::current_exception(), TProjectionContext::Reporting, TDeferredFailureSource::Menus);
		}
	}

	bool TMenuState::IdentityCurrent(const TComponent& Item, const TComponent& Root, const void* Binding) const noexcept
	{
		if (Source.Get() != &Root)
			return false;
		return TCommandAccess::MenuRoot(Item) == &Root && Form && TCommandAccess::State(*Form.Get()).get() == Binding;
	}

	void MenuAuthoredAccessibilityChanged(TMenuItem& Item)
	{
		TCommandAccess::MenuAuthoredChanged(Item);
	}

	std::wstring MenuShortcutText(const TShortcut& Value)
	{
		return TCommandAccess::ShortcutText(Value);
	}

	TMenuPresentation DesignMenuPresentation(TMenuItem& Item)
	{
		const auto Action = Item.GetAction();
		return TCommandAccess::MenuPresentation(Item, { Action ? Action.Get()->GetActionList().Get() : nullptr });
	}

	std::shared_ptr<void> RetainMainMenuProjection(TForm& Form)
	{
		const auto Commands = TCommandAccess::State(Form);
		return Commands->Main ? Commands->Main->Native : nullptr;
	}

	void TCommandTestAccess::Fail(TCommandFault Fault, unsigned After)
	{
		CommandFault = Fault;
		CommandFaultAfter = After;
	}

	TCommandCounts TCommandTestAccess::Counts()
	{
		return CommandCounts;
	}

	TCommandTestAccess::TMenuPresentationCounts TCommandTestAccess::MenuPresentations()
	{
#ifdef DCL_RUNTIME_INSTRUMENTED
		return MenuPresentationCounts;
#else
		return {};
#endif
	}

	TCommandTestAccess::TMenuAnnotationView TCommandTestAccess::MenuAnnotationView(TForm& Form, HMENU Menu, DWORD Child)
	{
		TMenuAnnotationView Result;
#ifdef DCL_RUNTIME_INSTRUMENTED
		const auto State = TCommandAccess::State(Form);
		std::shared_ptr<TNativeMenu> Native;
		const auto Select = [&](const std::shared_ptr<TMenuState>& Candidate)
		{
			if (!Candidate || Candidate->Form.Get() != State->Form.Get() || !Candidate->Native)
				return;
			if (std::none_of(Candidate->Native->Branches.begin(), Candidate->Native->Branches.end(),
					[&](const auto& Branch)
					{
						return Branch.Handle == Menu;
					}))
				return;
			if (Native && Native != Candidate->Native)
				throw std::logic_error("Menu annotation observation has ambiguous native ownership.");
			Native = Candidate->Native;
		};
		Select(State->Main);
		for (const auto& Weak : State->Popups)
			Select(Weak.lock());
		if (!Native)
			throw std::invalid_argument("Menu annotation observation requires an installed native branch.");
		const auto& Owner = Native->Annotations;
		if (Owner.Slots.size() > 128)
			throw std::logic_error("Menu annotation observation bound exceeded.");
		for (std::size_t I = 0; I < Owner.Slots.size(); ++I)
		{
			const auto& Slot = Owner.Slots[I];
			if (Slot.Menu != Menu)
				continue;
			Result.Slots.push_back({ I, Slot.Menu, Slot.Child, Slot.Item.GetIdentity(), Slot.Kind, Slot.Registered, Slot.Registering,
				Slot.Applied.Role, Slot.Applied.Name, &Owner.Slots, Slot.Applied.Description, Slot.Applied.FullDescription, Slot.Applied.Accelerator,
				Slot.Applied.Mask(), Slot.SetCalls, Slot.ClearCalls, Slot.SetResult, Slot.ClearResult, Slot.Caption, Slot.Shortcut,
				Slot.Item.Get()->GetAccessibleRole() == TAccessibleRole::Auto
					? (Slot.Kind == TMenuItemKind::Separator ? TAccessibleRole::Separator : TAccessibleRole::MenuItem)
					: Slot.Item.Get()->GetAccessibleRole(),
				Slot.NativeRole, Slot.Server });
		}
		if (!Owner.Services)
		{
			Result.Compose = S_FALSE;
			Result.RoleCode = Result.NameCode = S_OK;
			return Result;
		}
		TMenuAnnotationServer* Server = nullptr;
		for (const auto& Slot : Owner.Slots)
			if (Slot.Menu == Menu && Slot.Child == Child)
			{
				Server = Slot.Server;
				break;
			}
		BYTE* Identity = nullptr;
		DWORD Length = 0;
		Result.Compose = Owner.Services->ComposeHmenuIdentityString(Menu, Child, &Identity, &Length);
		if (SUCCEEDED(Result.Compose) && Server)
		{
			const auto Props = TMenuAnnotations::Properties();
			for (std::size_t I = 0; I < Props.size(); ++I)
			{
				auto& Answer = Result.Answers[I];
				VARIANT Value{};
				Answer.Code = Server->GetPropValue(Identity, Length, Props[I], &Value, &Answer.Has);
				Answer.Type = Value.vt;
				if (Value.vt == VT_I4)
					Answer.Number = Value.lVal;
				if (Value.vt == VT_BSTR)
					Answer.Text.assign(Value.bstrVal, SysStringLen(Value.bstrVal));
				VariantClear(&Value);
			}
		}
		const auto& Role = Result.Answers[3];
		const auto& Name = Result.Answers[0];
		Result.RoleCode = Role.Code;
		Result.NameCode = Name.Code;
		Result.HasRole = Role.Has;
		Result.HasName = Name.Has;
		Result.RoleType = Role.Type;
		Result.NameType = Name.Type;
		Result.Role = Role.Number;
		Result.Name = Name.Text;
		CoTaskMemFree(Identity);
#else
		(void)Form;
		(void)Menu;
		(void)Child;
#endif
		return Result;
	}

	std::vector<TCommandTestAccess::TMenuAnnotationSlotView> TCommandTestAccess::MenuAnnotationSlots(TForm& Form)
	{
		std::vector<TMenuAnnotationSlotView> Result;
#ifdef DCL_RUNTIME_INSTRUMENTED
		const auto State = TCommandAccess::State(Form);
		if (!State->Main || !State->Main->Native)
			return Result;
		const auto& Owner = State->Main->Native->Annotations;
		if (Owner.Slots.size() > 128)
			throw std::logic_error("Menu annotation observation bound exceeded.");
		for (std::size_t I = 0; I < Owner.Slots.size(); ++I)
		{
			const auto& Slot = Owner.Slots[I];
			Result.push_back({ I, Slot.Menu, Slot.Child, Slot.Item.GetIdentity(), Slot.Kind, Slot.Registered, Slot.Registering, Slot.Applied.Role,
				Slot.Applied.Name, &Owner.Slots, Slot.Applied.Description, Slot.Applied.FullDescription, Slot.Applied.Accelerator,
				Slot.Applied.Mask(), Slot.SetCalls, Slot.ClearCalls, Slot.SetResult, Slot.ClearResult, Slot.Caption, Slot.Shortcut,
				Slot.Item.Get()->GetAccessibleRole() == TAccessibleRole::Auto
					? (Slot.Kind == TMenuItemKind::Separator ? TAccessibleRole::Separator : TAccessibleRole::MenuItem)
					: Slot.Item.Get()->GetAccessibleRole(),
				Slot.NativeRole, Slot.Server });
		}
#else
		(void)Form;
#endif
		return Result;
	}

	TCommandTestAccess::TMenuLifetimeObserver TCommandTestAccess::ObserveMenuLifetimes(TMenuLifetimeObserver Observer)
	{
#ifdef DCL_RUNTIME_INSTRUMENTED
		return std::exchange(MenuLifetimeObserver, Observer);
#else
		(void)Observer;
		return nullptr;
#endif
	}

	TCommandTestAccess::TAnnotationCounts TCommandTestAccess::AnnotationCounts()
	{
#ifdef DCL_RUNTIME_INSTRUMENTED
		return MenuAnnotationCounts;
#else
		return {};
#endif
	}

	TCommandTestAccess::TAnnotationObserver TCommandTestAccess::ObserveAnnotations(TAnnotationObserver Observer)
	{
#ifdef DCL_RUNTIME_INSTRUMENTED
		return std::exchange(MenuAnnotationObserver, Observer);
#else
		(void)Observer;
		return nullptr;
#endif
	}

	bool TCommandTestAccess::Pending(TForm& F)
	{
		return TCommandAccess::State(F)->Pending;
	}

	TCommandTestAccess::TPendingObservation TCommandTestAccess::ObservePending(TForm& F)
	{
		const auto State = TCommandAccess::State(F);
		return { State->Revision, State->Epoch, State->Pending, State->WakeQueued, State->Failed, State->Main && State->Main->Failed,
			State->Main && State->Main->StructureRecovery };
	}
#ifdef DCL_RUNTIME_INSTRUMENTED
	TCommandTestAccess::TMenuStructureWorkCounts TCommandTestAccess::MenuStructureWorkCounts() noexcept
	{
		return MenuStructureCounts;
	}

	TCommandTestAccess::TMenuRangeObservation TCommandTestAccess::ExerciseMenuAnnotationRange(TForm& Form, HMENU Parent, DWORD First, DWORD Last)
	{
		const auto Commands = TCommandAccess::State(Form);
		const auto Menu = Commands->Main;
		const auto Native = Menu->Native;
		auto& Ledger = Native->Annotations;
		if (Ledger.Slots.size() > 128)
			throw std::logic_error("Menu annotation range observation bound exceeded.");
		const auto Before = MenuAnnotationSlots(Form);
		const auto CountsBefore = MenuAnnotationCounts;

		struct TRelease
		{
			void operator()(TMenuAnnotationServer* P) const noexcept
			{
				P->Release();
			}
		};

		struct TRetained
		{
			HMENU Menu;
			DWORD Child;
			std::unique_ptr<TMenuAnnotationServer, TRelease> Server;
		};

		std::vector<TRetained> Retained;
		for (auto& Slot : Ledger.Slots)
			if (Slot.Menu == Parent && Slot.Child >= First && Slot.Child <= Last && Slot.Server)
			{
				Retained.reserve(Retained.size() + 1);
				Slot.Server->AddRef();
				Retained.push_back({ Slot.Menu, Slot.Child, std::unique_ptr<TMenuAnnotationServer, TRelease>(Slot.Server) });
			}
		TMenuRangeObservation Result{};
		Result.Retained = static_cast<unsigned>(Retained.size());
		Result.StaleQuiet = !Ledger.ClearPositions(Parent, First, Last,
								[]
								{
									return false;
								}) &&
			MenuAnnotationCounts.LifetimeClears == CountsBefore.LifetimeClears;
		const auto Current = [&]
		{
			return Commands->Form && Menu->Source && Menu->Native == Native;
		};
		TCommandAccess::Publication(Form.GetContext(),
			[&]
			{
				Result.Completed = Ledger.ClearPositions(Parent, First, Last, Current);
				Result.OutsideUnchanged = true;
				Result.Cleared = true;
				const auto After = MenuAnnotationSlots(Form);
				for (std::size_t I = 0; I < Before.size(); ++I)
				{
					const auto& B = Before[I];
					const auto& A = After[I];
					if (B.Menu == Parent && B.Child >= First && B.Child <= Last)
						Result.Cleared = Result.Cleared && !A.Registered && !A.Server && A.Mask == 0;
					else
						Result.OutsideUnchanged = Result.OutsideUnchanged && A.Registered == B.Registered && A.Server == B.Server &&
							A.Mask == B.Mask && A.SetCalls == B.SetCalls && A.ClearCalls == B.ClearCalls;
				}
				Result.RetainedEmpty = true;
				for (const auto& Hold : Retained)
				{
					BYTE* Identity = nullptr;
					DWORD Length = 0;
					TMenuAnnotations::Check(
						Ledger.Services->ComposeHmenuIdentityString(Hold.Menu, Hold.Child, &Identity, &Length), "Range fixture identity");
					for (const auto& Property : TMenuAnnotations::Properties())
					{
						VARIANT Value{};
						BOOL Has = TRUE;
						const auto H = Hold.Server->GetPropValue(Identity, Length, Property, &Value, &Has);
						Result.RetainedEmpty = Result.RetainedEmpty && H == S_OK && !Has && Value.vt == VT_EMPTY;
						VariantClear(&Value);
						++Result.RetainedProperties;
					}
					CoTaskMemFree(Identity);
				}
				Result.Restored = TCommandAccess::Annotate(Native, Commands, Current);
			});
		Result.ClearCalls = MenuAnnotationCounts.LifetimeClears - CountsBefore.LifetimeClears;
		Result.SetCalls = MenuAnnotationCounts.Sets - CountsBefore.Sets;
		return Result;
	}

	TCommandTestAccess::TMenuStorageObservation TCommandTestAccess::ExerciseMenuStorage()
	{
		const auto Before = CommandCounts;
		TMenuStorageObservation Result{};
		{
			auto Left = std::make_unique<TNativeMenuStorage>(false, &Result);
			auto Right = std::make_unique<TNativeMenuStorage>(false, &Result);
			auto Child = std::make_unique<TNativeMenuStorage>(false, &Result);
			auto Leaf = std::make_unique<TNativeMenuStorage>(false, &Result);
			const auto L = Left->Handle(), R = Right->Handle(), C = Child->Handle(), F = Leaf->Handle();
			const auto Attach = [](TNativeMenuStorage& Parent, std::unique_ptr<TNativeMenuStorage>& Node)
			{
				Parent.ReserveChildren(1);
				MENUITEMINFOW Info{};
				Info.cbSize = sizeof(Info);
				Info.fMask = MIIM_SUBMENU;
				Info.hSubMenu = Node->Handle();
				if (!InsertMenuItemW(Parent.Handle(), 0, TRUE, &Info))
					NativeError("Storage fixture insert");
				Parent.Attach(std::move(Node));
			};
			Attach(*Child, Leaf);
			Attach(*Left, Child);
			Result.Attached = GetSubMenu(L, 0) == C && GetSubMenu(C, 0) == F;
			if (!RemoveMenu(L, 0, MF_BYPOSITION))
				NativeError("Storage fixture detach");
			Child = Left->Detach(C);
			Result.Detached = GetMenuItemCount(L) == 0 && IsMenu(C) && GetSubMenu(C, 0) == F;
			Attach(*Right, Child);
			Result.Reattached = GetSubMenu(R, 0) == C && GetSubMenu(C, 0) == F;
			Left.reset();
			Result.OldParentDestroyed = !IsMenu(L) && IsMenu(R) && IsMenu(C) && IsMenu(F);
			if (!RemoveMenu(R, 0, MF_BYPOSITION))
				NativeError("Storage fixture second detach");
			Child = Right->Detach(C);
			Right.reset();
			Result.DetachedSurvives = !IsMenu(R) && IsMenu(C) && GetSubMenu(C, 0) == F;
			Child.reset();
			Result.NewParentDestroyed = !IsMenu(C) && !IsMenu(F);
		}
		Result.Created = CommandCounts.MenusCreated - Before.MenusCreated;
		Result.Destroyed = CommandCounts.MenusDestroyed - Before.MenusDestroyed;
		return Result;
	}

	std::vector<TCommandTestAccess::TMenuBranchObservation> TCommandTestAccess::NativeMenuBranches(TForm& Form, HMENU Handle)
	{
		std::vector<TMenuBranchObservation> Result;
		const auto State = TCommandAccess::State(Form);
		if (!State || !Handle)
			return Result;
		std::shared_ptr<TNativeMenu> Native;
		if (State->Main && State->Main->Native && State->Main->Native->Handle() == Handle)
			Native = State->Main->Native;
		if (!Native)
			for (const auto& Weak : State->Popups)
				if (const auto Menu = Weak.lock(); Menu && Menu->Native && Menu->Native->Handle() == Handle)
				{
					Native = Menu->Native;
					break;
				}
		if (!Native)
			return Result;
		std::size_t Count = Native->Branches.size();
		for (const auto& Branch : Native->Branches)
			Count += Branch.Members.size();
		if (Count > 128)
			throw std::logic_error("Native menu branch observation bound exceeded.");
		Result.reserve(Native->Branches.size());
		for (const auto& Branch : Native->Branches)
		{
			TMenuBranchObservation View{ Branch.Source.GetIdentity(), Branch.Handle, Branch.Parent, {} };
			View.Members.reserve(Branch.Members.size());
			for (const auto& Member : Branch.Members)
				View.Members.push_back({ Member.Item.GetIdentity(), Member.Kind, Member.Id, Member.Submenu });
			Result.push_back(std::move(View));
		}
		return Result;
	}
#endif
	std::vector<TCommandTestAccess::TMenuCandidateObservation> TCommandTestAccess::MenuCandidates(TForm& Form)
	{
		std::vector<TMenuCandidateObservation> Result;
#ifdef DCL_RUNTIME_INSTRUMENTED
		const auto State = TCommandAccess::State(Form);
		if (!State->Main || !State->Main->Native)
			return Result;
		const auto Menu = State->Main;
		const auto Native = Menu->Native;
		if (Native->Annotations.Slots.size() > 128)
			throw std::logic_error("Menu candidate observation bound exceeded.");
		const auto Frame = TMenuFrameBasis::Read(Form.GetHandle());
		for (std::size_t I = 0; I < Native->Annotations.Slots.size(); ++I)
		{
			const auto& Slot = Native->Annotations.Slots[I];
			const auto& Item = *Slot.Item.Get();
			const auto Kind = Item.GetKind();
			std::wstring Caption(Item.GetCaption()), Shortcut;
			if (const auto* Action = Item.GetAction().Get())
				if (const auto Key = Action->GetShortcut())
					Shortcut = TCommandAccess::ShortcutText(*Key);
			const auto Parsed = ParseCaption(Caption).Text;
			TMenuAnnotationValues Values;
			if (Kind != TMenuItemKind::Submenu)
			{
				const auto Name = Item.GetAccessibleName(), Description = Item.GetAccessibleDescription();
				const auto Role = Item.GetAccessibleRole();
				auto NativeName = Parsed;
				if (!Shortcut.empty())
					NativeName += L"	" + Shortcut;
				if (const auto* Text = std::get_if<TExplicitAccessibleText>(&Name))
				{
					if (Text->Text != NativeName)
						Values.Name = Text->Text;
				}
				else if (!Shortcut.empty())
					Values.Name = Parsed;
				if (const auto* Text = std::get_if<TExplicitAccessibleText>(&Description); Text && !Text->Text.empty())
				{
					Values.Description = Text->Text;
					Values.FullDescription = Text->Text;
				}
				const auto NativeRole =
					Kind == TMenuItemKind::Separator && Slot.Menu != Native->Handle() ? ROLE_SYSTEM_SEPARATOR : ROLE_SYSTEM_MENUITEM;
				const auto Effective = Role == TAccessibleRole::Auto
					? (Kind == TMenuItemKind::Separator ? ROLE_SYSTEM_SEPARATOR : ROLE_SYSTEM_MENUITEM)
					: AccessibleLegacyRole(Role);
				if (Effective != NativeRole)
					Values.Role = Effective;
				if (!Shortcut.empty())
					Values.Accelerator = Shortcut;
			}
			const unsigned Differences = (Values.Name != Slot.Applied.Name ? 1u : 0u) | (Values.Description != Slot.Applied.Description ? 2u : 0u) |
				(Values.FullDescription != Slot.Applied.FullDescription ? 4u : 0u) | (Values.Role != Slot.Applied.Role ? 8u : 0u) |
				(Values.Accelerator != Slot.Applied.Accelerator ? 16u : 0u);
			if (!Shortcut.empty())
				Caption += L"	" + Shortcut;
			bool NativeDifference = false;
			for (std::size_t E = 0; E < Menu->Entries.size(); ++E)
				if (Menu->Entries[E].AnnotationSlot == I)
				{
					const auto Flags =
						static_cast<UINT>((Item.GetEnabled() ? MFS_ENABLED : MFS_DISABLED) | (Item.GetChecked() ? MFS_CHECKED : MFS_UNCHECKED));
					NativeDifference = Caption != Native->Rows.at(E).Caption || Flags != Native->Rows.at(E).State;
					break;
				}
			Result.push_back({ Slot.Menu, Slot.Child, I, Slot.Applied.Mask(), Values.Mask(), Differences, Slot.Registered,
				Slot.Registered != (Values.Mask() != 0), Slot.Kind != Kind, NativeDifference, !Native->Basis || *Native->Basis != Frame,
				Native->Dpi != Form.GetWindowDpi(), Slot.Server });
		}
#else
		(void)Form;
#endif
		return Result;
	}

	bool TCommandTestAccess::EmptyInvalidationPlan(TForm& Form)
	{
		const auto Plan = TCommandAccess::PrepareInvalidation(TCommandAccess::State(Form), true);
		return !Plan.State && Plan.CompoundViews.empty() && Plan.SingleViews.empty() && !Plan.PopupConsumers && !Plan.Menu &&
			!Plan.DesignActions.GetIdentity() && Plan.Claims.empty();
	}

	std::size_t TCommandTestAccess::PopupConsumerCount(const TContextMenu& Menu)
	{
		const auto State = TCommandAccess::MenuState(const_cast<TContextMenu&>(Menu));
		const auto Consumers = State->Consumers;
		if (!Consumers)
			return 0;
		return std::count_if(Consumers->begin(), Consumers->end(),
			[](const auto& Ref)
			{
				return static_cast<bool>(Ref);
			});
	}
#ifdef DCL_RUNTIME_INSTRUMENTED
	HACCEL TCommandTestAccess::Accelerators(TForm& Form)
	{
		const auto& Table = TCommandAccess::State(Form)->Accelerators;
		return Table ? Table->Handle : nullptr;
	}

	void TCommandTestAccess::InvalidateAcceleratorsForTesting(TForm& Form)
	{
		const auto Plan = TCommandAccess::PrepareInvalidation(TCommandAccess::State(Form), true);
		Plan.CheckCurrent();
		TCommandAccess::Invalidate(Plan);
	}

	bool TCommandTestAccess::InstalledMenuMnemonic(TForm& Form, wchar_t Key)
	{
		return TCommandAccess::InstalledMenuMnemonic(TCommandAccess::State(Form), Key);
	}

	std::array<std::uint64_t, 3> TCommandTestAccess::NativeIdentityCounts(TForm& F)
	{
		const auto C = TCommandAccess::State(F);
		return { C->Ids.LiveCount(), C->Ids.Revision(), C->Issued.size() };
	}

	std::array<std::uint64_t, 3> TCommandTestAccess::NativeIdentityCounters(TForm& F)
	{
		const auto C = TCommandAccess::State(F);
		return { C->Ids.Revision(), C->Epoch, TCommandAccess::EpochTail(C) };
	}

	void TCommandTestAccess::AdvanceCommandRevision(TForm& F, std::uint64_t Revision)
	{
		const auto Commands = TCommandAccess::State(F);
		if (Revision < UINT64_MAX - 8 || Revision < Commands->Revision)
			throw std::invalid_argument("Command revision observation only advances within the terminal test range.");
		Commands->Revision = Revision;
	}

	void TCommandTestAccess::AdvanceNativeIdentityCounters(TForm& F, std::uint64_t Pool, std::uint64_t Epoch)
	{
		const auto C = TCommandAccess::State(F);
		if (Pool < C->Ids.Revision() || Epoch < C->Epoch)
			throw std::invalid_argument("Identity counter observations only advance.");
		C->Ids.AdvanceRevisionForTesting(Pool);
		C->Epoch = Epoch;
	}

	void TCommandTestAccess::ReserveNativeIdentityTree(TForm& F, TComponent& Root)
	{
		const auto C = TCommandAccess::State(F);
		if (Root.GetClassIdentity().IsA(TContextMenu::StaticIdentity()))
		{
			const auto M = TCommandAccess::MenuState(Root);
			if (M->Form.Get() != &F)
			{
				if (M->Form)
					throw std::invalid_argument("Identity fixture popup is already bound.");
				TCommandAccess::ReserveEpoch(C);
				C->Popups.emplace_back(M);
				TCommandAccess::TInputRetirement Input(C);
				M->Form = TComponentRef<TForm>(F);
			}
		}
		auto R = TCommandAccess::ReserveIds(C);
		const auto Walk = [&](auto&& Self, TComponent& Owner) -> void
		{
			for (std::size_t I = 0; I < Owner.GetComponentCount(); ++I)
			{
				auto& Item = Owner.GetComponent(I);
				if (auto* M = TCommandAccess::MenuItem(&Item))
				{
					if (M->GetKind() == TMenuItemKind::Command)
						(void)R->Resolve(Item, Root, TCommandAccess::IdentityOwner(Root));
					Self(Self, Item);
				}
				else if (const auto Identity = TCommandAccess::IdentityOwner(Root); Identity && Identity->IdentityCurrent(Item, Root, C.get()))
					(void)R->Resolve(Item, Root, Identity);
			}
		};
		Walk(Walk, Root);
		TCommandAccess::ReserveEpoch(C, 0);
		R->Publish();
	}
#endif
}

TAction::TAction(TConstructionKey Key)
	: TComponent(
		  Key,
		  +[](const TComponent& Owner)
		  {
			  return Owner.GetClassIdentity().IsA(TActionList::StaticIdentity());
		  })
	, OnExecute_(*this)
	, OnUpdate_(*this)
{
}

void TAction::PrepareOwnedComponentAdoption(TComponent&)
{
	throw std::invalid_argument("An action cannot own components.");
}

TAction::~TAction() noexcept
{
	Detail::TCommandLinkAccess::Detach(*this);
}

void TAction::PrepareDisposal() noexcept
{
	// List membership completes consumer retirement before an extracted Action is destroyed.
}

TActionId TAction::GetActionId() const
{
	GetContext().CheckThread();
	return Id_;
}

std::wstring_view TAction::GetCaption() const
{
	GetContext().CheckThread();
	return Caption_;
}

std::wstring_view TAction::GetHint() const
{
	GetContext().CheckThread();
	return Hint_;
}

std::optional<TShortcut> TAction::GetShortcut() const
{
	GetContext().CheckThread();
	return Shortcut_;
}

int TAction::GetImageIndex() const
{
	GetContext().CheckThread();
	return ImageIndex_;
}

bool TAction::GetEnabled() const
{
	GetContext().CheckThread();
	return Enabled_;
}

bool TAction::GetAutoCheck() const
{
	GetContext().CheckThread();
	return AutoCheck_;
}

void TAction::SetAutoCheck(bool Value)
{
	CheckMutable();
	AutoCheck_ = Value;
}

bool TAction::GetChecked() const
{
	GetContext().CheckThread();
	return Checked_;
}

TEvent<>& TAction::GetOnExecute() noexcept
{
	return OnExecute_;
}

TEvent<>& TAction::GetOnUpdate() noexcept
{
	return OnUpdate_;
}

TComponentRef<TActionList> TAction::GetActionList() const
{
	GetContext().CheckThread();
	auto* List = List_.Get();
	return List && GetOwner() == List ? List_ : TComponentRef<TActionList>{};
}

void TAction::Changed(const Detail::TPreparedCommandInvalidation& Plan) noexcept
{
	if (auto* List = List_.Get())
		List->Changed(Plan);
}

void TAction::SetCaption(std::wstring_view Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TCommandAccess::Text(Value, true);
	if (Value == Caption_)
	{
		return;
	}
	std::wstring Prepared(Value);
	auto Plan = Detail::TCommandAccess::PrepareActionInvalidation(*this, false, Detail::CommandCaptionMeaningChanged(Caption_, Value));
	Plan.CheckCurrent();
	Detail::TCommandAccess::PublishActionText(*this, false, Prepared);
	Changed(Plan);
	Detail::TCommandAccess::Complete(Plan);
}

void TAction::SetHint(std::wstring_view Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TCommandAccess::Text(Value, false);
	if (Value == Hint_)
	{
		return;
	}
	std::wstring Prepared(Value);
	auto Plan = Detail::TCommandAccess::PrepareActionInvalidation(*this, false);
	Plan.CheckCurrent();
	Detail::TCommandAccess::PublishActionText(*this, true, Prepared);
	Changed(Plan);
	Detail::TCommandAccess::Complete(Plan);
}

void TCompiledFormWrites::Shortcut(TAction& Action, const std::wstring& Text)
{
	Action.SetShortcut(Detail::TCommandAccess::ParseShortcut(Text));
}

void TAction::SetShortcut(std::optional<TShortcut> Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TCommandAccess::Shortcut(Value);
	if (Value == Shortcut_)
	{
		return;
	}
	const auto List = GetActionList();
	std::vector<ACCEL> Entries;
	if (List)
		Entries = Detail::TCommandAccess::ValidateShortcuts(*List.Get(), this, Value);
	auto Plan = Detail::TCommandAccess::PrepareActionInvalidation(*this, true);
	if (List)
		Detail::TCommandAccess::PrepareShortcutTables(Plan, *List.Get(), std::move(Entries));
	Plan.CheckCurrent();
	Detail::TCommandAccess::PublishActionShortcut(*this, Value);
	Changed(Plan);
	Detail::TCommandAccess::Complete(Plan);
}

void TAction::SetImageIndex(int Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Value < -1)
	{
		throw std::out_of_range("Image index must be absent or nonnegative.");
	}
	if (auto List = GetActionList();
		List && List.Get()->GetImages() && Value >= 0 && static_cast<std::size_t>(Value) >= List.Get()->GetImages().Get()->GetCount())
		throw std::out_of_range("Action image index exceeds image count.");
	if (Value != ImageIndex_)
	{
		Detail::ValidateControlAction(*this, Value, Checked_);
		auto Plan = Detail::TCommandAccess::PrepareActionInvalidation(*this, false);
		Plan.CheckCurrent();
		Detail::TCommandAccess::PublishActionScalar(*this, Detail::TCommandAccess::TActionProperty::ImageIndex, Value);
		Changed(Plan);
		Detail::TCommandAccess::Complete(Plan);
	}
}

void TAction::SetEnabled(bool Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Value != Enabled_)
	{
		auto Plan = Detail::TCommandAccess::PrepareActionInvalidation(*this, false, true);
		Plan.CheckCurrent();
		Detail::TCommandAccess::PublishActionScalar(*this, Detail::TCommandAccess::TActionProperty::Enabled, Value);
		Changed(Plan);
		Detail::TCommandAccess::Complete(Plan);
	}
}

void TAction::SetChecked(bool Value)
{
	Detail::TCommandAccess::SetActionCheck(*this, Value, GroupIndex_);
}

std::int64_t TAction::GetGroupIndex() const
{
	GetContext().CheckThread();
	return GroupIndex_;
}

void TAction::SetGroupIndex(std::int64_t Value)
{
	Detail::TCommandAccess::SetActionCheck(*this, Checked_, Value);
}

TComponentRef<TComponent> TAction::GetActionComponent() const
{
	GetContext().CheckThread();
	return ActionComponent_;
}

bool TAction::Execute()
{
	TDispatchScope Scope(GetContext());
	auto List = GetActionList();
	return List && List.Get()->Execute(Id_);
}

void TAction::Update()
{
	UpdateRequest({});
}

void TAction::UpdateRequest(const std::function<bool()>& Current)
{
	TDispatchScope Scope(GetContext());
	if (!IsApplicationReady() || Updating_)
	{
		return;
	}
	Updating_ = true;

	struct TFlag
	{
		bool& Value;

		~TFlag()
		{
			Value = false;
		}
	} Flag{ Updating_ };

	const auto Session = ExistingSession(GetContext());
	if (Session && Session->ApplicationEvents.HasListener(&TApplicationEvents::GetOnActionUpdate))
	{
		const TComponentRef<TAction> Self(*this);
		const auto OriginalList = List_;
		const auto Valid = [&]
		{
			return Self && OriginalList.GetIdentity() == List_.GetIdentity() && !Session->Stopped && !Session->Error && (!Current || Current());
		};
		const auto Handled = Detail::ApplicationCallback(
			[&]
			{
				return Session->ApplicationEvents.Offer(&TApplicationEvents::GetOnActionUpdate, *this, Valid);
			});
		if (Handled || !Valid())
			return;
	}
	::Dcl::Detail::ApplicationCallback(
		[&]
		{
			OnUpdate_.Invoke();
		});
}

namespace Detail
{
	struct TActionMembership
	{
		using TMembers = std::vector<TComponentRef<TAction>>;
		using TBank = std::shared_ptr<TMembers>;
		std::array<TBank, 3> Banks;
		std::shared_ptr<const TMembers> Current;
		TBank Pending;
		TActionId PreparedId = 0;
		std::vector<std::uint64_t> Reissued;

		void PrepareId(const TMembers& Members, std::uint32_t Next)
		{
			if (Next <= 0x7fff)
			{
				PreparedId = static_cast<TActionId>(Next);
				return;
			}
			// Only long-lived lists that have exhausted the unused numbers need to
			// distinguish recycled IDs until queued commands have drained.
			std::bitset<0x7000> Used;
			for (const auto& Ref : Members)
				if (const auto* Item = Ref.Get())
					Used.set(Item->GetActionId() - 0x1000);
			std::size_t Index = 0;
			while (Used[Index])
				++Index;
			if (Index >= Reissued.size())
				Reissued.resize(Index + 1);
			PreparedId = static_cast<TActionId>(Index + 0x1000);
		}

		TActionMembership()
		{
			for (auto& Bank : Banks)
				Bank = std::make_shared<TMembers>();
			Current = Banks[0];
		}

		TBank Spare() const noexcept
		{
			for (const auto& Bank : Banks)
				if (Bank.use_count() == 1)
					return Bank;
			FatalNativeCleanup();
		}

		void Prepare(const TMembers& Members, TAction& Added)
		{
			Pending.reset();
			if (Banks[0]->capacity() < Members.size() + 1)
			{
				std::array<TBank, 3> Prepared;
				const auto Capacity = std::max(Members.size() + 1, Banks[0]->capacity() * 2);
				for (auto& Bank : Prepared)
				{
					Bank = std::make_shared<TMembers>();
					Bank->reserve(Capacity);
				}
				auto Candidate = Prepared[0];
				Candidate->assign(Members.begin(), Members.end());
				Candidate->emplace_back(Added);
				Banks.swap(Prepared);
				Pending = std::move(Candidate);
			}
			else
			{
				auto Candidate = Spare();
				Candidate->assign(Members.begin(), Members.end());
				Candidate->emplace_back(Added);
				Pending = std::move(Candidate);
			}
		}

		void Added() noexcept
		{
			Current = std::move(Pending);
		}

		void Removed(const TMembers& Members) noexcept
		{
			Pending.reset();
			auto Candidate = Spare();
			Candidate->assign(Members.begin(), Members.end());
			Current = std::move(Candidate);
		}
	};
}

TActionId Detail::TCommandAccess::PreparedActionId(const TActionList& List) noexcept
{
	return List.Membership_->PreparedId;
}

bool Detail::TCommandAccess::PendingRetiredCommand(const TActionList& List, TActionId Id) noexcept
{
	const auto& Entries = List.Membership_->Reissued;
	const auto Index = static_cast<std::size_t>(Id - 0x1000);
	return Index < Entries.size() && Entries[Index] == NativeCommandDrain.Sequence();
}

TActionList::TActionList(TConstructionKey Key)
	: TComponent(Key)
	, Membership_(std::make_unique<Detail::TActionMembership>())
{
}

TActionList::~TActionList() noexcept = default;

void TActionList::PrepareDisposal() noexcept
{
	try
	{
		Detail::TCommandAccess::RetireDisposedList(*this);
	}
	catch (...)
	{
		FatalNativeCleanup();
	}
}

TAction& TActionList::Add()
{
	return Create<TAction>();
}

void TActionList::PrepareOwnedComponentAdoption(TComponent& Component)
{
	if (!Component.GetClassIdentity().IsA(TAction::StaticIdentity()))
		throw std::invalid_argument("Action lists own only actions.");
	auto* Action = static_cast<TAction*>(&Component);
	if (Actions_.size() >= 0x7000)
		throw std::overflow_error("Action IDs exhausted.");
	if (Images_ && Action->GetImageIndex() >= 0 && static_cast<std::size_t>(Action->GetImageIndex()) >= Images_.Get()->GetCount())
		throw std::out_of_range("Adopted action image index exceeds image count.");
	if (Action->Checked_ && Action->GroupIndex_ != 0)
	{
		for (const auto& Ref : Actions_)
		{
			const auto* Peer = Ref.Get();
			if (Peer && Peer != Action && Peer->Checked_ && Peer->GroupIndex_ == Action->GroupIndex_)
				throw std::invalid_argument("Two checked actions belong to the same group.");
		}
	}
	Detail::TCommandAccess::Shortcut(Action->Shortcut_);
	if (Action->Shortcut_)
		for (const auto& Ref : Actions_)
			if (const auto* Other = Ref.Get(); Other && Other->GetOwner() == this && Other->Shortcut_ == Action->Shortcut_)
				throw std::invalid_argument("Duplicate action shortcut.");
	Detail::ReserveAppendCapacity(Actions_);
	if (GetMode() == TCreationMode::Runtime)
		Membership_->PrepareId(Actions_, NextId_);
	Membership_->Prepare(Actions_, *Action);
}

void TActionList::PrepareOwnedComponentRemoval(TComponent&)
{
}

void TActionList::PrepareOwnedComponentsRemoval(std::span<const TComponentRef<TComponent>>)
{
}

std::unique_ptr<TComponent::TPreparedOwnershipChange> TActionList::PrepareOwnershipChange(const TOwnershipChange& Change)
{
	return Detail::TCommandAccess::PrepareActionMembership(*this, Change);
}

void TActionList::OwnedComponentAdded(TComponent& Component) noexcept
{
	auto& Action = static_cast<TAction&>(Component);
	Action.Id_ = Membership_->PreparedId;
	if (Action.Id_)
	{
		if (NextId_ <= 0x7fff)
			++NextId_;
		else
			Membership_->Reissued[Action.Id_ - 0x1000] = Detail::NativeCommandDrain.Sequence();
	}
	Action.List_ = TComponentRef<TActionList>(*this);
	Actions_.emplace_back(Action);
	Membership_->Added();
}

void TActionList::OwnedComponentRemoved(TComponent& Component) noexcept
{
	auto& Action = static_cast<TAction&>(Component);
	std::erase_if(Actions_,
		[&](const auto& Ref)
		{
			return Ref.GetIdentity() == Action.GetIdentity();
		});
	Membership_->Removed(Actions_);
	Action.List_ = {};
	Action.Id_ = 0;
	Detail::RefreshCommandViews(*this);
}

std::size_t TActionList::GetActionCount() const
{
	GetContext().CheckThread();
	std::size_t Result = 0;
	for (const auto& Ref : Actions_)
		if (auto* A = Ref.Get(); A && A->GetOwner() == this)
		{
			++Result;
		}
	return Result;
}

TAction& TActionList::GetAction(std::size_t Index) const
{
	GetContext().CheckThread();
	for (const auto& Ref : Actions_)
		if (auto* A = Ref.Get(); A && A->GetOwner() == this)
		{
			if (!Index--)
			{
				return *A;
			}
		}
	throw std::out_of_range("Action index is unavailable.");
}

TComponentRef<TAction> TActionList::Find(TActionId Id) const
{
	GetContext().CheckThread();
	if (!Id)
		return {};
	for (const auto& Ref : Actions_)
		if (auto* A = Ref.Get(); A && A->Id_ == Id && A->GetOwner() == this)
		{
			return Ref;
		}
	return {};
}

bool TActionList::BeforeExecute(TActionId)
{
	return true;
}

bool TActionList::Execute(TActionId Id)
{
	TDispatchScope Scope(GetContext());
	const auto Origin = Form_ ? Detail::TCommandAccess::State(*Form_.Get()) : nullptr;
	return ExecuteRequest(Id, true, Origin, Origin ? Origin->Epoch : 0, {}, {});
}

bool TActionList::ExecuteRequest(TActionId Id, bool Current, const std::shared_ptr<Detail::TFormCommands>& Origin, std::uint64_t Epoch,
	const std::function<bool()>& Valid, const std::function<bool()>& Operation, bool RequireEpoch, TComponentRef<TComponent> Source)
{
	TDispatchScope Scope(GetContext());
	if (!IsApplicationReady())
	{
		return false;
	}
	const TComponentRef<TActionList> Self(*this);
	Detail::TCommandAccess::Advance(RequestSerial_);
	const auto Serial = RequestSerial_;
	const auto Allowed = BeforeExecute(Id);
	const auto BindingCurrent = [&]
	{
		return Current && (!Valid || Valid()) &&
			(!Origin ||
				(Origin->Form && (!RequireEpoch || Origin->Epoch == Epoch) &&
					Detail::IncludesActionList(*Origin->Form.Get(), Origin->Actions.Get(), this)));
	};
	if (!Self || RequestSerial_ != Serial || !Allowed || Updating_ || !BindingCurrent())
	{
		return false;
	}
	auto Ref = Find(Id);
	auto* Action = Ref.Get();
	if (!Action || Action->Executing_ || Action->Updating_)
	{
		return false;
	}
	const auto Session = ExistingSession(GetContext());
	const auto RequestCurrent = [&]
	{
		return Self && RequestSerial_ == Serial && Ref && Ref.Get()->GetOwner() == this && BindingCurrent() &&
			(!Session || !Session->ApplicationEvents.Depth || (!Session->Stopped && !Session->Error));
	};

	struct TSourceScope
	{
		TComponentRef<TComponent>& Slot;
		TComponentRef<TComponent> Previous;

		~TSourceScope()
		{
			Slot = Previous;
		}
	} SourceScope{ Action->ActionComponent_, std::exchange(Action->ActionComponent_, Source) };

	Action->UpdateRequest(RequestCurrent);
	if (!RequestCurrent() || !Ref.Get()->Enabled_ || !Detail::TCommandAccess::HasExecuteReceiver(*Ref.Get()))
		return false;
	if (Operation)
		return Operation();
	Action->Executing_ = true;

	struct TFlag
	{
		bool& Value;

		~TFlag()
		{
			Value = false;
		}
	} Flag{ Action->Executing_ };

	if (Action->AutoCheck_ && (!Action->Checked_ || Action->GroupIndex_ == 0))
	{
		Action->SetChecked(!Action->Checked_);
		if (!RequestCurrent() || !Action->Enabled_)
			return false;
	}

	if (Session && Session->ApplicationEvents.HasListener(&TApplicationEvents::GetOnActionExecute))
	{
		const auto CanExecute = [&]
		{
			return RequestCurrent() && Ref.Get()->Enabled_;
		};
		if (Detail::ApplicationCallback(
				[&]
				{
					return Session->ApplicationEvents.Offer(&TApplicationEvents::GetOnActionExecute, *Action, CanExecute);
				}))
			return true;
		if (!CanExecute())
			return false;
	}
	if (!Action->OnExecute_.GetReceiver())
		return false;
	::Dcl::Detail::ApplicationCallback(
		[&]
		{
			Action->OnExecute_.Invoke();
		});
	return true;
}

void Detail::TCommandAccess::UpdateActions(TActionList& List, TProjectionContext Context)
{
	TDispatchScope Scope(List.GetContext());
	TProjectionFailureScope Projection(TDeferredFailureSource::CommandViews);
	try
	{
		Publication(List.GetContext(),
			[&]
			{
				if (!List.IsApplicationReady() || List.Updating_)
				{
					return;
				}
				const TComponentRef<TActionList> Self(List);
				const auto Shared = ModuleCommand(List);
				const auto Roots = Shared ? ListRoots(List) : std::vector<std::shared_ptr<TFormCommands>>{};
				const auto CheckListener = [&](const std::shared_ptr<TFormCommands>& Commands)
				{
					const auto Session = Commands->Session.lock();
					const bool GlobalExecute = Session->ApplicationEvents.HasListener(&TApplicationEvents::GetOnActionExecute);
					if (GlobalExecute != Commands->GlobalExecuteAvailable)
					{
						auto Plan = PrepareInvalidation(Commands, false);
						Plan.CheckCurrent();
						Invalidate(
							Plan,
							[&]() noexcept
							{
								Commands->GlobalExecuteAvailable = GlobalExecute;
							},
							TCommandUpdateOrigin::StateChange);
					}
				};
				if (auto* Form = List.Form_.Get())
					CheckListener(State(*Form));
				for (const auto& Root : Roots)
					if (Root->Form)
						CheckListener(Root);
				if (!Self)
					return;
				{
					const auto Snapshot = List.Membership_->Current;
					List.Updating_ = true;
					struct TFlag
					{
						bool& Value;
						~TFlag()
						{
							Value = false;
						}
					} Flag{ List.Updating_ };
					for (const auto& Ref : *Snapshot)
					{
						if (!Self)
						{
							return;
						}
						if (auto* A = Ref.Get(); A && A->GetOwner() == &List)
						{
							A->Update();
						}
					}
				}
				if (Self)
					if (auto* Form = List.Form_.Get())
					{
						Project(State(*Form), Context);
					}
				for (const auto& Root : Roots)
					if (Self && Root->Form)
						Project(Root, Context);
			});
	}
	catch (...)
	{
		if (Context == TProjectionContext::Throwing)
			throw;
		if (auto* Form = List.Form_.Get())
		{
			const auto Commands = State(*Form);
			ProjectionFailure(Commands, Commands->Session.lock(), std::current_exception(), Context);
		}
		else
			ReportCommandProjectionFailure(
				ExistingSession(List.GetContext()), std::current_exception(), Context, TDeferredFailureSource::CommandViews);
	}
}

std::wstring_view TAction::GetCategory() const
{
	GetContext().CheckThread();
	return Category_;
}

void TAction::SetCategory(std::wstring_view Value)
{
	CheckMutable();
	TDispatchScope Scope(GetContext());
	Detail::TCommandAccess::Text(Value, true);
	Category_ = Value;
	Detail::RefreshCommandViews(*this);
}

void TActionList::Update()
{
	Detail::TCommandAccess::UpdateActions(*this, Detail::TProjectionContext::Throwing);
}

void TActionList::Changed(const Detail::TPreparedCommandInvalidation& Plan) noexcept
{
	if (!Plan.State && !Plan.DesignActions && Plan.Roots.empty())
		Detail::RefreshCommandViews(*this);
	if (auto* List = Plan.DesignActions.Get())
		Detail::TDesignConstruction::For(*List)->Invalidate(Plan);
	Detail::TCommandAccess::Invalidate(Plan);
}

void TActionList::Invalidate()
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	auto Plan = Detail::TCommandAccess::PrepareListInvalidation(*this, false);
	Plan.CheckCurrent();
	Changed(Plan);
	if (GetMode() == TCreationMode::Design)
		Detail::TCommandAccess::Complete(Plan);
}

void TActionList::RebuildAccelerators()
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (GetMode() == TCreationMode::Design)
		return;
	if (auto* Form = Form_.Get())
	{
		auto C = Detail::TCommandAccess::State(*Form);
		Detail::TCommandAccess::RebuildAccelerators(*this, C);
		C->Failed = false;
	}
	else if (Detail::ModuleCommand(*this))
		for (const auto& C : Detail::TCommandAccess::ListRoots(*this))
			if (C->Actions.Get() == this)
			{
				Detail::TCommandAccess::RebuildAccelerators(*this, C);
				C->Failed = false;
			}
}

HACCEL TActionList::GetAcceleratorHandle() const
{
	GetContext().CheckThread();
	if (GetMode() == TCreationMode::Design)
		return nullptr;
	if (auto* F = Form_.Get())
	{
		const auto State = Detail::TCommandAccess::State(*F);
		if (State->Accelerators)
		{
			return State->Accelerators->Handle;
		}
	}
	return nullptr;
}

TComponentRef<TForm> TActionList::GetForm() const
{
	GetContext().CheckThread();
	return Form_;
}

TMenuItem::TMenuItem(TConstructionKey Key, TMenuItemKind Kind)
	: TComponent(
		  Key,
		  +[](const TComponent& Owner)
		  {
			  const auto& Type = Owner.GetClassIdentity();
			  if (Type.IsA(TMenuItem::StaticIdentity()))
				  return static_cast<const TMenuItem&>(Owner).Kind_ == TMenuItemKind::Submenu;
			  return Type.IsA(TMainMenu::StaticIdentity()) || Type.IsA(TContextMenu::StaticIdentity());
		  })
	, Kind_(Kind)
	, OnClick_(*this)
{
	if (Kind != TMenuItemKind::Command && Kind != TMenuItemKind::Separator && Kind != TMenuItemKind::Submenu)
	{
		throw std::invalid_argument("Unknown menu item kind.");
	}
	AccessiblePart_ = Detail::TAccessibilityAccess::NewPartId(*this);
}

TMenuItem::~TMenuItem() noexcept = default;

TMenuItemKind TMenuItem::GetKind() const
{
	GetContext().CheckThread();
	return Kind_;
}

std::wstring_view TMenuItem::GetCaption() const
{
	GetContext().CheckThread();
	if (Action_.GetIdentity())
	{
		auto* A = Action_.Get();
		if (!A)
		{
			throw std::logic_error("Menu action is unavailable.");
		}
		return A->GetCaption();
	}
	return Caption_;
}

bool TMenuItem::GetEnabled() const
{
	GetContext().CheckThread();
	if (Action_.GetIdentity())
	{
		auto* A = Action_.Get();
		return A && A->GetActionList() && A->GetEnabled();
	}
	return Enabled_;
}

bool TMenuItem::GetChecked() const
{
	GetContext().CheckThread();
	if (Action_.GetIdentity())
	{
		auto* A = Action_.Get();
		return A && A->GetChecked();
	}
	return Checked_;
}

TComponentRef<TAction> TMenuItem::GetAction() const
{
	GetContext().CheckThread();
	return Action_;
}

TEvent<>& TMenuItem::GetOnClick() noexcept
{
	return OnClick_;
}

void TMenuItem::CheckLocal() const
{
	if (Kind_ == TMenuItemKind::Separator || Action_.GetIdentity())
	{
		throw std::logic_error("Menu presentation is unavailable or action-bound.");
	}
}

void TMenuItem::Changed(const Detail::TPreparedCommandInvalidation& Plan) noexcept
{
	Detail::TCommandAccess::MenuChanged(*this, Plan);
}

std::wstring_view TMenuItem::GetHint() const
{
	GetContext().CheckThread();
	if (Action_.GetIdentity())
	{
		auto* Action = Action_.Get();
		if (!Action)
			throw std::logic_error("Menu action is unavailable.");
		return Action->GetHint();
	}
	return Hint_;
}

std::wstring_view TMenuItem::GetLocalHint() const
{
	GetContext().CheckThread();
	return Hint_;
}

void TMenuItem::SetLocalHint(std::wstring_view Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TCommandAccess::Text(Value, false);
	Hint_ = Value;
}

void TMenuItem::SetHint(std::wstring_view Value)
{
	GetContext().CheckThread();
	CheckLocal();
	SetLocalHint(Value);
}

std::wstring_view TMenuItem::GetLocalCaption() const
{
	GetContext().CheckThread();
	return Caption_;
}

bool TMenuItem::GetLocalEnabled() const
{
	GetContext().CheckThread();
	return Enabled_;
}

bool TMenuItem::GetLocalChecked() const
{
	GetContext().CheckThread();
	return Checked_;
}

void TMenuItem::SetKind(TMenuItemKind Value)
{
	SetLocalPresentation(Value, Caption_, Enabled_, Checked_);
}

void TMenuItem::SetLocalCaption(std::wstring_view Value)
{
	SetLocalPresentation(Kind_, Value, Enabled_, Checked_);
}

void TMenuItem::SetLocalEnabled(bool Value)
{
	SetLocalPresentation(Kind_, Caption_, Value, Checked_);
}

void TMenuItem::SetLocalChecked(bool Value)
{
	SetLocalPresentation(Kind_, Caption_, Enabled_, Value);
}

void Detail::TCommandAccess::ValidateMenuLocal(TMenuItem& Item, TMenuItemKind Kind, std::wstring_view Caption, bool Enabled, bool Checked)
{
	Text(Caption, true);
	if (Kind != TMenuItemKind::Command && Kind != TMenuItemKind::Separator && Kind != TMenuItemKind::Submenu)
		throw std::invalid_argument("Unknown menu item kind.");
	if (Kind == TMenuItemKind::Separator && (!Caption.empty() || !Enabled || Checked))
		throw std::invalid_argument("Clear Caption and Checked and set Enabled true before selecting Separator.");
	if (Kind != TMenuItemKind::Command && Item.Action_.GetIdentity())
		throw std::invalid_argument("Clear Action before selecting this kind.");
	if (Kind != TMenuItemKind::Command && Item.OnClick_.GetBindingKind() != TEventBindingKind::Empty)
		throw std::invalid_argument("Clear OnClick before selecting this kind.");
	if (Kind != TMenuItemKind::Submenu && Item.GetComponentCount())
		throw std::invalid_argument("Clear owned items before selecting a leaf kind.");
}

void Detail::TCommandAccess::SetMenuLocal(
	TMenuItem& Item, TMenuItemKind Kind, std::wstring_view Caption, bool Enabled, bool Checked, bool Visible, bool Radio, std::int64_t Group)
{
	TDispatchScope Scope(Item.GetContext());
	Item.CheckMutable();
	ValidateMenuLocal(Item, Kind, Caption, Enabled, Checked);
	if (Kind == Item.Kind_ && Caption == Item.Caption_ && Enabled == Item.Enabled_ && Checked == Item.Checked_ && Visible == Item.Visible_ &&
		Radio == Item.RadioItem_ && Group == Item.GroupIndex_)
		return;
	// Enabling a row changes neither its command id nor the menu's structure or metrics.
	if (Kind == Item.Kind_ && Caption == Item.Caption_ && Checked == Item.Checked_ && Visible == Item.Visible_ && Radio == Item.RadioItem_ &&
		Group == Item.GroupIndex_ && Item.ImageIndex_ < 0 && !Item.Action_.GetIdentity() && Item.GetMode() == TCreationMode::Runtime)
	{
		const auto Menu = MenuState(Item);
		const auto Commands = Menu && Menu->Form ? State(*Menu->Form.Get()) : nullptr;
		if ((!Menu || (Menu->ContentPending.expired() && !Menu->Failed && !Menu->StructureRecovery)) &&
			(!Commands || (Commands->StructurePending.expired() && !Commands->Working && !Commands->RetiringInput)))
		{
			if (Menu && Menu->Meaning == UINT64_MAX)
				throw std::overflow_error("Menu meaning exhausted.");
			if (Commands)
				ReserveRevision(Commands, 1);
			std::vector<TMenuInputChange> Changes;
			const auto Collect = [&](auto&& Self, TMenuItem& Node) -> void
			{
				Changes.emplace_back(Node);
				for (std::size_t I = 0; I < Node.GetItemCount(); ++I)
					Self(Self, Node.GetItem(I));
			};
			Collect(Collect, Item);
			const auto Native = Menu ? Menu->Native : nullptr;
			bool Heading = false;
			if (Native)
			{
				const auto At = std::ranges::find_if(Menu->Entries,
					[&](const auto& Entry)
					{
						return Entry.Item.Get() == &Item;
					});
				if (At != Menu->Entries.end())
				{
					auto& Row = Native->Rows.at(At - Menu->Entries.begin());
					const UINT State = Enabled ? MFS_ENABLED : MFS_DISABLED;
					CommandCall(TCommandFault::MenuPresent);
					if (EnableMenuItem(At->Parent, At->Position, MF_BYPOSITION | State) == UINT(-1))
						NativeError("Enable menu row");
					Row.State = (Row.State & ~MFS_DISABLED) | State;
					Heading = Commands && Commands->Main == Menu && At->Parent == Native->Handle();
					if (Heading)
					{
						MENUITEMINFOW Info{ sizeof(Info) };
						Info.fMask = MIIM_STATE;
						Info.fState = Row.State | (Item.Default_ ? MFS_DEFAULT : 0);
						if (auto* Embedded = TEmbeddedFrame::Get(Commands->Window))
							Embedded->UpdateMenuItem(At->Parent, At->Position, Info);
					}
				}
			}
			Item.Enabled_ = Enabled;
			for (const auto& Change : Changes)
				Change.Publish();
			if (Menu)
				++Menu->Meaning;
			if (Commands)
				++Commands->Revision;
			if (Heading && !DrawMenuBar(Commands->Window))
				NativeError("Draw menu heading");
			return;
		}
	}
	const std::array<TPropertyValue, 7> Values{ static_cast<std::int64_t>(Kind), std::wstring(Caption), Enabled, Checked, Visible, Radio, Group };
	auto Prepared = PrepareMenuWrite(Item, {}, Values);
	if (!Prepared->IsCurrent())
		throw std::logic_error("Menu presentation preparation was superseded.");
	Prepared->Publish();
	Prepared->Complete();
}

void TMenuItem::SetLocalPresentation(TMenuItemKind Kind, std::wstring_view Caption, bool Enabled, bool Checked)
{
	Detail::TCommandAccess::SetMenuLocal(*this, Kind, Caption, Enabled, Checked, Visible_, RadioItem_, GroupIndex_);
}

bool TMenuItem::GetVisible() const
{
	GetContext().CheckThread();
	return Visible_;
}

void TMenuItem::SetVisible(bool Value)
{
	Detail::TCommandAccess::SetMenuLocal(*this, Kind_, Caption_, Enabled_, Checked_, Value, RadioItem_, GroupIndex_);
}

void TMenuItem::SetCaption(std::wstring_view Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	CheckLocal();
	SetLocalCaption(Value);
}

void TMenuItem::SetEnabled(bool Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	CheckLocal();
	SetLocalEnabled(Value);
}

void TMenuItem::SetChecked(bool Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	CheckLocal();
	SetLocalChecked(Value);
}

void Detail::TCommandAccess::ValidateMenuAction(TMenuItem& Item, TComponentRef<TAction> Value)
{
	if (Value.GetIdentity() && Item.Kind_ != TMenuItemKind::Command)
		throw std::logic_error("Only command items can bind actions.");
	if (Value.GetIdentity())
	{
		auto* A = Value.Get();
		if (!A)
		{
			throw std::invalid_argument("Menu action expired.");
		}
		Item.CheckRelationship(*A);
		if (A->GetMode() != Item.GetMode())
			throw std::invalid_argument("Menu action requires matching creation mode.");
		if (!A->GetActionList())
		{
			throw std::invalid_argument("Menu action must belong to a list.");
		}
		if (auto Menu = MenuState(Item))
			if (auto* Form = Menu->Form.Get(); Form && Form->GetMainMenu().Get() == Menu->Source.Get())
			{
				if (!TMenuActionScope{ Form->GetActionList().Get(), Menu->Source.Get(), Form }.Includes(A->GetActionList().Get()))
				{
					throw std::invalid_argument("Menu action is outside the bound action list.");
				}
			}
	}
	TPopupAccess::ValidateAction(Item, Value);
}

void TMenuItem::SetAction(TComponentRef<TAction> Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TCommandAccess::ValidateMenuAction(*this, Value);
	if (Action_.GetIdentity() == Value.GetIdentity() && !RetiredAction_)
		return;
	const std::array<TPropertyValue, 1> Values{ TComponentRef<TComponent>(Value) };
	auto Prepared = Detail::TCommandAccess::PrepareMenuActionWrite(*this, {}, Values);
	if (!Prepared->IsCurrent())
		throw std::logic_error("Menu Action preparation was superseded.");
	Prepared->Publish();
	Prepared->Complete();
}

TMenuItem& TMenuItem::AddItem(TMenuItemKind Kind)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Kind_ != TMenuItemKind::Submenu)
	{
		throw std::logic_error("Only submenus own items.");
	}
	return Detail::TCommandAccess::AddItem(*this, Kind);
}

std::size_t TMenuItem::GetItemCount() const
{
	return GetComponentCount();
}

TMenuItem& TMenuItem::GetItem(std::size_t Index) const
{
	return Detail::TCommandAccess::Item(const_cast<TMenuItem&>(*this), Index);
}

std::uint16_t TMenuItem::GetNativeCommandId() const
{
	GetContext().CheckThread();
	if (auto State = Detail::TCommandAccess::MenuState(const_cast<TMenuItem&>(*this)))
	{
		if (State->Native && !State->Dirty && State->ContentPending.expired())
			for (const auto& E : State->Entries)
				if (E.Item.Get() == this)
				{
					return E.Id;
				}
	}
	return 0;
}

TMainMenu::TMainMenu(TConstructionKey Key)
	: TComponent(Key)
	, State_(std::make_shared<Detail::TMenuState>(*this))
	, OnOpening_(*this)
{
}

TMainMenu::~TMainMenu() noexcept = default;

void TMainMenu::PrepareDisposal() noexcept
{
	try
	{
		Detail::TCommandAccess::RetireDisposedMain(*this);
	}
	catch (...)
	{
		FatalNativeCleanup();
	}
}

TMenuItem& TMainMenu::AddItem(TMenuItemKind Kind)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	return Detail::TCommandAccess::AddItem(*this, Kind);
}

std::size_t TMainMenu::GetItemCount() const
{
	return GetComponentCount();
}

TMenuItem& TMainMenu::GetItem(std::size_t Index) const
{
	return Detail::TCommandAccess::Item(const_cast<TMainMenu&>(*this), Index);
}

TComponentRef<TForm> TMainMenu::GetForm() const
{
	GetContext().CheckThread();
	return State_->Form;
}

TEvent<>& TMainMenu::GetOnOpening() noexcept
{
	return OnOpening_;
}

HMENU TMainMenu::GetHandle() const
{
	GetContext().CheckThread();
	return State_->Native ? State_->Native->Handle() : nullptr;
}

void TMainMenu::Rebuild()
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (GetMode() == TCreationMode::Design)
		return;
	Detail::TCommandAccess::RebuildMenu(State_, true, Detail::TProjectionContext::Throwing);
}

void TMainMenu::ReleaseHandle()
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (GetMode() == TCreationMode::Design)
		return;
	const auto Commands = State_->Form ? Detail::TCommandAccess::State(*State_->Form.Get()) : nullptr;
	Detail::TCommandAccess::TInputRetirement Input(Commands);
	Detail::TCommandAccess::ReleaseMenu(State_);
	State_->Failed = true;
}

TContextMenu::TContextMenu(TConstructionKey Key)
	: TComponent(Key)
	, State_(std::make_shared<Detail::TMenuState>(*this))
	, OnOpening_(*this)
	, OnClose_(*this)
{
	Detail::TPopupAccess::Register(*this);
}

TContextMenu::~TContextMenu() noexcept = default;

void TContextMenu::PrepareDisposal() noexcept
{
	try
	{
		const auto C = State_->Form ? Detail::TCommandAccess::State(*State_->Form.Get()) : nullptr;
		Detail::TCommandAccess::TInputRetirement Input(C, true, true);
		Detail::TPopupAccess::PopupDisposed(*this);
		if (C)
			Detail::TCommandAccess::ReleaseIdentityTree(C, *this);
		Detail::TCommandAccess::ReleaseMenu(State_);
		State_->Form = {};
	}
	catch (...)
	{
		FatalNativeCleanup();
	}
}

TMenuItem& TContextMenu::AddItem(TMenuItemKind Kind)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	return Detail::TCommandAccess::AddItem(*this, Kind);
}

std::size_t TContextMenu::GetItemCount() const
{
	return GetComponentCount();
}

TMenuItem& TContextMenu::GetItem(std::size_t Index) const
{
	return Detail::TCommandAccess::Item(const_cast<TContextMenu&>(*this), Index);
}

TEvent<>& TContextMenu::GetOnOpening() noexcept
{
	return OnOpening_;
}

namespace Detail
{
	// The selected command may open the same menu again. Restore its caller's
	// source when the nested invocation finishes.
	struct TPopupInvocation
	{
		TComponentRef<TContextMenu> Menu;
		TComponentRef<TComponent> Source;
		TComponentRef<TForm> Owner;
		HWND Window;
		std::uint64_t Generation;
		TPixelPoint Point;
		TPopupInvocation* Previous;
		bool Opening = false;
		bool Cancelled = false;

		TPopupInvocation(TContextMenu& Value, TComponent& Invoker, TForm& Target, POINT P)
			: Menu(Value)
			, Source(Invoker)
			, Owner(Target)
			, Window(Target.GetHandle())
			, Generation(TFormAccess::NativeGeneration(Target))
			, Point{ P.x, P.y }
			, Previous(std::exchange(Value.Invocation_, this))
		{
		}

		~TPopupInvocation()
		{
			if (Menu)
				Menu.Get()->Invocation_ = Previous;
		}

		bool Open()
		{
			Opening = true;
			ApplicationCallback(
				[&]
				{
					Menu.Get()->GetOnOpening().Invoke();
				});
			Opening = false;
			return !Cancelled && Menu && Source;
		}

		bool OwnerAlive() const
		{
			return Source && Owner && Owner.Get()->GetHandle() == Window && TFormAccess::NativeGeneration(*Owner.Get()) == Generation;
		}

		bool Prepare(const TComponentRef<TForm>& RootRef, const std::shared_ptr<TFormCommands>& Commands, const std::function<bool()>& Valid)
		{
			const auto State = Menu.Get()->State_;
			const auto Actions = Commands->Actions;
			const auto PreviousForm = State->Form;
			const bool NewRoot = PreviousForm.Get() != RootRef.Get();
			std::vector<std::weak_ptr<Detail::TMenuState>> Popups(0);
			if (NewRoot)
			{
				Popups = Commands->Popups;
				if (std::none_of(Popups.begin(), Popups.end(),
						[&](const auto& Ref)
						{
							return Ref.lock() == State;
						}))
					Popups.emplace_back(State);
			}

			struct TPreparing
			{
				Detail::TFormCommands& Commands;

				explicit TPreparing(Detail::TFormCommands& Value)
					: Commands(Value)
				{
					Commands.PreparingPopup = true;
				}

				~TPreparing()
				{
					Commands.PreparingPopup = false;
				}
			} Preparing(*Commands);

			if (!Open() || !Valid() || State->Form.GetIdentity() != PreviousForm.GetIdentity())
				return false;
			Detail::TCommandAccess::Update(Commands, Detail::TProjectionContext::Throwing);
			if (!Valid() || !State->ContentPending.expired())
				return false;
			std::vector<TComponentRef<TActionList>> LocalLists;
			Detail::TCommandAccess::CollectPopupActionLists(*Menu.Get(), Actions.Get(), LocalLists);
			for (const auto& List : LocalLists)
			{
				if (List)
					List.Get()->Update();
				if (!Valid() || !State->ContentPending.expired())
					return false;
			}
			if (!LocalLists.empty())
				State->StateDirty = true;
			std::optional<Detail::TCommandAccess::TPreparedMenu> Prepared;
			if (NewRoot || State->Dirty || !State->Native || State->Failed)
				Prepared = Detail::TCommandAccess::PrepareMenu(*RootRef.Get(), State, false);
			if (!Valid())
				return false;
			if (NewRoot)
			{
				const auto PreviousCommands = PreviousForm ? Detail::TCommandAccess::State(*PreviousForm.Get()) : nullptr;
				Detail::TCommandAccess::TInputRetirement Input(PreviousCommands);
				if (PreviousCommands && PreviousCommands != Commands)
					Detail::TCommandAccess::ReleaseIdentityTree(PreviousCommands, *Menu.Get());
				Detail::TCommandAccess::ReleaseMenu(State);
				if (!Valid())
					return false;
				State->Form = RootRef;
				Commands->Popups.swap(Popups);
				State->Dirty = true;
			}
			if (Prepared)
			{
				const auto Epoch = Prepared->Epoch;
				Detail::TCommandAccess::InstallMenu(std::move(*Prepared), false, Epoch, Detail::TProjectionContext::Throwing);
			}
			else
			{
				Detail::TCommandAccess::PresentMenu(State);
			}
			if (!Valid() || State->Form.Get() != RootRef.Get() || !State->Native)
				return false;
			return true;
		}

		bool Close(bool Selected)
		{
			if (!Menu)
				return false;
			const auto Reason =
				!OwnerAlive() ? TPopupCloseReason::OwnerDestroyed : (Selected ? TPopupCloseReason::Selection : TPopupCloseReason::Cancelled);
			ApplicationCallback(
				[&]
				{
					Menu.Get()->GetOnClose().Invoke(Reason);
				});
			return Reason == TPopupCloseReason::Selection && Menu && Source;
		}
	};
}

TComponentRef<TComponent> TContextMenu::GetPopupComponent() const
{
	GetContext().CheckThread();
	return Invocation_ && Invocation_->Source ? Invocation_->Source : TComponentRef<TComponent>{};
}

TPixelPoint TContextMenu::GetPopupPoint() const
{
	GetContext().CheckThread();
	return Invocation_ ? Invocation_->Point : TPixelPoint{ -1, -1 };
}

void TContextMenu::CancelOpening()
{
	GetContext().CheckThread();
	if (Invocation_ && Invocation_->Opening)
		Invocation_->Cancelled = true;
}

TEvent<TPopupCloseReason>& TContextMenu::GetOnClose() noexcept
{
	return OnClose_;
}

HMENU TContextMenu::GetHandle() const
{
	GetContext().CheckThread();
	return State_->Native ? State_->Native->Handle() : nullptr;
}

void TContextMenu::Rebuild()
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (GetMode() == TCreationMode::Design)
		return;
	Detail::TCommandAccess::RebuildMenu(State_, false, Detail::TProjectionContext::Throwing);
}

void TContextMenu::ReleaseHandle()
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (GetMode() == TCreationMode::Design)
		return;
	const auto Commands = State_->Form ? Detail::TCommandAccess::State(*State_->Form.Get()) : nullptr;
	Detail::TCommandAccess::TInputRetirement Input(Commands);
	Detail::TCommandAccess::ReleaseMenu(State_);
	State_->Failed = true;
}

bool TContextMenu::Popup(TForm& Target, TPixelPoint ScreenPixelPoint)
{
	return Track(Target, Target, { ScreenPixelPoint.X, ScreenPixelPoint.Y }, {});
}

bool TContextMenu::Track(TForm& Target, TComponent& Invoker, POINT Point, const std::function<bool()>& Current)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	CheckRelationship(Target);
	if (GetMode() != TCreationMode::Runtime || Target.GetMode() != TCreationMode::Runtime)
		throw std::invalid_argument("Popup tracking requires Runtime participants.");
	auto* Root = Detail::TFormAccess::CommandRoot(Target);
	if (!Target.IsApplicationReady() || !Target.HandleAllocated() || !Root || !Root->IsApplicationReady() || !Root->HandleAllocated())
		throw std::logic_error("Popup target is unavailable.");
	const auto Commands = Detail::TCommandAccess::State(*Root);
	if (Detail::MenuPopupActive(Commands))
		return false;
	Detail::TPopupAccess::Validate(*this, Target);
	const auto State = State_;
	Detail::TPopupInvocation Invocation(*this, Invoker, Target, Point);
	const auto& TargetRef = Invocation.Owner;
	const TComponentRef<TForm> RootRef(*Root);
	const auto RootWindow = Root->GetHandle();
	const auto RootGeneration = Detail::TFormAccess::NativeGeneration(*Root);
	const auto Context = Commands->CommandContext;
	const auto Actions = Commands->Actions;
	const auto Valid = [&]
	{
		return State->Source && Invocation.OwnerAlive() && RootRef && RootRef.Get()->GetHandle() == RootWindow &&
			Detail::TFormAccess::CommandRoot(*TargetRef.Get()) == RootRef.Get() &&
			Detail::TFormAccess::NativeGeneration(*RootRef.Get()) == RootGeneration && Commands->CommandContext == Context &&
			Commands->Actions.GetIdentity() == Actions.GetIdentity() && Commands->Window == RootWindow &&
			Detail::TFormAccess::Eligible(*TargetRef.Get()) && (!Current || Current());
	};
	Detail::TMenuCommandRequest Selection;
	{
		Detail::TNativePopupScope Activity(Commands);

		if (!Invocation.Prepare(RootRef, Commands, Valid))
			return false;
		const auto Native = State->Native;
		Commands->Tracking = true;
		Commands->TrackingMenu = Native;

		struct TTracking
		{
			Detail::TFormCommands& Commands;

			~TTracking()
			{
				Commands.Tracking = false;
				Commands.TrackingMenu.reset();
			}
		} Tracking{ *Commands };

		const auto Id = [&]
		{
			Detail::TCallbackLoopBarrier Barrier;
			Detail::TNativeCommandDrain::TNativeLoop Drain(Detail::NativeCommandDrain);
			return TrackPopupMenuEx(Native->Handle(), TPM_RETURNCMD, Point.x, Point.y, Commands->Window, nullptr);
		}();
		if (Id && Valid() && State->Native == Native && State->Form.Get() == RootRef.Get())
			Selection = Detail::TCommandAccess::CaptureMenu(*TargetRef.Get(), static_cast<std::uint16_t>(Id));
	}
	return Invocation.Close(Selection.Issued.has_value()) && Valid() && Detail::TCommandAccess::ExecuteMenu(Selection);
}

TComponentRef<TActionList> TForm::GetActionList() const
{
	GetContext().CheckThread();
	return ActionList_;
}

void TForm::InvalidateCommandContext()
{
	GetContext().CheckThread();
	if (const auto Commands = Detail::TCommandAccess::State(*this))
	{
		Detail::TCommandAccess::ReserveEpoch(Commands);
		if (Commands->CommandContext == UINT64_MAX)
			throw std::overflow_error("Command context generation exhausted.");
		Detail::TCommandAccess::TInputRetirement Input(Commands);
		++Commands->CommandContext;
	}
}

TEvent<>& TForm::GetOnMenuStart() noexcept
{
	return OnMenuStart_;
}

TEvent<>& TForm::GetOnMenuComplete() noexcept
{
	return OnMenuComplete_;
}

TComponentRef<TMainMenu> TForm::GetMainMenu() const
{
	GetContext().CheckThread();
	return MainMenu_;
}

bool TForm::GetNativePopupActive() const
{
	GetContext().CheckThread();
	const auto Commands = Detail::TCommandAccess::State(*const_cast<TForm*>(this));
	return Detail::MenuPopupActive(Commands) || Detail::TCollectionAccess::NativePopupActive(*this);
}

void TForm::SetActionList(TComponentRef<TActionList> Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TCommandAccess::ValidateFormActions(*this, Value);
	if (ActionList_.GetIdentity() == Value.GetIdentity())
		return;
	Detail::TCommandAccess::SetFormActions(*this, Value);
}

void TForm::SetMainMenu(TComponentRef<TMainMenu> Value)
{
	Detail::TProjectionFailureScope Projection(TDeferredFailureSource::Menus);
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TCommandAccess::ValidateFormMenu(*this, Value);
	if (MainMenu_.GetIdentity() == Value.GetIdentity())
		return;
	Detail::TCommandAccess::SetFormMenu(*this, Value);
}

const Dcl::TClassIdentity& TAction::StaticIdentity()
{
	static const Dcl::TClassIdentity Identity("TAction", &TComponent::StaticIdentity());
	return Identity;
}

const TClassDescriptor& TAction::StaticClass()
{
	static const Dcl::TClassDescriptor Type = []
	{
		constexpr auto Persistent = TPropertyRole::PersistentValue;
		const std::array Properties{
			MakeReadOnlyProperty<TAction, std::int64_t, &TAction::GetActionId>("ActionId").WithCategory(TPropertyCategory::Action),
			MakeProperty<TAction, std::wstring, &TAction::GetCaption, &TAction::SetCaption>(
				"Caption", nullptr, Persistent,
				[](const TPropertyValue& V)
				{
					Detail::TCommandAccess::Text(std::get<std::wstring>(V), true);
				},
				{}, {}, Detail::TCommandAccess::PrepareActionWrite<Detail::TCommandAccess::TActionProperty::Caption>)
				.WithCompiledWrite(TCompiledFormWrite::Setter)
				.WithCategory(TPropertyCategory::Appearance)
				.WithTextLines(TTextLines::Single),
			MakeProperty<TAction, std::wstring, &TAction::GetCategory, &TAction::SetCategory>("Category", nullptr, Persistent, nullptr,
				L"Group in the Customize window.", {},
				[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					auto& Action = Detail::DescriptorReceiver<TAction>(O);
					const auto& Value = std::get<std::wstring>(V.front());
					Detail::TCommandAccess::Text(Value, true);
					return std::make_unique<Detail::TPreparedStoredField<std::wstring, Detail::RefreshCommandViews>>(Action, Action.Category_, Value);
				}),
			MakeProperty<TAction, std::wstring, &TAction::GetHint, &TAction::SetHint>(
				"Hint", nullptr, Persistent,
				[](const TPropertyValue& V)
				{
					Detail::TCommandAccess::Text(std::get<std::wstring>(V), false);
				},
				{}, {}, Detail::TCommandAccess::PrepareActionWrite<Detail::TCommandAccess::TActionProperty::Hint>)
				.WithCompiledWrite(TCompiledFormWrite::Setter)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TAction, bool, &TAction::GetEnabled, &TAction::SetEnabled>("Enabled", nullptr, Persistent, nullptr, {}, {},
				Detail::TCommandAccess::PrepareActionWrite<Detail::TCommandAccess::TActionProperty::Enabled>)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TAction, bool, &TAction::GetAutoCheck, &TAction::SetAutoCheck>("AutoCheck", nullptr, Persistent, nullptr,
				L"Toggle Checked before execution. In an exclusive group, select this action and clear its peers.", {},
				[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					auto& Action = Detail::DescriptorReceiver<TAction>(C);
					return std::make_unique<Detail::TPreparedStoredField<bool>>(Action, Action.AutoCheck_, std::get<bool>(V.front()));
				})
				.WithCompiledWrite(TCompiledFormWrite::Setter)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TAction, bool, &TAction::GetChecked, &TAction::SetChecked>("Checked", nullptr, Persistent)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TAction, std::int64_t, &TAction::GetGroupIndex, &TAction::SetGroupIndex>(
				"GroupIndex", nullptr, Persistent,
				[](const TPropertyValue& V)
				{
					Detail::TCommandAccess::CheckActionGroup(std::get<std::int64_t>(V));
				},
				L"Nonzero values group mutually exclusive actions in this action list.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TAction, std::int64_t, &TAction::GetImageIndex, &TAction::SetImageIndex>(
				"ImageIndex", nullptr, Persistent,
				[](const TPropertyValue& V)
				{
					const auto I = std::get<std::int64_t>(V);
					if (I < -1 || I > INT_MAX)
						throw std::out_of_range("Invalid image index.");
				},
				{}, {}, Detail::TCommandAccess::PrepareActionWrite<Detail::TCommandAccess::TActionProperty::ImageIndex>)
				.WithCompiledWrite(TCompiledFormWrite::Setter)
				.WithCategory(TPropertyCategory::Appearance)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::ImageIndex)),
			TPropertyDescriptor(
				"Shortcut", TValueKind::Utf16String,
				[](const TComponent& C) -> TPropertyValue
				{
					const auto S = Detail::DescriptorReceiver<TAction>(C).GetShortcut();
					return S ? Detail::TCommandAccess::ShortcutText(*S) : std::wstring{};
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					Detail::DescriptorReceiver<TAction>(C).SetShortcut(Detail::TCommandAccess::ParseShortcut(std::get<std::wstring>(V)));
				},
				nullptr, Persistent,
				[](const TPropertyValue& V)
				{
					(void)Detail::TCommandAccess::ParseShortcut(std::get<std::wstring>(V));
				},
				nullptr,
				[](TComponent& C)
				{
					(void)Detail::DescriptorReceiver<TAction>(C);
				},
				L"Exact Ctrl+/Shift+/Alt+ order and a supported key name; empty means none.", {}, TReferenceLoadPhase::References, nullptr,
				Detail::TCommandAccess::PrepareActionWrite<Detail::TCommandAccess::TActionProperty::Shortcut>)
				.WithCompiledRead("Dcl::TCompiledFormReads::Shortcut")
				.WithCompiledWrite(TCompiledFormWrite::Operation)
				.WithCategory(TPropertyCategory::Behavior)
		};
		const std::array Events{ MakeEvent<TAction, &TAction::GetOnExecute>("OnExecute",
									 L"When an enabled action passes its execution checks. Sender is the action; perform the command here.")
									 .WithCategory(TPropertyCategory::Action),
			MakeEvent<TAction, &TAction::GetOnUpdate>(
				"OnUpdate", L"When a ready action is asked to update. Set Enabled and Checked here; the update does not execute the command.")
				.WithCategory(TPropertyCategory::Action) };
		const std::array<TPropertyAssignment, 9> Defaults{ { { "AutoCheck", false }, { "GroupIndex", std::int64_t{ 0 } },
			{ "Category", std::wstring{} }, { "Caption", std::wstring{} }, { "Hint", std::wstring{} }, { "Shortcut", std::wstring{} },
			{ "Enabled", true }, { "Checked", false }, { "ImageIndex", std::int64_t{ -1 } } } };

		constexpr std::array<std::string_view, 2> Members{ "Checked", "GroupIndex" };
		const TPropertyGroupDescriptor CheckGroup(
			"ActionCheck", Members,
			[](std::span<const TPropertyValue> V)
			{
				Detail::TCommandAccess::CheckActionGroup(std::get<std::int64_t>(V[1]));
			},
			[](TComponent& C, std::span<const TPropertyValue> V)
			{
				Detail::TCommandAccess::SetActionCheck(Detail::DescriptorReceiver<TAction>(C), std::get<bool>(V[0]), std::get<std::int64_t>(V[1]));
			},
			[](TComponent& C)
			{
				(void)Detail::DescriptorReceiver<TAction>(C);
			},
			nullptr, TPropertyGroupLoadPhase::BeforeOwnership, Detail::TCommandAccess::PrepareActionCheck);
		return TClassDescriptor(
			StaticIdentity(), &TComponent::StaticClass(), std::vector(Properties.begin(), Properties.end()),
			std::vector(Events.begin(), Events.end()), Dcl::TClassConstruction::Concrete, std::vector(Defaults.begin(), Defaults.end()),
			{ CheckGroup }, TVisualCapabilities{},
			[](const TClassDescriptor& Owner)
			{
				if (!Owner.IsA(TActionList::StaticIdentity()))
					throw std::invalid_argument("An action requires an Action List owner.");
			},
			[](std::span<const TOwnedComponentValues> Children, const TComponentGraphView&)
			{
				if (!Children.empty())
					throw std::invalid_argument("An action cannot own components.");
			});
	}();
	return Type;
}

const TClassIdentity& TAction::GetClassIdentity() const
{
	return StaticIdentity();
}

const Dcl::TClassIdentity& TActionList::StaticIdentity()
{
	static const Dcl::TClassIdentity Identity("TActionList", &TComponent::StaticIdentity());
	return Identity;
}

const TClassDescriptor& TActionList::StaticClass()
{
	static const Dcl::TClassDescriptor Type = []
	{
		const std::array Properties{ TPropertyDescriptor(
			"Images", TValueKind::ComponentReference,
			[](const TComponent& C) -> TPropertyValue
			{
				return TComponentRef<TComponent>(Detail::DescriptorReceiver<TActionList>(C).GetImages());
			},
			[](TComponent& C, const TPropertyValue& V)
			{
				const auto Ref = std::get<TComponentRef<TComponent>>(V);
				auto* Images = static_cast<TImageList*>(Ref.Get());
				Detail::DescriptorReceiver<TActionList>(C).SetImages(Images ? TComponentRef<TImageList>(*Images) : TComponentRef<TImageList>{});
			},
			&TImageList::StaticIdentity(), TPropertyRole::PersistentValue, nullptr, nullptr,
			[](TComponent& C)
			{
				(void)Detail::DescriptorReceiver<TActionList>(C);
			},
			L"Image source for this Action List; none preserves stored indices.", {}, TReferenceLoadPhase::References, nullptr,
			Detail::TCommandAccess::PrepareListImages)
				.WithCompiledWrite(TCompiledFormWrite::Setter)
				.WithCategory(TPropertyCategory::Appearance) };
		const std::array<TPropertyAssignment, 1> Defaults{ { { "Images", TComponentRef<TComponent>{} } } };

		return TClassDescriptor(
			StaticIdentity(), &TComponent::StaticClass(), std::vector(Properties.begin(), Properties.end()), {}, Dcl::TClassConstruction::Concrete,
			std::vector(Defaults.begin(), Defaults.end()), {}, TVisualCapabilities{}, nullptr,
			[](std::span<const TOwnedComponentValues> Children, const TComponentGraphView& Graph)
			{
				std::unordered_set<std::int64_t> CheckedGroups;
				std::size_t ActionCount = 0;
				Detail::TCommandAccess::TShortcutSet Chords;
				for (const auto& Child : Children)
				{
					if (!Child.IsClassAvailable())
					{
						Graph.Defer(Child, "ActionListComposition");
						continue;
					}
					if (Child.RequireClass("CommandGraph").IsA(TActionBarItem::StaticIdentity()))
						continue;
					if (++ActionCount > 0x7000)
						throw std::out_of_range("Action list membership exceeds its bound.");
					if (!Child.RequireClass("CommandGraph").IsA(TAction::StaticIdentity()))
						throw std::invalid_argument("Action lists own only actions.");
					const auto& Node = Graph.Find(Child.Id);
					const auto Group = std::get<std::int64_t>(Node.GetValue("GroupIndex", "ActionGroup"));
					if (Group != 0 && std::get<bool>(Node.GetValue("Checked", "ActionGroup")))
					{
						if (!CheckedGroups.insert(Group).second)
							throw TComponentGraphError(
								TComponentGraphErrorKind::Property, Node.Id, "Checked", "Two checked actions belong to the same group.");
					}
					const auto At = std::find_if(Child.GetValues("CommandGraph").begin(), Child.GetValues("CommandGraph").end(),
						[](const auto& V)
						{
							return V.Name == "Shortcut";
						});
					if (At == Child.GetValues("CommandGraph").end())
						throw std::invalid_argument("Action requires a prepared Shortcut.");
					const auto S = Detail::TCommandAccess::ParseShortcut(std::get<std::wstring>(At->Value));
					if (!S)
						continue;
					Chords.Add(*S);
				}
			},
			[](const TComponentGraphNode& Node, const TComponentGraphView& Graph)
			{
				const auto Source = Node.GetReference("Images", "CommandGraph");
				if (!Source)
					return;
				const auto& Images = Graph.Find(*Source);
				const auto Count = std::get<TImageCollection>(Images.GetValue("Images", "CommandGraph")).GetCount();
				for (const auto Id : Node.Children)
				{
					const auto& Action = Graph.Find(Id);
					if (!Action.IsClassAvailable())
					{
						Graph.Defer(Action, "ActionImageIndex");
						continue;
					}
					if (Action.RequireClass("CommandGraph").IsA(TActionBarItem::StaticIdentity()))
						continue;
					const auto Index = std::get<std::int64_t>(Action.GetValue("ImageIndex", "CommandGraph"));
					if (Index >= 0 && static_cast<std::size_t>(Index) >= Count)
						throw TComponentGraphError(
							TComponentGraphErrorKind::Property, Action.Id, "ImageIndex", "Action image index requires an existing image.");
				}
			});
	}();
	return Type;
}

const TClassIdentity& TActionList::GetClassIdentity() const
{
	return StaticIdentity();
}

namespace Detail
{
	constexpr std::array<std::string_view, 7> MenuMembers{ "Kind", "Caption", "Enabled", "Checked", "Visible", "RadioItem", "GroupIndex" };

	TMenuItemKind MenuKind(std::int64_t Value)
	{
		if (Value < 0 || Value > 2)
			throw std::out_of_range("Unknown menu item kind.");
		return static_cast<TMenuItemKind>(Value);
	}

	void ValidateMenuPresentation(std::span<const TPropertyValue> Values)
	{
		const auto Kind = MenuKind(std::get<std::int64_t>(Values[0]));
		const auto& Caption = std::get<std::wstring>(Values[1]);
		TCommandAccess::Text(Caption, true);
		if (Kind == TMenuItemKind::Separator && (!Caption.empty() || !std::get<bool>(Values[2]) || std::get<bool>(Values[3])))
			throw std::invalid_argument("Clear Caption and Checked and set Enabled true before selecting Separator.");
	}

	void ValidateMenuChildren(std::span<const TOwnedComponentValues> Children, const TComponentGraphView& Graph)
	{
		for (const auto& Child : Children)
		{
			if (!Child.IsClassAvailable())
			{
				Graph.Defer(Child, "MenuComposition");
				continue;
			}
			if (!Child.RequireClass("MenuComposition").IsA(TMenuItem::StaticIdentity()))
				throw std::invalid_argument("Menus own only menu items.");
		}
	}

	void ValidateMenuGraph(const TComponentGraphNode& Node, const TComponentGraphView& Graph)
	{
		const auto Kind = MenuKind(std::get<std::int64_t>(Node.GetValue("Kind", "CommandGraph")));
		if (Kind != TMenuItemKind::Submenu && !Node.Children.empty())
			throw TComponentGraphError(TComponentGraphErrorKind::Ownership, Node.Id, "", "Clear owned items before selecting a leaf kind.");
		if (Kind != TMenuItemKind::Command)
		{
			if (Node.GetReference("Action", "CommandGraph"))
				throw TComponentGraphError(TComponentGraphErrorKind::Reference, Node.Id, "Action", "Clear Action before selecting this kind.");
			if (!Node.Events.empty())
				throw TComponentGraphError(TComponentGraphErrorKind::Event, Node.Id, "OnClick", "Clear OnClick before selecting this kind.");
		}
		Graph.CheckRule(
			[&]
			{
				if (Node.Owner)
				{
					const auto& Owner = Graph.Find(*Node.Owner);
					if (std::get<bool>(Node.GetValue("Checked", "MenuRadio")) && std::get<bool>(Node.GetValue("RadioItem", "MenuRadio")))
					{
						const auto Group = std::get<std::int64_t>(Node.GetValue("GroupIndex", "MenuRadio"));
						for (auto Id : Owner.Children)
						{
							if (Id == Node.Id)
								break;
							const auto& Peer = Graph.Find(Id);
							if (Peer.IsClassAvailable() && std::get<bool>(Peer.GetValue("RadioItem", "MenuRadio")) &&
								std::get<bool>(Peer.GetValue("Checked", "MenuRadio")) &&
								std::get<std::int64_t>(Peer.GetValue("GroupIndex", "MenuRadio")) == Group)
								throw TComponentGraphError(
									TComponentGraphErrorKind::Property, Node.Id, "Checked", "Two checked radio items belong to the same menu group.");
						}
					}
					if (std::get<bool>(Node.GetValue("Default", "MenuDefault")))
					{
						for (auto Id : Owner.Children)
						{
							if (Id == Node.Id)
								break;
							const auto& Sibling = Graph.Find(Id);
							if (Sibling.IsClassAvailable() && std::get<bool>(Sibling.GetValue("Default", "MenuDefault")))
								throw TComponentGraphError(
									TComponentGraphErrorKind::Property, Node.Id, "Default", "A menu level can have only one default item.");
						}
					}
					if (Owner.RequireClass("MenuOwner").IsA(TMenuItem::StaticIdentity()) &&
						MenuKind(std::get<std::int64_t>(Owner.GetValue("Kind", "MenuOwner"))) != TMenuItemKind::Submenu)
						throw TComponentGraphError(TComponentGraphErrorKind::Ownership, Node.Id, "", "Menu items require an actual Submenu owner.");
				}
			});
		Graph.CheckRule(
			[&]
			{
				if (const auto Action = Node.GetReference("Action", "CommandGraph"))
				{
					const auto& Target = Graph.Find(*Action);
					if (!Target.Owner || !Graph.Find(*Target.Owner).RequireClass("MenuActionOwner").IsA(TActionList::StaticIdentity()))
						throw TComponentGraphError(
							TComponentGraphErrorKind::Reference, Node.Id, "Action", "Menu actions require an Action List owner in this graph.");
				}
			});
	}

	void ValidateFormMenuGraph(const TComponentGraphNode& Node, const TComponentGraphView& Graph)
	{
		Graph.CheckRule(
			[&]
			{
				const auto Target = Node.GetReference("ActiveControl", "FormFocus");
				if (!Target)
					return;
				const auto* Child = &Graph.Find(*Target);
				const auto& Type = Child->RequireClass("FormFocus");
				if (Child == &Node || !Type.IsA(TWinControl::StaticIdentity()) ||
					(!Type.GetIdentity().GetTraits().TabStop && !std::get<bool>(Child->GetValue("TabStop", "FormFocus"))))
					throw TComponentGraphError(
						TComponentGraphErrorKind::Reference, Node.Id, "ActiveControl", "ActiveControl needs a focusable child.");
				while (Child->Id != Node.Id)
				{
					if (!Child->Parent || Child->RequireClass("FormFocus").IsA(TForm::StaticIdentity()))
						throw TComponentGraphError(
							TComponentGraphErrorKind::Reference, Node.Id, "ActiveControl", "ActiveControl must belong to this form.");
					Child = &Graph.Find(*Child->Parent);
				}
			});
		for (const auto Field : { "DefaultButton", "CancelButton" })
			Graph.CheckRule(
				[&]
				{
					const auto Target = Node.GetReference(Field, "FormDialogButtons");
					if (!Target)
						return;
					const auto* Button = &Graph.Find(*Target);
					if (!Button->RequireClass("FormDialogButtons").IsA(TButton::StaticIdentity()))
						throw TComponentGraphError(TComponentGraphErrorKind::Reference, Node.Id, Field, "Form dialog buttons require a Button.");
					while (Button->Id != Node.Id)
					{
						(void)Button->RequireClass("FormDialogButtons");
						if (!Button->Parent)
							throw TComponentGraphError(TComponentGraphErrorKind::Reference, Node.Id, Field,
								"Form dialog buttons require this form's final visual ancestry.");
						Button = &Graph.Find(*Button->Parent);
					}
				});
		Graph.CheckRule(
			[&]
			{
				if (auto Ref = Node.GetReference("WindowMenu", "MDIMenus"))
				{
					const auto& I = Graph.Find(*Ref);
					if (!I.Owner || I.Owner != Node.GetReference("MainMenu", "MDIMenus") ||
						MenuKind(std::get<std::int64_t>(I.GetValue("Kind", "MDIMenus"))) != TMenuItemKind::Submenu)
						throw TComponentGraphError(
							TComponentGraphErrorKind::Reference, Node.Id, "WindowMenu", "WindowMenu must be a submenu of the form's main menu.");
				}
			});
		const auto Menu = Node.GetReference("MainMenu", "CommandGraph");
		if (!Menu)
			return;
		const auto List = Node.GetReference("ActionList", "CommandGraph");
		const auto Visit = [&](auto&& Self, const TComponentGraphNode& Owner) -> void
		{
			for (const auto Child : Owner.Children)
			{
				const auto& Item = Graph.Find(Child);
				if (Item.IsClassAvailable())
				{
					if (const auto Action = Item.GetReference("Action", "CommandGraph"); Action && (!List || Graph.Find(*Action).Owner != List))
						throw TComponentGraphError(TComponentGraphErrorKind::Reference, Item.Id, "Action",
							"Attached menu actions require the form's configured ActionList.");
				}
				else
					Graph.Defer(Item, "FormMenuActions");
				Self(Self, Item);
			}
		};
		Visit(Visit, Graph.Find(*Menu));
	}
}

const Dcl::TClassIdentity& TMenuItem::StaticIdentity()
{
	static const Dcl::TClassIdentity Identity("TMenuItem", &TComponent::StaticIdentity(),
		[]
		{
			auto Traits = TComponent::StaticIdentity().GetTraits();
			Traits.PublishesVisible = true;
			return Traits;
		}());
	return Identity;
}

std::int64_t TMenuItem::GetGroupIndex() const
{
	GetContext().CheckThread();
	return GroupIndex_;
}

bool TMenuItem::GetDefault() const
{
	GetContext().CheckThread();
	return Default_;
}

void TMenuItem::SetDefault(bool Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Value == Default_)
		return;
	Detail::TCommandAccess::TMenuDefaultWrite Write(*this, Value);
	Write.Publish();
	Write.Complete();
}

void TMenuItem::SetGroupIndex(std::int64_t Value)
{
	CheckMutable();
	if (Value < 0 || Value > 255)
		throw std::out_of_range("GroupIndex must be between 0 and 255.");
	Detail::TCommandAccess::SetMenuLocal(*this, Kind_, Caption_, Enabled_, Checked_, Visible_, RadioItem_, Value);
}

bool TMenuItem::GetRadioItem() const
{
	GetContext().CheckThread();
	return RadioItem_;
}

void TMenuItem::SetRadioItem(bool Value)
{
	Detail::TCommandAccess::SetMenuLocal(*this, Kind_, Caption_, Enabled_, Checked_, Visible_, Value, GroupIndex_);
}

namespace Detail
{
	void RefreshMenuImages(TComponent& Owner)
	{
		auto Plan = TCommandAccess::PrepareMenuInvalidation(Owner, false);
		TCommandAccess::MenuChanged(Owner, Plan);
		TCommandAccess::Complete(Plan);
	}
}

int TMenuItem::GetImageIndex() const
{
	if (Action_)
		return Action_.Get()->GetImageIndex();
	return GetLocalImageIndex();
}

int TMenuItem::GetLocalImageIndex() const
{
	GetContext().CheckThread();
	return ImageIndex_;
}

void TMenuItem::SetImageIndex(int Value)
{
	CheckMutable();
	Detail::ItemImageIndex(Value);
	if (Value == ImageIndex_)
		return;
	ImageIndex_ = Value;
	Detail::RefreshMenuImages(*this);
}

void TCompiledFormWrites::MenuPresentation(
	TMenuItem& Control, std::int64_t Kind, const std::wstring& Caption, bool Enabled, bool Checked, bool Visible, bool Radio, std::int64_t Group)
{
	Detail::TCommandAccess::SetMenuLocal(Control, Detail::MenuKind(Kind), Caption, Enabled, Checked, Visible, Radio, Group);
}

const TClassDescriptor& TMenuItem::StaticClass()
{
	static const Dcl::TClassDescriptor Type = []
	{
		constexpr auto Persistent = TPropertyRole::PersistentValue;
		const std::array Choices{ TPropertyChoice{ std::int64_t{ 0 }, L"Command" }, TPropertyChoice{ std::int64_t{ 1 }, L"Separator" },
			TPropertyChoice{ std::int64_t{ 2 }, L"Submenu" } };
		const std::array Properties{
			MakeProperty<TMenuItem, std::int64_t, &TMenuItem::GetLocalImageIndex, &TMenuItem::SetImageIndex>(
				"ImageIndex", nullptr, TPropertyRole::PersistentValue,
				[](const TPropertyValue& V)
				{
					(void)Detail::ItemImageIndex(std::get<std::int64_t>(V));
				},
				L"Image in the associated image list, or -1 for none.", {},
				[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					auto& C = Detail::DescriptorReceiver<TMenuItem>(O);
					return std::make_unique<Detail::TPreparedStoredField<int, Detail::RefreshMenuImages>>(
						C, C.ImageIndex_, Detail::ItemImageIndex(std::get<std::int64_t>(V.front())));
				})
				.WithCompiledRead("GetLocalImageIndex")
				.WithCategory(TPropertyCategory::Appearance)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::ImageIndex)),
			MakeProperty<TMenuItem, bool, &TMenuItem::GetDefault, &TMenuItem::SetDefault>("Default", nullptr, Persistent, nullptr,
				L"Show this item in bold as the default choice at this menu level.", {},
				[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					return std::make_unique<Detail::TCommandAccess::TMenuDefaultWrite>(
						Detail::DescriptorReceiver<TMenuItem>(C), std::get<bool>(V.front()));
				})
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TMenuItem, std::int64_t, &TMenuItem::GetGroupIndex, &TMenuItem::SetGroupIndex>(
				"GroupIndex", nullptr, Persistent,
				[](const TPropertyValue& V)
				{
					const auto Index = std::get<std::int64_t>(V);
					if (Index < 0 || Index > 255)
						throw std::out_of_range("GroupIndex must be between 0 and 255.");
				},
				L"Groups sibling radio items and assigns the top-level group for in-place activation.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TMenuItem, bool, &TMenuItem::GetRadioItem, &TMenuItem::SetRadioItem>(
				"RadioItem", nullptr, Persistent, nullptr, L"Show a bullet for the checked choice in this group.")
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"Kind", TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TMenuItem>(C).GetKind());
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					Detail::DescriptorReceiver<TMenuItem>(C).SetKind(Detail::MenuKind(std::get<std::int64_t>(V)));
				},
				nullptr, Persistent,
				[](const TPropertyValue& V)
				{
					(void)Detail::MenuKind(std::get<std::int64_t>(V));
				},
				nullptr,
				[](TComponent& C)
				{
					(void)Detail::DescriptorReceiver<TMenuItem>(C);
				},
				L"Command, Separator, or Submenu; incompatible values must be cleared explicitly.", Choices)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TMenuItem, std::wstring, &TMenuItem::GetLocalHint, &TMenuItem::SetLocalHint>(
				"Hint", nullptr, Persistent,
				[](const TPropertyValue& V)
				{
					Detail::TCommandAccess::Text(std::get<std::wstring>(V), false);
				},
				L"Help shown while this item is highlighted. A linked action supplies its hint.", {},
				[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					auto& Item = Detail::DescriptorReceiver<TMenuItem>(O);
					return std::make_unique<Detail::TPreparedStoredField<std::wstring>>(Item, Item.Hint_, std::get<std::wstring>(V.front()));
				})
				.WithCompiledRead("GetLocalHint")
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TMenuItem, std::wstring, &TMenuItem::GetLocalCaption, &TMenuItem::SetLocalCaption>(
				"Caption", nullptr, Persistent,
				[](const TPropertyValue& V)
				{
					Detail::TCommandAccess::Text(std::get<std::wstring>(V), true);
				},
				L"Configured local caption; a bound Action supplies the displayed caption.")
				.WithCompiledRead("GetLocalCaption")
				.WithCategory(TPropertyCategory::Appearance)
				.WithTextLines(TTextLines::Single),
			MakeProperty<TMenuItem, bool, &TMenuItem::GetLocalEnabled, &TMenuItem::SetLocalEnabled>(
				"Enabled", nullptr, Persistent, nullptr, L"Configured local availability; a bound Action supplies the effective value.")
				.WithCompiledRead("GetLocalEnabled")
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TMenuItem, bool, &TMenuItem::GetLocalChecked, &TMenuItem::SetLocalChecked>(
				"Checked", nullptr, Persistent, nullptr, L"Configured local check state; a bound Action supplies the effective value.")
				.WithCompiledRead("GetLocalChecked")
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TMenuItem, bool, &TMenuItem::GetVisible, &TMenuItem::SetVisible>(
				"Visible", nullptr, Persistent, nullptr, L"Whether this item and its submenu are included in the displayed menu.")
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"Action", TValueKind::ComponentReference,
				[](const TComponent& C) -> TPropertyValue
				{
					return TComponentRef<TComponent>(Detail::DescriptorReceiver<TMenuItem>(C).GetAction());
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					const auto& Ref = std::get<TComponentRef<TComponent>>(V);
					if (Ref.GetIdentity() && (!Ref || !Ref.Get()->GetClassIdentity().IsA(TAction::StaticIdentity())))
						throw std::invalid_argument("Action requires a live Action.");
					Detail::DescriptorReceiver<TMenuItem>(C).SetAction(
						Ref ? TComponentRef<TAction>(static_cast<TAction&>(*Ref.Get())) : TComponentRef<TAction>{});
				},
				&TAction::StaticIdentity(), Persistent, nullptr, nullptr,
				[](TComponent& C)
				{
					(void)Detail::DescriptorReceiver<TMenuItem>(C);
				},
				L"When an action is assigned, its caption, enabled and checked state are shown instead of the stored local values. Set Action to (none) to use the local values.",
				{}, TReferenceLoadPhase::References, nullptr, Detail::TCommandAccess::PrepareMenuActionWrite)
				.WithCompiledWrite(TCompiledFormWrite::Setter)
				.WithCategory(TPropertyCategory::Action)
		};
		const std::array Events{ MakeEvent<TMenuItem, &TMenuItem::GetOnClick>(
			"OnClick", L"When an enabled command item invokes its local command without an Action binding. Sender is the menu item.")
				.WithCategory(TPropertyCategory::Action) };
		const std::array<TPropertyAssignment, 11> Defaults{ { { "ImageIndex", std::int64_t{ -1 } }, { "Hint", std::wstring{} },
			{ "RadioItem", false }, { "Default", false }, { "GroupIndex", std::int64_t{ 0 } }, { "Kind", std::int64_t{ 0 } },
			{ "Caption", std::wstring{} }, { "Enabled", true }, { "Checked", false }, { "Visible", true },
			{ "Action", TComponentRef<TComponent>{} } } };
		const std::array Groups{ TPropertyGroupDescriptor(
			"MenuPresentation", Detail::MenuMembers, &Detail::ValidateMenuPresentation,
			[](TComponent& C, std::span<const TPropertyValue> V)
			{
				TCompiledFormWrites::MenuPresentation(Detail::DescriptorReceiver<TMenuItem>(C), std::get<std::int64_t>(V[0]),
					std::get<std::wstring>(V[1]), std::get<bool>(V[2]), std::get<bool>(V[3]), std::get<bool>(V[4]), std::get<bool>(V[5]),
					std::get<std::int64_t>(V[6]));
			},
			[](TComponent& C)
			{
				(void)Detail::DescriptorReceiver<TMenuItem>(C);
			},
			nullptr, TPropertyGroupLoadPhase::BeforeOwnership, Detail::TCommandAccess::PrepareMenuWrite) };

		return TClassDescriptor(
			StaticIdentity(), &TComponent::StaticClass(), Detail::AccessibilityProperties<TMenuItem>(Properties),
			std::vector(Events.begin(), Events.end()), Dcl::TClassConstruction::Concrete, Detail::AccessibilityDefaults(Defaults),
			Detail::AccessibilityGroups<TMenuItem>(Groups), TVisualCapabilities{},
			[](const TClassDescriptor& Owner)
			{
				if (!Owner.IsA(TMainMenu::StaticIdentity()) && !Owner.IsA(TMenuItem::StaticIdentity()) && !Owner.IsA(TContextMenu::StaticIdentity()))
					throw std::invalid_argument("Menu items require a menu owner.");
			},
			&Detail::ValidateMenuChildren, &Detail::ValidateMenuGraph);
	}();
	return Type;
}

const TClassIdentity& TMenuItem::GetClassIdentity() const
{
	return StaticIdentity();
}

const Dcl::TClassIdentity& TMainMenu::StaticIdentity()
{
	static const Dcl::TClassIdentity Identity("TMainMenu", &TComponent::StaticIdentity());
	return Identity;
}

TComponentRef<TImageList> TMainMenu::GetImages() const
{
	GetContext().CheckThread();
	return State_->Images;
}

void TMainMenu::SetImages(TComponentRef<TImageList> Value)
{
	CheckMutable();
	if (Value.GetIdentity() == State_->Images.GetIdentity())
		return;
	Detail::TBoundImagesWrite<TMainMenu, Detail::RefreshMenuImages> Write(*this, State_->Images, Value);
	Write.Publish();
	Write.Complete();
}

std::unique_ptr<TPreparedPropertyWrite> TMainMenu::PrepareImages(
	TComponent& Owner, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
{
	auto& C = Detail::DescriptorReceiver<TMainMenu>(Owner);
	return std::make_unique<Detail::TBoundImagesWrite<TMainMenu, Detail::RefreshMenuImages>>(
		C, C.State_->Images, Detail::ButtonImageSource(V.front()));
}

const TClassDescriptor& TMainMenu::StaticClass()
{
	static const Dcl::TClassDescriptor Type = []
	{
		const std::array Events{ MakeEvent<TMainMenu, &TMainMenu::GetOnOpening>(
			"OnOpening", L"Before the menu opens. Sender is the main menu; update menu content or command state here.")
				.WithCategory(TPropertyCategory::Behavior) };

		return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(), { Detail::BoundImagesProperty<TMainMenu, &TMainMenu::PrepareImages>() },
			std::vector(Events.begin(), Events.end()), Dcl::TClassConstruction::Concrete, { { "Images", TComponentRef<TComponent>{} } }, {},
			TVisualCapabilities{}, nullptr, &Detail::ValidateMenuChildren);
	}();
	return Type;
}

const TClassIdentity& TMainMenu::GetClassIdentity() const
{
	return StaticIdentity();
}

const Dcl::TClassIdentity& TContextMenu::StaticIdentity()
{
	static const Dcl::TClassIdentity Identity("TContextMenu", &TComponent::StaticIdentity());
	return Identity;
}

TComponentRef<TImageList> TContextMenu::GetImages() const
{
	GetContext().CheckThread();
	return State_->Images;
}

void TContextMenu::SetImages(TComponentRef<TImageList> Value)
{
	CheckMutable();
	if (Value.GetIdentity() == State_->Images.GetIdentity())
		return;
	Detail::TBoundImagesWrite<TContextMenu, Detail::RefreshMenuImages> Write(*this, State_->Images, Value);
	Write.Publish();
	Write.Complete();
}

std::unique_ptr<TPreparedPropertyWrite> TContextMenu::PrepareImages(
	TComponent& Owner, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
{
	auto& C = Detail::DescriptorReceiver<TContextMenu>(Owner);
	return std::make_unique<Detail::TBoundImagesWrite<TContextMenu, Detail::RefreshMenuImages>>(
		C, C.State_->Images, Detail::ButtonImageSource(V.front()));
}

const TClassDescriptor& TContextMenu::StaticClass()
{
	static const Dcl::TClassDescriptor Type = []
	{
		const std::array Events{ MakeEvent<TContextMenu, &TContextMenu::GetOnOpening>("OnOpening",
									 L"Before tracking starts. Inspect PopupComponent and PopupPoint, update commands or call CancelOpening."),
			MakeEvent<TContextMenu, &TContextMenu::GetOnClose>(
				"OnClose", L"After the popup closes and before a selected command executes. Receives the close reason.") };

		return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(),
			{ Detail::BoundImagesProperty<TContextMenu, &TContextMenu::PrepareImages>() }, std::vector(Events.begin(), Events.end()),
			Dcl::TClassConstruction::Concrete, { { "Images", TComponentRef<TComponent>{} } }, {}, TVisualCapabilities{}, nullptr,
			&Detail::ValidateMenuChildren);
	}();
	return Type;
}

const TClassIdentity& TContextMenu::GetClassIdentity() const
{
	return StaticIdentity();
}

void TMenuItem::PrepareOwnedComponentAdoption(TComponent& C)
{
	if (Kind_ != TMenuItemKind::Submenu)
		throw std::invalid_argument("Only submenu items own children.");
	Detail::TCommandAccess::PrepareMenuMembership(*this, C);
}

void TMainMenu::PrepareOwnedComponentAdoption(TComponent& C)
{
	Detail::TCommandAccess::PrepareMenuMembership(*this, C);
}

void TContextMenu::PrepareOwnedComponentAdoption(TComponent& C)
{
	Detail::TCommandAccess::PrepareMenuMembership(*this, C);
}

std::unique_ptr<TComponent::TPreparedOwnershipChange> TMenuItem::PrepareOwnershipChange(const TOwnershipChange& Change)
{
	return Detail::TCommandAccess::PrepareMenuOwnership(Change);
}

std::unique_ptr<TComponent::TPreparedOwnershipChange> TMainMenu::PrepareOwnershipChange(const TOwnershipChange& Change)
{
	return Detail::TCommandAccess::PrepareMenuOwnership(Change);
}

std::unique_ptr<TComponent::TPreparedOwnershipChange> TContextMenu::PrepareOwnershipChange(const TOwnershipChange& Change)
{
	return Detail::TCommandAccess::PrepareMenuOwnership(Change);
}

TMenuItem& TMenuItem::InsertItem(std::size_t Index, TMenuItemKind Kind)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	auto Pending = MakeComponent<TMenuItem>(GetConstructionContext(), Kind);
	return AdoptOwnedComponentAt(std::move(Pending), Index);
}

void TMenuItem::MoveItem(TMenuItem& Item, std::size_t Index)
{
	MoveOwnedComponent(Item, Index);
}

TMenuItem& TMainMenu::InsertItem(std::size_t Index, TMenuItemKind Kind)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	auto Pending = MakeComponent<TMenuItem>(GetConstructionContext(), Kind);
	return AdoptOwnedComponentAt(std::move(Pending), Index);
}

void TMainMenu::MoveItem(TMenuItem& Item, std::size_t Index)
{
	MoveOwnedComponent(Item, Index);
}

TMenuItem& TContextMenu::InsertItem(std::size_t Index, TMenuItemKind Kind)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	auto Pending = MakeComponent<TMenuItem>(GetConstructionContext(), Kind);
	return AdoptOwnedComponentAt(std::move(Pending), Index);
}

void TContextMenu::MoveItem(TMenuItem& Item, std::size_t Index)
{
	MoveOwnedComponent(Item, Index);
}

void TCompiledFormWrites::ActionCheck(TAction& Control, bool Checked, std::int64_t GroupIndex)
{
	using namespace Detail;
	TCommandAccess::SetActionCheck(Control, Checked, GroupIndex);
}

std::wstring TCompiledFormReads::Shortcut(const TAction& C)
{
	const auto Value = C.GetShortcut();
	return Value ? Detail::TCommandAccess::ShortcutText(*Value) : std::wstring{};
}
