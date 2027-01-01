#pragma once
#include <dcl/api.hpp>
#include <dcl/persistence.hpp>
#include <memory>
#include <typeinfo>

namespace Dcl
{
	namespace Detail
	{
		struct TDockProjection;
		class TFormGraphLoader;
		class TCompiledFormLoader;
		struct TComponentModules;
		struct TComponentPackageAccess;
	}

	struct TFormComponentRegistration
	{
		const TClassDescriptor* Type;
		const std::type_info* CppIdentity;
		std::string_view CppType, Header;
		TComponentFactory Factory;
		bool DefaultFactory = false;
		std::string_view FactorySymbol{}, FactoryHeader{};
	};

	template<class T>
		requires std::derived_from<T, TComponent>
	TFormComponentRegistration MakeFormComponentRegistration(std::string_view CppType, std::string_view Header)
	{
		return { &T::StaticClass(), &typeid(T), CppType, Header, MakeComponentFactory<T>(), true };
	}

	template<class T>
		requires std::derived_from<T, TComponent>
	TFormComponentRegistration MakeFormComponentRegistration(std::string_view CppType, std::string_view Header, TComponentFactory Factory,
		std::string_view FactorySymbol = {}, std::string_view FactoryHeader = {})
	{
		return { &T::StaticClass(), &typeid(T), CppType, Header, Factory, false, FactorySymbol, FactoryHeader };
	}

	struct TFormComponentBinding
	{
		const TClassDescriptor* Type;
		const std::type_info* CppIdentity;
		std::string CppType, Header;
		bool DefaultFactory;
		std::string FactorySymbol, FactoryHeader;
	};

	struct TExactFormComponents
	{
	};

	class TFormComponentSet final
	{
	public:
		DCL_API TFormComponentSet(TExactFormComponents, std::span<const TFormComponentRegistration> Entries);

		DCL_API void EnableDocking();

		bool HasDocking() const noexcept
		{
			return Docking_ != nullptr;
		}

		const TClassRegistry& GetRegistry() const noexcept
		{
			return Registry_;
		}

		const TFormClassCatalog& GetCatalog() const noexcept
		{
			return *Catalog_;
		}

		std::span<const TFormComponentBinding> GetBindings() const noexcept
		{
			return Bindings_;
		}

		DCL_API const TClassDescriptor& Describe(const TComponent&) const;
		DCL_API const TFormComponentBinding* FindClass(std::string_view Name) const noexcept;
		DCL_API const TFormComponentBinding* FindObject(const TComponent&) const noexcept;

	private:
		friend struct Detail::TComponentPackageAccess;
		friend class Detail::TFormGraphLoader;
		friend class Detail::TCompiledFormLoader;
		const Detail::TDockProjection* Docking_ = nullptr;
		TClassRegistry Registry_;
		std::vector<TFormComponentBinding> Bindings_;
		std::optional<TFormClassCatalog> Catalog_;
	};

	DCL_API std::shared_ptr<const TFormComponentSet> CreateFullFormComponentSet(std::span<const TFormComponentRegistration> Additional = {});
	DCL_API std::shared_ptr<const TFormComponentSet> GetBuiltinFormComponents();
}
