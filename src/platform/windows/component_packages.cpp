#include <dcl/component_packages.hpp>
#include <dcl/package_entry.hpp>
#include <dcl/windows.hpp>
#include "component_modules.hpp"
#include "package_validation.hpp"
#include "component_presentation_validation.hpp"
#include "../../forms/component_registration.hpp"
#include <nlohmann_json/json.hpp>
#include <array>
#include <algorithm>
#include <bit>
#include <limits>
#include <set>
#include <system_error>
#include <utility>

extern "C" const void* __cdecl DclRuntimeIdentityV1(void) noexcept
{
	static constexpr unsigned char Identity = 0;
	return &Identity;
}

namespace Dcl
{
	const TDclPackageAbiV1& GetComponentRuntimeAbi() noexcept
	{
		static constexpr auto Abi = ComponentPackageBuildAbi();
		return Abi;
	}

	namespace
	{
		constexpr std::array AbiNames{ "revision", "machine", "pointer_bytes", "compiler", "compiler_full", "compiler_build", "stl_version",
			"stl_update", "debug_crt", "iterator_debug", "pack", "cxx_mode", "rtti", "exceptions", "runtime_flavor" };

		auto AbiValues(const TDclPackageAbiV1& A)
		{
			return std::array{ A.Revision, A.Machine, A.PointerBytes, A.Compiler, A.CompilerFull, A.CompilerBuild, A.StlVersion, A.StlUpdate,
				A.DebugCrt, A.IteratorDebug, A.Pack, A.CxxMode, A.Rtti, A.Exceptions, A.RuntimeFlavor };
		}

		std::string PathText(const std::filesystem::path& Path)
		{
			const auto Bytes = Path.u8string();
			return { reinterpret_cast<const char*>(Bytes.data()), Bytes.size() };
		}

		constexpr std::array StageNames{ "configuration", "preflight", "compatibility", "dependency", "load", "query", "registration", "catalog" };

		std::string ErrorText(TComponentPackageStage Stage, const std::filesystem::path& Path, std::string_view Id, std::string_view Detail)
		{
			auto Text = "DCL package " + std::string(StageNames[static_cast<std::size_t>(Stage)]);
			if (!Id.empty())
				Text += " [" + std::string(Id) + "]";
			if (!Path.empty())
				Text += " " + PathText(Path);
			return Text + ": " + std::string(Detail);
		}

		[[noreturn]] void NativeError(const char* Operation)
		{
			const auto Code = GetLastError();
			throw std::system_error(static_cast<int>(Code), std::system_category(), Operation);
		}

		struct TLoaderErrorMode
		{
			DWORD Previous;

			TLoaderErrorMode()
			{
				if (!SetThreadErrorMode(GetThreadErrorMode() | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX, &Previous))
					NativeError("Set loader error mode");
			}

			~TLoaderErrorMode() noexcept
			{
				if (!SetThreadErrorMode(Previous, nullptr))
					std::terminate();
			}
		};

		struct TResourceMap
		{
			HMODULE Handle;

			explicit TResourceMap(const std::filesystem::path& Path)
				: Handle(nullptr)
			{
				const TLoaderErrorMode ErrorMode;
				Handle = LoadLibraryExW(Path.c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE_EXCLUSIVE | LOAD_LIBRARY_AS_IMAGE_RESOURCE);
				if (!Handle)
					NativeError("Map package resources");
			}

			TResourceMap(TResourceMap&& Other) noexcept
				: Handle(std::exchange(Other.Handle, nullptr))
			{
			}

			TResourceMap(const TResourceMap&) = delete;
			TResourceMap& operator=(const TResourceMap&) = delete;

			~TResourceMap()
			{
				if (Handle && !FreeLibrary(Handle))
					std::terminate();
			}
		};

		struct TRequirement
		{
			std::string Id, Version;
		};

