#pragma once

#include "ps2x/state_io.h"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <fstream>
#include <memory>
#include <mutex>
#include <vector>

namespace ps2x::toasave
{
    struct CardSave;
}

namespace ps2x::iop::detail
{
    // libmc's RPC server on the IOP (mcserv / xmcserv): every sceMc* command's result reaches the EE in its reply.
    constexpr uint32_t kMemoryCardServerSid = 0x80000400u;

    // Writes the pages the virtual memory cards changed since the last call to their files and waits until the OS
    // has them on the disk (fdatasync / FlushFileBuffers). Called before mcserv's RPC reply goes to the EE: the game
    // learns that a card command finished only from that reply, so every write it was told about is durable, with
    // one commit per card command. Cheap when nothing is dirty (one atomic load).
    // by/id: what hands over (logged with PS2X_MEMCARD_LOG): "rpc" + sid, "exit".
    void commitMemoryCards(const char *by = "exit", uint32_t id = 0u);

    // One save of the game as one step (toa's src/save_commit.cpp; one file per save only). The game deletes and rewrites
    // its files over many card commands; while the hold is on, the changes stay in the card image and no commit, not even
    // the exit's, writes them. A process that ends during the hold leaves every file as it was.
    // holdCardSave: false (no hold) without a toasave card, or when earlier changes are still not on the disk.
    // finishCardSave: ends the hold and writes every changed file once; false when the disk refused (retried at the next
    // command). A job that failed takes no file away. dropCardSave: a save state was loaded during the hold: back to what the files hold.
    bool holdCardSave();
    [[nodiscard]] bool cardSaveHeld();
    bool finishCardSave(bool jobEndedWell = true);
    void dropCardSave();
    // abandonCardSave: a background save whose job has not ended after the give-up time: the hold stays until the job
    // ends, and then finishCardSave gives the card back what it held before the job (as for a failed one) and writes nothing.
    void abandonCardSave();
    // endGivenUpSave: the given-up job has still not ended (it may never): the card gets back what it held, the hold ends so
    // later saves are written again, and the file `keep` takes no later change of that job.
    void endGivenUpSave(const std::string &keep);

    // The same end of a hold for a save that the player does not wait for (toa's autosave): the caller only copies the
    // changed pages (well under 1 ms); a worker thread writes the files. False: no toasave card, nothing was done, the hold
    // goes on. While it runs no other commit starts: a card command's is put off to the next command, every other caller
    // waits. The card the game sees stays as the game wrote it, whatever happens here: when the disk refuses, the changes
    // are unwritten again and the next commit tries them (beforeFile is asked then as well).
    bool finishCardSaveInBackground(toasave::CardSave save);
    uint32_t cardFreeClusters(); // of the toasave card as it is now, 1 KB each
    [[nodiscard]] bool cardSaveBusy(); // such a write is not over yet
    void waitCardWorker();             // returns when the worker has nothing left to do
    void onCardWorker(std::function<void()> task); // other file work of the same caller, in order

    // A counter that moves with every write call and sync of a card commit (thread-safe, any thread): PS2X_GS_ROBUST's
    // fatal watchdog reads it so that it does not end the process in the middle of a commit that is still going.
    uint64_t memoryCardCommitProgress();

    // PS2X_MC_BUFFER=1 (internal knob, off by default until a PC A/B): the card image lives in memory, reads come from
    // it, writes change it and mark their pages dirty, commit() puts the dirty pages in the file. A crash before the
    // commit loses only writes of a command the game was not told about yet: the file stays at the last command whose
    // result reached the EE. Off: every chunk goes to the file at once (seekp + write + flush), as before.
    class VirtualMemoryCard
    {
    public:
        VirtualMemoryCard() = default;
        ~VirtualMemoryCard();
        VirtualMemoryCard(const VirtualMemoryCard &) = delete;
        VirtualMemoryCard &operator=(const VirtualMemoryCard &) = delete;

