#pragma once
// What a GS back end does for the in-game settings panel (overlay-1212), as an interface of its own (a back end that has
// it derives from it too; callers ask with dynamic_cast): gs_backend.h stays as the recompiled code sees it.
// GS thread only, while the EE is held (GSThreadedBackend::RunOnActiveWorker).
class GSLiveBackend
{
public:
    virtual ~GSLiveBackend() = default;
    // The last picture again with the present's current overlay; false when it cannot (nothing shown, no window).
    virtual bool RepresentLast() = 0;
    // A setting changed while the game runs. key "texUpscale": value 0 off, 1 xbrz2, 2 hybrid2, 3 esrgan.
    virtual bool LiveSetting(const char *key, int value) = 0;
};
