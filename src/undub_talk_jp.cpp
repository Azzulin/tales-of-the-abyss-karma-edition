// The Japanese release (toa_jp): no undub talk copy (undub_talk.cpp is USA code and is not compiled here).
#include "undub_talk.h"

#include <cstdio>

namespace toa::undub_talk
{
void install(PS2Runtime &)
{
    std::fprintf(stderr, "[undub] Japan: not used (the Japanese disc has its own voices)\n");
}
}
