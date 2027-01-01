namespace Detail
{
	template<class W, class C>
	TPropertyGroupDescriptor PreparedControlGroup(std::string_view Name, std::span<const std::string_view> Members,
		TPropertyGroupDescriptor::TValidator Validate, TPropertyGroupDescriptor::TPatch Patch = nullptr,
		TPropertyGroupLoadPhase Phase = TPropertyGroupLoadPhase::Ordinary)
	{
		return { Name, Members, Validate,
			[](TComponent& Component, std::span<const TPropertyValue> V)
			{
				W Write(DescriptorReceiver<C>(Component), V);
				Write.Publish();
				Write.Complete();
			},
			[](TComponent& Component)
			{
				(void)DescriptorReceiver<C>(Component);
			},
			Patch, Phase,
			[](TComponent& Component, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
			{
				return std::make_unique<W>(DescriptorReceiver<C>(Component), V);
			} };
	}

	std::uint64_t TControlAccess::AdvanceCaption(TControl& C) noexcept
	{
		return ++C.CaptionRevision_;
	}

	std::uint64_t TControlAccess::AdvanceEnabled(TControl& C) noexcept
	{
		return ++C.EnabledRevision_;
	}

	std::uint64_t TControlAccess::AdvanceVisible(TControl& C) noexcept
	{
		return ++C.VisibleRevision_;
	}

	void TControlAccess::PublishCaption(TControl& C, std::wstring& V) noexcept
	{
		C.Caption_.swap(V);
	}

	void TControlAccess::PublishEnabled(TControl& C, bool V) noexcept
	{
		C.Enabled_ = V;
	}

	void TControlAccess::PublishVisible(TControl& C, bool V) noexcept
	{
		C.Visible_ = V;
		if (!V)
			CancelTargetHints(C);
	}

	// A control is enabled only while its visual parent chain is enabled.
	bool TControlAccess::ParentsEnabled(const TControl& C)
	{
		return !C.Parent_ || C.Parent_->GetEnabled();
	}

	void TControlAccess::ProjectNativeEnabled(TWinControl& C, bool Enabled)
	{
		if (SetNativeEnabledIfChanged(C.Handle_, Enabled))
			InvalidateRect(C.Handle_, nullptr, !C.Custom_);
	}

	// The effective state of every descendant with its own Enabled set follows a change of its parent's effective state.
	void TControlAccess::ParentEnabledChanged(TWinControl& Parent)
	{
		std::vector<TComponentRef<TControl>> Children;
		for (auto* Child : Parent.Controls_)
			if (Child->EffectiveEnabled())
				Children.emplace_back(*Child);
		for (const auto& Child : Children)
		{
			if (!Child)
				continue;
			auto& C = *Child.Get();
			if (auto* Native = C.WindowControl())
			{
				if (Native->Handle_)
					ProjectNativeEnabled(*Native, Native->GetMode() == TCreationMode::Design || Native->GetEnabled());
				if (Child)
					ParentEnabledChanged(*Native);
			}
			else
				C.ApplyEnabled(true);
			if (!Child)
				continue;
			TAccessibilityAccess::Changed(C, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::State } });
			NativeAccessibleDialogChanged(C);
			TCheckAccess::EligibilityChanged(C);
			TRangeAccess::EligibilityChanged(C);
		}
	}

	bool TControlAccess::ProjectVisible(TControl& C, bool Value, std::uint64_t Revision, bool FocusSource)
	{
		const bool WasReady = C.IsReady();
		const TComponentRef<TControl> Self(C);
		if (auto* Native = C.WindowControl())
			TControlInputAccess::Retire(*Native, true, FocusSource ? TControlInputRetirement::Source : TControlInputRetirement::Pointer);
		if (WasReady && !Self)
			throw std::logic_error("Control disposed during visibility update.");
		C.CheckMutable();
		if (C.VisibleRevision_ == Revision)
		{
			C.ApplyVisible(Value);
			if (WasReady && !Self)
				throw std::logic_error("Control disposed during visibility update.");
			C.CheckMutable();
			if (C.VisibleRevision_ == Revision)
				return true;
		}
		for (;;)
		{
			const auto Current = C.VisibleRevision_;
			C.ApplyVisible(C.Visible_);
			if (WasReady && !Self)
				throw std::logic_error("Control disposed during visibility update.");
			C.CheckMutable();
			if (C.VisibleRevision_ == Current)
				break;
		}
		return false;
	}

	struct TControlAccess::TWrite final : TPreparedPropertyWrite
	{
		TPropertyReceiver<TControl> Target;
		TPropertyReceiver<TWinControl> Native;
		TKind Kind;
		std::wstring Caption, Projection;
		bool Value = false, Dormant = false, SemanticChanged = false, InputMeaningChanged = false;
		wchar_t PreviousCaptionKey = 0;
		std::uint64_t Revision, Published = 0, ParentRevision, NativeGeneration = 0;
		HWND Window = nullptr;
		std::optional<TLayoutAccess::TWriteGuard> Layout;

		static std::uint64_t CurrentRevision(const TControl& C, TKind K)
		{
			switch (K)
			{
				case TKind::Caption:
					return C.CaptionRevision_;
				case TKind::Enabled:
					return C.EnabledRevision_;
				case TKind::Visible:
					return C.VisibleRevision_;
			}
			std::terminate();
		}

		TWrite(TControl& C, TKind K, const TPropertyValue& V)
			: Target(C)
			, Kind(K)
			, Revision(CurrentRevision(C, K))
			, ParentRevision(C.ParentRevision_)
		{
			if (Revision == UINT64_MAX)
				throw std::overflow_error("Control property revision exhausted.");
			if (K == TKind::Caption)
			{
				Caption = std::get<std::wstring>(V);
				TControl::ValidateCaption(Caption);
				Projection = Caption;
				SemanticChanged = C.Caption_ != Caption;
			}
			else
			{
				Value = std::get<bool>(V);
				SemanticChanged = (K == TKind::Enabled ? C.Enabled_ : C.Visible_) != Value;
			}
			if (K == TKind::Visible)
			{
				C.ValidateVisible(Value);
				TLayoutAccess::ValidateClient(C, C.Parent_, C.Align_, Value);
				Layout.emplace(C);
			}
			else
				Dormant = C.HasActionPresentation();
			if (auto* W = C.WindowControl())
			{
				Native = TPropertyReceiver<TWinControl>(*W);
				Window = W->Handle_;
				NativeGeneration = W->NativeGeneration_;
				if (K == TKind::Caption && !Dormant)
					PreviousCaptionKey = TFormMnemonicAccess::CaptionKey(*W);
				InputMeaningChanged = !Dormant &&
					((K == TKind::Enabled && SemanticChanged) || (K == TKind::Caption && CommandCaptionMeaningChanged(C.Caption_, Projection)));
				if (!Dormant && K != TKind::Visible)
				{
					if (auto* B = TButtonAccess::LocalTarget(*W))
						TWidgetAccess::Reserve(*B->Widget_, 2, InputMeaningChanged ? 2u : 0u);
					else if (InputMeaningChanged)
					{
						if (W->NativeOwner_)
							W->NativeOwner_->ReserveInput(*W, 1, true);
						else if (W->Widget_ && W->Widget_->SeparateInputMeaning)
							TWidgetAccess::Reserve(*W->Widget_, 1, 1);
					}
				}
			}
		}

		bool IsCurrent() const override
		{
			auto* C = Target.Model();
			if (!C || CurrentRevision(*C, Kind) != Revision || C->ParentRevision_ != ParentRevision)
				return false;
			if (Native.GetIdentity() &&
				(!Native.Model() || Native.Model()->Handle_ != Window || Native.Model()->NativeGeneration_ != NativeGeneration))
				return false;
			return Kind == TKind::Visible ? Layout->Current() : C->HasActionPresentation() == Dormant;
		}

		void Publish() noexcept override
		{
			auto& C = *Target.Model();
			switch (Kind)
			{
				case TKind::Caption:
					Published = AdvanceCaption(C);
					PublishCaption(C, Caption);
					break;
				case TKind::Enabled:
					Published = AdvanceEnabled(C);
					PublishEnabled(C, Value);
					break;
				case TKind::Visible:
					Published = AdvanceVisible(C);
					PublishVisible(C, Value);
					break;
			}
		}

		void Complete() override
		{
			if (Dormant || !Target)
				return;
			auto& C = *Target.Get();
			TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
			TAccessiblePublicationBatch Accessibility(C.GetContext());
			const auto Work = [&]
			{
				std::optional<TViewRetirement> Retirement;
				if (Native)
					Retirement = TDeferredAccess::Capture(*Native.Get(), TDeferredFailureSource::ControlViews);
				try
				{
					switch (Kind)
					{
						case TKind::Caption:
							if (InputMeaningChanged)
								if (auto* B = TButtonAccess::LocalTarget(C))
									TButtonAccess::Retire(*B);
							C.ApplyCaption(Projection);
							break;
						case TKind::Enabled:
							if (InputMeaningChanged)
							{
								if (auto* B = TButtonAccess::LocalTarget(C))
									TButtonAccess::Retire(*B);
								else if (Native)
								{
									auto& W = *Native.Get();
									if (W.NativeOwner_)
										W.NativeOwner_->Retire(W, false, true);
									else if (W.Widget_ && W.Widget_->SeparateInputMeaning)
									{
										TWidgetAccess::Purge(W.Widget_, W.Handle_, W.Widget_->Generation);
										TWidgetAccess::Advance(*W.Widget_);
									}
								}
							}
							C.ApplyEnabled(Value);
							break;
						case TKind::Visible:
							if (ProjectVisible(C, Value, Published, SemanticChanged))
							{
								if (Value)
									RealizeIfShowing(C);
								TLayoutAccess::Changed(C);
								TLayoutAccess::Flush(C);
							}
							break;
					}
					TCallbackFailureScope::Check();
				}
				catch (...)
				{
					if (Target && CurrentRevision(*Target.Get(), Kind) == Published && Retirement)
						TDeferredAccess::Retire(*Retirement);
					throw;
				}
			};
			if (auto* Button = TButtonAccess::LocalTarget(C); Button && Kind != TKind::Visible)
				TButtonAccess::LocalPublication(*Button, Work);
			else
				Work();
			TCallbackFailureScope::Check();
			if (!Target || CurrentRevision(*Target.Get(), Kind) != Published)
				throw std::logic_error("Prepared control publication was superseded.");
			if (SemanticChanged)
				TAccessibilityAccess::Changed(C, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::State } });
			const bool DialogKeysChanged =
				Kind == TKind::Caption ? Native && PreviousCaptionKey != TFormMnemonicAccess::CaptionKey(*Native.Get()) : SemanticChanged;
			if (DialogKeysChanged)
				NativeAccessibleDialogChanged(C);
			if (SemanticChanged && Kind != TKind::Caption)
				TCheckAccess::EligibilityChanged(C);
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> TControlAccess::PrepareCaption(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return std::make_unique<TWrite>(DescriptorReceiver<TControl>(C), TKind::Caption, V[0]);
	}

	std::unique_ptr<TPreparedPropertyWrite> TControlAccess::PrepareEnabled(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return std::make_unique<TWrite>(DescriptorReceiver<TControl>(C), TKind::Enabled, V[0]);
	}

	std::unique_ptr<TPreparedPropertyWrite> TControlAccess::PrepareVisible(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return std::make_unique<TWrite>(DescriptorReceiver<TControl>(C), TKind::Visible, V[0]);
	}
}
