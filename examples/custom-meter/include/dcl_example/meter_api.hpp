#pragma once
#if defined(DCL_EXAMPLE_METER_SHARED)
#if defined(DCL_EXAMPLE_METER_BUILD)
#define DCL_EXAMPLE_METER_API __declspec(dllexport)
#else
#define DCL_EXAMPLE_METER_API __declspec(dllimport)
#endif
#else
#define DCL_EXAMPLE_METER_API
#endif
