// The archive's bench word (APP_ARCHITECTURE §4): a check of the card asked for as a wake from the chip's light sleep
// asks for one, with no sleep; Archive driven, counted and undone with no Settings button; and the card's folders
// listed and timed, changing nothing.
//
//   index forget     asks for a check, which the live model's status task runs within its 2 s poll and the archive
//                    logs; answers `@index forgotten`
//   index forget told erases which cards were told of as not seen before (unseen_card.h), so the next boot with one in
//                    tells it again; answers `@index told forgotten`
//   index count     answers `@index archivable <n>`, what Archive would move now, -1 with no index of the card
//   index archive    starts Archive on its own task; answers `@index archive started`, then `@index archive moving
//                    <moved> of <total>` before each hold after the first and `@index archive <outcome> <moved> of
//                    <total>` at the end
//   index restore    moves every recording in the card's archive back to its folder, then starts a Scan files, which
//                    lists them; answers `@index restored <n>`, before that scan ends
//   index scan       lists the card's recordings and todos folders with FatFS, one hold of the bus each, opening no
//                    file, then finds its first and last file again by name, as opening one would; answers
//                    `@index scan <folder> <files> files in <ms> ms, <sized> sized, <dated> dated, first <name>
//                    <bytes> B <yyyy-mm-dd hh:mm:ss>; found first in <ms> ms, last in <ms> ms` for each, `-` for a
//                    find not timed, `@index scan <folder> 0 files in <ms> ms` for an empty one, or
//                    `@index scan <folder> error <why>`
//   index scan files starts Scan files on its own task; answers `@index scan files started`, then `@index scan files
//                    reading <read> of <total>, <found> found, <unread> unread` before each hold of the recordings and
//                    the same line with how it ended, `done`, `none`, `stopped`, `nocard`, `pulled` or `failed`
//   index scan stop  stops it; answers `@index scan files stopping`
//
// Any other line answers `@index error <why> (try: index forget [told]|count|archive|restore|scan [files|stop])` and
// changes nothing. `forget` and `count` read no card: they take only the archive's own mutex. `restore` reads and moves the
// card's files on the console's task, five a hold of the bus; `archive` moves them on Archive's. `scan` reads the card
// on the console's task, and `scan files` on the scan's; neither changes anything on it.
#include "index_bench.h"

#ifdef CONFIG_FOLLOUP_BENCH_INDEX_WORD

#include <cstdio>
#include <cstring>

#include "app_hooks.h"
#include "esp_err.h"
#include "recording_archive_service.h"
#include "storage_service.h"
#include "unseen_card.h"

