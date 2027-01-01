#pragma once
#include <dcl/api.hpp>

#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <typeinfo>
#include <utility>
#include <vector>

namespace Dcl
{

	class TComponent;
	class TClassDescriptor;
	class TClassIdentity;
	class TFormComponentSet;
	class TAccessiblePeer;
	struct TAccessibleChange;
	class TUiContext;
	class TConstructionContext;
	class TDispatchScope;
	class TEventBase;
	class TDeferredFailureEvent;

	namespace Detail
	{
		struct TModuleLinks;
		template<class T>
		class TPropertyReceiver;
	}

	namespace Detail
	{
		class TComponentReadinessObserver;
		struct TAuthoredAccessibility;
		struct TAccessibilityAccess;
		struct TNativeSession;
		void EnsureOle(TUiContext&);
		class TAccessibleBinding;
		class TAccessibleDisconnectionBackend;
		class TAccessiblePublicationBatch;
		class TFormCaptureScope;
		struct TFormPublication;
		struct TLoadedService;
		struct TScreenTipProvider;
		struct TDropTracking;
		struct TDockProjection;
		struct TStrokeInput;
		struct TDesignConstruction;
		class TModalRetirementFrame;
		struct TPreparedEditAccess;
		struct TComponentAccess;
		struct TImageAccess;
		struct TImageSourceChange;
		struct TPreparedImageClient;
	}
	template<class T>
	class THandlerTable;

	using TComponentId = std::uint64_t;

	struct TComponentDeleter
	{
		DCL_API void operator()(TComponent* Component) const noexcept;
	};

	template<class T>
	using TComponentPtr = std::unique_ptr<T, TComponentDeleter>;

	namespace Detail
	{
		DCL_API TComponentPtr<TComponent> CheckFactoryResult(TComponentPtr<TComponent>, const TClassIdentity&, const TConstructionContext&);
	}

	template<class T, class... Args>
	TComponentPtr<T> MakeComponent(const TConstructionContext& Context, Args&&... Arguments);

	template<class T>
	class TComponentRef;

	namespace Detail
	{
		struct TUiDispatcherState;
	}

	class TUiDispatcher
	{
	public:
		DCL_API bool Queue(std::function<void()> Work) const;
		DCL_API bool Queue(TComponentRef<TComponent> Owner, std::function<void()> Work) const;

	private:
		friend class TUiContext;

		explicit TUiDispatcher(std::shared_ptr<Detail::TUiDispatcherState> State) noexcept
			: State_(std::move(State))
		{
		}

		std::shared_ptr<Detail::TUiDispatcherState> State_;
	};

	class TUiContext
	{
	public:
		DCL_API TUiContext();
		DCL_API ~TUiContext() noexcept;
		TUiContext(const TUiContext&) = delete;
		TUiContext& operator=(const TUiContext&) = delete;
		TUiContext(TUiContext&&) = delete;
		TUiContext& operator=(TUiContext&&) = delete;

		DCL_API void CheckThread() const;
		DCL_API bool IsCurrentThread() const noexcept;
		DCL_API TUiDispatcher GetDispatcher();

	private:
		friend class TComponent;
		friend class Detail::TComponentReadinessObserver;
		friend struct TComponentDeleter;
		friend class TDispatchScope;
		friend class Detail::TFormCaptureScope;
		friend struct Detail::TScreenTipProvider;
		friend struct Detail::TDockProjection;
		friend struct Detail::TDropTracking;
		friend struct Detail::TStrokeInput;
		friend struct Detail::TAccessibilityAccess;
		friend class TApplication;
		friend struct Detail::TModuleLinks;
		std::vector<TComponentRef<TComponent>> DataModules_;
		friend struct Detail::TNativeSession;
		friend void Detail::EnsureOle(TUiContext&);
		friend class TAccessiblePeer;
		friend class Detail::TAccessiblePublicationBatch;
		friend class Detail::TModalRetirementFrame;
		DCL_API TComponentId RegisterComponent();
		DCL_API void UnregisterComponent() noexcept;
		DCL_API void EnterDispatch();
		DCL_API void LeaveDispatch() noexcept;
		DCL_API void Retire(TComponent* Component) noexcept;
		DCL_API void DrainRetired() noexcept;
		void DrainRetiredQueue(TComponent*& Head, TComponent*& Tail) noexcept;
		static TComponentId OldestOwnedIdentity(const TComponent&) noexcept;
		static void AppendRetired(TComponent*& Head, TComponent*& Tail, TComponent* First, TComponent* Last) noexcept;

