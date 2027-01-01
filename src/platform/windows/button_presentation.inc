namespace Detail
{
	void TButtonAccess::CompleteLocal(TButtonControl& Button)
	{
		const TComponentRef<TButtonControl> Self(Button);
		const auto State = Button.Widget_;
		while (Self && Self.Get()->HandleAllocated() && State->ButtonDirty && !State->Mutation)
		{
			auto& Current = *Self.Get();
			const auto Before = std::tuple{ Current.CaptionRevision_, Current.EnabledRevision_, Current.ParentRevision_, State->ButtonActionRevision,
				State->ButtonHintRevision, State->ButtonCheckRevision };
			auto View = Prepare(Current, Current.Action_);
			Publish(Current, std::move(View),
				Current.Action_.GetIdentity() ? TNativePublicationPurpose::SourceChange : TNativePublicationPurpose::Presentation,
				TNativePresentationMode::Live);
			if (!Self ||
				std::tuple{ Self.Get()->CaptionRevision_, Self.Get()->EnabledRevision_, Self.Get()->ParentRevision_, State->ButtonActionRevision,
					State->ButtonHintRevision, State->ButtonCheckRevision } == Before)
				break;
		}
	}

	template<class F>
	void TButtonAccess::LocalPublication(TButtonControl& Button, F&& Work)
	{
		const TComponentRef<TButtonControl> Self(Button);
		TCommandAccess::Publication(Button.GetContext(),
			[&]
			{
				Work();
				if (Self)
					CompleteLocal(*Self.Get());
			});
	}

	void TButtonAccess::ApplyLocalCaption(TButtonControl& Button, const std::wstring& Local)
	{
		const auto& Value = TBitButtonAccess::LocalCaption(Button, Local);
		if (!Button.Handle_)
			return;
		if (Button.Widget_->Mutation)
		{
			const auto State = Button.Widget_;
			const auto Window = Button.Handle_;
			TWidgetMutation Mutation(State);
			State->ButtonDirty = true;
			TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
			if (!SetWindowTextW(Window, Value.c_str()))
				NativeError("Button caption publication");
			TCallbackFailureScope::Check();
			return;
		}
		TButtonView View;
		View.Check = TCheckAccess::EffectiveState(Button, {});
		View.Caption = Value;
		View.Hint = Button.LocalHint_;
		View.Enabled = Button.GetLocalEnabled();
		View.LocalCaptionRevision = Button.CaptionRevision_;
		Publish(Button, std::move(View), TNativePublicationPurpose::Presentation, TNativePresentationMode::Live);
	}

	void TButtonAccess::ApplyLocalEnabled(TButtonControl& Button, bool Value)
	{
		if (!Button.Handle_)
			return;
		if (Button.Widget_->Mutation)
		{
			const auto State = Button.Widget_;
			const auto Window = Button.Handle_;
			const bool Design = Button.GetMode() == TCreationMode::Design;
			TWidgetMutation Mutation(State);
			State->ButtonDirty = true;
			TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
			if (!Value && !Design && !TFormAccess::DefocusDisabled(Button))
				return;
			SetNativeEnabledIfChanged(Window, Design || (Value && TControlAccess::ParentsEnabled(Button)));
			TCallbackFailureScope::Check();
			return;
		}
		auto View = Prepare(Button, {});
		View.Enabled = Value;
		Publish(Button, std::move(View), TNativePublicationPurpose::Presentation, TNativePresentationMode::Live);
	}

	TNativeButtonRead NativeAccessibleButtonRead(const TButtonControl& Button)
	{
		return TButtonAccess::AccessibleRead(Button);
	}

	TButtonView TButtonAccess::Prepare(TButtonControl& Button, TComponentRef<TAction> Action)
	{
		TButtonView View;
		PrepareInto(Button, Action, View);
		return View;
	}

	void TButtonAccess::PrepareInto(TButtonControl& Button, TComponentRef<TAction> Action, TButtonView& View, std::optional<TDpi> Dpi)
	{
		if (!Dpi)
			Dpi = Button.GetWindowDpi();
		const auto State = Button.Widget_;
		View.Action = Action;
		View.ActionAvailable = static_cast<bool>(Action);
		View.Check = TCheckAccess::EffectiveState(Button, Action);
		if (!Action.GetIdentity())
		{
			View.Caption = TBitButtonAccess::LocalCaption(Button, Button.Caption_);
			View.Hint = Button.LocalHint_;
			View.Enabled = Button.GetLocalEnabled();
		}
		else if (auto* Live = Action.Get())
		{
			View.Caption = Live->GetCaption();
			View.Hint = Live->GetHint();
			View.Enabled = ValidControlAction(Button, *Live) && Live->GetEnabled();
			if (const auto Shortcut = Live->GetShortcut())
				View.Shortcut = TCommandAccess::ShortcutText(*Shortcut);
			if (!TCheckAccess::CheckedControl(Button))
			{
				View.Images = ActionImages(*Live);
				View.Index = Live->GetImageIndex();
			}
		}
		else
		{
			View.Caption = State->InstalledButton.Caption;
			View.Hint = State->InstalledButton.Hint;
			View.Enabled = false;
		}
		// A control's own caption may hold line breaks; Action captions are single-line by their metadata.
		TCommandAccess::Text(View.Caption, false);
		TCommandAccess::Text(View.Hint, false);
		if (auto* Images = View.Images.Get())
		{
			View.ImageAvailable = true;
			View.ImageRevision = Images->State_->Revision;
			if (View.Index >= 0)
			{
				if (static_cast<std::size_t>(View.Index) >= Images->GetCount())
					throw std::out_of_range("Button Action image index exceeds source count.");
				if (Dpi)
					View.Projection = TImageAccess::Acquire(*Images, *Dpi, View.Index);
			}
		}
		if (State->RegisteredImages.GetIdentity() != View.Images.GetIdentity())
		{
			View.ImageMembership.emplace();
			ImageMembership(Button, View.Images, *View.ImageMembership);
		}
	}

	void TButtonAccess::ImageMembership(TButtonControl& Button, TComponentRef<TImageList> Value, TImageMembershipWrite& Write)
	{
		const auto State = Button.Widget_;
		if (TCheckAccess::CheckedControl(Button))
			Value = {};
		if (State->RegisteredImages.GetIdentity() == Value.GetIdentity())
			return;
		Write.Bind(std::weak_ptr<TWidgetState>(State), std::array{ State->RegisteredImages }, std::array{ Value });
		Write.Register(State, Value);
	}

	TComponentRef<TImageList> TButtonAccess::ActionImages(const TAction& Action)
	{
		const auto List = Action.GetActionList();
		return List ? List.Get()->GetImages() : TComponentRef<TImageList>{};
	}

	bool TButtonAccess::CurrentValues(TButtonControl& B, const TButtonView& V, bool Published)
	{
		const auto State = B.Widget_;
		if (V.ImageMembership && !V.ImageMembership->Current())
			return false;
		const auto& Caption = Published ? State->InstalledButton.Caption : V.Caption;
		const auto& Hint = Published ? State->InstalledButton.Hint : V.Hint;
		if (TCheckAccess::EffectiveState(B, V.Action) != (Published ? State->InstalledButton.Check : V.Check))
			return false;
		if (static_cast<bool>(V.Action) != V.ActionAvailable || static_cast<bool>(V.Images) != V.ImageAvailable)
			return false;
		if (V.ImageAvailable && ImageRevision(*V.Images.Get()) != V.ImageRevision)
			return false;
		if (auto* A = V.Action.Get())
		{
			const auto List = A->GetActionList();
			const auto Images = List ? List.Get()->GetImages() : TComponentRef<TImageList>{};
			return A->GetCaption() == Caption && A->GetHint() == Hint && (ValidControlAction(B, *A) && A->GetEnabled()) == V.Enabled &&
				(TCheckAccess::CheckedControl(B) || (A->GetImageIndex() == V.Index && Images.GetIdentity() == V.Images.GetIdentity()));
		}
		if (V.Action.GetIdentity())
			return true;
		const bool CaptionCurrent =
			V.LocalCaptionRevision ? B.CaptionRevision_ == *V.LocalCaptionRevision : TBitButtonAccess::LocalCaption(B, B.Caption_) == Caption;
		return CaptionCurrent && B.GetLocalHint() == Hint && B.GetLocalEnabled() == V.Enabled;
	}

	void TButtonAccess::ValidateBinding(TButtonControl& Button, TComponentRef<TAction> Value)
	{
		if (!Value.GetIdentity())
		{
			TCheckAccess::ValidateAction(Button, Value);
			return;
		}
		auto* Action = Value.Get();
		if (!Action)
			throw std::invalid_argument("Button Action reference expired.");
		Button.CheckRelationship(*Action);
		if (!ValidControlAction(Button, *Action))
			throw std::invalid_argument("Button Action requires the same mode and an action list in the current command scope.");
		if (Button.IsApplicationReady() && !Action->IsApplicationReady())
			throw std::logic_error("Button Action requires committed ancestry.");
		TCheckAccess::ValidateAction(Button, Value);
	}

	void TButtonAccess::PublishBinding(TButtonControl& Button, TComponentRef<TAction> Value, TButtonView* View) noexcept
	{
		if (View && View->ImageMembership)
		{
			View->ImageMembership->Publish();
			View->ImageMembership.reset();
		}
		Button.Action_ = Value;
		++Button.Widget_->ButtonActionRevision;
		CommitRetirement(Button);
		if (View && !TCheckAccess::CheckedControl(Button))
			TButtonImageDelivery::Publish(Button, Button.Handle_, Button.NativeGeneration_, Button.Widget_, 0, View->Projection);
	}

	void TButtonAccess::PublishHint(TButtonControl& Button, std::wstring& Value) noexcept
	{
		Button.LocalHint_.swap(Value);
		++Button.Widget_->ButtonHintRevision;
	}

	void TButtonAccess::PrepareRetirement(TButtonControl& Button, bool Meaning)
	{
		const auto State = Button.Widget_;
		TWidgetAccess::Reserve(*State, 2, Meaning ? 2u : 0u);
		if (Meaning)
			TWidgetAccess::Purge(State, Button.Handle_, State->Generation, !State->Self);
	}

	void TButtonAccess::CommitRetirement(TButtonControl& Button, bool Meaning) noexcept
	{
		TWidgetAccess::Commit(*Button.Widget_, Meaning);
		Button.Widget_->ButtonDirty = true;
	}

	void TButtonAccess::Retire(TButtonControl& Button, bool Meaning)
	{
		const auto State = Button.Widget_;
		TWidgetAccess::Reserve(*State, 1, Meaning ? 1u : 0u);
		if (Meaning)
			TWidgetAccess::Purge(State, Button.Handle_, State->Generation, !State->Self);
		CommitRetirement(Button, Meaning);
	}

	void TButtonAccess::ProjectNoThrow(TButtonControl& Button, TNativePublicationPurpose Purpose, TNativePresentationMode Mode) noexcept
	{
		const auto Retirement = TDeferredAccess::Capture(Button, TDeferredFailureSource::Buttons);
		TProjectionFailureScope Projection(TDeferredFailureSource::Buttons);
		const auto State = Button.Widget_;
		const auto Session = Button.Session_;
		try
		{
			if (!Button.HandleAllocated() && TDeferredAccess::PrepareRetry(Button))
				return;
			Project(Button, Purpose, Mode);
		}
		catch (...)
		{
			const auto Error = std::current_exception();
			TDeferredAccess::Retire(Retirement);
			ReportCommandProjectionFailure(Session, Error, TProjectionContext::Reporting, TDeferredFailureSource::Buttons);
		}
	}

	void TButtonAccess::PublishNoThrow(
		TButtonControl& Button, TButtonView&& View, TNativePublicationPurpose Purpose, TNativePresentationMode Mode) noexcept
	{
		const auto Retirement = TDeferredAccess::Capture(Button, TDeferredFailureSource::Buttons);
		TProjectionFailureScope Projection(TDeferredFailureSource::Buttons);
		const auto State = Button.Widget_;
		const auto Session = Button.Session_;
		try
		{
			if (!Button.HandleAllocated() && TDeferredAccess::PrepareRetry(Button))
				return;
			Publish(Button, std::move(View), Purpose, Mode);
		}
		catch (...)
		{
			const auto Error = std::current_exception();
			TDeferredAccess::Retire(Retirement);
			ReportCommandProjectionFailure(Session, Error, TProjectionContext::Reporting, TDeferredFailureSource::Buttons);
		}
	}

	void TButtonAccess::Release(TButtonControl& Button)
	{
		const auto State = Button.Widget_;
		const auto Window = Button.Handle_;
		if (Window && State->ButtonProjection)
		{
			const auto Lease = State->ButtonProjection;
			BUTTON_IMAGELIST Empty{};
			Empty.himl = BCCL_NOGLYPH;
			Empty.uAlign = BUTTON_IMAGELIST_ALIGN_LEFT;
			NativeOperationResult(SendMessageW(Window, BCM_SETIMAGELIST, 0, reinterpret_cast<LPARAM>(&Empty)) != 0, "Button image detach failed.");
			BUTTON_IMAGELIST Actual{};
			NativeOperationResult(SendMessageW(Window, BCM_GETIMAGELIST, 0, reinterpret_cast<LPARAM>(&Actual)) != 0 && Actual.himl == BCCL_NOGLYPH,
				"Button image detach readback failed.");
			++ImageDetaches;
		}
		State->ButtonProjection.reset();
		State->ButtonImages = {};
		State->ButtonImageRevision = 0;
		State->ButtonImageIndex = -1;
		State->ButtonDirty = true;
		State->InstalledButton.Window = nullptr;
		State->InstalledButton.NativeGeneration = 0;
	}

	void TButtonAccess::Publish(TButtonControl& Button, TButtonView&& View, TNativePublicationPurpose Purpose, TNativePresentationMode Mode)
	{
		TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
		const TComponentRef<TButtonControl> Self(Button);
		const auto BeforeState = Button.Widget_;
		const auto Before = std::tuple{ Button.CaptionRevision_, Button.EnabledRevision_, Button.ParentRevision_, BeforeState->ButtonActionRevision,
			BeforeState->ButtonHintRevision, BeforeState->ButtonCheckRevision };
		const auto PendingCaption = View.LocalCaptionRevision;
		TCommandAccess::Publication(Button.GetContext(),
			[&]
			{
				const auto Work = [&]
				{
					TAccessiblePublicationBatch Accessibility(Button.GetContext());
					const auto State = Button.Widget_;
					const auto Window = Button.Handle_;
					if (!Window || State->Mutation)
					{
						State->ButtonDirty = true;
						return;
					}
					const auto NativeGeneration = Button.NativeGeneration_;
					const auto Parent = Button.Parent_ ? TComponentRef<TWinControl>(*Button.Parent_) : TComponentRef<TWinControl>{};
					const auto ParentWindow = Parent ? Parent.Get()->Handle_ : nullptr;
					const auto ParentGeneration = Parent ? Parent.Get()->NativeGeneration_ : 0;
					const auto Id = Button.ControlId_;
					if (!NativePresentationCurrent(CurrentValues(Button, View), Mode, "Button presentation source was superseded."))
					{
						State->ButtonDirty = true;
						return;
					}
					if (!Button.UsesActionImage())
						View.Projection.reset();
					const bool ImageDeferred = !TCheckAccess::CheckedControl(Button) &&
						TButtonImageDelivery::Publish(Button, Window, NativeGeneration, State, 0, View.Projection);
					const bool Same = State->InstalledButton.Window == Window && State->InstalledButton.NativeGeneration == NativeGeneration &&
						State->InstalledButton.Action.GetIdentity() == View.Action.GetIdentity() && State->InstalledButton.Caption == View.Caption &&
						State->InstalledButton.Hint == View.Hint && State->InstalledButton.Shortcut == View.Shortcut &&
						State->InstalledButton.Enabled == View.Enabled && State->InstalledButton.Check == View.Check &&
						State->ButtonProjection == View.Projection;
					if (Same && View.Check < 0)
					{
						State->ButtonDirty = false;
						return;
					}
					const bool DialogKeysChanged = State->InstalledButton.Window != Window ||
						State->InstalledButton.NativeGeneration != NativeGeneration || State->InstalledButton.Enabled != View.Enabled ||
						(State->InstalledButton.Caption != View.Caption &&
							TFormMnemonicAccess::NormalizeCaptionKey(ParseCaption(State->InstalledButton.Caption).Mnemonic) !=
								TFormMnemonicAccess::NormalizeCaptionKey(ParseCaption(View.Caption).Mnemonic));
					TWidgetMutation Mutation(State);
					const bool MeaningChanged = State->InstalledButton.Window != Window ||
						State->InstalledButton.NativeGeneration != NativeGeneration ||
						State->InstalledButton.Action.GetIdentity() != View.Action.GetIdentity() || State->InstalledButton.Enabled != View.Enabled ||
						State->InstalledButton.Shortcut != View.Shortcut ||
						CommandCaptionMeaningChanged(State->InstalledButton.Caption, View.Caption);
					if (MeaningChanged || Purpose == TNativePublicationPurpose::SourceChange)
						Retire(Button, MeaningChanged);
					const auto Generation = State->Generation;
					TWidgetSuppression Quiet(State);
					bool ValuesPublished = false;
					const auto Require = [&]
					{
						TCallbackFailureScope::Check();
						auto* Current = Self.Get();
						const bool Valid = !Mutation.Superseded && Current && Current->Widget_ == State && State->Generation == Generation &&
							Current->Handle_ == Window && Current->NativeGeneration_ == NativeGeneration &&
							Current->Action_.GetIdentity() == View.Action.GetIdentity() && Current->Parent_ == Parent.Get() &&
							Current->ControlId_ == Id && Parent && Parent.Get()->Handle_ == ParentWindow &&
							Parent.Get()->NativeGeneration_ == ParentGeneration && ::GetParent(Window) == ParentWindow &&
							static_cast<unsigned>(GetDlgCtrlID(Window)) == Id && CurrentValues(*Current, View, ValuesPublished);
						if (!NativePresentationCurrent(Valid, Mode, "Button presentation was superseded."))
						{
							State->ButtonDirty = true;
							return false;
						}
						return true;
					};
					try
					{
						if (!Require())
							return;
						if (View.ImageMembership)
						{
							View.ImageMembership->Publish();
							View.ImageMembership.reset();
						}
						const auto OldProjection = State->ButtonProjection;
						BUTTON_IMAGELIST Native{};
						Native.himl = View.Projection ? View.Projection->Handle : BCCL_NOGLYPH;
						Native.uAlign = BUTTON_IMAGELIST_ALIGN_LEFT;
						if (!ImageDeferred &&
							(OldProjection != View.Projection ||
								(View.Projection &&
									(State->InstalledButton.Window != Window || State->InstalledButton.NativeGeneration != NativeGeneration))))
						{
							TButtonImageDelivery Delivery(Button, Window, NativeGeneration, State, BCM_SETIMAGELIST, 0, &Native, View.Projection);
							const auto Published = CallbackSendMessage(Window, BCM_SETIMAGELIST, 0, reinterpret_cast<LPARAM>(&Native));
							auto* Current = Self.Get();
							if (!Current || Current->Handle_ != Window || Current->NativeGeneration_ != NativeGeneration)
							{
								if (!Require())
									return;
							}
							NativeOperationResult(Published != 0, "Button image publication failed.");
							BUTTON_IMAGELIST Actual{};
							NativeOperationResult(CallbackSendMessage(Window, BCM_GETIMAGELIST, 0, reinterpret_cast<LPARAM>(&Actual)) != 0,
								"Button image readback failed.");
							Current = Self.Get();
							if (Current && Current->Handle_ == Window && Current->NativeGeneration_ == NativeGeneration)
							{
								if (Actual.himl == Native.himl)
									State->ButtonProjection = View.Projection;
								else if (Actual.himl == (OldProjection ? OldProjection->Handle : BCCL_NOGLYPH))
									State->ButtonProjection = OldProjection;
								else
									NativeOperationResult(Actual.himl == (State->ButtonProjection ? State->ButtonProjection->Handle : BCCL_NOGLYPH),
										"Button image owner differs.");
							}
							if (!Require())
								return;
							NativeOperationResult(Actual.himl == Native.himl, "Button image readback differs.");
							if (OldProjection)
								++ImageDetaches;
						}
						if (State->InstalledButton.Window != Window || State->InstalledButton.NativeGeneration != NativeGeneration ||
							State->InstalledButton.Caption != View.Caption)
						{
							if (!SetWindowTextW(Window, View.Caption.c_str()))
								NativeError("Button caption publication");
							if (!Require())
								return;
						}
						if (State->InstalledButton.Window != Window || State->InstalledButton.NativeGeneration != NativeGeneration ||
							State->InstalledButton.Enabled != View.Enabled)
						{
							if (Button.GetMode() == TCreationMode::Runtime && !View.Enabled)
							{
								if (!TFormAccess::DefocusDisabled(Button) || !Require())
									return;
							}
							SetNativeEnabledIfChanged(
								Window, Button.GetMode() == TCreationMode::Design || (View.Enabled && TControlAccess::ParentsEnabled(Button)));
							if (!Require())
								return;
						}
						if (View.Check >= 0)
						{
							TCheckAccess::ProjectState(Button, View.Check, Mode);
							if (!Require())
								return;
						}
						if (Same)
						{
							State->ButtonDirty = false;
							return;
						}
						State->InstalledButton.Caption.swap(View.Caption);
						State->InstalledButton.Hint.swap(View.Hint);
						State->InstalledButton.Shortcut.swap(View.Shortcut);
						State->InstalledButton.Action = View.Action;
						State->InstalledButton.Enabled = View.Enabled;
						State->InstalledButton.Check = View.Check;
						State->ButtonImages = View.Images;
						State->ButtonImageIndex = View.Index;
						State->ButtonImageRevision = View.ImageRevision;
						ValuesPublished = true;
						State->InstalledButton.Window = Window;
						State->InstalledButton.NativeGeneration = NativeGeneration;
						State->ButtonDirty = false;
						if (TCheckAccess::RadioMember(Button))
							TCheckAccess::RefreshParent(Button.GetParent());
						if (!Require())
							return;
						if (DialogKeysChanged)
							NativeAccessibleDialogChanged(Button);
					}
					catch (...)
					{
						const auto Failure = std::current_exception();
						if (auto* Current = State->Self.Get(); Current && Current->Handle_ == Window && State->Generation == Generation)
						{
							try
							{
								Current->ReleaseHandle();
							}
							catch (...)
							{
								FatalNativeCleanup();
							}
						}
						std::rethrow_exception(Failure);
					}
				};
				Work();
				if (Self && BeforeState->ButtonDirty && !BeforeState->Mutation)
				{
					auto& Current = *Self.Get();
					const auto After = std::tuple{ Current.CaptionRevision_, Current.EnabledRevision_, Current.ParentRevision_,
						BeforeState->ButtonActionRevision, BeforeState->ButtonHintRevision, BeforeState->ButtonCheckRevision };
					if (After != Before && (!PendingCaption || Current.CaptionRevision_ != *PendingCaption || Current.Action_.GetIdentity()))
						CompleteLocal(Current);
				}
			});
	}

	void TButtonAccess::Project(TButtonControl& Button, TNativePublicationPurpose Purpose, TNativePresentationMode Mode)
	{
		const auto State = Button.Widget_;
		if (!Button.Handle_ || !State->ButtonDirty)
			return;
		if (auto Prepared = std::exchange(State->PreparedButton, {}))
		{
			Publish(Button, std::move(*Prepared), Purpose, Mode);
			return;
		}
		if (Purpose == TNativePublicationPurpose::Presentation && Mode == TNativePresentationMode::Live)
			return;
		auto Prepared = Prepare(Button, Button.Action_);
		Publish(Button, std::move(Prepared), Purpose, Mode);
	}

	void TButtonAccess::Click(TButtonControl& Button, std::optional<bool> RadioValue)
	{
		if (!TControlInputAccess::NativeClick(Button))
			return;
		const auto State = Button.Widget_;
		const auto Window = Button.Handle_;
		const auto Meaning = State->InputMeaning;
		if (Button.GetMode() != TCreationMode::Runtime || !Button.IsApplicationReady() || Button.Suppressed_ || State->Suppression || !Window ||
			!Button.GetEnabled() || !IsWindowEnabled(Window) || !TCollectionAccess::InputActive(Button) || !TFormAccess::Input(Button))
			return;
		const auto Ref = Button.Action_;
		const auto NativeGeneration = Button.NativeGeneration_;
		const auto Parent = TComponentRef<TWinControl>(*Button.Parent_);
		const auto ParentWindow = Parent.Get()->Handle_;
		const auto ParentGeneration = Parent.Get()->NativeGeneration_;
		const auto Id = Button.ControlId_;
		const auto InputRevision = Button.Input_->Revision, InputEpoch = Button.Input_->Epoch;
		const auto InputFocus = GetFocus();
		const TComponentRef<TButtonControl> Self(Button);
		const auto CurrentClaim = [Self, State, Window, Ref, NativeGeneration, Parent, ParentWindow, ParentGeneration, Id, InputRevision, InputEpoch,
									  InputFocus](std::uint64_t Meaning)
		{
			auto* Current = Self.Get();
			return Current && Current->Input_->Revision == InputRevision && Current->Input_->Epoch == InputEpoch && GetFocus() == InputFocus &&
				TControlInputAccess::Continue(*Current) && Current->Handle_ == Window && State->InputMeaning == Meaning &&
				Current->NativeGeneration_ == NativeGeneration && Current->Action_.GetIdentity() == Ref.GetIdentity() && Parent &&
				Current->Parent_ == Parent.Get() && Parent.Get()->Handle_ == ParentWindow && Parent.Get()->NativeGeneration_ == ParentGeneration &&
				::GetParent(Window) == ParentWindow && Current->ControlId_ == Id && static_cast<unsigned>(GetDlgCtrlID(Window)) == Id &&
				Current->IsApplicationReady() && !Current->Suppressed_ && !State->Suppression && Current->GetEnabled() && IsWindowEnabled(Window) &&
				TCollectionAccess::InputActive(*Current) && TFormAccess::Input(*Current) &&
				(!Ref.GetIdentity() || (Ref && ValidControlAction(*Current, *Ref.Get())));
		};
		const auto Valid = [CurrentClaim, Meaning]
		{
			return CurrentClaim(Meaning);
		};
		const auto Session = Button.Session_;
		const auto Frame = Session->Modals.empty() ? nullptr : Session->Modals.back();
		auto* ClickRoot = ParentForm(Button);
		const auto RootRef = ClickRoot ? TComponentRef<TForm>(*ClickRoot) : TComponentRef<TForm>{};
		const auto RootGeneration = ClickRoot ? ClickRoot->NativeGeneration_ : 0;
		const auto ClickList = Ref ? Ref.Get()->GetActionList() : TComponentRef<TActionList>{};
		const auto FinishClick = [&]
		{
			auto* Current = Self.Get();
			auto* Form = RootRef.Get();
			if (!Current || !Form || Current->Handle_ != Window || Current->NativeGeneration_ != NativeGeneration || !Parent ||
				Current->Parent_ != Parent.Get() || Parent.Get()->NativeGeneration_ != ParentGeneration ||
				Current->Action_.GetIdentity() != Ref.GetIdentity() ||
				(Ref.GetIdentity() &&
					(!Ref || !ClickList || Ref.Get()->GetActionList().Get() != ClickList.Get() || !ValidControlAction(*Current, *Ref.Get()))) ||
				ParentForm(*Current) != Form || Form->NativeGeneration_ != RootGeneration || Session->Stopped || Session->Error ||
				(Session->Modals.empty() ? nullptr : Session->Modals.back()) != Frame || (Frame && Frame->Result))
				return;
			const bool Modal = Frame && Frame->Dialog && Frame->Dialog->Self.Get() == Form && Frame->Dialog->Generation == Frame->DialogGeneration &&
				Frame->Dialog->Window == Frame->DialogWindow;
			Current->FinishButtonClick(*Form, Modal);
		};
		if (!Ref.GetIdentity())
		{
			if (Valid())
			{
				const auto Completed = TCheckAccess::Activate(Button, RadioValue);
				if (Completed && CurrentClaim(*Completed))
				{
					::Dcl::Detail::ApplicationCallback(
						[&]
						{
							Self.Get()->GetOnClick().Invoke();
						});
					FinishClick();
				}
			}
			return;
		}
		auto* Action = Ref.Get();
		if (!Action)
			return;
		const auto List = Action->GetActionList();
		auto* Root = ParentForm(Button);
		const auto Origin = Root ? TCommandAccess::State(*Root) : nullptr;
		if (List && Origin && List.Get()->ExecuteRequest(Action->GetActionId(), Valid(), Origin, Origin->Epoch, Valid, {}, true, Self))
			FinishClick();
	}

}

