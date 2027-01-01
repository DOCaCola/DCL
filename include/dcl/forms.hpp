#pragma once
#include <dcl/api.hpp>
#include <dcl/form_components.hpp>
#include <dcl/persistence.hpp>
#include <dcl/windows.hpp>
#include <typeinfo>

namespace Dcl
{
	namespace Detail
	{
		struct TLoadedFormStorage;
		class TFormGraphLoader;
		class TCompiledFormLoader;
		class TFormGraphCapture;
		struct TCapturedFormStorage;
		DCL_API TComponent* FindFormComponent(const TComponent&, std::string_view);
		[[noreturn]] DCL_API void IncompatibleFormComponent(std::string_view);

		template<class T>
		TComponentRef<T> DocumentReference(TComponentRef<TComponent> Reference)
		{
			auto* Typed = TComponentAccess::As<T>(Reference.Get());
			if (!Typed)
				throw std::invalid_argument("Document ID has an incompatible component type.");
			return TComponentRef<T>(*Typed);
		}
	}

	// Resolve a component from its owner through a dot-separated ownership path.
	template<class T>
		requires std::derived_from<T, TComponent>
	TComponentRef<T> GetFormComponent(const TComponent& Owner, std::string_view Path)
	{
		auto* Typed = Detail::TComponentAccess::As<T>(Detail::FindFormComponent(Owner, Path));
		if (!Typed)
			Detail::IncompatibleFormComponent(Path);
		return TComponentRef<T>(*Typed);
	}

	struct TFormLocalId
	{
		const char* Local;
		const char* Instance;
	};

	class TFormLookup
	{
	public:
		TFormLookup(const TFormLookup&) = delete;
		TFormLookup& operator=(const TFormLookup&) = delete;
		DCL_API TComponentRef<TComponent> GetReference(std::string_view Id) const;

		template<class T>
			requires std::derived_from<T, TComponent>
		TComponentRef<T> GetReference(std::string_view Id) const
		{
			return Detail::DocumentReference<T>(GetReference(Id));
		}

		template<class T>
			requires std::derived_from<T, TComponent>
		T& Get(std::string_view Id) const
		{
			return *GetReference<T>(Id).Get();
		}

	private:
		friend class Detail::TFormGraphLoader;
		friend class Detail::TCompiledFormLoader;
		friend class TLoadedForm;

		explicit TFormLookup(const Detail::TLoadedFormStorage& Storage, const TFrameInstance* Scope = nullptr)
			: Storage_(Storage)
			, Scope_(Scope)
		{
		}

		TFormLookup(const Detail::TLoadedFormStorage& Storage, std::span<const TFormLocalId> LocalIds)
			: Scope_(nullptr)
			, Storage_(Storage)
			, LocalIds_(LocalIds)
		{
		}

		const TFrameInstance* Scope_;
		const Detail::TLoadedFormStorage& Storage_;
		std::span<const TFormLocalId> LocalIds_;
	};

	class TDataModule : public TComponent
	{
	public:
		using TIdentityClass = TDataModule;
		DCL_API explicit TDataModule(TConstructionKey Key);
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	private:
		friend struct Detail::TModuleLinks;
		std::vector<std::string> Dependencies_;
	};

	class TFormRuntimeAdapter
	{
	public:
		virtual ~TFormRuntimeAdapter() noexcept = default;
		virtual TComponentPtr<TComponent> CreateRoot(const TConstructionContext& Context) const = 0;
		virtual std::unique_ptr<TFormHandlerResolver> CreateHandlers(TComponent& Root) const = 0;
		virtual void BindFields(TComponent& Root, const TFormLookup& Lookup) const = 0;
	};

	template<class T>
		requires(std::derived_from<T, TForm> || std::derived_from<T, TFrame> || std::derived_from<T, TDataModule>)
	class TTypedFormRuntimeAdapter final : public TFormRuntimeAdapter
	{
	public:
		using TFactory = TComponentPtr<T> (*)(const TConstructionContext&);
		using TRegister = void (*)(T&, THandlerTable<T>&);
		using TBindFields = void (*)(T&, const TFormLookup&);

		explicit TTypedFormRuntimeAdapter(TRegister Register = nullptr, TBindFields Fields = nullptr, TFactory Factory = &MakeRoot)
			: Factory_(Factory)
			, Register_(Register)
			, Fields_(Fields)
		{
			if (!Factory_)
			{
				throw std::invalid_argument("Behavior adapter requires a root factory.");
			}
		}

		TComponentPtr<TComponent> CreateRoot(const TConstructionContext& Context) const override
		{
			return Factory_(Context);
		}