		struct TManifest
		{
			std::filesystem::path Path;
			TResourceMap Resources;
			std::string Id, Version;
			TDclPackageAbiV1 Abi{};
			std::vector<TRequirement> Requires;
			HMODULE Module = nullptr;
			TDclPackageQueryResultV1 Query{};
		};

		bool Version(std::string_view S)
		{
			if (S.empty() || S.size() >= 64)
				return false;
			unsigned Dots = 0, Digits = 0;
			for (char C : S)
			{
				if (C == '.')
				{
					if (!Digits || ++Dots > 2)
						return false;
					Digits = 0;
				}
				else if (C >= '0' && C <= '9')
					++Digits;
				else
					return false;
			}
			return Dots == 2 && Digits;
		}

#include "package_manifest_reader.inc"

		void RequireAbi(const TDclPackageAbiV1& Actual, const TManifest& M)
		{
			const auto Expected = AbiValues(GetComponentRuntimeAbi()), Values = AbiValues(Actual);
			for (std::size_t I = 0; I < Values.size(); ++I)
				if (Values[I] != Expected[I])
					throw TComponentPackageError(TComponentPackageStage::Compatibility, M.Path, M.Id,
						std::string(AbiNames[I]) + " expected=" + std::to_string(Expected[I]) + " actual=" + std::to_string(Values[I]) +
							((I >= 3 && I <= 5) ? "; exact MSVC toolset and decorated event-signature names must be compatible" : ""));
			if (!std::equal(std::begin(Actual.SdkBuild), std::end(Actual.SdkBuild), std::begin(GetComponentRuntimeAbi().SdkBuild)))
				throw TComponentPackageError(TComponentPackageStage::Compatibility, M.Path, M.Id,
					"sdk expected=" + std::string(GetComponentRuntimeAbi().SdkBuild, 64) + " actual=" + std::string(Actual.SdkBuild, 64));
		}

		TManifest ReadManifest(const std::filesystem::path& Path)
		{
			TManifest M{ Path, TResourceMap(Path) };
			const auto Resource = FindResourceW(M.Resources.Handle, MAKEINTRESOURCEW(DCL_PACKAGE_MANIFEST_RESOURCE), RT_RCDATA);
			if (!Resource)
				NativeError("Find package manifest");
			const auto Size = SizeofResource(M.Resources.Handle, Resource);
			if (!Size || Size > 64 * 1024)
				throw std::invalid_argument("Package manifest exceeds 64 KiB or is empty.");
			const auto Loaded = LoadResource(M.Resources.Handle, Resource);
			if (!Loaded)
				NativeError("Load package manifest");
			const auto* Data = static_cast<const char*>(LockResource(Loaded));
			if (!Data)
				throw std::runtime_error("LockResource did not provide package manifest bytes.");
			TManifestReader Reader(M);
			if (!nlohmann::json::sax_parse(Data, Data + Size, &Reader) || !Reader.Complete())
				throw std::invalid_argument("Incomplete package manifest.");
			RequireAbi(M.Abi, M);
			return M;
		}

		std::vector<TManifest> ReadManifests(std::span<const std::filesystem::path> Paths, std::span<const std::string> ExpectedIds)
		{
			if (!ExpectedIds.empty() && ExpectedIds.size() != Paths.size())
				throw TComponentPackageError(TComponentPackageStage::Configuration, {}, "", "Configured IDs must match the selected path count.");
			std::vector<TManifest> Packages;
			Packages.reserve(Paths.size());
			for (std::size_t I = 0; I < Paths.size(); ++I)
			{
				const auto& Input = Paths[I];
				std::filesystem::path Path;
				try
				{
					Path = std::filesystem::canonical(Input);
					for (const auto& P : Packages)
						if (std::filesystem::equivalent(Path, P.Path))
							throw std::invalid_argument("Duplicate package file selection.");
				}
				catch (const std::bad_alloc&)
				{
					throw;
				}
				catch (const std::exception&)
				{
					Detail::RethrowPackageConfigurationError(Input);
				}
				try
				{
					auto M = ReadManifest(Path);
					if (!ExpectedIds.empty() && ExpectedIds[I] != M.Id)
						throw TComponentPackageError(TComponentPackageStage::Configuration, Path, ExpectedIds[I],
							"Configured package ID expected=" + ExpectedIds[I] + " actual=" + M.Id);
					for (const auto& P : Packages)
						if (P.Id == M.Id)
							throw TComponentPackageError(
								TComponentPackageStage::Configuration, Path, M.Id, "Duplicate package ID also selected from " + PathText(P.Path));
					Packages.push_back(std::move(M));
				}
				catch (const TComponentPackageError&)
				{
					throw;
				}
				catch (const std::bad_alloc&)
				{
					throw;
				}
				catch (const std::exception&)
				{
					throw TComponentPackageError(TComponentPackageStage::Preflight, Path, "", Detail::PackageFailureText(std::current_exception()));
				}
			}
			return Packages;
		}

