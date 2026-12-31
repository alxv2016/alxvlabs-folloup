// Host test of the cards the person has been told of (components/folloup/unseen_card.cpp), on the computer with no
// board: the archive's unseen card and NVS are stand-ins the test sets. It checks that a card is told once and kept so
// through a restart, that a card the archive knows is never told, that the last eight are kept and the oldest makes
// room, that a card with no serial is told once a boot and kept nowhere, that a write NVS refuses and a record of
// another size are no worse than a card told once more, and that the bench's erase has the next boot tell again
// (APP_ARCHITECTURE §12, A card not seen before).
// host-sources: tests/host/stubs/bench/unseen_card.cpp
// Build and run: bash tests/host/run.sh unseen_card

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#define CONFIG_FOLLOUP_BENCH_INDEX_WORD 1
#include "../../components/folloup/unseen_card.h"
#include "nvs.h"
#include "recording_archive_service.h"

namespace unseen_card = folloup::unseen_card;

namespace {

int s_failures = 0, s_checks = 0;

void Check(bool ok, const std::string &what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL  %s\n", what.c_str());
    }
}

bool s_unseen = false;       // the card in was never listed
uint64_t s_card = 0;         // its identity
std::vector<uint8_t> s_kept;  // NVS's app_state/scan_told; empty with none
esp_err_t s_write_err = ESP_OK;
int s_writes = 0;

void PutCard(uint64_t card, bool unseen = true)
{
    s_card = card;
    s_unseen = unseen;
}

// The card in is told of as the news does it: only when it is untold. Whether it was.
bool Tell()
{
    if (!unseen_card::Untold()) {
        return false;
    }
    unseen_card::MarkTold();
    return true;
}

}  // namespace

namespace recording_archive_service {
bool UnseenCard(uint64_t *card)
{
    if (s_unseen) {
        *card = s_card;
    }
    return s_unseen;
}
}  // namespace recording_archive_service

esp_err_t nvs_open(const char *name_space, nvs_open_mode_t, nvs_handle_t *out_handle)
{
    *out_handle = 7;
    return std::string(name_space) == "app_state" ? ESP_OK : ESP_ERR_NVS_NOT_FOUND;
}
esp_err_t nvs_get_blob(nvs_handle_t, const char *key, void *out_value, size_t *length)
{
    if (std::string(key) != "scan_told" || s_kept.empty() || s_kept.size() > *length) {
        return ESP_ERR_NVS_NOT_FOUND;
    }
    std::memcpy(out_value, s_kept.data(), s_kept.size());
    *length = s_kept.size();
    return ESP_OK;
}
esp_err_t nvs_set_blob(nvs_handle_t, const char *key, const void *value, size_t length)
{
    ++s_writes;
    if (s_write_err == ESP_OK && std::string(key) == "scan_told") {
        const auto *bytes = static_cast<const uint8_t *>(value);
        s_kept.assign(bytes, bytes + length);
    }
    return s_write_err;
}
esp_err_t nvs_erase_key(nvs_handle_t, const char *key)
{
    if (std::string(key) != "scan_told" || s_kept.empty()) {
        return ESP_ERR_NVS_NOT_FOUND;
    }
    s_kept.clear();
    return ESP_OK;
}
esp_err_t nvs_commit(nvs_handle_t) { return ESP_OK; }
void nvs_close(nvs_handle_t) {}

namespace {

void TestToldOnce()
{
    unseen_card::Load();
    PutCard(5, false);
    Check(!Tell() && s_writes == 0, "a card the archive knows is not told");
    PutCard(5);
    Check(unseen_card::Untold() && unseen_card::Untold(), "a card never listed is untold until it is marked");
    Check(Tell() && !Tell() && s_writes == 1, "it is told once, and kept with one write");
    unseen_card::MarkTold();
    Check(s_writes == 1, "marked again it writes nothing");
    unseen_card::Load();
    Check(!Tell(), "nor is it told after a restart");
}

void TestLastEightKept()
{
    for (uint64_t card = 11; card < 11 + unseen_card::kCards; ++card) {
        PutCard(card);
        Check(Tell(), "card " + std::to_string(card) + " is told");
    }
    unseen_card::Load();
    PutCard(11);
    Check(!Tell(), "the first of the last eight is still known");
    PutCard(5);
    Check(Tell(), "the one before them made room, so it is told again");
    PutCard(11);
    Check(Tell(), "and takes the oldest one's place");
}

void TestNoSerial()
{
    const int writes = s_writes;
    PutCard(0);
    Check(Tell() && !Tell() && s_writes == writes, "a card with no serial is told once, and kept nowhere");
    unseen_card::Load();
    Check(Tell(), "and again after a restart");
}

void TestNotKept()
{
    PutCard(99);
    s_write_err = ESP_FAIL;
    Check(Tell() && !Tell(), "with NVS refusing the write it is told once this boot");
    s_write_err = ESP_OK;
    unseen_card::Load();
    Check(Tell(), "and once more after a restart");
    s_kept.resize(s_kept.size() / 2);
    unseen_card::Load();
    Check(Tell(), "a record of another size is taken for none");
}

void TestEraseTold()
{
    PutCard(5);
    (void)Tell();
    Check(unseen_card::EraseTold() && !Tell(), "the bench's erase leaves this boot as it was");
    unseen_card::Load();
    Check(Tell(), "and the next one tells the card again");
    Check(unseen_card::EraseTold() && unseen_card::EraseTold(), "erased with none kept, it is done all the same");
}

}  // namespace

int main()
{
    TestToldOnce();
    TestLastEightKept();
    TestNoSerial();
    TestNotKept();
    TestEraseTold();
    std::printf("unseen card test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
