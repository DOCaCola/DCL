#include <dcl/events.hpp>

namespace Dcl
{
	struct TEventSignature::TStorage
	{
		std::string Identity;
		std::vector<TEventCppParameter> Parameters;
	};

	TEventSignature::TEventSignature(std::string_view Identity, std::initializer_list<Detail::TEventParameter> Parameters)
	{
		if (Identity.empty())
			throw std::invalid_argument("An event signature requires a C++ type identity.");
		auto Storage = std::make_shared<TStorage>();
		Storage->Identity = Identity;
		Storage->Parameters.reserve(Parameters.size());
		for (const auto& Parameter : Parameters)
		{
			auto& P = Storage->Parameters.emplace_back();
			if (Parameter.Constant)
				P.Type = "const ";
			P.Type += Parameter.Name;
			if (Parameter.Reference)
				P.Type += '&';
			P.Header = Parameter.Header;
		}
		Storage_ = std::move(Storage);
	}

	std::string_view TEventSignature::GetIdentity() const noexcept
	{
		return Storage_->Identity;
	}

	std::span<const TEventCppParameter> TEventSignature::GetParameters() const noexcept
	{
		return Storage_->Parameters;
	}

	bool TEventSignature::operator==(const TEventSignature& Other) const noexcept
	{
		return Storage_->Identity == Other.Storage_->Identity;
	}

	Detail::TEventBinding::TEventBinding(
		TComponentRef<TComponent> Target, TEventSignature Type, TInvoke Code, void* Data, TEventBindingKind BindingKind, std::string_view Name)
		: Receiver(Target)
		, Signature(std::move(Type))
		, Kind(BindingKind)
		, Symbol(Name)
		, Code_(Code)
		, Data_(Data)
	{
	}

	Detail::TEventBinding::~TEventBinding()
	{
		if (Destroy_)
			Destroy_(Data_);
	}

	TComponent* Detail::THandlerBindings::Prepare(std::string_view Symbol, const TEventSignature& Signature) const
	{
		Context.CheckThread();
		if (Symbol.empty())
			throw std::invalid_argument("A named handler requires a nonempty symbol.");
		for (const auto& Entry : Entries)
			if (Entry->Symbol == Symbol && Entry->Signature == Signature)
				throw std::invalid_argument("Duplicate named handler symbol and signature.");
		auto* Target = Receiver.GetBindingTarget();
		if (!Target)
			throw std::logic_error("Cannot register a handler for a disposed receiver.");
		return Target;
	}

	void Detail::THandlerBindings::Add(std::string_view Symbol, const TEventSignature& Signature, TEventBinding::TInvoke Code, void* Data)
	{
		auto Prepared = std::make_shared<TEventBinding>(Receiver, Signature, Code, Data, TEventBindingKind::Named, Symbol);
		if (!Prepared->Receiver.GetBindingTarget())
			throw std::logic_error("Handler receiver was disposed during registration.");
		Entries.push_back(std::move(Prepared));
	}

	void TEventBase::BindHandler(TComponent& Receiver, const TEventSignature& Signature, Detail::TEventBinding::TInvoke Code, void* Data,
		Detail::TEventBinding::TCapture Capture)
	{
		TDispatchScope Mutation(Context());
		const auto Source = SourceReference();
		const auto Target = PrepareReceiver(Receiver);
		if (!Code)
			throw std::invalid_argument("An event binding requires a callable.");
		auto Prepared = std::make_shared<Detail::TEventBinding>(Target, Signature, Code, Data, TEventBindingKind::Runtime, std::string_view{});
		if (Capture)
			Capture(*Prepared, Data);
		CommitBinding(Source, std::move(Prepared));
	}

	void TEventBase::BindSymbol(const Detail::THandlerBindings& Table, std::string_view Symbol)
	{
		TDispatchScope Mutation(Context());
		const auto Source = SourceReference();
		Table.Context.CheckThread();
		for (const auto& Entry : Table.Entries)
		{
			if (Entry->Symbol != Symbol || !(Entry->Signature == GetSignature()))
				continue;
			auto Prepared = Entry;
			auto* Receiver = Prepared->Receiver.GetBindingTarget();
			if (!Receiver)
				throw std::logic_error("Cannot bind a disposed receiver.");
			PrepareReceiver(*Receiver);
			CommitBinding(Source, std::move(Prepared));
			return;
		}
		throw std::invalid_argument("Unknown named handler symbol or incompatible event signature.");
	}

