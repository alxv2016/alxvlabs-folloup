// The archive's bench word (APP_ARCHITECTURE §4): the index set aside as a wake from the chip's light sleep sets it
// aside, with no sleep, so the next write scans the card on the refresh worker and logs the stack it left; and Archive
// driven, counted and undone with no Settings button.
//
//   index forget     sets the index aside; answers `@index forgotten`
//   index count      answers `@index archivable <n>`, what Archive would move now, -1 when the card is not read
//   index archive    starts Archive on its own task; answers `@index archive started`, then `@index archive moving
//                    <moved> of <total>` before each hold after the first and `@index archive <outcome> <moved> of
//                    <total>` at the end
//   index restore    moves every recording in the card's archive back to its list; answers `@index restored <n>`
//
// Any other line answers `@index error <why> (try: index forget|count|archive|restore)` and changes nothing. `forget`
// and `count` read no card: they take only the archive's own mutex. `restore` reads and moves the card's files on the
// console's task, five a hold of the bus; `archive` moves them on Archive's.
#include "index_bench.h"

#ifdef CONFIG_FOLLOUP_BENCH_INDEX_WORD

#include <cstdio>
#include <cstring>

#include "app_hooks.h"
#include "recording_archive_service.h"

namespace folloup::index_bench {
namespace {

namespace archive = recording_archive_service;

constexpr const char *kUsage = "(try: index forget|count|archive|restore)";

const char *OutcomeName(archive::ArchiveOutcome outcome)
{
    switch (outcome) {
    case archive::ArchiveOutcome::kMoving:
        return "moving";
    case archive::ArchiveOutcome::kDone:
        return "done";
    case archive::ArchiveOutcome::kNothing:
        return "nothing";
    case archive::ArchiveOutcome::kUnread:
        return "unread";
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

void ConsoleIndex(const char *arg)
{
    const char *sub = arg == nullptr ? "" : arg;
    if (std::strcmp(sub, "forget") == 0) {
        archive::InvalidateIndex();
        std::printf("@index forgotten\n");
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