		TComponentPackageManifest Describe(const TManifest& M)
		{
			TComponentPackageManifest Result{ M.Id, M.Version, M.Path, {} };
			Result.Dependencies.reserve(M.Requires.size());
			for (const auto& R : M.Requires)
				Result.Dependencies.push_back({ R.Id, R.Version });
			return Result;
		}

		std::vector<std::size_t> DependencyOrder(const std::vector<TManifest>& Packages)
		{
			std::vector<unsigned char> State(Packages.size(), 0);
			std::vector<std::size_t> Order, Stack;
			const auto Visit = [&](auto&& Self, std::size_t Index) -> void
			{
				const auto& M = Packages[Index];
				if (State[Index] == 2)
					return;
				if (State[Index] == 1)
				{
					std::string Chain;
					for (const auto I : Stack)
						Chain += Packages[I].Id + " -> ";
					throw TComponentPackageError(TComponentPackageStage::Dependency, M.Path, M.Id, "Dependency cycle: " + Chain + M.Id);
				}
				State[Index] = 1;
				Stack.push_back(Index);
				for (const auto& R : M.Requires)
				{
					const auto Found = std::find_if(Packages.begin(), Packages.end(),
						[&](const auto& P)
						{
							return P.Id == R.Id;
						});
					if (Found == Packages.end())
						throw TComponentPackageError(
							TComponentPackageStage::Dependency, M.Path, M.Id, "Select required package " + R.Id + "@" + R.Version + " explicitly.");
					if (Found->Version != R.Version)
						throw TComponentPackageError(TComponentPackageStage::Dependency, M.Path, M.Id,
							"Dependency " + R.Id + " version expected=" + R.Version + " actual=" + Found->Version);
					Self(Self, static_cast<std::size_t>(Found - Packages.begin()));
				}
				Stack.pop_back();
				State[Index] = 2;
				Order.push_back(Index);
			};
			for (std::size_t I = 0; I < Packages.size(); ++I)
				Visit(Visit, I);
			return Order;
		}

		template<std::size_t N>
		std::string QueryText(const char (&Text)[N])
		{
			const auto End = std::find(std::begin(Text), std::end(Text), '\0');
			if (End == std::end(Text))
				throw std::invalid_argument("Unterminated package query text.");
			return { Text, End };
		}

		uint32_t QueryPackage(TDclPackageQueryV1 Query, TDclPackageQueryResultV1& Result) noexcept
		{
			return Query(DCL_PACKAGE_PROTOCOL_V1, &Result);
		}

