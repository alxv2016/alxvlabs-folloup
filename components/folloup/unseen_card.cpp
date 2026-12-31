#include "unseen_card.h"

#include <algorithm>
#include <array>
#include <cstdint>

#include "esp_err.h"
#include "esp_log.h"
#include "nvs.h"
#include "recording_archive_service.h"

namespace folloup::unseen_card {
namespace {

constexpr const char *kTag = "unseen_card";
// Beside the archive's mark (live_model.cpp): the identities as they lie in RAM, 0 for none.
constexpr const char *kNvsNamespace = "app_state";
constexpr const char *kNvsKey = "scan_told";

std::array<uint64_t, kCards> s_told = {};
bool s_unnamed_told = false;  // a card with no identity, this boot
uint64_t s_found = 0;         // the card Untold last found

}  // namespace

void Load()
{
    s_told = {};
    s_unnamed_told = false;
    nvs_handle_t handle = 0;
    if (nvs_open(kNvsNamespace, NVS_READONLY, &handle) != ESP_OK) {
        return;
    }
    size_t size = sizeof s_told;
    if (nvs_get_blob(handle, kNvsKey, s_told.data(), &size) != ESP_OK || size != sizeof s_told) {
        s_told = {};
    }
    nvs_close(handle);
}

bool Untold()
{
    uint64_t card = 0;
    if (!recording_archive_service::UnseenCard(&card)) {
        return false;
    }
    s_found = card;
    return card == 0 ? !s_unnamed_told : std::find(s_told.begin(), s_told.end(), card) == s_told.end();
}

void MarkTold()
{
    if (s_found == 0) {
        s_unnamed_told = true;
        return;
    }
    if (std::find(s_told.begin(), s_told.end(), s_found) != s_told.end()) {
        return;
    }
    std::rotate(s_told.begin(), s_told.end() - 1, s_told.end());  // the card told longest ago makes room
    s_told.front() = s_found;
    nvs_handle_t handle = 0;
    esp_err_t err = nvs_open(kNvsNamespace, NVS_READWRITE, &handle);
    if (err == ESP_OK) {
        err = nvs_set_blob(handle, kNvsKey, s_told.data(), sizeof s_told);
        if (err == ESP_OK) {
            err = nvs_commit(handle);
        }
        nvs_close(handle);
    }
    if (err != ESP_OK) {
        ESP_LOGW(kTag, "the card told of is not kept: %s", esp_err_to_name(err));
    }
}

#ifdef CONFIG_FOLLOUP_BENCH_INDEX_WORD
bool EraseTold()
{
    nvs_handle_t handle = 0;
    if (nvs_open(kNvsNamespace, NVS_READWRITE, &handle) != ESP_OK) {
        return false;
    }
    esp_err_t err = nvs_erase_key(handle, kNvsKey);
    if (err == ESP_OK || err == ESP_ERR_NVS_NOT_FOUND) {
        err = nvs_commit(handle);
    }
    nvs_close(handle);
    return err == ESP_OK;
}
#endif

}  // namespace folloup::unseen_card
