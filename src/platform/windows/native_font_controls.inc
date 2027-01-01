namespace Detail
{
	struct TNativeFontView
	{
		TNativePaintLifetime Paint;
		TNativeFontLease Managed, Alias;
		std::shared_ptr<const void> InstalledLease;
		HFONT Borrowed = nullptr;
		bool Override = false;
		std::uint64_t Revision = 0, PresentationGeneration = 0;
	};

	std::array<const void*, 3> TFormTestAccess::NativeFontOwnership(const TWinControl& C)
	{
		const auto& View = C.NativeFont_;
		if (!View)
			return {};
		const auto Installed = View->InstalledLease.get();
		return { View->Managed.get(), C.Session_->Fonts.FindOwned(reinterpret_cast<HFONT>(const_cast<void*>(Installed))).get(), Installed };
	}

	struct TPreparedNativeFontViews
	{
		struct TEntry
		{
			TComponentRef<TWinControl> Control;
			std::shared_ptr<TNativeFontView> View;
		};

		std::vector<TEntry> Entries;
	};

	class TManagedFontDelivery
	{
	public:
		TManagedFontDelivery(
			TWinControl& C, HWND Window, std::uint64_t Generation, HFONT Font, TNativePublicationPurpose Purpose, TNativePresentationMode Mode)
			: Previous_(Current)
			, Control_(C)
			, Window_(Window)
			, Generation_(Generation)
			, Font_(Font)
			, Delivery_{ Purpose, Mode, this }
		{
			Current = this;
		}

		~TManagedFontDelivery()
		{
			Current = Previous_;
		}

		static std::optional<TNativeFontDelivery> Consume(TWinControl& C, HWND Window, std::uint64_t Generation, HFONT Font) noexcept
		{
			auto* Token = Current;
			if (!Token || Token->Consumed_ || !Token->Matches(C, Window, Generation) || Token->Font_ != Font)
				return {};
			Token->Consumed_ = true;
			return Token->Delivery_;
		}

		static bool Pending(const TWinControl& C, HWND Window, std::uint64_t Generation) noexcept
		{
			for (auto* Token = Current; Token; Token = Token->Previous_)
				if (!Token->Forwarded_ && Token->Matches(C, Window, Generation))
					return true;
			return false;
		}

		bool Forward(TWinControl& C, HWND Window, std::uint64_t Generation, HFONT Font) noexcept
		{
			if (!Consumed_ || Forwarded_ || !Matches(C, Window, Generation) || Font_ != Font)
				return false;
			Forwarded_ = true;
			return true;
		}

	private:
		bool Matches(const TWinControl& C, HWND Window, std::uint64_t Generation) const noexcept
		{
			return Control_.Get() == &C && Window_ == Window && Generation_ == Generation;
		}

		static inline thread_local TManagedFontDelivery* Current = nullptr;
		TManagedFontDelivery* Previous_;
		TComponentRef<TWinControl> Control_;
		HWND Window_;
		std::uint64_t Generation_;
		HFONT Font_;
		bool Consumed_ = false, Forwarded_ = false;
		TNativeFontDelivery Delivery_;
	};

	namespace
	{
		void DeliverManagedFont(TWinControl& C, HWND Window, std::uint64_t Generation, const TNativeFontLease& Font,
			TNativePublicationPurpose Purpose, TNativePresentationMode Mode)
		{
			if (TManagedFontDelivery::Pending(C, Window, Generation))
				return;
			TManagedFontDelivery Token(C, Window, Generation, Font->GetHandle(), Purpose, Mode);
			CallbackSendMessage(Window, WM_SETFONT, reinterpret_cast<WPARAM>(Font->GetHandle()), TRUE);
		}

		const TFontValue& SystemMessageValue()
		{
			static const TFontValue Value = TSystemMessageFont{};
			return Value;
		}
	}

	std::uint64_t TFormTestAccess::NativeWindowGeneration(const TWinControl& C)
	{
		C.GetContext().CheckThread();
		return C.NativeGeneration_;
	}

	void TFormTestAccess::SendManagedFontAtGeneration(TWinControl& C, std::uint64_t Generation, HFONT Font)
	{
		C.GetContext().CheckThread();
		TManagedFontDelivery Delivery(C, C.Handle_, Generation, Font, TNativePublicationPurpose::Presentation, TNativePresentationMode::Live);
		CallbackSendMessage(C.Handle_, WM_SETFONT, reinterpret_cast<WPARAM>(Font), TRUE);
	}

	bool TNativeFontAccess::UsesMenuFont(const TControl& C)
	{
		const auto* Window = C.WindowControl();
		return Window && Window->NativeState_->UseSystemMenuFont;
	}

	void TNativeFontAccess::SetMenuFontSource(TWinControl& C, bool Menu) noexcept
	{
		C.NativeState_->UseSystemMenuFont = Menu;
	}

	TNativeFontAccess::TSource TNativeFontAccess::ResolveSource(const TControl& C, const TControl* Target, const TFontValue* Proposed, bool Menu)
	{
		for (auto* Current = &C; Current; Current = Current->Parent_)
		{
			if (Current == Target ? Menu : UsesMenuFont(*Current))
				return { SystemMessageValue(), true };
			const auto& Font = Current == Target ? *Proposed : Current->Font_;
			if (!std::holds_alternative<TParentFont>(Font))
				return { Font, false };
		}
		return { SystemMessageValue(), false };
	}

	const TFontValue& TNativeFontAccess::Resolve(const TControl& C)
	{
		return ResolveSource(C).Value;
	}

	bool TNativeFontAccess::HasView(const TWinControl& C) noexcept
	{
		return C.NativeFont_ != nullptr;
	}

	TNativeFontLease TNativeFontAccess::Pin(const TWinControl& C) noexcept
	{
		const auto& View = C.NativeFont_;
		return View ? (View->Override ? View->Alias : View->Managed) : TNativeFontLease{};
	}

	std::shared_ptr<TNativeFontView> TNativeFontAccess::PrepareView(TWinControl& C, TDpi Dpi)
	{
		auto View = std::make_shared<TNativeFontView>();
		const auto Source = ResolveSource(C);
		View->Managed = C.Session_->Fonts.Prepare(Source.Value, Dpi, Source.Menu);
		return View;
	}

	std::shared_ptr<TPreparedNativeFontViews> TNativeFontAccess::PrepareViews(std::span<const TComponentRef<TWinControl>> Controls, TDpi Dpi)
	{
		auto Plan = std::make_shared<TPreparedNativeFontViews>();
		Plan->Entries.reserve(Controls.size());
		for (const auto& Ref : Controls)
		{
			auto* C = Ref.Get();
			if (!C)
				throw std::logic_error("Design font preparation source is unavailable.");
			Plan->Entries.push_back({ Ref, PrepareView(*C, Dpi) });
		}
		return Plan;
	}

	void TNativeFontAccess::Created(TWinControl& C)
	{
		std::shared_ptr<TNativeFontView> View;
		if (C.Design_ && C.Design_->Building)
		{
			const auto& Plan = C.Design_->PreparedFonts;
			if (!Plan)
				throw std::logic_error("Design native fonts were not prepared.");
			const auto Entry = std::find_if(Plan->Entries.begin(), Plan->Entries.end(),
				[&](const auto& E)
				{
					return E.Control.Get() == &C;
				});
			if (Entry == Plan->Entries.end() || !Entry->View)
				throw std::logic_error("Design native font candidate is unavailable or already consumed.");
			const auto& Candidate = Entry->View;
			const auto Source = ResolveSource(C);
			if (Candidate->Managed->IsMenuFont() != Source.Menu || Candidate->Managed->GetDpi() != *C.GetWindowDpi() ||
				Candidate->Managed->GetRequested() != Source.Value || Candidate->Managed->GetEpoch() != C.Session_->Fonts.GetEpoch())
				throw std::logic_error("Prepared Design font differs from its actual native view.");
			View = std::exchange(Entry->View, {});
		}
		else
			View = PrepareView(C, *C.GetWindowDpi());
		C.NativeFont_ = View;
		TNativeContentAccess::Created(C);
		TNativeThemeAccess::Created(C);
		DeliverManagedFont(
			C, C.Handle_, C.NativeGeneration_, View->Managed, TNativePublicationPurpose::Presentation, TNativePresentationMode::Strict);
	}

	void TNativeFontAccess::Destroying(const TWinControl& C, HWND Window) noexcept
	{
		static constexpr std::array DeletesInstalledFont{ TWinControl::TNativeKind::IPAddress };
		if (std::ranges::find(DeletesInstalledFont, C.Kind_) != DeletesInstalledFont.end())
		{
			// These window classes delete their current HFONT during native teardown. Session and caller fonts are borrowed.
			DefSubclassProc(Window, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), FALSE);
		}
	}

	TNativeFontDelivery TNativeFontAccess::Observe(TWinControl& C, HWND Window, UINT Message, WPARAM W, LPARAM L)
	{
		TNativeFontDelivery Delivery{ TNativePublicationPurpose::SourceChange, TNativePresentationMode::Strict };
		if (Message == WM_SETFONT && C.NativeFont_)
		{
			const auto Font = reinterpret_cast<HFONT>(W);
			if (const auto Managed = TManagedFontDelivery::Consume(C, Window, C.NativeGeneration_, Font))
				Delivery = *Managed;
			else
			{
				auto Alias = C.Session_->Fonts.FindOwned(Font);
				auto& View = *C.NativeFont_;
				if (View.Revision == UINT64_MAX)
					throw std::overflow_error("Native font revision exhausted.");
				++View.Revision;
				View.Alias = std::move(Alias);
				View.Borrowed = Font;
				View.Override = true;
			}
		}
		if (Message == WM_SETTINGCHANGE || Message == WM_FONTCHANGE || Message == WM_THEMECHANGED || Message == WM_SYSCOLORCHANGE)
			TFormAccess::SettingsChanged(C, Message, W, L);
		return Delivery;
	}

	LRESULT TNativeFontAccess::Default(TWinControl& C, HWND Window, UINT Message, WPARAM W, LPARAM L, bool Subclass, TNativeFontDelivery Delivery)
	{
		const TComponentRef<TWinControl> Self(C);
		const auto Generation = C.NativeGeneration_;
		TNativeFontLease Lease;
		if (Message == WM_SETFONT && Delivery.Managed && Delivery.Managed->Forward(C, Window, Generation, reinterpret_cast<HFONT>(W)))
		{
			const auto& View = *C.NativeFont_;
			Lease = View.Override ? View.Alias : View.Managed;
			W = reinterpret_cast<WPARAM>(View.Override ? View.Borrowed : View.Managed->GetHandle());
		}
		const auto Result = C.DefaultWindowMessage(Window, Message, W, L, Subclass);
		if (Message == WM_SETFONT && Self && C.Handle_ == Window && C.NativeGeneration_ == Generation)
			Installed(C, Window, Subclass);
		return Result;
	}

	void TNativeFontAccess::Installed(TWinControl& C, HWND Window, bool Subclass)
	{
		const TComponentRef<TWinControl> Self(C);
		const auto Generation = C.NativeGeneration_;
		const auto View = C.NativeFont_;
		const auto Font = reinterpret_cast<HFONT>(Subclass ? DefSubclassProc(Window, WM_GETFONT, 0, 0) : DefWindowProcW(Window, WM_GETFONT, 0, 0));
		if (Self && C.Handle_ == Window && C.NativeGeneration_ == Generation && C.NativeFont_ == View)
			View->InstalledLease = std::shared_ptr<const void>(C.Session_->Fonts.FindOwned(Font), Font);
	}

	TNativePaintLease TNativeFontAccess::PaintLifetime(const TWinControl& C)
	{
		return TNativePaintLease(C.NativeFont_, &C.NativeFont_->Paint);
	}

	TNativePaintLease TNativeFontAccess::PreparedPaintLifetime(const std::shared_ptr<TPreparedNativeFontViews>& Plan, const TWinControl& C)
	{
		const auto Entry = std::find_if(Plan->Entries.begin(), Plan->Entries.end(),
			[&](const auto& E)
			{
				return E.Control.Get() == &C;
			});
		if (Entry == Plan->Entries.end() || !Entry->View)
			throw std::logic_error("The prepared native paint lifetime is unavailable.");
		return TNativePaintLease(Entry->View, &Entry->View->Paint);
	}

	TNativeFontSelection TNativeFontAccess::Select(const TWinControl& C, HDC Dc, TNativePaintLease Paint)
	{
		const auto& View = *C.NativeFont_;
		if (View.Override)
		{
			auto Borrowed = View.Borrowed;
			// An explicit external WM_SETFONT(null) requests the Win32 system font.
			if (!Borrowed)
			{
				Borrowed = static_cast<HFONT>(GetStockObject(SYSTEM_FONT));
				if (!Borrowed)
					NativeError("External default system font");
			}
			return TNativeFontSelection(Dc, Borrowed, View.Alias, std::move(Paint));
		}
		return TNativeFontSelection(Dc, View.Managed, std::move(Paint));
	}

	struct TNativeFontAccess::TCohort
	{
		struct TSource
		{
			TComponentRef<TControl> Control;
			std::uint64_t FontRevision, ParentRevision, NativeGeneration = 0;
			HWND Window = nullptr;
			std::vector<TComponentId> Children;
		};

		struct TNode
		{
			TComponentRef<TWinControl> Control;
			HWND Window;
			std::uint64_t NativeGeneration, ViewRevision;
			std::shared_ptr<TNativeFontView> View;
			TNativeFontLease Prepared, Previous, PreviousAlias;
			std::shared_ptr<TLayoutWorkspace> Work, PreviousWork;
			bool Installed = false, Superseded = false;
		};

		std::vector<TSource> Sources;
		std::unordered_map<TComponentId, std::size_t> SourceIndex;
		std::vector<TNode> Nodes;
		TComponentRef<TControl> Target;
		TComponentRef<TForm> Scope;
		std::uint64_t ScopeGeneration = 0, ScopeNativeGeneration = 0;
		TFontValue Value = TParentFont{};
		std::shared_ptr<TNativeSession> Session;
		std::uint64_t SettingsEpoch = 0;
		bool MenuFont = false;
		bool Published = false, WorkInstalled = false, Held = false, ClearTarget = false;
		TNativePublicationPurpose Purpose;

		explicit TCohort(TNativePublicationPurpose Value)
			: Purpose(Value)
		{
		}

		~TCohort()
		{
			Release();
		}

		void ReleaseHold() noexcept
		{
			if (std::exchange(Held, false))
				--Session->LayoutBatchDepth;
		}

		void Release() noexcept
		{
			if (WorkInstalled)
				for (auto& N : Nodes)
					if (auto* C = N.Control.Get(); N.Installed && C && C->NativeFont_ == N.View && C->NativeState_->PreparedLayout == N.Work)
						C->NativeState_->PreparedLayout = N.PreviousWork;
			WorkInstalled = false;
			ReleaseHold();
		}

		void Source(TControl& C)
		{
			if (!SourceIndex.try_emplace(C.GetIdentity(), Sources.size()).second)
				return;
			TSource S{ TComponentRef<TControl>(C), C.FontRevision_, C.ParentRevision_ };
			if (auto* W = C.WindowControl())
			{
				S.Window = W->Handle_;
				S.NativeGeneration = W->NativeGeneration_;
				for (auto* Child : W->Controls_)
					S.Children.push_back(Child->GetIdentity());
			}
			Sources.push_back(std::move(S));
		}

		void Add(TControl& C)
		{
			for (auto* Ancestor = &C; Ancestor; Ancestor = Ancestor->Parent_)
				Source(*Ancestor);
			if (auto* W = C.WindowControl(); W && W->Handle_)
			{
				const auto& View = W->NativeFont_;
				if (!View)
					throw std::logic_error("Native font view has not been published.");
				if (View->Revision == UINT64_MAX)
					throw std::overflow_error("Native font revision exhausted.");
				Session = W->Session_;
				SettingsEpoch = Session->Fonts.GetEpoch();
				const auto Font = ResolveSource(C, Target.Get(), &Value, MenuFont);
				Nodes.push_back({ TComponentRef<TWinControl>(*W), W->Handle_, W->NativeGeneration_, View->Revision, View,
					Session->Fonts.Prepare(Font.Value, *W->GetWindowDpi(), Font.Menu), View->Managed, View->Alias,
					TLayoutAccess::PrepareDesignLayout(*W), W->NativeState_->PreparedLayout });
			}
		}

		void Inheriting(TControl& C, bool Root)
		{
			if (!Root && (!C.IsConstructionComplete() || UsesMenuFont(C) || !std::holds_alternative<TParentFont>(C.Font_)))
				return;
			Add(C);
			if (auto* W = C.WindowControl())
				for (auto* Child : W->Controls_)
					Inheriting(*Child, false);
		}

		void Reserve()
		{
			if (Session)
				ReserveAppendCapacity(Session->Layouts, Sources.size());
		}

		bool Current() const
		{
			if (Session && Session->Fonts.GetEpoch() != SettingsEpoch)
				return false;
			for (const auto& S : Sources)
			{
				auto* C = S.Control.Get();
				if (!C || C->FontRevision_ != S.FontRevision + (Published && C == Target.Get() ? 1 : 0) || C->ParentRevision_ != S.ParentRevision)
					return false;
				if (auto* W = C->WindowControl())
				{
					if (W->Handle_ != S.Window || W->NativeGeneration_ != S.NativeGeneration || W->Controls_.size() != S.Children.size())
						return false;
					for (std::size_t I = 0; I < S.Children.size(); ++I)
						if (W->Controls_[I]->GetIdentity() != S.Children[I])
							return false;
				}
			}
			for (const auto& N : Nodes)
			{
				auto* C = N.Control.Get();
				if (!C || C->Handle_ != N.Window || C->NativeGeneration_ != N.NativeGeneration || C->NativeFont_ != N.View ||
					(!N.Installed && N.View->Revision != N.ViewRevision) ||
					(N.Installed && (N.View->Revision < N.ViewRevision + 1 || N.View->Managed != N.Prepared)) ||
					C->GetWindowDpi() != N.Prepared->GetDpi())
					return false;
			}
			return true;
		}

		void Require() const
		{
			if (!Current())
				throw std::logic_error("Prepared font subtree changed before coherent completion.");
		}

		bool ScopeCurrent() const
		{
			return !Scope.GetIdentity() ||
				(Scope && Scope.Get()->NativeGeneration_ == ScopeNativeGeneration && Scope.Get()->Presentation_->Generation == ScopeGeneration);
		}

		bool NodeCurrent(const TNode& N) const
		{
			if (!ScopeCurrent())
				return false;
			auto* C = N.Control.Get();
			if (!C || Session->Fonts.GetEpoch() != SettingsEpoch || C->Handle_ != N.Window || C->NativeGeneration_ != N.NativeGeneration ||
				C->NativeFont_ != N.View || (!N.Installed && N.View->Revision != N.ViewRevision) ||
				(N.Installed && N.View->Revision < N.ViewRevision + 1) || (N.Installed && N.View->Managed != N.Prepared) ||
				C->GetWindowDpi() != N.Prepared->GetDpi())
				return false;
			for (auto* P = static_cast<TControl*>(C); P; P = P->Parent_)
			{
				const auto At = SourceIndex.find(P->GetIdentity());
				if (At == SourceIndex.end())
					return false;
				const auto& S = Sources[At->second];
				if (P->FontRevision_ != S.FontRevision + (Published && P == Target.Get() ? 1 : 0) || P->ParentRevision_ != S.ParentRevision)
					return false;
			}
			return true;
		}

		bool Complete(TNativePresentationMode Mode)
		{
			if (Mode == TNativePresentationMode::Strict)
				Require();
			if (Nodes.empty())
				return true;
			bool Completed = true;
			++Session->LayoutBatchDepth;
			Held = true;
			for (auto& N : Nodes)
			{
				if (Mode == TNativePresentationMode::Live && !NodeCurrent(N))
				{
					N.Superseded = true;
					Completed = false;
					continue;
				}
				auto& C = *N.Control.Get();
				C.NativeState_->PreparedLayout = N.Work;
				N.View->Managed = N.Prepared;
				++N.View->Revision;
				if (ClearTarget && &C == Target.Get())
				{
					N.View->Override = false;
					N.View->Borrowed = nullptr;
					N.View->Alias.reset();
				}
				N.Installed = true;
			}
			WorkInstalled = true;
			for (auto& N : Nodes)
			{
				if (Mode == TNativePresentationMode::Strict)
					Require();
				else if (N.Superseded || !NodeCurrent(N))
				{
					N.Superseded = true;
					Completed = false;
					continue;
				}
				if (!N.View->Override)
					DeliverManagedFont(*N.Control.Get(), N.Window, N.NativeGeneration, N.Prepared, Purpose, Mode);
				if (Mode == TNativePresentationMode::Strict)
					Require();
				else if (!NodeCurrent(N))
				{
					N.Superseded = true;
					Completed = false;
					continue;
				}
				if (!InvalidateRect(N.Window, nullptr, FALSE))
					NativeError("Font presentation invalidation");
			}
			return Completed;
		}
	};

	std::shared_ptr<TNativeFontAccess::TCohort> TNativeFontAccess::PrepareRefresh(std::span<const TComponentRef<TWinControl>> Controls, TForm& Root)
	{
		auto Plan = std::make_shared<TCohort>(TNativePublicationPurpose::Presentation);
		Plan->Scope = TComponentRef<TForm>(Root);
		Plan->ScopeGeneration = Root.Presentation_->Generation;
		Plan->ScopeNativeGeneration = Root.NativeGeneration_;
		for (const auto& Ref : Controls)
		{
			if (!Plan->ScopeCurrent())
				break;
			auto* C = Ref.Get();
			if (!C)
				continue;
			Plan->Add(*C);
		}
		Plan->Reserve();
		return Plan;
	}

	bool TNativeFontAccess::CompleteRefresh(const std::shared_ptr<TCohort>& Plan, TNativePresentationMode Mode)
	{
		const auto Completed = Plan->Complete(Mode);
		Plan->Release();
		return Completed;
	}

	struct TNativeFontAccess::TWrite final : TPreparedPropertyWrite
	{
		std::shared_ptr<TCohort> Plan = std::make_shared<TCohort>(TNativePublicationPurpose::SourceChange);
		TComponentRef<TWinControl> LayoutRoot;
		bool Authored;
		bool ModelOnly;

		TWrite(TControl& C, const TFontValue& V, bool WriteAuthored = true, bool MenuFont = false)
			: Authored(WriteAuthored)
			, ModelOnly(!PresentationTreeConstructed(C))
		{
			ValidateFontValue(V);
			if (WriteAuthored && C.FontRevision_ == UINT64_MAX)
				throw std::overflow_error("Font revision exhausted.");
			Plan->Target = TComponentRef<TControl>(C);
			Plan->Value = V;
			Plan->MenuFont = WriteAuthored ? MenuFont : UsesMenuFont(C);
			Plan->ClearTarget = true;
			if (ModelOnly)
			{
				Plan->Source(C);
				return;
			}
			if (WriteAuthored)
				Plan->Inheriting(C, true);
			else
				Plan->Add(C);
			Plan->Reserve();
			if (auto* W = C.WindowControl())
			{
				for (auto* Root = W; Root; Root = Root->Parent_)
					LayoutRoot = TComponentRef<TWinControl>(*Root);
			}
			else if (C.Parent_)
			{
				for (auto* Root = C.Parent_; Root; Root = Root->Parent_)
					LayoutRoot = TComponentRef<TWinControl>(*Root);
			}
		}

		bool IsCurrent() const override
		{
			return Plan->Current() && (!ModelOnly || !PresentationTreeConstructed(*Plan->Target.Get()));
		}

		void Publish() noexcept override
		{
			if (Authored)
			{
				auto& C = *Plan->Target.Get();
				C.Font_.swap(Plan->Value);
				if (auto* W = C.WindowControl())
					SetMenuFontSource(*W, Plan->MenuFont);
				++C.FontRevision_;
				Plan->Published = true;
			}
		}

		void Complete() override
		{
			if (ModelOnly)
				return;
			TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
			std::optional<TViewRetirement> Retirement;
			if (LayoutRoot)
				Retirement = TDeferredAccess::Capture(*LayoutRoot.Get(), TDeferredFailureSource::ControlViews);
			try
			{
				const bool Completed = Plan->Complete(TNativePresentationMode::Live);
				Plan->ReleaseHold();
				if (!Completed)
				{
					Plan->Release();
					return;
				}
				if (auto* Target = Plan->Target.Get())
					TGraphicAccess::PresentationChanged(*Target);
				if (Plan->Nodes.empty())
					return;
				auto* Root = LayoutRoot.Get();
				if (!Root)
				{
					Plan->Release();
					return;
				}
				// Remeasuring for a font change preserves active gestures in sibling controls.
				TLayoutAccess::RequestProjection(*Root);
				TLayoutAccess::Drain(*Root->Session_);
				if (!Plan->Current())
				{
					Plan->Release();
					return;
				}
				auto* Physical = TFormAccess::DpiRoot(*Root);
				const auto PhysicalRoot = Physical ? TComponentRef<TForm>(*Physical) : TComponentRef<TForm>{};
				const auto NativeGeneration = Physical ? Physical->NativeGeneration_ : 0;
				const auto Generation =
					Physical ? TFormAccess::AdvancePresentation(*Physical, TPresentationChangeFlags::Font) : std::optional<std::uint64_t>{};
				if (Generation)
					for (const auto& N : Plan->Nodes)
					{
						N.View->PresentationGeneration = *Generation;
						const TPresentationChange Change{ TPresentationChangeFlags::Font, *N.Control.Get()->GetWindowDpi(), *Generation };
						ApplicationCallback(
							[&]
							{
								N.Control.Get()->PresentationChanged(Change);
							});
						if (!PhysicalRoot || PhysicalRoot.Get()->NativeGeneration_ != NativeGeneration ||
							PhysicalRoot.Get()->Presentation_->Generation != *Generation)
						{
							Plan->Release();
							return;
						}
						if (!Plan->Current())
						{
							Plan->Release();
							return;
						}
					}
				TCallbackFailureScope::Check();
				Plan->Release();
			}
			catch (...)
			{
				if (Retirement)
					TDeferredAccess::Retire(*Retirement);
				throw;
			}
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> TNativeFontAccess::PrepareMenuFont(
		TComponent& Receiver, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
	{
		auto& Bar = DescriptorReceiver<TActionMainMenuBar>(Receiver);
		const auto& Font = std::get<TFontValue>(Values[0]);
		return std::make_unique<TWrite>(Bar, Font, true, std::get<bool>(Values[1]) && std::holds_alternative<TParentFont>(Font));
	}

	std::unique_ptr<TPreparedPropertyWrite> TNativeFontAccess::PrepareWrite(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return std::make_unique<TWrite>(DescriptorReceiver<TControl>(C), std::get<TFontValue>(V[0]));
	}
}

TFontValue TControl::GetFont() const
{
	GetContext().CheckThread();
	return Font_;
}

void TControl::SetFont(const TFontValue& Value)
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	Detail::ValidateFontValue(Value);
	if (!IsConstructionComplete())
	{
		TFontValue Prepared = Value;
		Font_.swap(Prepared);
		++FontRevision_;
		if (auto* W = WindowControl())
			Detail::TNativeFontAccess::SetMenuFontSource(*W, false);
		return;
	}
	if (Font_ == Value && !Detail::TNativeFontAccess::UsesMenuFont(*this))
	{
		const auto* W = WindowControl();
		if (!W || !W->NativeFont_ || !W->NativeFont_->Override)
			return;
	}
	auto Write = std::make_unique<Detail::TNativeFontAccess::TWrite>(*this, Value);
	if (!Write->IsCurrent())
		throw std::logic_error("Font source changed during preparation.");
	Write->Publish();
	Write->Complete();
}

void TWinControl::ClearNativeFontOverride()
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	if (!NativeFont_ || !NativeFont_->Override)
		return;
	auto Write = std::make_unique<Detail::TNativeFontAccess::TWrite>(*this, Font_, false);
	if (!Write->IsCurrent())
		throw std::logic_error("Native font override changed during preparation.");
	Write->Publish();
	Write->Complete();
}