        static constexpr uint32_t kPageSize = 512u;
        static constexpr uint32_t kSpareSize = 16u;
        static constexpr uint32_t kRawPageSize = kPageSize + kSpareSize;
        static constexpr uint32_t kPagesPerBlock = 16u;
        static constexpr uint32_t kPageCount = 0x4000u;
        static constexpr uint64_t kImageSize = uint64_t{kRawPageSize} * kPageCount;
        static constexpr uint8_t kTerminatorReady = 0x55u;

        void attach(std::filesystem::path path, bool createIfMissing);
        void reset();
        [[nodiscard]] bool present();

        size_t transfer(const std::vector<uint8_t> &command, std::vector<uint8_t> &response);

        // Dirty pages to the file + fdatasync / FlushFileBuffers. False when that failed (the pages stay dirty for
        // the next commit); true when nothing was dirty.
        bool commit();
        [[nodiscard]] bool dirty() const noexcept;
        [[nodiscard]] bool hasStore() const; // toasave: one file per save
        void reopen();                       // forgets what is not on the disk, reads the files again
        // finishCardSaveInBackground: the changed pages leave the card (they count as written), the worker writes the
        // files from them.
        struct PageCopy
        {
            std::vector<uint32_t> numbers;
            std::vector<uint8_t> bytes; // kRawPageSize for each
            std::vector<uint8_t> whole; // the whole image, when the worker has none yet
        };
        [[nodiscard]] PageCopy takeDirtyPages();
        bool writePages(PageCopy &copy, const toasave::CardSave &save, bool &kept);
        void markDirty(const PageCopy &copy); // they were not written
        // A save job's changes can be taken back: the pages are as at startUndo() again, and the guest sees another card
        // put in, so its driver forgets what it has read of this one.
        void startUndo();
        void dropUndo(); // the job ended well
        void undoChanges();
        [[nodiscard]] uint32_t freeClusters() const;
        // Counters for tests: commits that wrote pages, pages written, write calls.
        struct Stats
        {
            uint64_t commits = 0u;
            uint64_t pages = 0u;
            uint64_t writeCalls = 0u;
            uint64_t failures = 0u;
        };
        [[nodiscard]] Stats stats() const;

        template <typename Ar>
        void serialize(Ar &ar)
        {
            ps2x::state::fields(ar, m_terminator, m_transferAddress);
        }

    private:
        bool open();
        bool openUnbuffered();
        void readUnbuffered(uint64_t address, uint8_t *destination, size_t size);
        void writeUnbuffered(uint64_t address, const uint8_t *source, size_t size);
        void close();
        bool commitLocked();
        void read(uint64_t address, uint8_t *destination, size_t size);
        void write(uint64_t address, const uint8_t *source, size_t size);
        void eraseBlock(uint64_t address);

        std::filesystem::path m_path;
        bool m_create = false;
        bool m_opened = false;
        bool m_available = false;
        mutable std::mutex m_lock;          // image, dirty pages, file: the IOP thread and the exit commit
        std::vector<uint8_t> m_image;       // kImageSize bytes once open
        std::vector<uint64_t> m_dirty;      // one bit per raw page
        size_t m_dirtyPages = 0u;
        intptr_t m_handle = -1;             // POSIX fd or Windows HANDLE
        Stats m_stats{};
        struct Undo // the pages a held save has changed, as they were
        {
            std::vector<uint64_t> seen; // one bit per raw page; empty: not recorded
            std::vector<uint32_t> pages;
            std::vector<uint8_t> bytes; // kRawPageSize for each
        } m_undo;
        std::atomic<bool> m_changedCard{false};
        bool m_registered = false;
        bool m_buffered = false; // PS2X_MC_BUFFER=1, read at attach
        std::fstream m_file;     // unbuffered path
        uint8_t m_terminator = kTerminatorReady;
        uint64_t m_transferAddress = 0u;
    };
}
