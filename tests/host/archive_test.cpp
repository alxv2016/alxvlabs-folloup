// Host test of the recording archive (components/recording_archive_service) against a real folder on the computer,
// with no board: the storage service is stood in for by a mkdtemp folder as the card's mount point, and the archive's
// own code writes, scans, lists, marks, loads and moves to the trash there with cJSON's real source
// (FOLLOUP_UI_PORT §19). It checks that a save lands in recordings/ or todos/ by its tag, that the scan's counts follow
// each save, mark and delete, that a delete moves the files to trash/<folder>/ and never overwrites one there, that a
// corrupt metadata file is skipped, that an absent folder lists as empty with ESP_OK, that a failed scan keeps the
// counts it had, and that the event handler fires when a count changes.
// host-sources: components/recording_archive_service/recording_archive_service.cpp
// host-sources: components/recording_service/recording_service.cpp managed_components/espressif__cjson/cJSON/cJSON.c
// Build and run: bash tests/host/run.sh archive

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <unistd.h>
#include <vector>

#include "esp_timer.h"
#include "freertos/task.h"
#include "recording_archive_service.h"
#include "recording_service.h"
#include "storage_service.h"

namespace fs = std::filesystem;
namespace archive = recording_archive_service;

namespace {

int s_failures = 0;
int s_checks = 0;

void Check(bool ok, const std::string &what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL  %s\n", what.c_str());
    }
}

// The card as the stand-in storage service has it: the folder it mounts at, and whether a handler's run fails.
std::string s_mount;
bool s_card_fails = false;

// Each event the archive sent, with the counts it carried.
std::vector<archive::Snapshot> s_events;

void OnEvent(const archive::Event &event, void *context)
{
    Check(context == &s_events, "the handler gets the context it was set with");
    s_events.push_back(event.snapshot);
}

// RefreshAsync's worker, run inline on the test's thread, so its scan has ended when RefreshAsync returns.
BaseType_t RunInline(void (*task)(void *), const char *, void *arg)
{
    task(arg);
    return pdPASS;
}

// A new recording id each save: the archive names one by the time since boot.
void Tick()
{
    host_stub::g_now_us += 1500000;
}

bool Exists(const fs::path &path)
{
    std::error_code ec;
    return fs::exists(path, ec);
}

std::string ReadAll(const fs::path &path)
{
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

void WriteAll(const fs::path &path, const std::string &text)
{
    std::ofstream out(path, std::ios::binary);
    out << text;
}

archive::SaveResult Save(archive::RecordingTag tag)
{
    Tick();
    archive::SaveOptions options;
    options.tag = tag;
    // A second of silence at the microphone's 16 kHz, saved as a recording is.
    recording_service::RecordedClip::ChunkList chunks;
    chunks.emplace_back(16000, int16_t{0});
    const recording_service::RecordedClip second(16000, 16000, std::move(chunks));
    return archive::SaveClip(second, options);
}

bool Counts(const archive::Snapshot &s, int recordings, int notes, int todos, int done, int followups)
{
    return s.available && s.recording_count == recordings && s.notes_recording_count == notes &&
           s.todo_recording_count == todos && s.completed_todo_count == done &&
           s.incomplete_todo_count == todos - done && s.follow_up_recording_count == followups;
}

}  // namespace

// --- The stand-in storage service: only the call the archive makes ---------------------------------------------------

namespace storage_service {
esp_err_t RunWithMountedFilesystem(MountedFilesystemHandler handler, void *context)
{
    if (s_card_fails) {
        return ESP_FAIL;
    }
    return handler(s_mount.c_str(), context);
}
}  // namespace storage_service

