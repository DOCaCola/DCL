#pragma once

// Keep each size preference local to its includes. Restore the translation unit's command-line options immediately afterwards.
#ifdef DCL_OPTIMIZE_COLD_CODE
#define DCL_BEGIN_COLD_CODE __pragma(optimize("s", on))
#define DCL_END_COLD_CODE __pragma(optimize("", on))
#else
#define DCL_BEGIN_COLD_CODE
#define DCL_END_COLD_CODE
#endif