		std::shared_ptr<Detail::TUiDispatcherState> Dispatcher_;
		void (*SyncDropHost_)(TComponent&, bool) = nullptr;
		void (*BeforeDragDisposal_)(TComponent&) noexcept = nullptr;
		void (*ReleaseOle_)() noexcept = nullptr;
		const std::thread::id Thread_;
		TComponentId NextId_ = 1;
		std::uint64_t NextAccessiblePartId_ = 1;
		Detail::TAccessiblePublicationBatch* AccessibleBatch_ = nullptr;
		Detail::TAccessibleDisconnectionBackend* AccessibleDisconnection_ = nullptr;
		const Detail::TStrokeInput* StrokeInput_ = nullptr;
		const Detail::TDockProjection* DockProjection_ = nullptr;
		const Detail::TScreenTipProvider* ScreenTips_ = nullptr;
		Detail::TComponentReadinessObserver* ReadinessObserver_ = nullptr;
		std::size_t LiveCount_ = 0;
		std::size_t DispatchDepth_ = 0;
		TComponent* RetiredHead_ = nullptr;
		TComponent* RetiredTail_ = nullptr;
		Detail::TModalRetirementFrame* ModalRetirements_ = nullptr;
		bool Draining_ = false;
		bool CaptureActive_ = false;
		bool StopOnException_ = false;
	};

	class TDispatchScope
	{
	public:
		DCL_API explicit TDispatchScope(TUiContext& Context);
		DCL_API ~TDispatchScope() noexcept;
		TDispatchScope(const TDispatchScope&) = delete;
		TDispatchScope& operator=(const TDispatchScope&) = delete;
		TDispatchScope(TDispatchScope&&) = delete;
		TDispatchScope& operator=(TDispatchScope&&) = delete;

	private:
		TUiContext& Context_;
	};

	enum class TCreationMode
	{
		Runtime,
		Design
	};

	class TConstructionMode
	{
	public:
		constexpr TConstructionMode() noexcept = default;

		static constexpr TConstructionMode Runtime() noexcept
		{
			return {};
		}

		DCL_API static TConstructionMode Design() noexcept;

		constexpr TCreationMode GetCreationMode() const noexcept
		{
			return Projection_ ? TCreationMode::Design : TCreationMode::Runtime;
		}

	private:
		friend struct Detail::TDesignConstruction;
		const Detail::TDesignConstruction* Projection_ = nullptr;
	};

	enum class TLoadState
	{
		Pending,
		Committed,
		Aborted
	};

	namespace Detail
	{
		struct TFormPublicationEntry
		{
			TComponentId Identity;
			const TFormPublication* Participant;
		};

		struct TLoadDomain
		{
			TLoadState State = TLoadState::Pending;
			std::size_t ConstructionDepth = 0;
			std::vector<TFormPublicationEntry> Publications;
			std::vector<const TLoadedService*> LoadedServices;
			const TComponent* LinkSource = nullptr;
			const TComponent* LinkTarget = nullptr;
		};
		class TConstructionScope;
	}

	class TConstructionContext
	{
	public:
		DCL_API explicit TConstructionContext(
			TUiContext& Context, TConstructionMode Mode = {}, std::shared_ptr<const TFormComponentSet> Metadata = {});
		DCL_API TUiContext& GetUiContext() const noexcept;

		const std::shared_ptr<const TFormComponentSet>& GetMetadata() const noexcept
		{
			return Metadata_;
		}

		DCL_API TCreationMode GetMode() const noexcept;
		DCL_API bool Matches(const TConstructionContext& Other) const;

