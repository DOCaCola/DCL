#pragma once
#include <dcl/api.hpp>
#include <stdint.h>

#define DCL_PACKAGE_PROTOCOL_V1 1u
#define DCL_PACKAGE_MANIFEST_RESOURCE 7101
#define DCL_PACKAGE_QUERY_ENTRY "DclQueryPackageV1"
#define DCL_PACKAGE_ABI_REVISION 188u

#ifdef __cplusplus
#define DCL_PACKAGE_NOEXCEPT noexcept
extern "C"
{
#else
#define DCL_PACKAGE_NOEXCEPT
#endif

	typedef const void*(__cdecl* TDclRuntimeIdentityV1)(void);
	typedef void(__cdecl* TDclPackageProviderV1)(void* Registration);

#pragma pack(push, 8)

	typedef struct TDclPackageAbiV1
	{
		uint32_t Revision, Machine, PointerBytes;
		uint32_t Compiler, CompilerFull, CompilerBuild, StlVersion, StlUpdate;
		uint32_t DebugCrt, IteratorDebug, Pack, CxxMode, Rtti, Exceptions, RuntimeFlavor;
		char SdkBuild[65];
	} TDclPackageAbiV1;

	typedef struct TDclPackageQueryResultV1
	{
		uint32_t Size, Protocol;
		TDclPackageAbiV1 Abi;
		TDclRuntimeIdentityV1 RuntimeIdentity;
		TDclPackageProviderV1 Provider;
		char PackageId[128], PackageVersion[64], Diagnostic[512];
	} TDclPackageQueryResultV1;

#pragma pack(pop)

	typedef uint32_t(__cdecl* TDclPackageQueryV1)(uint32_t HostProtocol, TDclPackageQueryResultV1* Result);
	DCL_API const void* __cdecl DclRuntimeIdentityV1(void) DCL_PACKAGE_NOEXCEPT;

#ifdef __cplusplus
}
#endif