		void LoadPackage(TManifest& M)
		{
			try
			{
				const TLoaderErrorMode ErrorMode;
				M.Module = LoadLibraryExW(
					M.Path.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_APPLICATION_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
				if (!M.Module)
					NativeError("Load package");
				HMODULE Pinned;
				if (!GetModuleHandleExW(
						GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, reinterpret_cast<LPCWSTR>(M.Module), &Pinned))
					NativeError("Pin package");
			}
			catch (const std::bad_alloc&)
			{
				throw;
			}
			catch (const std::exception&)
			{
				throw TComponentPackageError(TComponentPackageStage::Load, M.Path, M.Id, Detail::PackageFailureText(std::current_exception()));
			}
			try
			{
				const auto Address = GetProcAddress(M.Module, DCL_PACKAGE_QUERY_ENTRY);
				if (!Address)
					NativeError("Find package query");
				const auto Query = std::bit_cast<TDclPackageQueryV1>(Address);
				M.Query.Size = sizeof(M.Query);
				const auto Status = QueryPackage(Query, M.Query);
				if (Status)
					throw std::invalid_argument("Query status=" + std::to_string(Status) + ": " + QueryText(M.Query.Diagnostic));
				if (M.Query.Size != sizeof(M.Query) || M.Query.Protocol != DCL_PACKAGE_PROTOCOL_V1)
					throw std::invalid_argument("Query size/protocol mismatch.");
				RequireAbi(M.Query.Abi, M);
				if (M.Query.RuntimeIdentity != &DclRuntimeIdentityV1)
					throw TComponentPackageError(TComponentPackageStage::Compatibility, M.Path, M.Id, "Canonical runtime entry identity mismatch.");
				if (QueryText(M.Query.PackageId) != M.Id || QueryText(M.Query.PackageVersion) != M.Version)
					throw std::invalid_argument("Executable query disagrees with package manifest ID/version.");
				if (!M.Query.Provider)
					throw std::invalid_argument("Package has no registration provider.");
			}
			catch (const TComponentPackageError&)
			{
				throw;
			}
			catch (const std::bad_alloc&)
			{
				throw;
			}
			catch (const std::exception&)
			{
				throw TComponentPackageError(TComponentPackageStage::Query, M.Path, M.Id, Detail::PackageFailureText(std::current_exception()));
			}
		}

		struct TRecordOwner
		{
			TFormComponentRegistration Record;
			std::string Owner;
		};

		void AppendRecords(TClassRegistry& Registry, std::vector<TFormComponentRegistration>& Records, std::vector<TRecordOwner>& Owners,
			std::span<const TFormComponentRegistration> Additional, const std::filesystem::path& Path, std::string_view Owner)
		{
			for (const auto& R : Additional)
			{
				try
				{
					Detail::ValidateComponentRegistration(R);
					for (const auto& Prior : Owners)
					{
						if (Prior.Record.Type->GetName() == R.Type->GetName() || *Prior.Record.CppIdentity == *R.CppIdentity ||
							Prior.Record.CppType == R.CppType)
							throw std::invalid_argument("Class/C++ binding conflict: " + std::string(R.Type->GetName()) + " from " +
								std::string(Owner) + " conflicts with " + Prior.Owner + " (" + std::string(Prior.Record.Type->GetName()) + ").");
					}
					if (Registry.Find(R.Type->GetName()))
						throw std::invalid_argument("Class " + std::string(R.Type->GetName()) + " conflicts with a built-in class.");
					Registry.Register(*R.Type, R.Factory);
					Records.push_back(R);
					Owners.push_back({ R, std::string(Owner) });
				}
				catch (const std::bad_alloc&)
				{
					throw;
				}
				catch (const std::exception&)
				{
					throw TComponentPackageError(TComponentPackageStage::Registration, Path, Owner,
						std::string("Class ") + (R.Type ? std::string(R.Type->GetName()) : "<null>") + ": " +
							Detail::PackageFailureText(std::current_exception()));
				}
			}
		}
	} // namespace

	TComponentPackageError::TComponentPackageError(
		TComponentPackageStage Stage, const std::filesystem::path& Path, std::string_view Id, std::string_view Detail)
		: std::runtime_error(ErrorText(Stage, Path, Id, Detail))
		, Stage_(Stage)
		, Path_(Path)
		, Id_(Id)
	{
	}

