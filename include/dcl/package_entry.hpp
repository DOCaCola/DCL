#pragma once
#include <dcl/component_packages.hpp>
#include <dcl/package_build.hpp>
#include <yvals_core.h>

static_assert(_MSC_FULL_VER == DCL_PACKAGE_EXPECTED_COMPILER, "Package compiler differs from the DCL SDK.");
static_assert(
	_MSVC_STL_VERSION == DCL_PACKAGE_EXPECTED_STL && _MSVC_STL_UPDATE == DCL_PACKAGE_EXPECTED_STL_UPDATE, "Package STL differs from the DCL SDK.");
static_assert(_MSVC_LANG == 202002L, "The package SDK requires C++20.");

namespace Dcl
{
	constexpr TDclPackageAbiV1 ComponentPackageBuildAbi() noexcept
	{
#if defined(_M_X64)
		constexpr unsigned Machine = 0x8664;
#elif defined(_M_IX86)
		constexpr unsigned Machine = 0x14c;
#else
#error Unsupported DCL package architecture
#endif
#if defined(_DEBUG)
		constexpr unsigned DebugCrt = 1;
#else
		constexpr unsigned DebugCrt = 0;
#endif
#if defined(DCL_RUNTIME_INSTRUMENTED)
		constexpr unsigned Flavor = 1;
#else
		constexpr unsigned Flavor = 0;
#endif
#if !defined(_CPPRTTI) || !defined(_CPPUNWIND) || !defined(_DLL) || !defined(_NATIVE_WCHAR_T_DEFINED)
#error DCL packages require RTTI, exceptions, the DLL CRT and native wchar_t
#endif
		return { DCL_PACKAGE_ABI_REVISION, Machine, sizeof(void*), _MSC_VER, _MSC_FULL_VER, _MSC_BUILD, _MSVC_STL_VERSION, _MSVC_STL_UPDATE, DebugCrt,
			_ITERATOR_DEBUG_LEVEL, 16, _MSVC_LANG, 1, 1, Flavor, DCL_PACKAGE_SDK_BUILD };
	}

	inline uint32_t InitializeComponentPackageQuery(
		uint32_t Protocol, TDclPackageQueryResultV1* Result, const char* Id, const char* Version, TDclPackageProviderV1 Provider) noexcept
	{
		if (Protocol != DCL_PACKAGE_PROTOCOL_V1 || !Result || Result->Size != sizeof(*Result))
			return 1;
		*Result = { sizeof(*Result), DCL_PACKAGE_PROTOCOL_V1, ComponentPackageBuildAbi(), &DclRuntimeIdentityV1, Provider, {}, {}, {} };
		const auto Copy = [](auto& Destination, const char* Source) noexcept
		{
			std::size_t I = 0;
			for (; I + 1 < sizeof(Destination) && Source[I]; ++I)
				Destination[I] = Source[I];
			return Source[I] == 0;
		};
		return Copy(Result->PackageId, Id) && Copy(Result->PackageVersion, Version) ? 0u : 2u;
	}
}
