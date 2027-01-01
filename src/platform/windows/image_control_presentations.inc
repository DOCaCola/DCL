namespace Detail
{
	TNativeImageDelivery TCollectionAccess::ObserveImageDelivery(TWinControl& C, HWND Window, UINT M, WPARAM W, LPARAM L)
	{
		TNativeImageDelivery Delivery;
		if (M == TVM_SETIMAGELIST && W == TVSIL_NORMAL && C.Kind_ == TWinControl::TNativeKind::TreeView)
			Delivery.Tree = TTreeImageDelivery::Consume(C, Window, C.NativeGeneration_, static_cast<TTreeView&>(C).Tree_, M, W, L);
		if (M == LVM_SETIMAGELIST && (W == LVSIL_SMALL || W == LVSIL_NORMAL) && C.Kind_ == TWinControl::TNativeKind::ListView)
			Delivery.List = TListImageDelivery::Consume(C, Window, C.NativeGeneration_, static_cast<TListView&>(C).List_, M, W, L);
		if (C.NativeOwner_)
			Delivery.Owner = C.NativeOwner_->ObserveImageDelivery(C, Window, M, W, L);
		if (M == BCM_SETIMAGELIST && C.Kind_ == TWinControl::TNativeKind::Button)
			Delivery.Button = TButtonImageDelivery::Consume(C, Window, C.NativeGeneration_, C.Widget_, M, W, L);
		return Delivery;
	}

	template<class TState, class TRequest>
	LRESULT TCollectionAccess::ForwardImageDelivery(TNativeImageDeliveryToken<TState, TRequest>* Token, TWinControl& C, HWND Window, UINT M, WPARAM W,
		LPARAM L, bool Subclass, const std::shared_ptr<TState>& State, const std::shared_ptr<TImageProjection>& Desired,
		std::shared_ptr<TImageProjection>& Installed, UINT Query, HIMAGELIST* Borrowed, bool Button)
	{
		const auto Native = [&](LPARAM Value)
		{
			return C.DefaultWindowMessage(Window, M, W, Value, Subclass);
		};
		const TComponentRef<TWinControl> Self(C);
		const auto Generation = C.NativeGeneration_;
		if (!Token->Forward(C, Window, Generation, State, M, W, L))
			return Native(L);
		const auto Lease = Desired, Previous = Installed;
		const auto Handle = [&](const auto& Value)
		{
			return Value ? Value->Handle : Button ? BCCL_NOGLYPH : nullptr;
		};
		BUTTON_IMAGELIST Value{};
		if (Button)
		{
			Value = *reinterpret_cast<const BUTTON_IMAGELIST*>(L);
			Value.himl = Handle(Lease);
		}
		const auto Result = Native(Button ? reinterpret_cast<LPARAM>(&Value) : reinterpret_cast<LPARAM>(Handle(Lease)));
		if (!Self || C.Handle_ != Window || C.NativeGeneration_ != Generation)
			return Result;
		HIMAGELIST Actual = nullptr;
		if (Button)
		{
			BUTTON_IMAGELIST Read{};
			if (!(Subclass ? DefSubclassProc(Window, Query, W, reinterpret_cast<LPARAM>(&Read))
						   : DefWindowProcW(Window, Query, W, reinterpret_cast<LPARAM>(&Read))))
				throw std::runtime_error("Native Button image delivery readback failed.");
			Actual = Read.himl;
		}
		else
			Actual = reinterpret_cast<HIMAGELIST>(Subclass ? DefSubclassProc(Window, Query, W, 0) : DefWindowProcW(Window, Query, W, 0));
		if (!Self || C.Handle_ != Window || C.NativeGeneration_ != Generation)
			return Result;
		if (Actual == Handle(Lease))
			Installed = Lease;
		else if (Actual == Handle(Desired))
			Installed = Desired;
		else if (Actual == Handle(Previous))
			Installed = Previous;
		else if (Actual != Handle(Installed))
			throw std::runtime_error("Native image delivery owner differs.");
		if (Borrowed)
			*Borrowed = Actual;
		// Replace both toolbar atlases while the previous projection is still alive.
		if (M == TB_SETIMAGELIST)
		{
			const auto Disabled = Installed ? Installed->Disabled->Handle : nullptr;
			DefSubclassProc(Window, TB_SETDISABLEDIMAGELIST, W, reinterpret_cast<LPARAM>(Disabled));
		}
		return Result;
	}

	LRESULT TCollectionAccess::ImageDefault(TWinControl& C, HWND Window, UINT M, WPARAM W, LPARAM L, bool Subclass, TNativeImageDelivery Delivery)
	{
		const auto Native = [&](LPARAM Value)
		{
			return C.DefaultWindowMessage(Window, M, W, Value, Subclass);
		};
		if (!Delivery.Tree && !Delivery.List && !Delivery.Owner.Token && !Delivery.Button)
			return Native(L);
		if (Delivery.Tree)
		{
			const auto State = static_cast<TTreeView&>(C).Tree_;
			return ForwardImageDelivery(
				Delivery.Tree, C, Window, M, W, L, Subclass, State, State->Lease, State->InstalledLease, TVM_GETIMAGELIST, nullptr, false);
		}
		if (Delivery.Owner.Token)
			return Delivery.Owner.Forward(Delivery.Owner.Token, C, Window, M, W, L, Subclass);
		if (Delivery.Button)
		{
			const auto State = C.Widget_;
			return ForwardImageDelivery(Delivery.Button, C, Window, M, W, L, Subclass, State, Delivery.Button->Desired, State->ButtonProjection,
				BCM_GETIMAGELIST, nullptr, true);
		}
		const auto State = static_cast<TListView&>(C).List_;
		const unsigned Slot = W == LVSIL_SMALL ? 0u : 1u;
		return ForwardImageDelivery(
			Delivery.List, C, Window, M, W, L, Subclass, State, State->Leases[Slot], State->InstalledLeases[Slot], LVM_GETIMAGELIST, nullptr, false);
	}
}