	namespace Detail
	{
		void ValidateComponentPresentation(const TClassRegistry& Registry, const TClassDescriptor& Type, const DclDesigner::TComponentPresentation& P)
		{
			if (!Registry.GetFactory(Type))
				throw std::invalid_argument("Design component requires a registered factory.");
			const auto ValidateLabel = [](std::wstring_view Text)
			{
				TControl::ValidateCaption(Text);
				if (Text.empty() || Text.size() > 32767 || Text.find_first_of(L"\r\n") != Text.npos)
					throw std::invalid_argument("Component presentation requires bounded single-line text.");
			};
			ValidateLabel(P.DisplayName);
			ValidateLabel(P.Category);
			for (const auto& Tag : P.Tags)
			{
				ValidateLabel(Tag);
				for (const auto* Derived : { L"Container", L"Nonvisual" })
				{
					if (CompareStringOrdinal(Tag.c_str(), -1, Derived, -1, TRUE) == CSTR_EQUAL)
						throw std::invalid_argument("Container and Nonvisual tags are supplied by the designer.");
				}
			}
			for (const auto& Keyword : P.Keywords)
				ValidateLabel(Keyword);
			TControl::ValidateCaption(P.PlacementCaption);
			TComponent::ValidateName(P.NameSeed);
			if (P.NameSeed.empty())
				throw std::invalid_argument("Component name seed is empty.");
			if (!P.IconResource || P.IconResource > 65535)
				throw std::invalid_argument("Component icon resource is invalid.");
			if (!FindResourceW(P.ResourceModule, MAKEINTRESOURCEW(P.IconResource), RT_GROUP_ICON))
				NativeError("Component catalog icon resource");
			const auto Caps = Type.GetVisualCapabilities();
			if (Caps.TopLevelOnly)
			{
				if (P.ToolboxPlaceable || P.TrayItem)
					throw std::invalid_argument("Designer root cannot participate in toolbox or tray.");
				if (!Caps.Visual || !Caps.AcceptsChildren)
					throw std::invalid_argument("Design root must be a visual container.");
			}
			(void)Type.PreparePersistentValues();
		}
	}

	TComponentPackageManifest InspectComponentPackage(const std::filesystem::path& Path)
	{
		const std::array Paths{ Path };
		return Describe(ReadManifests(Paths, {}).front());
	}

	std::vector<TComponentPackageManifest> PreflightComponentPackages(
		std::span<const std::filesystem::path> Paths, std::span<const std::string> ExpectedIds)
	{
		const auto Packages = ReadManifests(Paths, ExpectedIds);
		const auto Order = DependencyOrder(Packages);
		std::vector<TComponentPackageManifest> Result;
		Result.reserve(Order.size());
		for (const auto I : Order)
			Result.push_back(Describe(Packages[I]));
		return Result;
	}