namespace {

void TestEmptyCard()
{
    archive::Init();
    archive::SetEventHandler(OnEvent, &s_events);
    Check(archive::GetSnapshot().initialized && !archive::GetSnapshot().available, "Init: initialized, no counts yet");

    // A card with neither folder yet: the scan reads it as empty, and the listing too, with ESP_OK.
    Check(archive::Refresh(), "an empty card scans");
    Check(Counts(archive::GetSnapshot(), 0, 0, 0, 0, 0), "an empty card counts nothing");
    Check(s_events.size() == 1, "Refresh tells the handler");
    esp_err_t status = ESP_FAIL;
    Check(archive::ListRecordings(&status).empty() && status == ESP_OK, "absent folders list as empty with ESP_OK");

    // The scan that runs on a worker tells the handler only of a change: none here.
    archive::RefreshAsync();
    Check(s_events.size() == 1, "RefreshAsync with nothing changed sends no event");
}

void TestSaves(std::string *note_id, std::string *task_id, std::string *idea_id)
{
    const fs::path root = s_mount;
    s_events.clear();
    const archive::SaveResult note = Save(archive::RecordingTag::kNote);
    Check(note.success && note.clip_saved && note.metadata_saved, "a Note saves");
    Check(Exists(root / "recordings" / (note.recording_id + ".wav")), "a Note's .wav is in recordings/");
    Check(Exists(root / "recordings" / (note.recording_id + ".json")), "a Note's .json is in recordings/");
    Check(fs::file_size(root / "recordings" / (note.recording_id + ".wav")) == 44 + 32000,
          "a second at 16 kHz is a 44-byte header and 32000 bytes of samples");
    Check(ReadAll(root / "recordings" / (note.recording_id + ".json")).find("\"tag\":\"note\"") != std::string::npos,
          "a Note's metadata says note");
    Check(s_events.size() == 1 && Counts(s_events.back(), 1, 1, 0, 0, 0), "a save tells the handler its counts");

    const archive::SaveResult task = Save(archive::RecordingTag::kTask);
    Check(task.success && Exists(root / "todos" / (task.recording_id + ".wav")) &&
              Exists(root / "todos" / (task.recording_id + ".json")),
          "a To-do's files are in todos/");
    Check(!Exists(root / "recordings" / (task.recording_id + ".wav")), "a To-do is not in recordings/");

    const archive::SaveResult idea = Save(archive::RecordingTag::kIdea);
    Check(idea.success && Exists(root / "recordings" / (idea.recording_id + ".json")), "an Idea is in recordings/");
    Check(note.recording_id != task.recording_id && task.recording_id != idea.recording_id, "each save has its own id");

    Check(Counts(archive::GetSnapshot(), 3, 2, 1, 0, 0), "three saved: two notes, one open to-do");

    const recording_service::RecordedClip empty(16000, 0, {});
    Check(archive::SaveClip(empty).error_code == "empty_audio", "an empty clip is refused");
    *note_id = note.recording_id;
    *task_id = task.recording_id;
    *idea_id = idea.recording_id;
}

void TestMarks(const std::string &note_id, const std::string &task_id, const std::string &idea_id)
{
    s_events.clear();
    Check(archive::MarkRecordingCompleted(task_id, true), "a To-do is marked done");
    Check(Counts(archive::GetSnapshot(), 3, 2, 1, 1, 0), "the done count follows the mark");
    Check(!s_events.empty() && s_events.back().completed_todo_count == 1, "the handler hears the to-do done");

    Check(archive::MarkRecordingFollowUp(note_id, true, false), "a Note is made a follow-up");
    Check(Counts(archive::GetSnapshot(), 3, 2, 1, 1, 1), "the follow-up count follows the mark");
    Check(s_events.back().follow_up_recording_count == 1, "the handler hears the follow-up");
    // A completed follow-up stays a row of Follow-ups, so it is still counted, whichever of the flags is set: the old's
    // complete cleared `follow_up`, the port's keeps it (FOLLOUP_UI_PORT §5).
    Check(archive::MarkRecordingFollowUp(note_id, false, true), "a follow-up is completed as the old did");
    Check(Counts(archive::GetSnapshot(), 3, 2, 1, 1, 1), "a completed follow-up is still counted");
    Check(archive::MarkRecordingFollowUp(note_id, true, false), "and made open again");

    Check(archive::MarkRecordingCompleted(task_id, false), "a To-do is marked open again");
    Check(Counts(archive::GetSnapshot(), 3, 2, 1, 0, 1), "the to-do is open again");

    Check(!archive::MarkRecordingCompleted("rec_missing", true), "a mark on a recording not on the card fails");
    Check(!archive::MarkRecordingFollowUp("", true, false), "a mark with no id fails");

    // A tag changed in place: the Idea stays in recordings/ and is counted as a To-do.
    Check(archive::UpdateRecordingTag(idea_id, archive::RecordingTag::kTask), "an Idea is made a To-do");
    Check(Exists(fs::path(s_mount) / "recordings" / (idea_id + ".json")), "a retagged recording stays where it was");
    Check(Counts(archive::GetSnapshot(), 3, 1, 2, 0, 1), "a retagged recording moves between the counts");
    Check(archive::UpdateRecordingTag(idea_id, archive::RecordingTag::kIdea), "and back to an Idea");
}

void TestTranscriptAndLoad(const std::string &note_id)
{
    const archive::SaveResult saved = archive::SaveTranscript(note_id, "Buy milk");
    Check(saved.success && saved.transcript_saved && saved.metadata_saved, "a transcript saves");
    Check(ReadAll(fs::path(s_mount) / "recordings" / (note_id + ".txt")) == "Buy milk", "the .txt holds the words");
    esp_err_t status = ESP_FAIL;
    const std::vector<archive::RecordingEntry> entries = archive::ListRecordings(&status);
    Check(status == ESP_OK && entries.size() == 3, "the listing has the three recordings");
    bool found = false;
    for (const archive::RecordingEntry &entry : entries) {
        if (entry.recording_id == note_id) {
            found = true;
            Check(entry.metadata.has_transcript && entry.transcript_text == "Buy milk",
                  "the listing reads the transcript with its metadata");
            Check(entry.metadata.follow_up && entry.metadata.tag == archive::RecordingTag::kNote,
                  "the listing reads the marks back");
            Check(entry.metadata.duration_ms == 1000, "the listing reads the duration back");
        }
    }
    Check(found, "the Note is listed");
    Check(archive::SaveTranscript("rec_missing", "x").error_code == "recording_not_found",
          "a transcript for no recording is refused");

    const recording_service::RecordedClipPtr clip = archive::LoadClip(note_id);
    Check(clip != nullptr && clip->sample_count() == 16000 && clip->sample_rate_hz() == 16000,
          "a saved clip loads back whole");
    Check(archive::LoadClip("rec_missing") == nullptr, "a clip not on the card loads as nothing");
}

void TestCorruptMetadata()
{
    // A metadata file that is not JSON: neither counted nor listed, and the rest still are.
    WriteAll(fs::path(s_mount) / "recordings" / "rec_bad.json", "{not json");
    WriteAll(fs::path(s_mount) / "todos" / "notes.txt", "not metadata");
    s_events.clear();
    Check(archive::Refresh(), "a card with a corrupt file still scans");
    Check(Counts(archive::GetSnapshot(), 3, 2, 1, 0, 1), "a corrupt .json is not counted");
    esp_err_t status = ESP_FAIL;
    Check(archive::ListRecordings(&status).size() == 3 && status == ESP_OK, "a corrupt .json is not listed");

    // A file written behind the archive's back is a change the worker's scan tells.
    archive::RefreshAsync();
    Check(s_events.size() == 1, "Refresh always tells the handler; RefreshAsync with no change does not add to it");
    WriteAll(fs::path(s_mount) / "todos" / "rec_extra.json", "{\"tag\":\"task\",\"completed\":true}");
    archive::RefreshAsync();
    Check(s_events.size() == 2 && Counts(s_events.back(), 4, 2, 2, 1, 1), "RefreshAsync tells a changed count");
    std::error_code ec;
    fs::remove(fs::path(s_mount) / "todos" / "rec_extra.json", ec);
    archive::RefreshAsync();
    Check(s_events.size() == 3 && Counts(s_events.back(), 3, 2, 1, 0, 1), "and tells it going back");
}

void TestFailedScanKeepsCounts()
{
    s_events.clear();
    s_card_fails = true;
    Check(!archive::Refresh(), "a scan the card fails reports it");
    Check(Counts(archive::GetSnapshot(), 3, 2, 1, 0, 1), "a failed scan keeps the counts it had");
    Check(s_events.empty(), "a failed scan sends no event");
    esp_err_t status = ESP_OK;
    Check(archive::ListRecordings(&status).empty() && status == ESP_FAIL, "a failed listing says so");
    s_card_fails = false;
}

void TestDelete(const std::string &note_id, const std::string &task_id)
{
    const fs::path root = s_mount;
    const std::uintmax_t wav_size = fs::file_size(root / "recordings" / (note_id + ".wav"));
    s_events.clear();
    Check(archive::DeleteRecording(note_id), "a Note is deleted");
    for (const char *suffix : {".wav", ".json", ".txt"}) {
        Check(!Exists(root / "recordings" / (note_id + suffix)), std::string("a deleted ") + suffix + " leaves");
        Check(Exists(root / "trash" / "recordings" / (note_id + suffix)),
              std::string("a deleted ") + suffix + " is in trash/recordings/");
    }
    Check(fs::file_size(root / "trash" / "recordings" / (note_id + ".wav")) == wav_size, "moved, not rewritten");
    Check(Counts(archive::GetSnapshot(), 2, 1, 1, 0, 0), "a deleted recording leaves the counts");
    Check(!s_events.empty() && s_events.back().recording_count == 2, "the handler hears the delete");
    Check(archive::DeleteRecording(note_id), "deleting what is already gone succeeds");

    // A To-do whose id is already in the trash: refused, and neither copy is touched.
    std::error_code ec;
    fs::create_directories(root / "trash" / "todos", ec);
    WriteAll(root / "trash" / "todos" / (task_id + ".json"), "older");
    Check(!archive::DeleteRecording(task_id), "a delete onto a file in the trash is refused");
    Check(ReadAll(root / "trash" / "todos" / (task_id + ".json")) == "older", "the file in the trash is kept");
    Check(Exists(root / "todos" / (task_id + ".wav")) && Exists(root / "todos" / (task_id + ".json")),
          "the refused recording stays in todos/");
    Check(Counts(archive::GetSnapshot(), 2, 1, 1, 0, 0), "a refused delete leaves the counts");
    fs::remove(root / "trash" / "todos" / (task_id + ".json"), ec);
    Check(archive::DeleteRecording(task_id) && Exists(root / "trash" / "todos" / (task_id + ".wav")),
          "with the trash clear, the To-do moves to trash/todos/");
    Check(Counts(archive::GetSnapshot(), 1, 1, 0, 0, 0), "one Idea left");
}

void TestResetForFormat()
{
    s_events.clear();
    archive::ResetForFormat();
    Check(Counts(archive::GetSnapshot(), 0, 0, 0, 0, 0), "after a format the counts are empty");
    Check(s_events.size() == 1 && Counts(s_events.back(), 0, 0, 0, 0, 0), "and the handler hears it");
}

}  // namespace

int main()
{
    std::error_code ec;
    std::string folder = (fs::temp_directory_path(ec) / "folloup_archive_XXXXXX").string();
    if (ec || mkdtemp(folder.data()) == nullptr) {
        std::printf("archive test: no temporary folder\n");
        return 1;
    }
    s_mount = folder;
    host_stub::g_task_create = RunInline;

    std::string note_id, task_id, idea_id;
    TestEmptyCard();
    TestSaves(&note_id, &task_id, &idea_id);
    TestMarks(note_id, task_id, idea_id);
    TestTranscriptAndLoad(note_id);
    TestCorruptMetadata();
    TestFailedScanKeepsCounts();
    TestDelete(note_id, task_id);
    TestResetForFormat();

    fs::remove_all(folder, ec);
    std::printf("archive test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