	private:
		friend class TComponent;
		friend class TLoadCoordinator;
		friend struct Detail::TModuleLinks;
		friend class TClassRegistry;
		friend class Detail::TConstructionScope;
		friend struct Detail::TFormPublication;
		friend struct Detail::TLoadedService;
		DCL_API TConstructionContext(TUiContext& Context, TConstructionMode Mode, std::shared_ptr<Detail::TLoadDomain> Domain,
			std::shared_ptr<const TFormComponentSet> Metadata);
		TUiContext* const Context_;
		friend struct Detail::TDesignConstruction;
		const TConstructionMode Mode_;
		const std::shared_ptr<Detail::TLoadDomain> Domain_;
		const std::shared_ptr<const TFormComponentSet> Metadata_;
	};

	class TLoadCoordinator
	{
	public:
		DCL_API explicit TLoadCoordinator(TUiContext& Context, TConstructionMode Mode = {}, std::shared_ptr<const TFormComponentSet> Metadata = {});
		DCL_API ~TLoadCoordinator() noexcept;
		TLoadCoordinator(const TLoadCoordinator&) = delete;
		TLoadCoordinator& operator=(const TLoadCoordinator&) = delete;
		TLoadCoordinator(TLoadCoordinator&&) = delete;
		TLoadCoordinator& operator=(TLoadCoordinator&&) = delete;
		DCL_API TConstructionContext GetConstructionContext() const;
		DCL_API TLoadState GetState() const;
		DCL_API void Commit();
		DCL_API void Abort();

	private:
		const TConstructionContext Context_;
	};

	namespace Detail
	{
		class TConstructionScope
		{
		public:
			DCL_API explicit TConstructionScope(const TConstructionContext& Context);
			DCL_API ~TConstructionScope() noexcept;
			TConstructionScope(const TConstructionScope&) = delete;
			TConstructionScope& operator=(const TConstructionScope&) = delete;

		private:
			const TConstructionContext Context_;
		};
	}

	class TConstructionKey
	{
	public:
		TConstructionKey(const TConstructionKey&) = default;

		const TClassIdentity& GetClassIdentity() const
		{
			return Class_();
		}

	private:
		template<class T, class... Args>
		friend TComponentPtr<T> MakeComponent(const TConstructionContext&, Args&&...);
		friend class TComponent;
		using TClassProvider = const TClassIdentity& (*)();

		TConstructionKey(const TConstructionContext& Context, TClassProvider Class, const std::type_info& CppType)
			: Class_(Class)
			, CppType_(CppType)
			, Context_(Context)
		{
		}

		const TClassProvider Class_;
		const std::type_info& CppType_;
		const TConstructionContext Context_;
	};

	namespace Detail
	{

		struct THandlerBindings;

		struct TLifetimeState
		{
			TComponent* Target = nullptr;
			TUiContext* Context = nullptr;
			bool Constructed = false;
		};

	} // namespace Detail

	class TComponent
	{
	public:
		TComponent(const TComponent&) = delete;
		TComponent& operator=(const TComponent&) = delete;
		TComponent(TComponent&&) = delete;
		TComponent& operator=(TComponent&&) = delete;

		DCL_API TUiContext& GetContext() const noexcept;
		DCL_API TConstructionContext GetConstructionContext() const;
		DCL_API TCreationMode GetMode() const;
		DCL_API bool IsLoading() const;
		DCL_API bool IsConstructionComplete() const;
		DCL_API bool IsApplicationReady() const;
		DCL_API void CheckRelationship(const TComponent& Target) const;
		DCL_API TComponentId GetIdentity() const noexcept;
		DCL_API std::string_view GetName() const;
		DCL_API void SetName(std::string_view Value);
		DCL_API static void ValidateName(std::string_view Value);
		DCL_API TComponent* GetOwner() const;
		DCL_API std::size_t GetComponentCount() const;
		DCL_API TComponent& GetComponent(std::size_t Index) const;
		DCL_API TComponent* FindComponent(std::string_view Name) const;

		__declspec(property(get = GetName, put = SetName)) std::string_view Name;
		__declspec(property(get = GetOwner)) TComponent* Owner;

		template<class T, class... Args>
		T& Create(Args&&... Arguments);

		template<class T>
		T& Adopt(TComponentPtr<T>&& Pending);

		DCL_API TComponentPtr<TComponent> Extract(TComponent& Component);
		DCL_API void Erase(TComponent& Component);

		using TIdentityClass = TComponent;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API virtual const TClassIdentity& GetClassIdentity() const;

