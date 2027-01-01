#pragma once
#include <dcl/package_abi.h>
#include <dcl/form_components.hpp>
#include <dcl/component_presentation.hpp>
#include <filesystem>

namespace Dcl
{
	namespace Detail
	{
		struct TComponentModules;
	}

	struct TComponentPackageRegistration
	{
		std::span<const TFormComponentRegistration> Components;
		std::span<const DclDesigner::TComponentPresentation> Presentation;
	};

	struct TComponentPackageInfo
	{
		std::string Id, Version;
		std::filesystem::path Path;
		HINSTANCE Module;
	};

	struct TComponentPackageDependency
	{
		std::string Id, Version;
	};

	struct TComponentPackageManifest
	{
		std::string Id, Version;
		std::filesystem::path Path;
		std::vector<TComponentPackageDependency> Dependencies;
	};
	enum class TComponentPackageStage
	{
		Configuration,
		Preflight,
		Compatibility,
		Dependency,
		Load,
		Query,
		Registration,
		Catalog
	};

	class TComponentPackageError : public std::runtime_error
	{
	public:
		DCL_API TComponentPackageError(TComponentPackageStage Stage, const std::filesystem::path& Path, std::string_view Id, std::string_view Detail);

		TComponentPackageStage GetStage() const noexcept
		{
			return Stage_;
		}

		const std::filesystem::path& GetPath() const noexcept
		{
			return Path_;
		}

		std::string_view GetPackageId() const noexcept
		{
			return Id_;
		}

	private:
		TComponentPackageStage Stage_;
		std::filesystem::path Path_;
		std::string Id_;
	};

	class TComponentPackages final
	{
	public:
		const std::shared_ptr<const TFormComponentSet>& GetComponents() const noexcept
		{
			return Components_;
		}

		std::span<const DclDesigner::TComponentPresentation> GetPresentation() const noexcept
		{
			return Presentation_;
		}

		std::span<const TComponentPackageInfo> GetPackages() const noexcept
		{
			return Packages_;
		}

	private:
		friend DCL_API TComponentPackages LoadComponentPackages(std::span<const std::filesystem::path>, std::span<const TFormComponentRegistration>,
			std::span<const DclDesigner::TComponentPresentation>, std::span<const std::string>);
		std::shared_ptr<const Detail::TComponentModules> Modules_;
		std::shared_ptr<const TFormComponentSet> Components_;
		std::vector<TComponentPackageInfo> Packages_;
		std::vector<DclDesigner::TComponentPresentation> Presentation_;
	};

	DCL_API const TDclPackageAbiV1& GetComponentRuntimeAbi() noexcept;
	DCL_API TComponentPackageManifest InspectComponentPackage(const std::filesystem::path&);
	DCL_API std::vector<TComponentPackageManifest> PreflightComponentPackages(
		std::span<const std::filesystem::path> Paths, std::span<const std::string> ExpectedIds = {});
	DCL_API TComponentPackages LoadComponentPackages(std::span<const std::filesystem::path> Paths,
		std::span<const TFormComponentRegistration> Compiled = {}, std::span<const DclDesigner::TComponentPresentation> CompiledPresentation = {},
		std::span<const std::string> ExpectedIds = {});
}
