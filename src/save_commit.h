#pragma once

class PS2Runtime;

namespace toa::save_commit
{
    // The game's own saves written in one step (save-onestep-1215). The game saves in many memory card commands: it
    // deletes and rewrites its system data, then the save itself, and the port wrote every file after every command, so
    // a process that ended in the middle left half a file and a half .bak beside it. Now the changes stay in memory
    // until the game's save job has ended, then every file goes to the disk once, complete, before the game can say
    // "Save complete!". If the disk refuses them, the game is told that the save failed.
    // Only with one file per save (SaveFormat=toasave, the default). On by default; TOA_SAVE_ONE_STEP=0 (tests) turns
    // it off. Install after fast_load: it wraps whatever handles the card poll.
    void install(PS2Runtime &runtime);
    // Bound and on: a save job started now reaches the files in one step.
    bool active();
    // The autosave's way out: called on the game thread when a save's files are due, ended = its job is over (false: the
    // 30 s give-up). True: the caller handed the files to the card worker; false: they are written here, before the
    // game goes on (every save of the player's: the Save screen must be able to say that it failed).
    void setBackground(bool (*handOver)(bool ended));
}