std::wstring_view TButtonControl::AccessibilityHint() const
{
	return HandleAllocated() ? Detail::NativeAccessibleButtonRead(*this).Hint : GetHint();
}

void TButton::FinishButtonClick(TForm& Form, bool Modal)
{
	if (!Modal)
		return;
	const auto Result = Detail::ButtonResults.at(static_cast<std::size_t>(GetModalResult())).Result;
	if (Result)
		Form.FinishModal(*Result);
}

void TBitBtn::FinishButtonClick(TForm& Form, bool Modal)
{
	if (GetModalResult() == TButtonModalResult::None)
	{
		if (GetKind() == TBitButtonKind::Close)
		{
			Detail::CallbackSendMessage(Form.GetHandle(), WM_CLOSE, 0, 0);
			return;
		}
		if (GetKind() == TBitButtonKind::Help)
		{
			HELPINFO Info{ sizeof(HELPINFO) };
			Info.iContextType = HELPINFO_WINDOW;
			Info.hItemHandle = GetHandle();
			Info.iCtrlId = static_cast<int>(GetControlId());
			Detail::CallbackSendMessage(Form.GetHandle(), WM_HELP, 0, reinterpret_cast<LPARAM>(&Info));
			return;
		}
	}
	TButton::FinishButtonClick(Form, Modal);
}

