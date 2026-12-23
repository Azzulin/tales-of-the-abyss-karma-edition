// The Japanese release (toa_jp): no extra artes yet (extra_artes.cpp holds USA addresses and is not compiled here).
#include "extra_artes.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace toa::extra_artes
{
void install(PS2Runtime &)
{
    const char *value = std::getenv("PS2X_EXTRA_ARTES");
    if (value && std::strcmp(value, "1") == 0)
        std::fprintf(stderr, "[extra-artes] Japan: not available (USA only for now)\n");
}
}
