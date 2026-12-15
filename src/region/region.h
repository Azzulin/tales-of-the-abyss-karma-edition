// Which release's guest addresses the host code is built for. Force-included into the host targets (src/CMakeLists.txt,
// TOA_REGION): the USA release (SLUS-21386, toa) unless TOA_REGION_JP is set (SLPS-25586, toa_jp).
// TOA_A(usa address), TOA_S("usa text"), TOA_SW(L"usa text") stand for the value of the release being built: for the USA
// build they are the value itself, token for token, so its program is the same as without them.
#pragma once
#if defined(TOA_REGION_JP) && TOA_REGION_JP
#include "region_jp.h"
#else
#include "region_usa.h"
#endif