TComponentRef<TAction> TButtonControl::GetAction() const
{
	GetContext().CheckThread();
	return Action_;
}

void TButtonControl::SetAction(TComponentRef<TAction> Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Value.GetIdentity() && !Value)
		throw std::invalid_argument("Button Action reference expired.");
	if (Value.GetIdentity() == Action_.GetIdentity())
		return;
	Detail::TButtonAccess::ValidateBinding(*this, Value);
	const auto Self = TComponentRef<TButtonControl>(*this);
	const auto Previous = Action_;
	const auto Generation = Detail::TButtonAccess::Generation(*this);
	std::optional<Detail::TButtonView> Prepared;
	Detail::TImageMembershipWrite Membership;
	if (GetMode() == TCreationMode::Runtime)
		Prepared = Detail::TButtonAccess::Prepare(*this, Value);
	else
		Detail::TButtonAccess::ImageMembership(
			*this, Value ? Detail::TButtonAccess::ActionImages(*Value.Get()) : TComponentRef<TImageList>{}, Membership);
	const auto State = Detail::TWidgetAccess::State(*this);
	Detail::TPreparedActionLink Link(*this, State->ActionLink, State, Value);
	Detail::TButtonAccess::PrepareRetirement(*this);
	if (!Self || !Link.Current() || Detail::TButtonAccess::Generation(*this) != Generation || Action_.GetIdentity() != Previous.GetIdentity() ||
		(Value.GetIdentity() && !Value) || (Prepared ? !Detail::TButtonAccess::CurrentValues(*this, *Prepared) : !Membership.Current()))
		throw std::logic_error("Button Action preparation was superseded.");
	Membership.Publish();
	Detail::TButtonAccess::PublishBinding(*this, Value, Prepared ? &*Prepared : nullptr);
	Link.Publish();
	if (Prepared)
		Detail::TButtonAccess::PublishNoThrow(
			*this, std::move(*Prepared), Detail::TNativePublicationPurpose::SourceChange, Detail::TNativePresentationMode::Live);
	else
		Detail::TButtonAccess::ProjectNoThrow(*this, Detail::TNativePublicationPurpose::SourceChange, Detail::TNativePresentationMode::Live);
}