		std::unique_ptr<TFormHandlerResolver> CreateHandlers(TComponent& Root) const override
		{
			auto& Receiver = Detail::DescriptorReceiver<T>(Root);
			auto Resolver = std::make_unique<TTypedFormHandlerResolver<T>>(Receiver);
			if (Register_)
			{
				Register_(Receiver, Resolver->GetTable());
			}
			return Resolver;
		}

		void BindFields(TComponent& Root, const TFormLookup& Lookup) const override
		{
			auto& Receiver = Detail::DescriptorReceiver<T>(Root);
			if (Fields_)
			{
				Fields_(Receiver, Lookup);
			}
		}

	private:
		static TComponentPtr<T> MakeRoot(const TConstructionContext& Context)
		{
			return MakeComponent<T>(Context);
		}

		const TFactory Factory_;
		const TRegister Register_;
		const TBindFields Fields_;
	};

	struct TFormLoadOptions
	{
		TConstructionMode Mode;
		const TFormRuntimeAdapter* RuntimeAdapter = nullptr;
		// Receives the definition path relative to the outer document.
		std::function<const TFormRuntimeAdapter*(const std::filesystem::path&)> FrameAdapter;
		TFormLimits Limits;
		std::shared_ptr<const TFormComponentSet> Components;
		// Only design-mode loads resolve references against these preview modules.
		std::span<const TComponentRef<TDataModule>> DesignModules{};
	};
	enum class TFormLoadPhase
	{
		Construction,
		Composition,
		Values,
		References,
		Parent,
		ZOrder,
		Binding,
		Fields,
		Verification,
		Publication
	};

	struct TFormLoadDiagnostic
	{
		TFormLoadPhase Phase;
		std::string Path, ComponentId;
		std::string Message;
		std::exception_ptr Cause;

		TFormLoadDiagnostic(TFormLoadPhase Phase, std::string_view Path, std::string_view Id, std::exception_ptr Cause)
			: Phase(Phase)
			, Path(Path)
			, ComponentId(Id)
			, Cause(Cause)
		{
		}

		TFormLoadDiagnostic(const TFormLoadDiagnostic&) = default;
	};

	class TFormLoadError : public std::exception
	{
	public:
		DCL_API explicit TFormLoadError(const TFormLoadDiagnostic& Diagnostic);
		DCL_API const TFormLoadDiagnostic& GetDiagnostic() const noexcept;
		DCL_API const char* what() const noexcept override;

	private:
		std::shared_ptr<const TFormLoadDiagnostic> Diagnostic_;
	};

	class TLoadedForm
	{
	public:
		DCL_API TLoadedForm() noexcept;
		DCL_API ~TLoadedForm();
		TLoadedForm(const TLoadedForm&) = delete;
		TLoadedForm& operator=(const TLoadedForm&) = delete;
		DCL_API TLoadedForm(TLoadedForm&&) noexcept;
		DCL_API TLoadedForm& operator=(TLoadedForm&&) noexcept;
		DCL_API explicit operator bool() const noexcept;
		DCL_API TForm& GetRoot() const;
		DCL_API TFrame& GetFrameRoot() const;
		DCL_API TDataModule& GetModuleRoot() const;
		DCL_API const TFormDocument& GetSource() const;
		DCL_API TComponentRef<TComponent> GetReference(std::string_view Id) const;

		template<class T>
			requires std::derived_from<T, TComponent>
		TComponentRef<T> GetReference(std::string_view Id) const
		{
			return Detail::DocumentReference<T>(GetReference(Id));
		}

	private:
		friend class Detail::TFormGraphLoader;
		friend class Detail::TCompiledFormLoader;
		friend class Detail::TFormGraphCapture;
		DCL_API explicit TLoadedForm(std::unique_ptr<Detail::TLoadedFormStorage> Storage) noexcept;
		std::unique_ptr<Detail::TLoadedFormStorage> Storage_;
	};

	DCL_API TLoadedForm LoadForm(TUiContext& Context, const TFormDocument& Document, const TFormLoadOptions& Options);
	DCL_API TLoadedForm LoadForm(TUiContext& Context, std::string_view Utf8, const TFormLoadOptions& Options);
	DCL_API TLoadedForm LoadForm(TUiContext& Context, const TEmbeddedForm& Source, const TFormLoadOptions& Options);
	DCL_API TLoadedForm LoadForm(TUiContext& Context, const TEmbeddedForm& Source);
	DCL_API TLoadedForm LoadForm(TUiContext& Context, const TFormDocument& Document);
	DCL_API TLoadedForm LoadForm(TUiContext& Context, std::string_view Utf8);

