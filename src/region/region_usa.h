// The USA release (SLUS-21386): every region macro is its argument (region.h).
#pragma once
#define TOA_REGION_NAME "USA"
#define TOA_A(x) x
#define TOA_S(s) s
#define TOA_SW(s) s
#define TOA_SDK_INC "sdk_functions.inc"
#define TOA_EE_NATIVE_GEN_DECL "../generated/ee_native/ee_native_gen_decl.inc"
#define TOA_EE_NATIVE_GEN "../generated/ee_native/ee_native_gen.inc"
#define TOA_REGION_DEFAULTS
// cheats-jp hooks: the USA list, no CRC guard (each macro leaves the USA code as it was).
#define TOA_CHEATS_INC "cheats_builtin.inc"
#define TOA_CHEATS_CRC_GUARD(p, w)
#define TOA_CHEATS_ENV_GUARD(p)
#define TOA_CHEATS_ENV_SET(f)
#define TOA_CHEATS_ENV_RELOAD(f) f
// The launcher (both releases) and toa_jp keep the Japanese list's toa.ini keys; the USA toa leaves them out.
#if defined(TOA_CHEATS_BOTH_LISTS)
#define TOA_CHEATS_JP_KEYS {"Cheats", "BuiltinJP", ""}, {"Cheats", "FilesJP", ""},
#define TOA_CHEATS_JP_KEY_OK(k) || (k) == "BuiltinJP" || (k) == "FilesJP"
#else
#define TOA_CHEATS_JP_KEYS
#define TOA_CHEATS_JP_KEY_OK(k)
#endif