const wchar_t* TButtonControl::NativeCreationText() const
{
	return Detail::TButtonAccess::CreationCaption(*this).c_str();
}

const std::wstring& TButtonControl::EffectiveCaption() const
{
	if (Action_.GetIdentity())
	{
		auto* Action = Action_.Get();
		if (!Action)
			throw std::logic_error("Button Action is unavailable.");
		return Action->Caption_;
	}
	return TControl::EffectiveCaption();
}

bool TButtonControl::EffectiveEnabled() const
{
	return Action_.GetIdentity() ? Action_ && Detail::ValidControlAction(*this, *Action_.Get()) && Action_.Get()->GetEnabled() : GetLocalEnabled();
}

bool TButtonControl::HasActionPresentation() const
{
	return Action_.GetIdentity() != 0;
}

std::optional<TControlHint> TButtonControl::GetHintAt(TPixelPoint Point) const
{
	auto Area = TControl::GetHintAt(Point);
	if (!Area || !Action_)
		return Area;
	const auto Key = Action_.Get()->GetShortcut();
	const auto Text = Detail::SplitHint(Area->Text);
	if (Key && !Text.Short.empty() && ExistingSession(GetContext())->HintShortCuts)
	{
		Area->Text = std::wstring(Text.Short) + L" (" + Detail::TCommandAccess::ShortcutText(*Key) + L")|" + std::wstring(Text.Long);
	}
	return Area;
}

