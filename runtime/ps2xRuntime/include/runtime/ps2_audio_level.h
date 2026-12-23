#ifndef PS2_AUDIO_LEVEL_H
#define PS2_AUDIO_LEVEL_H

// The host audio queue's fill level, read from any thread, cheap; for the field60 entry. Its own header: ps2_audio.h is part of
// ps2_runtime.h, which every generated file includes.
namespace ps2_audio
{
    struct QueueLevel
    {
        double queuedMs = 0.0; // the queue's level now
        double targetMs = 0.0; // the level it steers to; 0: no sound has been queued yet
    };
    QueueLevel queueLevel();
}

#endif