	struct TEventBase::TStorage
	{
		TUiContext& Context;
		const TSourceValidator Validator;
		TBindingChanging Changing;
		void (*Changed)(TComponent&);
		TComponentRef<TComponent> Source;
		TEventSignature Signature;
		std::shared_ptr<const Detail::TEventBinding> Binding;
	};

	TEventBase::TEventBase(TComponent& Source, TEventSignature Signature, TSourceValidator Validator)
		: Storage_(std::make_unique<TStorage>(
			  TStorage{ Source.GetContext(), Validator, nullptr, nullptr, TComponentRef<TComponent>(Source), std::move(Signature), {} }))
	{
		Context().CheckThread();
	}

	TEventBase::~TEventBase() = default;

	void TEventBase::SetBindingChanged(void (*Callback)(TComponent&))
	{
		Storage_->Changed = Callback;
	}

	void TEventBase::SetBindingChanging(TBindingChanging Changing)
	{
		Storage_->Changing = Changing;
	}

	TUiContext& TEventBase::Context() const noexcept
	{
		return Storage_->Context;
	}

	TComponentRef<TComponent> TEventBase::SourceReference() const
	{
		return Storage_->Source;
	}

	const TEventSignature& TEventBase::GetSignature() const noexcept
	{
		return Storage_->Signature;
	}

	void TEventBase::CheckSourceMutable() const
	{
		Context().CheckThread();
		auto* Source = Storage_->Source.GetBindingTarget();
		if (!Source)
			throw std::logic_error("A disposed event source cannot be mutated.");
		Source->CheckMutable();
	}

	TComponentRef<TComponent> TEventBase::PrepareReceiver(TComponent& Receiver) const
	{
		CheckSourceMutable();
		Storage_->Source.GetBindingTarget()->CheckRelationship(Receiver);
		return TComponentRef<TComponent>(Receiver);
	}

	void TEventBase::CommitBinding(const TComponentRef<TComponent>& SourceTarget, std::shared_ptr<const Detail::TEventBinding> Prepared)
	{
		// Callable preparation may reenter; use the captured identities afterwards.
		auto* Source = SourceTarget.GetBindingTarget();
		auto* Receiver = Prepared->Receiver.GetBindingTarget();
		if (!Source || !Receiver)
			throw std::logic_error("Event source or receiver was disposed during binding preparation.");
		Source->CheckRelationship(*Receiver);
		if (!(Storage_->Signature == Prepared->Signature))
			throw std::invalid_argument("Incompatible event binding signature.");
		if (Storage_->Validator)
			Storage_->Validator(*Source);
		if (Storage_->Changing)
			Storage_->Changing(*Source, Receiver);
		auto Previous = std::exchange(Storage_->Binding, std::move(Prepared));
		if (Storage_->Changed)
			Storage_->Changed(*Source);
		// Destruction of Previous can dispose this event; do not access it again.
	}

	void TEventBase::Clear()
	{
		TDispatchScope Mutation(Context());
		CheckSourceMutable();
		if (Storage_->Changing)
			Storage_->Changing(*Storage_->Source.GetBindingTarget(), nullptr);
		auto Previous = std::exchange(Storage_->Binding, std::shared_ptr<const Detail::TEventBinding>{});
		if (Previous && Storage_->Changed)
			Storage_->Changed(*Storage_->Source.GetBindingTarget());
	}

	void TEventBase::Dispatch(void* Frame)
	{
		TDispatchScope Scope(Context());
		auto* Source = Storage_->Source.Get();
		if (!Source || !Source->IsEventReady())
			return;
		const auto Snapshot = Storage_->Binding;
		if (!Snapshot)
			return;
		auto* Receiver = Snapshot->Receiver.Get();
		if (!Receiver || !Receiver->IsEventReady())
			return;
		Snapshot->Invoke(*Source, Frame);
		// Snapshot is released before Scope drains; no event access after invocation.
	}

	TEventBindingKind TEventBase::GetBindingKind() const
	{
		Context().CheckThread();
		return Storage_->Binding ? Storage_->Binding->Kind : TEventBindingKind::Empty;
	}

	std::string_view TEventBase::GetSymbol() const
	{
		Context().CheckThread();
		return Storage_->Binding ? std::string_view(Storage_->Binding->Symbol) : std::string_view{};
	}

	TComponentRef<TComponent> TEventBase::GetReceiver() const
	{
		Context().CheckThread();
		return Storage_->Binding ? Storage_->Binding->Receiver : TComponentRef<TComponent>{};
	}
}