bool TButtonControl::HintAvailable() const
{
	return !Action_.GetIdentity() || Action_;
}

std::wstring_view TButtonControl::GetHint() const
{
	GetContext().CheckThread();
	if (Action_.GetIdentity())
	{
		auto* Action = Action_.Get();
		if (!Action)
			throw std::logic_error("Button Action is unavailable.");
		return Action->GetHint();
	}
	return GetLocalHint();
}

void TButtonControl::SetHint(std::wstring_view Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (HasActionPresentation())
		throw std::logic_error("Hint is supplied by the linked Action.");
	SetLocalHint(Value);
}

void TButtonControl::SetLocalHint(std::wstring_view Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TCommandAccess::Text(Value, false);
	if (Value == GetLocalHint())
		return;
	if (Detail::TWidgetAccess::State(*this)->ButtonHintRevision == UINT64_MAX)
		throw std::overflow_error("Button hint revision exhausted.");
	std::wstring Prepared(Value);
	const bool Effective = !HasActionPresentation();
	if (Effective)
		Detail::TButtonAccess::PrepareRetirement(*this, false);
	Detail::TButtonAccess::PublishHint(*this, Prepared);
	if (Effective)
	{
		Detail::TButtonAccess::CommitRetirement(*this, false);
		Detail::TButtonAccess::ProjectNoThrow(*this, Detail::TNativePublicationPurpose::SourceChange, Detail::TNativePresentationMode::Live);
	}
}