	struct TFormCaptureOptions
	{
		TFormLimits Limits;
		std::shared_ptr<const TFormComponentSet> Components;
	};
	enum class TFormCaptureCode
	{
		InvalidState,
		UnsupportedClass,
		InvalidRelationship,
		InvalidBinding,
		Disposed,
		RecursiveCapture,
		RetirementDraining,
		IdExhausted,
		DescriptorFailure
	};
	enum class TFormCapturePhase
	{
		Seed,
		Membership,
		Descriptor,
		Identity,
		Values,
		Relationships,
		Events,
		Validation
	};

	struct TFormCaptureDiagnostic
	{
		TFormCaptureCode Code;
		TFormCapturePhase Phase;
		std::string Path, ComponentId;
		std::exception_ptr Cause;

		TFormCaptureDiagnostic(TFormCaptureCode Code, TFormCapturePhase Phase, std::string_view Path, std::string_view Id, std::exception_ptr Cause)
			: Code(Code)
			, Phase(Phase)
			, Path(Path)
			, ComponentId(Id)
			, Cause(Cause)
		{
		}

		TFormCaptureDiagnostic(const TFormCaptureDiagnostic&) = default;
	};

	class TFormCaptureError : public std::exception
	{
	public:
		DCL_API explicit TFormCaptureError(const TFormCaptureDiagnostic& Diagnostic);
		DCL_API const TFormCaptureDiagnostic& GetDiagnostic() const noexcept;
		DCL_API const char* what() const noexcept override;

	private:
		std::shared_ptr<const TFormCaptureDiagnostic> Diagnostic_;
	};

	class TCapturedForm
	{
	public:
		DCL_API TCapturedForm() noexcept;
		DCL_API ~TCapturedForm();
		DCL_API TCapturedForm(TCapturedForm&&) noexcept;
		DCL_API TCapturedForm& operator=(TCapturedForm&&) noexcept;
		TCapturedForm(const TCapturedForm&) = delete;
		TCapturedForm& operator=(const TCapturedForm&) = delete;
		DCL_API explicit operator bool() const noexcept;
		DCL_API const TFormDocument& GetDocument() const;
		DCL_API TComponentRef<TComponent> GetReference(std::string_view Id) const;

		template<class T>
			requires std::derived_from<T, TComponent>
		TComponentRef<T> GetReference(std::string_view Id) const
		{
			return Detail::DocumentReference<T>(GetReference(Id));
		}

	private:
		friend class Detail::TFormGraphCapture;
		DCL_API explicit TCapturedForm(std::unique_ptr<Detail::TCapturedFormStorage> Storage) noexcept;
		std::unique_ptr<Detail::TCapturedFormStorage> Storage_;
	};

	namespace Detail
	{
		DCL_API TCapturedForm CaptureTypedForm(TComponent& Root, const std::type_info& Type, const TFormCaptureOptions& Options);
		DCL_API TCapturedForm CaptureTypedFullForm(TComponent& Root, const std::type_info& Type);
	}

	DCL_API TCapturedForm CaptureForm(const TLoadedForm& Loaded, const TFormCaptureOptions& Options = {});
	DCL_API TCapturedForm CaptureForm(const TCapturedForm& Previous, const TFormCaptureOptions& Options = {});
	DCL_API TCapturedForm CaptureForm(TForm& Root, const TFormCaptureOptions& Options);
	DCL_API TCapturedForm CaptureForm(TForm& Root);
	DCL_API TCapturedForm CaptureForm(TFrame& Root, const TFormCaptureOptions& Options);
	DCL_API TCapturedForm CaptureForm(TFrame& Root);
	DCL_API TCapturedForm CaptureForm(TDataModule& Root);
	DCL_API TCapturedForm CaptureForm(TDataModule& Root, const TFormCaptureOptions& Options);

	template<class T>
		requires(std::derived_from<T, TForm> || std::derived_from<T, TFrame> || std::derived_from<T, TDataModule>)
	TCapturedForm CaptureForm(TComponent& Root, const TFormCaptureOptions& Options)
	{
		return Detail::CaptureTypedForm(Root, typeid(T), Options);
	}

	template<class T>
		requires(std::derived_from<T, TForm> || std::derived_from<T, TFrame> || std::derived_from<T, TDataModule>)
	TCapturedForm CaptureForm(TComponent& Root)
	{
		return Detail::CaptureTypedFullForm(Root, typeid(T));
	}
} // namespace Dcl
