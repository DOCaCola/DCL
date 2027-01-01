namespace Detail
{
	TNativeThemePool& TNativeThemeAccess::Pool(const TWinControl& Control)
	{
		return Control.Session_->Themes;
	}

	TNativeThemeDeclaration TNativeThemeAccess::Read(TCustomControl& C, TNativePresentationMode Mode)
	{
		const TComponentRef<TCustomControl> Self(C);
		TNativeThemeDeclaration Result;
		Result.Profile = ApplicationCallback(
			[&]
			{
				return C.GetContentColorDefaults();
			});
		if (!NativePresentationCurrent(static_cast<bool>(Self), Mode, "The content profile source was disposed."))
			return {};
		if (Result.Profile)
		{
			(void)NativeSystemColorIndex(Result.Profile->Background);
			(void)NativeSystemColorIndex(Result.Profile->Text);
		}
		const auto Element = ApplicationCallback(
			[&]
			{
				return C.GetThemeElement();
			});
		if (!NativePresentationCurrent(static_cast<bool>(Self), Mode, "The theme element source was disposed."))
			return {};
		if (Element)
		{
			TControl::ValidateCaption(Element->ClassName);
			if (Element->ClassName.empty() || Element->ClassName.find(L'\0') != Element->ClassName.npos || Element->Part <= 0)
				throw std::invalid_argument("A theme element requires a class name and positive part.");
			Result.Element = TOwnedThemeElement{ std::wstring(Element->ClassName), Element->Part };
		}
		return Result;
	}

	std::shared_ptr<TNativeThemeView> TNativeThemeAccess::Prepare(TCustomControl& C, TDpi Dpi, TForm& Root, TNativePaintLease Paint, bool External,
		TNativePresentationMode Mode, const std::shared_ptr<TNativeContentColors>& Colors)
	{
		const TComponentRef<TCustomControl> Self(C);
		const TComponentRef<TForm> Scope(Root);
		auto Declaration = Read(C, Mode);
		if (!NativePresentationCurrent(Self && Scope, Mode, "The theme preparation source was disposed."))
			return {};
		const auto Epoch = Root.Session_->Themes.GetEpoch(), PaletteEpoch = C.Session_->Colors.GetEpoch();
		auto View = std::make_shared<TNativeThemeView>(Dpi);
		View->Declaration = std::move(Declaration);
		View->Root = Scope;
		View->Paint = std::move(Paint);
		View->Epoch = Epoch;
		View->PaletteEpoch = PaletteEpoch;
		const auto Defaults = View->Declaration.Profile.value_or(TContentColorDefaults{});
		View->Text = Colors ? Colors->Text : C.Session_->Colors.Prepare(Defaults.Text, Defaults.Text);
		View->Background = Colors ? Colors->Background : C.Session_->Colors.Prepare(Defaults.Background, Defaults.Background);
		View->DisabledText = Colors ? Colors->DisabledText : C.Session_->Colors.Prepare(TSystemColor::GrayText, TSystemColor::GrayText);
		View->UseTheme = !Colors || Colors->ResolvedBackground == TColorValue{ Defaults.Background };
		if (const auto& Element = View->Declaration.Element)
		{
			View->Theme = Root.Session_->Themes.Prepare(Dpi, Element->ClassName);
			if (View->Theme && !View->Theme->DefinesPart(Element->Part))
			{
				if (!External)
					throw std::invalid_argument("The custom-control theme element is undefined.");
				View->Undefined = std::make_exception_ptr(
					std::invalid_argument("The active theme no longer defines the custom-control element; classic content is displayed."));
			}
		}
		if (!NativePresentationCurrent(Self && Scope && Root.Session_->Themes.GetEpoch() == Epoch && C.Session_->Colors.GetEpoch() == PaletteEpoch,
				Mode, "Theme resources changed during preparation."))
			return {};
		return View;
	}

	void TNativeThemeAccess::Require(const std::shared_ptr<TPreparedNativeThemes>& Plan)
	{
		if (!Plan)
			return;
		for (const auto& Entry : Plan->Entries)
		{
			auto* C = Entry.Control.Get();
			auto* Root = Entry.View->Root.Get();
			if (!C || !Root || C->Handle_ != Entry.Window || C->NativeGeneration_ != Entry.NativeGeneration ||
				C->ParentRevision_ != Entry.ParentRevision || C->GetWindowDpi() != Entry.SourceDpi || C->Custom_->Theme != Entry.Previous ||
				Root->Session_->Themes.GetEpoch() != Entry.View->Epoch || C->Session_->Colors.GetEpoch() != Entry.View->PaletteEpoch ||
				!Entry.View->Paint->Current)
				throw std::logic_error("The prepared theme presentation was superseded.");
		}
	}

	std::shared_ptr<TPreparedNativeThemes> TNativeThemeAccess::PrepareViews(std::span<const TComponentRef<TWinControl>> Controls, TDpi Dpi,
		TForm& Root, const std::shared_ptr<TPreparedNativeFontViews>& Fonts, const TPreparedNativeContent* Colors)
	{
		std::shared_ptr<TPreparedNativeThemes> Plan;
		for (const auto& Ref : Controls)
		{
			auto* C = Ref.Get();
			if (!C)
				throw std::logic_error("The Design theme source is unavailable.");
			if (!C->Custom_)
				continue;
			if (!Plan)
				Plan = std::make_shared<TPreparedNativeThemes>(TNativePresentationMode::Strict);
			const auto Previous = C->Custom_->Theme;
			const auto Window = C->Handle_;
			const auto Generation = C->NativeGeneration_, Parent = C->ParentRevision_;
			const auto SourceDpi = C->GetWindowDpi();
			auto View = Prepare(static_cast<TCustomControl&>(*C), Dpi, Root, TNativeFontAccess::PreparedPaintLifetime(Fonts, *C), false,
				TNativePresentationMode::Strict, TNativeContentAccess::Candidate(Colors, *C));
			Plan->Entries.push_back({ Ref, std::move(View), Previous, Window, Generation, Parent, SourceDpi });
		}
		Require(Plan);
		return Plan;
	}

	std::shared_ptr<TPreparedNativeThemes> TNativeThemeAccess::PrepareRefresh(std::span<const TComponentRef<TWinControl>> Controls, TDpi Dpi,
		TForm& Root, TNativePresentationMode Mode, const TPreparedNativeContent* Colors, bool External)
	{
		std::shared_ptr<TPreparedNativeThemes> Plan;
		for (const auto& Ref : Controls)
		{
			auto* C = Ref.Get();
			if (!NativePresentationCurrent(C != nullptr, Mode, "The native theme source is unavailable."))
				continue;
			if (!C->Custom_)
				continue;
			if (!Plan)
				Plan = std::make_shared<TPreparedNativeThemes>(Mode);
			const auto Previous = C->Custom_->Theme;
			const auto Window = C->Handle_;
			const auto Generation = C->NativeGeneration_, Parent = C->ParentRevision_;
			const auto SourceDpi = C->GetWindowDpi();
			auto ColorView = TNativeContentAccess::Candidate(Colors, *C);
			auto View = Prepare(static_cast<TCustomControl&>(*C), Dpi, Root, TNativeFontAccess::PaintLifetime(*C), External, Mode, ColorView);
			Plan->Entries.push_back({ Ref, std::move(View), Previous, Window, Generation, Parent, SourceDpi, std::move(ColorView) });
		}
		if (Mode == TNativePresentationMode::Strict)
			Require(Plan);
		return Plan;
	}

	void TNativeThemeAccess::Publish(const std::shared_ptr<TPreparedNativeThemes>& Plan) noexcept
	{
		if (Plan)
			for (auto& Entry : Plan->Entries)
			{
				if (Plan->Mode == TNativePresentationMode::Live && !EntryCurrent(Entry, true))
				{
					Entry.Superseded = true;
					continue;
				}
				Entry.Control.Get()->Custom_->Theme = Entry.View;
				Entry.Published = true;
			}
	}

	bool TNativeThemeAccess::EntryCurrent(const TPreparedNativeThemes::TEntry& E, bool ColorsReady)
	{
		const auto* C = E.Control.Get();
		const auto* Root = E.View ? E.View->Root.Get() : nullptr;
		return C && Root && C->Handle_ == E.Window && C->NativeGeneration_ == E.NativeGeneration && C->ParentRevision_ == E.ParentRevision &&
			C->GetWindowDpi() == E.SourceDpi && C->Custom_->Theme == (E.Published ? E.View : E.Previous) &&
			Root->Session_->Themes.GetEpoch() == E.View->Epoch && C->Session_->Colors.GetEpoch() == E.View->PaletteEpoch && E.View->Paint->Current &&
			(!ColorsReady || !E.Colors || (C->NativeContent_ && C->NativeContent_->Current == E.Colors));
	}

	bool TNativeThemeAccess::Complete(const std::shared_ptr<TPreparedNativeThemes>& Plan)
	{
		if (!Plan)
			return true;
		bool Completed = true;
		for (auto& Entry : Plan->Entries)
		{
			if (Plan->Mode == TNativePresentationMode::Live && (Entry.Superseded || !EntryCurrent(Entry, true)))
			{
				Entry.Superseded = true;
				Completed = false;
				continue;
			}
			auto* C = Entry.Control.Get();
			if (!C)
				throw std::logic_error("The theme completion source was disposed.");
			const auto View = C->Custom_->Theme;
			if (!Current(static_cast<TCustomControl&>(*C), View))
				throw std::logic_error("The theme completion was superseded.");
			if (View->Undefined && (C->Custom_->ReportedThemeRoot != View->Root.GetIdentity() || C->Custom_->ReportedThemeEpoch != View->Epoch))
			{
				C->Custom_->ReportedThemeRoot = View->Root.GetIdentity();
				C->Custom_->ReportedThemeEpoch = View->Epoch;
				TFormAccess::ReportDeferred(*View->Root.Get(), View->Undefined, TDeferredFailureSource::ControlViews);
			}
		}
		return Completed;
	}

	void TNativeThemeAccess::Preparing(TWinControl& C)
	{
		if (!C.Custom_ || (C.Design_ && C.Design_->Building))
			return;
		auto* Root = TFormAccess::DpiRoot(C);
		if (!Root)
			throw std::logic_error("Custom themes require a physical form scope.");
		C.Custom_->PendingTheme = Prepare(static_cast<TCustomControl&>(C), *C.Parent_->GetWindowDpi(), *Root, {}, false,
			TNativePresentationMode::Strict, C.NativeContent_ ? C.NativeContent_->Pending : nullptr);
	}

	void TNativeThemeAccess::Created(TWinControl& C)
	{
		if (!C.Custom_)
			return;
		auto* Root = TFormAccess::DpiRoot(C);
		if (!Root)
			throw std::logic_error("Custom themes require a physical form scope.");
		std::shared_ptr<TNativeThemeView> View;
		if (C.Design_ && C.Design_->Building)
		{
			const auto& Content = C.Design_->PreparedContent;
			const auto Plan = Content ? Content->Themes : nullptr;
			if (!Plan)
				throw std::logic_error("Design themes were not prepared.");
			const auto Entry = std::find_if(Plan->Entries.begin(), Plan->Entries.end(),
				[&](const auto& E)
				{
					return E.Control.Get() == &C;
				});
			if (Entry == Plan->Entries.end() || !Entry->View)
				throw std::logic_error("The prepared Design theme is unavailable.");
			View = Entry->View;
			if (View->Dpi != C.GetWindowDpi() || View->Root.Get() != Root || View->Epoch != Root->Session_->Themes.GetEpoch() ||
				View->PaletteEpoch != C.Session_->Colors.GetEpoch() || View->Paint != TNativeFontAccess::PaintLifetime(C) ||
				C.ParentRevision_ != Entry->ParentRevision)
				throw std::logic_error("The prepared Design theme differs from its native view.");
		}
		else
		{
			View = C.Custom_->PendingTheme;
			if (!View || View->Dpi != C.GetWindowDpi() || View->Root.Get() != Root || View->Epoch != Root->Session_->Themes.GetEpoch() ||
				View->PaletteEpoch != C.Session_->Colors.GetEpoch())
				throw std::logic_error("The prepared Runtime theme differs from its native view.");
			View->Paint = TNativeFontAccess::PaintLifetime(C);
		}
		C.Custom_->Theme = std::move(View);
		C.Custom_->PendingTheme.reset();
	}

	std::shared_ptr<TNativeThemeView> TNativeThemeAccess::View(const TCustomControl& C)
	{
		return C.Custom_->Theme;
	}

	bool TNativeThemeAccess::Current(const TCustomControl& C, const std::shared_ptr<const TNativeThemeView>& View)
	{
		return View && View->Paint && View->Paint->Current && C.Custom_->Theme == View && View->Root && C.GetWindowDpi() == View->Dpi;
	}

	void TNativeThemeAccess::Invalidate(TCustomControl& C)
	{
		const bool Building = C.Design_ && C.Design_->Building;
		if (!C.Handle_ && !Building)
			return;
		const TComponentRef<TCustomControl> Self(C);
		const auto Declaration = Read(C, TNativePresentationMode::Strict);
		if (!Self)
			return;
		const auto CurrentView = C.Custom_->Theme;
		if (Building && !CurrentView)
		{
			const auto& Content = C.Design_->PreparedContent;
			const auto Plan = Content ? Content->Themes : nullptr;
			if (!Plan)
				throw std::logic_error("The pending Design theme is unavailable.");
			const auto Entry = std::find_if(Plan->Entries.begin(), Plan->Entries.end(),
				[&](const auto& E)
				{
					return E.Control.Get() == &C;
				});
			if (Entry == Plan->Entries.end() || Declaration != Entry->View->Declaration)
				throw std::logic_error("The Design theme declaration changed during native creation.");
			if (C.Handle_ && !InvalidateRect(C.Handle_, nullptr, FALSE))
				NativeError("Invalidate pending custom control");
			return;
		}
		auto* Root = TFormAccess::DpiRoot(C);
		if (!Root)
			throw std::logic_error("Custom themes require a physical form scope.");
		if (Current(C, CurrentView) && Declaration == CurrentView->Declaration &&
			(CurrentView->PaletteEpoch == C.Session_->Colors.GetEpoch() || TFormAccess::PresentationPaint(C)))
		{
			if (!InvalidateRect(C.Handle_, nullptr, FALSE))
				NativeError("Invalidate custom control");
			return;
		}
		auto Prepared = Prepare(C, *C.GetWindowDpi(), *Root, C.NativeFont_ ? TNativeFontAccess::PaintLifetime(C) : TNativePaintLease{}, false,
			TNativePresentationMode::Strict, C.NativeContent_ ? C.NativeContent_->Current : nullptr);
		if (!Self)
			return;
		if (C.NativeFont_)
			C.Custom_->Theme = std::move(Prepared);
		else
			C.Custom_->PendingTheme = std::move(Prepared);
		if (!InvalidateRect(C.Handle_, nullptr, FALSE))
			NativeError("Invalidate prepared custom control");
	}

	void TNativeThemeAccess::Retire(TWinControl& C) noexcept
	{
		if (C.Custom_)
		{
			C.Custom_->Theme.reset();
			C.Custom_->PendingTheme.reset();
		}
	}

	std::shared_ptr<const TNativeThemeView> TNativeThemeTestAccess::View(const TCustomControl& C)
	{
		C.GetContext().CheckThread();
		return TNativeThemeAccess::View(C);
	}

	bool TNativeThemeTestAccess::Current(const TCustomControl& C, const std::shared_ptr<const TNativeThemeView>& View)
	{
		C.GetContext().CheckThread();
		return TNativeThemeAccess::Current(C, View);
	}
}

std::optional<TContentColorDefaults> TControl::GetContentColorDefaults() const
{
	return {};
}
