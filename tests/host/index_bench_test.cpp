// Host test of the archive's bench word (components/folloup/index_bench.cpp), on the computer with no board: the
// `index` console word against a stand-in for the archive. It checks that `index forget` asks the archive for a check
// of the card once and answers `@index forgotten`, that `index forget told` erases the cards told, that `index count`, `index archive` and `index restore` answer what the archive
// returned in the bench's lines, that `index scan` answers each folder the storage service listed, with the first
// file's FAT date and time unpacked, or the folder's error, that `index scan files` and `index scan stop` start and
// stop Scan files and print its reports, and that `index` alone or with another subword answers its error with the
// usage and changes nothing (APP_ARCHITECTURE §12).
// host-sources: tests/host/stubs/bench/index_bench.cpp components/app_hooks/app_hooks.cpp
// Build and run: bash tests/host/run.sh index_bench

#include <unistd.h>

#include <cstdio>
#include <string>

#include "app_hooks.h"
#include "recording_archive_service.h"
#include "storage_service.h"

#define CONFIG_FOLLOUP_BENCH_INDEX_WORD 1
#include "../../components/folloup/index_bench.h"

namespace {

int s_failures = 0;
int s_checks = 0;
int s_forgotten = 0;  // the stand-in archive's InvalidateIndex calls

void Check(bool ok, const std::string &what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::fprintf(stderr, "FAIL  %s\n", what.c_str());
    }
}

// Runs one console line and returns what it printed.
std::string Run(const char *line)
{
    std::fflush(stdout);
    FILE *out = std::tmpfile();
    const int saved = dup(STDOUT_FILENO);
    dup2(fileno(out), STDOUT_FILENO);
    const bool ran = app_hooks::RunConsoleWord(line);
    std::fflush(stdout);
    dup2(saved, STDOUT_FILENO);
    close(saved);
    std::string text;
    std::rewind(out);
    char chunk[256];
    size_t n = 0;
    while ((n = std::fread(chunk, 1, sizeof chunk, out)) > 0) {
        text.append(chunk, n);
    }
    std::fclose(out);
    Check(ran, std::string("the console takes \"") + line + "\"");
    return text;
}

int s_told_erased = 0;  // EraseTold calls
bool s_erase_ok = true;

}  // namespace

namespace folloup::unseen_card {
bool EraseTold()
{
    ++s_told_erased;
    return s_erase_ok;
}
}  // namespace folloup::unseen_card

namespace recording_archive_service {
int s_starts = 0;     // StartArchive calls
int s_restores = 0;    // RestoreArchived calls
bool s_busy = false;   // StartArchive refuses, one already running

void InvalidateIndex()
{
    ++s_forgotten;
}

int CountArchivable()
{
    return 7;
}

// Archive as the stand-in runs it: inline, one hold and then the end, as the real task reports them.
bool StartArchive(ArchiveHandler handler, void *context)
{
    ++s_starts;
    if (s_busy) {
        return false;
    }
    handler({.outcome = ArchiveOutcome::kMoving, .moved = 10, .total = 12}, context);
    handler({.outcome = ArchiveOutcome::kStopped, .moved = 11, .total = 12}, context);
    return true;
}

int s_scans = 0;          // StartScan calls
bool s_scanning = false;  // StopScan finds a scan to stop

// A scan as the stand-in runs it: inline, each outcome's line in turn.
bool StartScan(ScanHandler handler, void *context)
{
    ++s_scans;
    if (s_busy) {
        return false;
    }
    handler({.outcome = ScanOutcome::kReading, .read = 0, .total = 12}, context);
    handler({.outcome = ScanOutcome::kDone, .read = 12, .total = 12, .found = 11, .unread = 1}, context);
    for (const ScanOutcome outcome : {ScanOutcome::kNone, ScanOutcome::kStopped, ScanOutcome::kNoCard,
                                      ScanOutcome::kPulled, ScanOutcome::kFailed}) {
        handler({.outcome = outcome}, context);
    }
    return true;
}

bool StopScan()
{
    return s_scanning;
}

int RestoreArchived()
{
    ++s_restores;
    return 105;
}
}  // namespace recording_archive_service