bool TTreeView::HasNativePresentationWork() const noexcept
{
	return Tree_->Images.GetIdentity() != 0;
}

std::shared_ptr<Detail::TPreparedControlPresentation> TTreeView::PrepareNativePresentation(TDpi Dpi)
{
	struct TPresentation final : Detail::TPreparedControlPresentation
	{
		Detail::TCollectionAccess::TTreeProjectionStamp Stamp;
		std::shared_ptr<Detail::TImageProjection> Lease;

		TPresentation(TTreeView& C, TDpi Dpi)
			: Stamp(C)
		{
			if (Stamp.Images)
				Lease = Detail::TImageAccess::Acquire(*Stamp.Images.Get(), Dpi);
			if (!IsCurrent())
				throw std::logic_error("Tree image preparation was superseded.");
		}

		Detail::TNativePresentationPhase GetPhase() const noexcept override
		{
			return Detail::TNativePresentationPhase::Collections;
		}

		bool IsCurrent() const override
		{
			return Stamp.Current();
		}

		void Publish() noexcept override
		{
			Stamp.State->Lease.swap(Lease);
			Stamp.Lease = Stamp.State->Lease;
		}

		bool Complete(Detail::TNativePresentationMode Mode) override
		{
			if (!Detail::NativePresentationCurrent(IsCurrent(), Mode, "Tree DPI presentation was superseded."))
				return false;
			Detail::TWidgetSuppression Quiet(Stamp.Widget);
			return Detail::TCollectionAccess::ProjectTreeImages(Stamp);
		}

		void Abandon() noexcept override
		{
		}

		void FinishSourceChange() override
		{
			if (Stamp.NativeCurrent())
				Detail::TCollectionAccess::ProjectTreeNoThrow(
					*Stamp.Self.Get(), Detail::TNativePublicationPurpose::Presentation, Detail::TCollectionAccess::TTreeProjection::Images);
		}
	};

	return std::make_shared<TPresentation>(*this, Dpi);
}

bool TListView::HasNativePresentationWork() const noexcept
{
	return List_->Images[0].GetIdentity() != 0 || List_->Images[1].GetIdentity() != 0;
}

std::shared_ptr<Detail::TPreparedControlPresentation> TListView::PrepareNativePresentation(TDpi Dpi)
{
	struct TPresentation final : Detail::TPreparedControlPresentation
	{
		Detail::TCollectionAccess::TListStamp Stamp;
		std::array<std::shared_ptr<Detail::TImageProjection>, 2> Leases;

		TPresentation(TListView& C, TDpi Dpi)
			: Stamp(C)
		{
			for (unsigned I = 0; I < 2; ++I)
				if (Stamp.Images[I])
					Leases[I] = Detail::TImageAccess::Acquire(*Stamp.Images[I].Get(), Dpi);
			if (!IsCurrent())
				throw std::logic_error("List image preparation was superseded.");
		}

		Detail::TNativePresentationPhase GetPhase() const noexcept override
		{
			return Detail::TNativePresentationPhase::Collections;
		}

		bool IsCurrent() const override
		{
			return Stamp.Current();
		}

		void Publish() noexcept override
		{
			for (unsigned I = 0; I < 2; ++I)
			{
				Stamp.State->Leases[I].swap(Leases[I]);
				Stamp.Leases[I] = Stamp.State->Leases[I];
			}
		}

		bool Complete(Detail::TNativePresentationMode Mode) override
		{
			if (!Detail::NativePresentationCurrent(IsCurrent(), Mode, "List DPI presentation was superseded."))
				return false;
			Detail::TWidgetSuppression Quiet(Stamp.Widget);
			return Detail::NativeListImages(Stamp);
		}

		void Abandon() noexcept override
		{
		}

		void FinishSourceChange() override
		{
			if (Stamp.NativeCurrent())
				Detail::TCollectionAccess::ProjectListNoThrow(
					*Stamp.Self.Get(), Detail::TNativePublicationPurpose::Presentation, Detail::TCollectionAccess::TListProjection::Images);
		}
	};

	return std::make_shared<TPresentation>(*this, Dpi);
}
