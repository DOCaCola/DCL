namespace Detail
{
	struct TLayoutAccess::TWriteGuard
	{
		struct TNode
		{
			TPropertyReceiver<TWinControl> Control;
			HWND Window;
			std::uint64_t ParentRevision, Revision, Generation;
			int MeasuredHeight;
		};

		TPropertyReceiver<TControl> Target;
		std::uint64_t ParentRevision, BoundsRevision;
		TAlign Align;
		unsigned BatchDepth = 0;
		std::vector<TNode> Chain;

		explicit TWriteGuard(TControl& C)
			: Target(C)
			, ParentRevision(C.ParentRevision_)
			, BoundsRevision(C.GeometryRevision_)
			, Align(C.Align_)
		{
			auto* Native = C.WindowControl();
			if (!Native)
				Native = C.Parent_;
			if (Native)
			{
				PrepareRequests(*Native, true);
				BatchDepth = Native->Session_->LayoutBatchDepth;
			}
			for (auto* P = Native; P; P = P->Parent_)
				Chain.push_back({ TPropertyReceiver<TWinControl>(*P), P->Handle_, P->ParentRevision_, P->NativeState_->Revision, P->NativeGeneration_,
					P->NativeState_->MeasuredHeight });
		}

		bool Current() const
		{
			auto* C = Target.Model();
			if (!C || C->ParentRevision_ != ParentRevision || C->GeometryRevision_ != BoundsRevision || C->Align_ != Align)
				return false;
			for (const auto& N : Chain)
			{
				auto* P = N.Control.Model();
				if (!P || P->Handle_ != N.Window || P->ParentRevision_ != N.ParentRevision || P->NativeState_->Revision != N.Revision ||
					P->NativeGeneration_ != N.Generation || P->NativeState_->MeasuredHeight != N.MeasuredHeight ||
					P->Session_->LayoutBatchDepth != BatchDepth)
					return false;
			}
			return true;
		}
	};

	struct TLayoutAccess::TLayoutWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TControl> Target;
		TWriteKind Kind;
		TControlGeometry Geometry;
		TInsets Insets;
		std::int64_t Value = 0;
		TWriteGuard Guard;
		std::uint64_t PublishedRevision = 0;

		TLayoutWrite(TControl& C, TWriteKind K, std::span<const TPropertyValue> V)
			: Target(C)
			, Kind(K)
			, Geometry(C.Geometry_)
			, Guard(C)
		{
			if (K == TWriteKind::Geometry)
			{
				if (Guard.BoundsRevision == UINT64_MAX)
					throw std::overflow_error("Control geometry revision exhausted.");
				Geometry = std::get<TControlGeometry>(V[0]);
				TControl::ValidateGeometry(Geometry);
				ValidateControlGeometryShape(Geometry, *C.GetClassIdentity().GetTraits().Geometry);
				ValidateGeometryProjection(C, Geometry);
			}
			else if (K == TWriteKind::Padding || K == TWriteKind::Margins)
			{
				Insets = std::get<TInsets>(V[0]);
				ValidateInsets(Insets);
				ValidateMinimumProjection(C, K, 0, Insets);
			}
			else if (K == TWriteKind::AlignWithMargins)
			{
				Value = std::get<bool>(V[0]);
				ValidateMinimumProjection(C, K, static_cast<int>(Value));
			}
			else
			{
				Value = std::get<std::int64_t>(V[0]);
				if (K == TWriteKind::Align)
				{
					if (Value < 0 || Value > 5)
						throw std::invalid_argument("Invalid alignment.");
					C.ValidateAlign(static_cast<TAlign>(Value));
					ValidateClient(C, C.Parent_, static_cast<TAlign>(Value));
					if (auto* View = TChildViewport::Get(C.GetParent()))
						View->ValidateAlign(C, static_cast<TAlign>(Value));
				}
				else
				{
					const auto N = CheckedIntegerCast<int>(Value);
					if (K == TWriteKind::MinWidth || K == TWriteKind::MinHeight)
					{
						TControl::ValidateSize(N);
						ValidateMinimumProjection(C, K, N);
					}
				}
			}
		}

		bool IsCurrent() const override
		{
			return Guard.Current();
		}

		bool OwnsPublication() const
		{
			auto* C = Target.Get();
			if (!C)
				return false;
			switch (Kind)
			{
				case TWriteKind::Anchors:
					return static_cast<std::int64_t>(C->Anchors_) == Value;
				case TWriteKind::MaxWidth:
					return C->MaxWidth_ == Value;
				case TWriteKind::MaxHeight:
					return C->MaxHeight_ == Value;
				case TWriteKind::Padding:
					return C->Padding_ == Insets;
				case TWriteKind::Margins:
					return C->Margins_ == Insets;
				case TWriteKind::AlignWithMargins:
					return C->AlignWithMargins_ == (Value != 0);
				case TWriteKind::Geometry:
					return C->GeometryRevision_ == PublishedRevision;
				case TWriteKind::Align:
					return static_cast<std::int64_t>(C->Align_) == Value;
				case TWriteKind::Order:
					return C->LayoutOrder_ == Value;
				case TWriteKind::MinWidth:
					return C->MinWidth_ == Value;
				case TWriteKind::MinHeight:
					return C->MinHeight_ == Value;
			}
			std::terminate();
		}

		void Publish() noexcept override
		{
			if (Kind == TWriteKind::Geometry)
				PublishedRevision = PublishGeometry(*Target.Get(), Geometry);
			else
				PublishValue(*Target.Get(), Kind, Value, Insets);
		}

		void Complete() override
		{
			auto& C = *Target.Get();
			TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
			std::optional<TViewRetirement> Retirement;
			if (auto* Native = C.WindowControl())
				Retirement = TDeferredAccess::Capture(*Native, TDeferredFailureSource::Layout);
			else if (C.Parent_)
				Retirement = TDeferredAccess::Capture(*C.Parent_, TDeferredFailureSource::Layout);
			try
			{
				if (Kind == TWriteKind::Geometry)
					CompleteGeometry(C, PublishedRevision);
				else if (Kind == TWriteKind::Align || Kind == TWriteKind::Anchors || Kind == TWriteKind::MaxWidth || Kind == TWriteKind::MaxHeight)
					ChangeAlignment(C);
				else
					ChangePublished(C);
				TCallbackFailureScope::Check();
			}
			catch (...)
			{
				if (OwnsPublication() && Retirement)
					TDeferredAccess::Retire(*Retirement);
				throw;
			}
			if (!OwnsPublication())
				throw std::logic_error("Prepared layout publication was superseded.");
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> TLayoutAccess::PrepareWrite(TControl& C, TWriteKind K, std::span<const TPropertyValue> V)
	{
		return std::make_unique<TLayoutWrite>(C, K, V);
	}

	std::unique_ptr<TPreparedPropertyWrite> PrepareControlGeometry(TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return TLayoutAccess::PrepareWrite(DescriptorReceiver<TControl>(C), TLayoutAccess::TWriteKind::Geometry, V);
	}

	std::unique_ptr<TPreparedPropertyWrite> PrepareControlAlign(TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return TLayoutAccess::PrepareWrite(DescriptorReceiver<TControl>(C), TLayoutAccess::TWriteKind::Align, V);
	}

	std::unique_ptr<TPreparedPropertyWrite> PrepareControlLayoutOrder(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return TLayoutAccess::PrepareWrite(DescriptorReceiver<TControl>(C), TLayoutAccess::TWriteKind::Order, V);
	}

	std::unique_ptr<TPreparedPropertyWrite> PrepareControlPadding(
		TComponent& Component, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
	{
		return TLayoutAccess::PrepareWrite(DescriptorReceiver<TControl>(Component), TLayoutAccess::TWriteKind::Padding, Values);
	}

	std::unique_ptr<TPreparedPropertyWrite> PrepareControlMargins(
		TComponent& Component, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
	{
		return TLayoutAccess::PrepareWrite(DescriptorReceiver<TControl>(Component), TLayoutAccess::TWriteKind::Margins, Values);
	}

	std::unique_ptr<TPreparedPropertyWrite> PrepareControlAlignWithMargins(
		TComponent& Component, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
	{
		return TLayoutAccess::PrepareWrite(DescriptorReceiver<TControl>(Component), TLayoutAccess::TWriteKind::AlignWithMargins, Values);
	}

	std::unique_ptr<TPreparedPropertyWrite> PrepareControlMinWidth(TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return TLayoutAccess::PrepareWrite(DescriptorReceiver<TControl>(C), TLayoutAccess::TWriteKind::MinWidth, V);
	}

	std::unique_ptr<TPreparedPropertyWrite> PrepareControlMinHeight(TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return TLayoutAccess::PrepareWrite(DescriptorReceiver<TControl>(C), TLayoutAccess::TWriteKind::MinHeight, V);
	}
}