namespace folloup::index_bench {
namespace {

namespace archive = recording_archive_service;

constexpr const char *kUsage = "(try: index forget [told]|count|archive|restore|scan [files|stop])";

// Microseconds as milliseconds to a tenth, or "-" for a time not taken.
const char *Ms(int64_t us, char *out, size_t size)
{
    if (us < 0) {
        std::snprintf(out, size, "-");
    } else {
        std::snprintf(out, size, "%lld.%01lld", static_cast<long long>(us / 1000),
                      static_cast<long long>(us % 1000 / 100));
    }
    return out;
}

// One folder's line: what FatFS's entries gave, with the first file's FAT date and time unpacked, and how long the
// first and the last file took to find by name.
void ScanFolder(const char *folder)
{
    storage_service::FolderListing listing;
    const esp_err_t err = storage_service::ListFolder(folder, &listing);
    if (err != ESP_OK) {
        std::printf("@index scan %s error %s\n", folder, esp_err_to_name(err));
        return;
    }
    if (listing.files == 0) {
        char whole[16];
        std::printf("@index scan %s 0 files in %s ms\n", folder, Ms(listing.elapsed_us, whole, sizeof whole));
        return;
    }
    const unsigned date = listing.sample_date;
    const unsigned time = listing.sample_time;
    char whole[16], first[16], last[16];
    std::printf("@index scan %s %d files in %s ms, %d sized, %d dated, first %s %lu B "
                "%04u-%02u-%02u %02u:%02u:%02u; found first in %s ms, last in %s ms\n",
                folder, listing.files, Ms(listing.elapsed_us, whole, sizeof whole), listing.sized, listing.dated,
                listing.sample_name, static_cast<unsigned long>(listing.sample_size),
                1980 + (date >> 9), (date >> 5) & 0x0F, date & 0x1F, time >> 11, (time >> 5) & 0x3F,
                (time & 0x1F) * 2, Ms(listing.first_stamp_us, first, sizeof first),
                Ms(listing.last_stamp_us, last, sizeof last));
}

const char *OutcomeName(archive::ArchiveOutcome outcome)
{
    switch (outcome) {
    case archive::ArchiveOutcome::kMoving:
        return "moving";
    case archive::ArchiveOutcome::kDone:
        return "done";
    case archive::ArchiveOutcome::kNothing:
        return "nothing";
    case archive::ArchiveOutcome::kNoCard:
        return "nocard";
    case archive::ArchiveOutcome::kStopped:
        return "stopped";
    case archive::ArchiveOutcome::kFailed:
        return "failed";
    }
    return "unknown";
}

// On Archive's task: a line the bench reads for each hold and for the end.
void OnArchive(const archive::ArchiveProgress &progress, void *)
{
    std::printf("@index archive %s %d of %d\n", OutcomeName(progress.outcome), progress.moved, progress.total);
    std::fflush(stdout);
}

const char *OutcomeName(archive::ScanOutcome outcome)
{
    switch (outcome) {
    case archive::ScanOutcome::kReading:
        return "reading";
    case archive::ScanOutcome::kDone:
        return "done";
    case archive::ScanOutcome::kNone:
        return "none";
    case archive::ScanOutcome::kStopped:
        return "stopped";
    case archive::ScanOutcome::kNoCard:
        return "nocard";
    case archive::ScanOutcome::kPulled:
        return "pulled";
    case archive::ScanOutcome::kFailed:
        return "failed";
    }
    return "unknown";
}

// On the scan's task, as OnArchive on Archive's.
void OnScan(const archive::ScanProgress &progress, void *)
{
    std::printf("@index scan files %s %d of %d, %d found, %d unread\n", OutcomeName(progress.outcome), progress.read,
                progress.total, progress.found, progress.unread);
    std::fflush(stdout);
}

void ConsoleIndex(const char *arg)
{
    const char *sub = arg == nullptr ? "" : arg;
    if (std::strcmp(sub, "forget") == 0) {
        archive::InvalidateIndex();
        std::printf("@index forgotten\n");
    } else if (std::strcmp(sub, "forget told") == 0) {
        std::printf(unseen_card::EraseTold() ? "@index told forgotten\n" : "@index error the cards told not erased\n");
    } else if (std::strcmp(sub, "count") == 0) {
        std::printf("@index archivable %d\n", archive::CountArchivable());
    } else if (std::strcmp(sub, "archive") == 0) {
        if (archive::StartArchive(OnArchive, nullptr)) {
            std::printf("@index archive started\n");
        } else {
            std::printf("@index error archive did not start\n");  // one already running, or no task
        }
    } else if (std::strcmp(sub, "restore") == 0) {
        std::printf("@index restored %d\n", archive::RestoreArchived());
    } else if (std::strcmp(sub, "scan") == 0) {
        ScanFolder("recordings");
        ScanFolder("todos");
    } else if (std::strcmp(sub, "scan files") == 0) {
        // One already running, an Archive running, or no task.
        std::printf(archive::StartScan(OnScan, nullptr) ? "@index scan files started\n"
                                                        : "@index error scan did not start\n");
    } else if (std::strcmp(sub, "scan stop") == 0) {
        std::printf(archive::StopScan() ? "@index scan files stopping\n" : "@index error no scan to stop\n");
    } else {
        std::printf("@index error %s %s\n", sub[0] == '\0' ? "no subword" : "unknown subword", kUsage);
    }
    std::fflush(stdout);
}

}  // namespace

void Install()
{
    app_hooks::OnConsoleWord("index", ConsoleIndex);
}

}  // namespace folloup::index_bench

#endif  // CONFIG_FOLLOUP_BENCH_INDEX_WORD