	protected:
		DCL_API explicit TComponent(TConstructionKey Key);
		using TOwnerPredicate = bool (*)(const TComponent&);
		DCL_API TComponent(TConstructionKey Key, TOwnerPredicate OwnerPredicate);
		DCL_API virtual ~TComponent() noexcept;
		DCL_API void CheckMutable() const;
		DCL_API bool IsReady() const noexcept;
		DCL_API virtual void PrepareDisposal() noexcept;
		DCL_API virtual std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer();
		DCL_API void PublishAccessibilityChanges(std::span<const TAccessibleChange>);
		DCL_API virtual const Detail::TAuthoredAccessibility* GetAuthoredAccessibility() const;
		DCL_API virtual void PrepareOwnedComponentAdoption(TComponent& Component);
		DCL_API virtual void OwnedComponentAdded(TComponent& Component) noexcept;
		DCL_API virtual void PrepareOwnedComponentRemoval(TComponent& Component);
		DCL_API virtual void OwnedComponentRemoved(TComponent& Component) noexcept;
		DCL_API void EraseOwnedComponents(std::span<const TComponentRef<TComponent>> Components);
		DCL_API virtual void PrepareOwnedComponentsRemoval(std::span<const TComponentRef<TComponent>> Components);
		DCL_API virtual void OwnedComponentsRemoved(std::span<const TComponentRef<TComponent>> Components) noexcept;
		DCL_API virtual void ValidatePreparedOwnedComponentAdoption(const TComponent&) const;
		DCL_API virtual void ValidatePreparedOwnedComponentRemoval(const TComponent&) const;
		DCL_API virtual void ValidatePreparedOwnedComponentsRemoval(std::span<const TComponentRef<TComponent>>) const;

		struct TOwnershipChange
		{
			TComponent* Source;
			TComponent* Destination;
			std::span<const TComponentRef<TComponent>> Components;
			std::size_t Position;
		};

		class TPreparedOwnershipChange
		{
		public:
			virtual ~TPreparedOwnershipChange() = default;
			virtual bool IsCurrent() const = 0;
			virtual void Publish() noexcept = 0;
			virtual void Complete() = 0;
		};

		DCL_API virtual std::unique_ptr<TPreparedOwnershipChange> PrepareOwnershipChange(const TOwnershipChange&);
		DCL_API void MoveOwnedComponent(TComponent& Component, std::size_t Position);
		template<class T>
		T& AdoptOwnedComponentAt(TComponentPtr<T>&& Pending, std::size_t Position);

	private:
		friend struct Detail::TImageAccess;
		friend struct Detail::TAccessibilityAccess;
		DCL_API virtual std::shared_ptr<Detail::TPreparedImageClient> PrepareImageSourceChange(Detail::TImageSourceChange&);
		friend struct TComponentDeleter;
		friend class TUiContext;
		friend class TEventBase;
		friend class TDeferredFailureEvent;
		friend class TClassRegistry;
		friend class TPropertyDescriptor;
		friend class TPreparedPropertyValues;
		friend class TPreparedPropertyEdit;
		friend struct Detail::TPreparedEditAccess;
		friend struct Detail::TComponentAccess;
		template<class T>
		friend class TComponentRef;
		template<class T, class... Args>
		friend TComponentPtr<T> MakeComponent(const TConstructionContext&, Args&&...);

		void NotifyReadiness() noexcept;
		DCL_API void CompleteConstruction() noexcept;
		DCL_API std::unique_ptr<TPreparedOwnershipChange> PrepareAdoption(TComponent& Component, std::size_t Position);
		DCL_API void CommitAdoption(TComponentPtr<TComponent>&& Component, std::size_t Position) noexcept;
		DCL_API void InvalidateSubtree() noexcept;
		DCL_API void PrepareSubtree() noexcept;
		DCL_API void ValidateOwnershipDestination(const TComponent& Component) const;
		DCL_API void ValidateSiblingName(const TComponent& Component, std::string_view Name) const;
		DCL_API bool IsEventReady() const noexcept;

