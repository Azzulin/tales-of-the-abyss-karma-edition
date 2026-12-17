#pragma once
// Set around one RwIm2D render call by src/battle_panels.cpp: the call is drawn across the whole wide picture, not
// squeezed into the 4:3 middle by the widescreen's Im2D handlers (widescreen.h). The EE thread only.
namespace toa::im2d
{
    inline thread_local bool g_keepWhole = false;
} // namespace toa::im2d