	TComponentPackages LoadComponentPackages(std::span<const std::filesystem::path> Paths, std::span<const TFormComponentRegistration> Compiled,
		std::span<const DclDesigner::TComponentPresentation> CompiledPresentation, std::span<const std::string> ExpectedIds)
	{
		auto Packages = ReadManifests(Paths, ExpectedIds);
		const auto Order = DependencyOrder(Packages);
		const auto Builtins = GetBuiltinFormComponents();
		auto Registry = Builtins->GetRegistry();
		std::vector<TFormComponentRegistration> Records;
		std::vector<TRecordOwner> Owners;
		for (const auto& B : Builtins->GetBindings())
			Owners.push_back({ { B.Type, B.CppIdentity, B.CppType, B.Header, Builtins->GetRegistry().GetFactory(*B.Type), B.DefaultFactory,
								   B.FactorySymbol, B.FactoryHeader },
				"<built-in>" });
		AppendRecords(Registry, Records, Owners, Compiled, {}, "<compiled>");
		auto Modules = std::make_shared<Detail::TComponentModules>();
		const auto AppendPresentation = [&](std::span<const DclDesigner::TComponentPresentation> Values, const std::filesystem::path& Path,
											std::string_view Owner, HINSTANCE Module)
		{
			try
			{
				for (auto P : Values)
				{
					const auto Found = std::find_if(Owners.begin(), Owners.end(),
						[&](const auto& R)
						{
							return R.Record.Type->GetName() == P.ClassName;
						});
					if (Found == Owners.end() || Found->Owner != Owner)
						throw std::invalid_argument("Presentation must name a class owned by this provider: " + std::string(P.ClassName));
					if (Owner != "<compiled>" && P.ResourceModule && P.ResourceModule != Module)
						throw std::invalid_argument("Package icon resources must use their owning module.");
					P.ResourceModule = Owner == "<compiled>" ? (P.ResourceModule ? P.ResourceModule : Module) : Module;
					Detail::ValidateComponentPresentation(Registry, *Found->Record.Type, P);
					if (Found->Record.Type->GetVisualCapabilities().TopLevelOnly)
						throw std::invalid_argument("Additional presentation cannot add a second designer root.");
					if (std::any_of(Modules->Presentation.begin(), Modules->Presentation.end(),
							[&](const auto& Prior)
							{
								return Prior.ClassName == P.ClassName;
							}))
						throw std::invalid_argument("Duplicate presentation: " + std::string(P.ClassName));
					Modules->Presentation.emplace_back(P, P.ResourceModule);
				}
			}
			catch (const std::bad_alloc&)
			{
				throw;
			}
			catch (const std::exception&)
			{
				throw TComponentPackageError(TComponentPackageStage::Catalog, Path, Owner, Detail::PackageFailureText(std::current_exception()));
			}
		};
		AppendPresentation(CompiledPresentation, {}, "<compiled>", GetModuleHandleW(nullptr));
		for (const auto Index : Order)
		{
			auto& M = Packages[Index];
			LoadPackage(M);
			TComponentPackageRegistration Registration{};
			try
			{
				M.Query.Provider(&Registration);
			}
			catch (const std::bad_alloc&)
			{
				throw;
			}
			catch (const std::exception&)
			{
				throw TComponentPackageError(
					TComponentPackageStage::Registration, M.Path, M.Id, Detail::PackageFailureText(std::current_exception()));
			}
			catch (...)
			{
				throw TComponentPackageError(TComponentPackageStage::Registration, M.Path, M.Id, "Provider threw a nonstandard C++ exception.");
			}
			AppendRecords(Registry, Records, Owners, Registration.Components, M.Path, M.Id);
			AppendPresentation(Registration.Presentation, M.Path, M.Id, M.Module);
			Modules->Packages.push_back({ M.Id, M.Version, M.Path, M.Module });
		}
		std::vector<TFormComponentRegistration> Complete;
		Complete.reserve(Builtins->GetBindings().size() + Records.size());
		for (const auto& B : Builtins->GetBindings())
			Complete.push_back({ B.Type, B.CppIdentity, B.CppType, B.Header, Builtins->GetRegistry().GetFactory(*B.Type), B.DefaultFactory,
				B.FactorySymbol, B.FactoryHeader });
		Complete.insert(Complete.end(), Records.begin(), Records.end());
		std::shared_ptr<TFormComponentSet> Components;
		try
		{
			Components = std::make_shared<TFormComponentSet>(TExactFormComponents{}, Complete);
			Components->EnableDocking();
		}
		catch (const std::bad_alloc&)
		{
			throw;
		}
		catch (const std::exception&)
		{
			throw TComponentPackageError(TComponentPackageStage::Registration, {}, "<profile>", Detail::PackageFailureText(std::current_exception()));
		}
		Detail::TComponentPackageAccess::Retain(*Components, Modules);
		TComponentPackages Result;
		Result.Modules_ = Modules;
		Result.Components_ = std::move(Components);
		Result.Packages_ = Modules->Packages;
		Result.Presentation_.reserve(Modules->Presentation.size());
		for (const auto& P : Modules->Presentation)
			Result.Presentation_.push_back(P.View());
		return Result;
	}
}
