#pragma once

#if defined(DCL_STATIC_RUNTIME)
#define DCL_API
#elif defined(DCL_BUILD_RUNTIME)
#define DCL_API __declspec(dllexport)
#else
#define DCL_API __declspec(dllimport)
#endif
