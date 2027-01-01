#pragma once
#include <dcl/compiled_form_values.hpp>
#include <ranges>

namespace Dcl
{
	template<class T>
	class TCompiledFormTable : public std::ranges::view_interface<TCompiledFormTable<T>>
	{
	public:
		TCompiledFormTable() = default;

		constexpr TCompiledFormTable(std::span<const T> Values) noexcept
			: Begin_(Values.data())
			, End_(Values.data() + Values.size())
		{
		}

		template<std::size_t N>
		constexpr TCompiledFormTable(const T (&Values)[N]) noexcept
			: Begin_(Values)
			, End_(Values + N)
		{
		}

		constexpr const T* begin() const noexcept
		{
			return Begin_;
		}

		constexpr const T* end() const noexcept
		{
			return End_;
		}

	private:
		const T* Begin_;
		const T* End_;
	};

	// Generated tables have static lifetime. Indices address the owning preorder of the form.
	struct TCompiledFormNode
	{
		const char* Id;
		const char* Name;
		int Owner, Parent, VisualIndex, TabOrder;
		int DesignRoot, DesignWidth, DesignHeight;
	};

	enum class TCompiledLiteralKind
	{
		Constructed,
		Boolean,
		Integer,
		Narrow,
		Wide
	};

	struct TCompiledFormProperty
	{
		int Node;
		const char* Name;
		TCompiledLiteralKind Kind;

		union
		{
			std::int64_t Number;
			const char* Narrow;
			const wchar_t* Wide;
		};

		std::size_t Length;
	};

	static_assert(std::is_trivial_v<TCompiledFormProperty>);

	struct TCompiledFormReference
	{
		int Node;
		const char* Name;
		int Target;
	};

	struct TCompiledFormEvent
	{
		int Node;
		const char* Name;
		const char* Symbol;
		int Receiver;
	};

	struct TCompiledFormFrame
	{
		int Node;
		const wchar_t* Path;
		TCompiledFormTable<TFormLocalId> LocalIds;
	};

	class TCompiledFrameOrigins
	{
	public:
		virtual TFormDocument CaptureOrigins() const = 0;
	};

	struct TCompiledFormDefinition
	{
		TCompiledFormTable<TCompiledFormNode> Nodes;
		TCompiledFormTable<TCompiledFormProperty> Properties;
		TCompiledFormTable<TCompiledFormReference> References;
		TCompiledFormTable<TCompiledFormEvent> Events;
		TCompiledFormTable<TCompiledFormFrame> Frames;
		const TCompiledFrameOrigins* Origins;
	};

	static_assert(std::is_trivial_v<TCompiledFormNode> && std::is_trivial_v<TCompiledFormEvent> && std::is_trivial_v<TCompiledFormReference> &&
		std::is_trivial_v<TCompiledFormFrame> && std::is_trivial_v<TCompiledFormDefinition>);

	struct TModuleReference
	{
		std::size_t Node;
		std::string_view Property, Module, Path;
		const TClassIdentity* Required;
	};

	class TCompiledFormConstruction
	{
	public:
		TCompiledFormConstruction(const TCompiledFormConstruction&) = delete;
		TCompiledFormConstruction& operator=(const TCompiledFormConstruction&) = delete;
		DCL_API const TConstructionContext& Context() const noexcept;
		DCL_API const TFormRuntimeAdapter* NextRootAdapter() const noexcept;
		DCL_API TComponent& Component(int Index) const;
		DCL_API void Adopt(int Index);
		DCL_API void AttachParents();
		DCL_API void UseModules(std::initializer_list<std::string_view> Names, std::initializer_list<TModuleReference> References);
		DCL_API void BindModule(std::size_t Index, void (*Set)(TComponent&, TComponent&));

		template<class T>
		const T& Keep(std::size_t Index, T Value)
		{
			return std::get<T>(Expect(Index, std::move(Value)));
		}

		template<class T, TComponentFactory Factory = nullptr>
		T& Create()
		{
			if constexpr (Factory != nullptr)
			{
				Detail::TConstructionScope Scope(Context());
				return static_cast<T&>(Add(Factory(Context()), T::StaticIdentity(), typeid(T)));
			}
			else
				return static_cast<T&>(Add(MakeComponent<T>(Context()), T::StaticIdentity(), typeid(T)));
		}

		template<class T, TComponentFactory Factory = nullptr>
		T& CreateRoot()
		{
			if (const auto* Adapter = NextRootAdapter())
			{
				Detail::TConstructionScope Scope(Context());
				return Detail::TComponentAccess::Require<T>(Add(Adapter->CreateRoot(Context()), T::StaticIdentity(), typeid(T)));
			}
			return Create<T, Factory>();
		}

	private:
		friend class Detail::TCompiledFormLoader;
		DCL_API const TPropertyValue& Expect(std::size_t Index, TPropertyValue Value);
		DCL_API TComponent& Add(TComponentPtr<TComponent>, const TClassIdentity&, const std::type_info&);

		explicit TCompiledFormConstruction(Detail::TCompiledFormLoader& Loader)
			: Loader_(Loader)
		{
		}

		Detail::TCompiledFormLoader& Loader_;
	};

	// The generated reader accesses only the persistent values of its concrete component.
	class TCompiledFormInspection
	{
	public:
		enum class TPhase
		{
			Fresh,
			Bind,
			Verify
		};

		TPhase GetPhase() const noexcept
		{
			return Phase_;
		}

		static std::int64_t Integer(std::optional<std::size_t> Index) noexcept
		{
			return Index ? static_cast<std::int64_t>(*Index) : -1;
		}

		template<class T>
		static std::int64_t Integer(T Value) noexcept
		{
			return static_cast<std::int64_t>(Value);
		}

		DCL_API void Reference(std::string_view Name, TComponentId Value);
		DCL_API void Event(std::string_view Name, TEventBase& Value);
		DCL_API void Number(std::string_view Name, std::int64_t Value, std::int64_t Default);
		DCL_API void Text(std::string_view Name, std::string_view Value, std::string_view Default);
		DCL_API void Text(std::string_view Name, std::wstring_view Value, std::wstring_view Default);
		DCL_API void Property(std::string_view Name, const TPropertyValue& Value, const TPropertyValue& Default);

	private:
		friend class Detail::TCompiledFormLoader;

		TCompiledFormInspection(Detail::TCompiledFormLoader& Loader, TPhase Phase)
			: Loader_(Loader)
			, Phase_(Phase)
		{
		}

		Detail::TCompiledFormLoader& Loader_;
		TPhase Phase_;
		std::string_view Requested_;
		TEventBase* Slot_ = nullptr;
		const TCompiledFormProperty* Expected(std::string_view Name) const;
		void Require(bool Matches, std::string_view Name) const;
	};

	struct TCompiledFormLoadOptions
	{
		TConstructionMode Mode;
		const TFormRuntimeAdapter* RuntimeAdapter = nullptr;
		std::function<const TFormRuntimeAdapter*(const std::filesystem::path&)> FrameAdapter;
	};

	class TCompiledFormBuilder
	{
	public:
		virtual void Inspect(TCompiledFormInspection&, int Node, TComponent&) const = 0;
		virtual void Build(TCompiledFormConstruction& Construction) const = 0;
		DCL_API TLoadedForm Load(TUiContext& Ui, const TCompiledFormDefinition& Definition, const TCompiledFormLoadOptions& Options,
			std::shared_ptr<const TFormComponentSet> Components = {}) const;
	};
}
