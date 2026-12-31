// Host test of the archive's bench word (components/folloup/index_bench.cpp), on the computer with no board: the
// `index` console word against a stand-in for the archive. It checks that `index forget` sets the archive's index aside
// once and answers `@index forgotten`, that `index count`, `index archive` and `index restore` answer what the archive
// returned in the bench's lines, and that `index` alone or with another subword answers its error with the usage and
// changes nothing (APP_ARCHITECTURE §12).
// host-sources: tests/host/stubs/bench/index_bench.cpp components/app_hooks/app_hooks.cpp
// Build and run: bash tests/host/run.sh index_bench

#include <unistd.h>

#include <cstdio>
#include <string>

#include "app_hooks.h"
#include "recording_archive_service.h"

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

}  // namespace

namespace recording_archive_service {
int s_starts = 0;      // StartArchive calls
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

int RestoreArchived()
{
    ++s_restores;
    return 105;
}
}  // namespace recording_archive_service

int main()
{
    namespace archive = recording_archive_service;
    folloup::index_bench::Install();

    Check(Run("index forget") == "@index forgotten\n", "index forget answers that the index is set aside");
    Check(s_forgotten == 1, "and sets it aside once");

    Check(Run("index count") == "@index archivable 7\n", "index count answers what Archive would move");

    const std::string ran = Run("index archive");
    Check(ran == "@index archive moving 10 of 12\n@index archive stopped 11 of 12\n@index archive started\n",
          "index archive prints each hold and the end, by its outcome's name: " + ran);
    archive::s_busy = true;
    Check(Run("index archive") == "@index error archive did not start\n", "an Archive already running is refused");
    Check(archive::s_starts == 2, "and each line asked once");

    Check(Run("index restore") == "@index restored 105\n", "index restore answers how many moved back");
    Check(archive::s_restores == 1, "and restores once");

    const char *usage = "(try: index forget|count|archive|restore)\n";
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
