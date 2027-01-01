namespace Detail
{
	struct TPumpEndpointStamp
	{
		std::shared_ptr<TFormEndpoint> State;
		HWND Window;
		std::uint64_t Generation, InputGeneration;
		TCommandStamp Commands;
	};

	struct TPumpCapacity
	{
		std::size_t Forms, Widgets, Bars, Inputs;
	};

	struct TPumpBank
	{
		std::vector<std::weak_ptr<TFormEndpoint>> Forms;
		std::vector<TWidgetStamp> Widgets;
		std::vector<TControlMouseStamp> Mouse;
		std::vector<TNativeOwnerStamp> Bars;
		std::vector<TPumpEndpointStamp> Endpoints;

		explicit TPumpBank(TPumpCapacity C)
		{
			Forms.reserve(C.Forms);
			Endpoints.reserve(C.Forms);
			Bars.reserve(C.Bars);
			if (C.Widgets > Widgets.max_size() / WidgetCaptureHandleCount)
				throw std::length_error("Pump widget capacity exhausted.");
			Widgets.reserve(C.Widgets * WidgetCaptureHandleCount);
			Mouse.reserve(C.Inputs);
		}

		void Clear() noexcept
		{
			Forms.clear();
			Mouse.clear();
			Widgets.clear();
			Bars.clear();
			Endpoints.clear();
		}
	};

	struct TPumpGeneration
	{
		TPumpCapacity Capacity;
		std::array<TPumpBank, 2> Banks;

		explicit TPumpGeneration(TPumpCapacity C)
			: Capacity(C)
			, Banks{ TPumpBank(C), TPumpBank(C) }
		{
		}
	};

	void AdvancePumpRevision(TNativeSession& S) noexcept
	{
		if (S.PumpRevision == UINT64_MAX)
			FatalNativeCleanup();
		++S.PumpRevision;
	}

	struct TPumpFrame::TData
	{
		TNativeSession& Session;
		TPumpFrame* Next = nullptr;
		std::shared_ptr<TPumpGeneration> Ready, Idle, Published;
		unsigned Bank = 0;

		explicit TData(TNativeSession& S)
			: Session(S)
		{
			S.Context.CheckThread();
			const auto Revision = S.PumpRevision;
			Ready = std::make_shared<TPumpGeneration>(
				TPumpCapacity{ S.Forms.capacity(), S.Widgets.capacity(), S.NativeOwners.capacity(), S.InputControls.capacity() });
			if (S.PumpRevision != Revision)
				throw std::logic_error("Pump entry preparation was superseded.");
		}
	};

	TPumpFrame::TPumpFrame(TNativeSession& S)
		: Data(std::make_unique<TData>(S))
	{
		Data->Next = S.PumpFrames;
		S.PumpFrames = this;
		AdvancePumpRevision(S);
	}

	TPumpFrame::~TPumpFrame() noexcept
	{
		auto& S = Data->Session;
		auto** Link = &S.PumpFrames;
		while (*Link != this)
			Link = &(*Link)->Data->Next;
		*Link = Data->Next;
		AdvancePumpRevision(S);
	}

	void TPumpFrame::BeginTurn() noexcept
	{
		Data->Bank ^= 1;
	}

	void TPumpFrame::EndTurn() noexcept
	{
		if (Data->Idle)
			Data->Idle->Banks[Data->Bank].Clear();
		if (Data->Published && Data->Published != Data->Idle)
			Data->Published->Banks[Data->Bank].Clear();
		Data->Idle.reset();
		Data->Published.reset();
		TNativeAccessibilityAccess::Drain();
	}

	const std::vector<std::weak_ptr<TFormEndpoint>>& TPumpFrame::CaptureForms() noexcept
	{
		Data->Idle = Data->Ready;
		auto& Result = Data->Idle->Banks[Data->Bank].Forms;
		Result.clear();
		for (const auto& Form : Data->Session.Forms)
			Result.push_back(Form);
		return Result;
	}

	void TPumpFrame::CaptureInput() noexcept
	{
		Data->Published = Data->Ready;
		auto& Bank = Data->Published->Banks[Data->Bank];
		auto& S = Data->Session;
		TControlInputAccess::Capture(S, Bank.Mouse);
		TWidgetAccess::Capture(S, Bank.Widgets);
		TNativeControlOwnerAccess::Capture(S, Bank.Bars);
		Bank.Endpoints.clear();
		for (const auto& Weak : S.Forms)
			if (auto State = Weak.lock(); State && State->Window && State->Self)
				Bank.Endpoints.push_back(
					{ State, State->Window, State->Generation, State->InputGeneration, TCommandAccess::Capture(*State->Self.Get()) });
	}

	const std::vector<TControlMouseStamp>& TPumpFrame::Mouse() const noexcept
	{
		return Data->Published->Banks[Data->Bank].Mouse;
	}

	const std::vector<TWidgetStamp>& TPumpFrame::Widgets() const noexcept
	{
		return Data->Published->Banks[Data->Bank].Widgets;
	}

	const std::vector<TNativeOwnerStamp>& TPumpFrame::Bars() const noexcept
	{
		return Data->Published->Banks[Data->Bank].Bars;
	}

	const std::vector<TPumpEndpointStamp>& TPumpFrame::Endpoints() const noexcept
	{
		return Data->Published->Banks[Data->Bank].Endpoints;
	}

	struct TPumpRegistration::TData
	{
		enum class TKind
		{
			Form,
			Widget,
			Bar,
			Input
		};
		TNativeSession& Session;
		TKind Kind;
		std::uint64_t Revision;
		bool Grow = false;
		TComponentRef<TWinControl> Input;
		std::vector<TComponentRef<TWinControl>> Inputs;
		std::weak_ptr<TFormEndpoint> Form;
		std::weak_ptr<TWidgetState> Widget;
		std::weak_ptr<TNativeControlOwner> Bar;
		std::vector<std::weak_ptr<TFormEndpoint>> Forms;
		std::vector<std::weak_ptr<TWidgetState>> Widgets;
		std::vector<std::weak_ptr<TNativeControlOwner>> Bars;

		struct TReplacement
		{
			TPumpFrame* Frame;
			std::shared_ptr<TPumpGeneration> Generation;
		};

		std::vector<TReplacement> Replacements;

		TData(TNativeSession& S, TKind K)
			: Session(S)
			, Kind(K)
			, Revision(S.PumpRevision)
		{
		}

		template<class T>
		std::size_t Prepare(std::vector<T>& Current, std::vector<T>& Prepared)
		{
			if (Current.size() < Current.capacity())
				return Current.capacity();
			if (Current.size() == Current.max_size())
				throw std::length_error("Pump registry exhausted.");
			const auto Capacity = Current.capacity() > Current.max_size() / 2 ? Current.max_size() : std::max<std::size_t>(1, Current.capacity() * 2);
			Prepared.reserve(Capacity);
			Prepared.assign(Current.begin(), Current.end());
			Grow = true;
			return Capacity;
		}

		void PrepareBanks(TPumpCapacity Capacity)
		{
			std::size_t Count = 0;
			for (auto* F = Session.PumpFrames; F; F = F->Data->Next)
				++Count;
			Replacements.reserve(Count);
			for (auto* F = Session.PumpFrames; F; F = F->Data->Next)
			{
				const auto C = F->Data->Ready->Capacity;
				if (C.Forms < Capacity.Forms || C.Widgets < Capacity.Widgets || C.Bars < Capacity.Bars || C.Inputs < Capacity.Inputs)
					Replacements.push_back({ F, std::make_shared<TPumpGeneration>(Capacity) });
			}
			if (Session.PumpRevision != Revision)
				throw std::logic_error("Pump registration preparation was superseded.");
		}
	};

	TPumpRegistration::TPumpRegistration(TNativeSession& S, const std::shared_ptr<TFormEndpoint>& State)
		: Data(std::make_unique<TData>(S, TData::TKind::Form))
	{
		Data->Form = State;
		const auto Capacity = Data->Prepare(S.Forms, Data->Forms);
		Data->PrepareBanks({ Capacity, S.Widgets.capacity(), S.NativeOwners.capacity(), S.InputControls.capacity() });
	}

	TPumpRegistration::TPumpRegistration(TNativeSession& S, const std::shared_ptr<TWidgetState>& State)
		: Data(std::make_unique<TData>(S, TData::TKind::Widget))
	{
		Data->Widget = State;
		const auto Capacity = Data->Prepare(S.Widgets, Data->Widgets);
		if (State->ButtonSource)
			ReserveAppendCapacity(S.SingleCommandViews);
		Data->PrepareBanks({ S.Forms.capacity(), Capacity, S.NativeOwners.capacity(), S.InputControls.capacity() });
	}

	TPumpRegistration::TPumpRegistration(TNativeSession& S, const std::shared_ptr<TNativeControlOwner>& State)
		: Data(std::make_unique<TData>(S, TData::TKind::Bar))
	{
		Data->Bar = State;
		const auto Capacity = Data->Prepare(S.NativeOwners, Data->Bars);
		Data->PrepareBanks({ S.Forms.capacity(), S.Widgets.capacity(), Capacity, S.InputControls.capacity() });
	}

	TPumpRegistration::TPumpRegistration(TNativeSession& S, TWinControl& Control)
		: Data(std::make_unique<TData>(S, TData::TKind::Input))
	{
		Data->Input = TComponentRef<TWinControl>(Control);
		const auto Capacity = Data->Prepare(S.InputControls, Data->Inputs);
		Data->PrepareBanks({ S.Forms.capacity(), S.Widgets.capacity(), S.NativeOwners.capacity(), Capacity });
	}

	TPumpRegistration::~TPumpRegistration() noexcept = default;

	void TPumpRegistration::Commit() noexcept
	{
		auto& S = Data->Session;
		if (S.PumpRevision != Data->Revision)
			FatalNativeCleanup();
		switch (Data->Kind)
		{
			case TData::TKind::Input:
				if (Data->Grow)
					S.InputControls.swap(Data->Inputs);
				S.InputControls.push_back(Data->Input);
				break;
			case TData::TKind::Form:
				if (Data->Grow)
					S.Forms.swap(Data->Forms);
				S.Forms.push_back(Data->Form);
				break;
			case TData::TKind::Widget:
			{
				const auto Widget = Data->Widget.lock();
				Widget->RegistrationOrder = S.PumpRevision;
				if (Widget->ButtonSource)
					S.SingleCommandViews.emplace_back(Widget);
				if (Data->Grow)
					S.Widgets.swap(Data->Widgets);
				S.Widgets.push_back(Widget);
				break;
			}
			case TData::TKind::Bar:
				Data->Bar.lock()->RegistrationOrder = S.PumpRevision;
				if (Data->Grow)
					S.NativeOwners.swap(Data->Bars);
				S.NativeOwners.push_back(Data->Bar);
				break;
		}
		for (auto& Replacement : Data->Replacements)
			Replacement.Frame->Data->Ready.swap(Replacement.Generation);
		AdvancePumpRevision(S);
	}

	void UnregisterPumpControl(TNativeSession& S, TComponentId Id, const TWidgetState* Widget, const TNativeControlOwner* Bar) noexcept
	{
		if (Widget && Widget->ButtonSource)
			std::erase_if(S.SingleCommandViews,
				[&](const auto& Weak)
				{
					const auto Owner = Weak.lock();
					return !Owner || Owner.get() == Widget;
				});
		const auto Forms = std::erase_if(S.Forms,
			[&](const auto& Weak)
			{
				auto P = Weak.lock();
				return !P || P->Self.GetIdentity() == Id;
			});
		const auto Widgets = std::erase_if(S.Widgets,
			[&](const auto& Weak)
			{
				auto P = Weak.lock();
				return !P || P.get() == Widget;
			});
		const auto Bars = std::erase_if(S.NativeOwners,
			[&](const auto& Weak)
			{
				auto P = Weak.lock();
				return !P || P.get() == Bar;
			});
		const auto Inputs = std::erase_if(S.InputControls,
			[&](const auto& Weak)
			{
				return !Weak || Weak.GetIdentity() == Id;
			});
		if (Forms || Widgets || Bars || Inputs)
			AdvancePumpRevision(S);
	}
}