		friend struct Detail::TDesignConstruction;
		const TConstructionContext Construction_;
		const TConstructionKey::TClassProvider Class_;
		const std::type_info& CppType_;
		const TOwnerPredicate OwnerPredicate_;
		TUiContext& Context_;
		std::shared_ptr<Detail::TLifetimeState> Lifetime_;
		std::unique_ptr<TAccessiblePeer> AccessibilityPeer_;
		TComponentId Identity_;
		std::string Name_ = "";
		TComponent* Owner_ = nullptr;
		std::vector<TComponentPtr<TComponent>> Components_;
		std::uint64_t OwnershipGeneration_ = 0;
		bool Destroying_ = false;
		bool Prepared_ = false;
		TComponent* RetiredNext_ = nullptr;
	};

	template<class T>
	class TComponentRef
	{
	public:
		TComponentRef() noexcept = default;

		explicit TComponentRef(T& Component)
			: Lifetime_(static_cast<TComponent&>(Component).Lifetime_)
			, Identity_(static_cast<TComponent&>(Component).Identity_)
		{
			static_assert(std::derived_from<T, TComponent>);
			static_cast<TComponent&>(Component).Context_.CheckThread();
		}

		template<class U>
			requires std::derived_from<U, T>
		TComponentRef(const TComponentRef<U>& Other) noexcept
			: Lifetime_(Other.Lifetime_)
			, Identity_(Other.Identity_)
		{
		}

		T* Get() const
		{
			const auto State = Lifetime_.lock();
			if (!State)
			{
				return nullptr;
			}
			State->Context->CheckThread();
			if (!State->Target || !State->Constructed)
			{
				return nullptr;
			}
			return static_cast<T*>(State->Target);
		}

		TComponentId GetIdentity() const noexcept
		{
			return Identity_;
		}

		explicit operator bool() const
		{
			return Get() != nullptr;
		}

	private:
		friend class TEventBase;
		friend struct Detail::TUiDispatcherState;
		friend class TPreparedPropertyEdit;
		friend class TDeferredFailureEvent;
		friend struct Detail::THandlerBindings;
		template<class U>
		friend class TComponentRef;
		template<class U>
		friend class Detail::TPropertyReceiver;

		T* GetBindingTarget() const
		{
			const auto State = Lifetime_.lock();
			if (!State)
			{
				return nullptr;
			}
			State->Context->CheckThread();
			return static_cast<T*>(State->Target);
		}

		std::weak_ptr<Detail::TLifetimeState> Lifetime_;
		TComponentId Identity_ = 0;
	};

	template<class T, class... Args>
	TComponentPtr<T> MakeComponent(const TConstructionContext& Context, Args&&... Arguments)
	{
		static_assert(std::derived_from<T, TComponent>);
		Detail::TConstructionScope Construction(Context);
		TComponentPtr<T> Result(new T(TConstructionKey(Context, &T::StaticIdentity, typeid(T)), std::forward<Args>(Arguments)...));
		static_cast<TComponent&>(*Result).CompleteConstruction();
		return Result;
	}

	template<class T, class... Args>
	T& TComponent::Create(Args&&... Arguments)
	{
		CheckMutable();
		auto Pending = MakeComponent<T>(Construction_, std::forward<Args>(Arguments)...);
		return Adopt(std::move(Pending));
	}

	template<class T>
	T& TComponent::Adopt(TComponentPtr<T>&& Pending)
	{
		return AdoptOwnedComponentAt(std::move(Pending), GetComponentCount());
	}

	template<class T>
	T& TComponent::AdoptOwnedComponentAt(TComponentPtr<T>&& Pending, std::size_t Position)
	{
		static_assert(std::derived_from<T, TComponent>);
		TDispatchScope Scope(Context_);
		CheckMutable();
		if (!Pending)
		{
			throw std::invalid_argument("Adopt requires an owning pointer.");
		}
		T& Result = *Pending;
		// Validation and reserve precede the derived-to-base owning-pointer move.
		auto Change = PrepareAdoption(Result, Position);
		const TComponentRef<TComponent> Child(Result);
		TComponentPtr<TComponent> Erased(std::move(Pending));
		CommitAdoption(std::move(Erased), Position);
		if (Change)
		{
			Change->Publish();
			Change->Complete();
		}
		if (!Child || Child.Get()->GetOwner() != this)
			throw std::logic_error("Adoption completion was superseded.");
		return Result;
	}

} // namespace Dcl