namespace storage_service {
std::string s_listed;      // the folders ListFolder was asked for, in order
bool s_todos_empty = false;  // the todos folder lists with no files; else it fails

// The recordings folder listed, 2026-12-30 14:07:22 its first file's time; the todos folder failed, or empty.
esp_err_t ListFolder(const char *folder, FolderListing *listing)
{
    s_listed += std::string(folder) + ";";
    *listing = {};
    if (std::string(folder) != "recordings") {
        listing->elapsed_us = 2'340;
        return s_todos_empty ? ESP_OK : ESP_FAIL;
    }
    listing->files = 618;
    listing->sized = 412;
    listing->dated = 618;
    listing->elapsed_us = 168'470;
    listing->first_stamp_us = 1'250;
    listing->last_stamp_us = -1;  // not timed: the bench line says "-"
    listing->sample_size = 48044;
    listing->sample_date = static_cast<uint16_t>(46 << 9 | 12 << 5 | 30);
    listing->sample_time = static_cast<uint16_t>(14 << 11 | 7 << 5 | 11);
    std::snprintf(listing->sample_name, sizeof listing->sample_name, "%s", "rec_1_2.wav");
    return ESP_OK;
}
}  // namespace storage_service

// `index scan files` and `index scan stop`, begun with the archive busy.
void TestScanFiles()
{
    namespace archive = recording_archive_service;
    Check(Run("index scan files") == "@index error scan did not start\n", "a scan the archive refuses is refused");
    archive::s_busy = false;
    const std::string files = Run("index scan files");
    const auto ended = [](const char *how) {
        return "@index scan files " + std::string(how) + " 0 of 0, 0 found, 0 unread\n";
    };
    Check(files == "@index scan files reading 0 of 12, 0 found, 0 unread\n"
                   "@index scan files done 12 of 12, 11 found, 1 unread\n" +
                       ended("none") + ended("stopped") + ended("nocard") + ended("pulled") + ended("failed") +
                       "@index scan files started\n",
          "index scan files prints each hold and the end, by its outcome's name: " + files);
    Check(archive::s_scans == 2, "and each line asked once");
    Check(Run("index scan stop") == "@index error no scan to stop\n", "index scan stop with none running says so");
    archive::s_scanning = true;
    Check(Run("index scan stop") == "@index scan files stopping\n", "and with one, that it is stopping");
}

int main()
{
    namespace archive = recording_archive_service;
    folloup::index_bench::Install();

    Check(Run("index forget") == "@index forgotten\n", "index forget answers that a check is asked for");
    Check(s_forgotten == 1 && s_told_erased == 0, "and asks for it once");
    Check(Run("index forget told") == "@index told forgotten\n" && s_told_erased == 1 && s_forgotten == 1,
          "index forget told erases the cards told, and asks for no check");
    s_erase_ok = false;
    Check(Run("index forget told") == "@index error the cards told not erased\n", "and says when it could not");

    Check(Run("index count") == "@index archivable 7\n", "index count answers what Archive would move");

    const std::string ran = Run("index archive");
    Check(ran == "@index archive moving 10 of 12\n@index archive stopped 11 of 12\n@index archive started\n",
          "index archive prints each hold and the end, by its outcome's name: " + ran);
    archive::s_busy = true;
    Check(Run("index archive") == "@index error archive did not start\n", "an Archive already running is refused");
    Check(archive::s_starts == 2, "and each line asked once");

    Check(Run("index restore") == "@index restored 105\n", "index restore answers how many moved back");
    Check(archive::s_restores == 1, "and restores once");

    const std::string scanned = Run("index scan");
    Check(scanned == "@index scan recordings 618 files in 168.4 ms, 412 sized, 618 dated, first rec_1_2.wav 48044 B "
                     "2026-12-30 14:07:22; found first in 1.2 ms, last in - ms\n@index scan todos error ESP_FAIL\n",
          "index scan answers each folder's listing, its first file's date unpacked, the times to find the first and "
          "the last file, and a folder that failed: " +
              scanned);
    Check(storage_service::s_listed == "recordings;todos;", "and lists the recordings folder, then todos");
    storage_service::s_todos_empty = true;
    const std::string empty = Run("index scan");
    Check(empty.ends_with("\n@index scan todos 0 files in 2.3 ms\n"),
          "an empty folder answers its count and time, with no first file: " + empty);

    TestScanFiles();

    const char *usage = "(try: index forget [told]|count|archive|restore|scan [files|stop])\n";
    const std::string alone = Run("index");
    Check(alone == std::string("@index error no subword ") + usage, "index alone answers its usage: " + alone);
    const std::string other = Run("index drop");
    Check(other == std::string("@index error unknown subword ") + usage,
          "another subword answers its usage: " + other);
    Check(Run("index forget now") == std::string("@index error unknown subword ") + usage,
          "forget with more after it is refused");
    Check(s_forgotten == 1 && archive::s_restores == 1, "a refused line sets nothing aside and moves nothing");

    std::printf("index_bench test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
