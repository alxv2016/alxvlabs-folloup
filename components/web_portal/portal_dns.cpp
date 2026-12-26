// The captive DNS (APP_ARCHITECTURE §10): Byte 90's. While the access point is up, UDP port 53 on its own address
// answers every A question with that address, and every other type with no address, so a phone that joined asks the
// Sticky for every name — its connectivity probe's included — and lands on the page. One task with the socket's receive
// timeout, so stopping it never waits long. A name asked is never logged.

#include <atomic>
#include <cerrno>
#include <cstring>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "lwip/inet.h"
#include "lwip/sockets.h"
#include "portal_internal.h"
#include "portal_logic.h"

namespace web_portal {
namespace {

constexpr const char *kTag = "web_portal";
constexpr uint32_t kTaskStack = 3072;  // a packet's buffers, and nothing else: logged at stop, not yet measured
// Under LVGL's task (4) and the keys' (5), as the Wi-Fi service's worker (FOLLOUP_UI_PORT §19, The setup page's server).
constexpr UBaseType_t kTaskPriority = 3;
constexpr int kReceiveTimeoutMs = 400;
constexpr int kErrorBackoffMs = 100;  // after a socket error that is not the timeout

struct Dns {
    int sock = -1;
    uint8_t ip[4] = {};
    std::atomic<bool> run{false};
    SemaphoreHandle_t ended = nullptr;
};
Dns g;

void Serve(void *)
{
    uint8_t query[kDnsMax + 1];
    uint8_t answer[kDnsMax + 16];
    while (g.run.load()) {
        sockaddr_in from = {};
        socklen_t from_len = sizeof(from);
        const int n = recvfrom(g.sock, query, sizeof(query), 0, reinterpret_cast<sockaddr *>(&from), &from_len);
        if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK) {
            // A socket error repeats at once: wait, so the task never spins.
            vTaskDelay(pdMS_TO_TICKS(kErrorBackoffMs));
            continue;
        }
        if (n <= 0) {
            continue;  // the receive timeout, so the stop is seen
        }
        const size_t len = DnsAnswer(query, static_cast<size_t>(n), g.ip, answer, sizeof(answer));
        if (len > 0) {
            sendto(g.sock, answer, len, 0, reinterpret_cast<const sockaddr *>(&from), from_len);
        }
    }
    ESP_LOGI(kTag, "portal_dns: %u bytes of its stack never used",
             static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
    xSemaphoreGive(g.ended);
    vTaskDeleteWithCaps(nullptr);
}

}  // namespace

bool DnsRunning()
{
    return g.run.load();
}

esp_err_t DnsStart(const char *ap_ip, const char *if_name)
{
    if (g.run.load()) {
        return ESP_OK;
    }
    in_addr addr = {};
    if (inet_pton(AF_INET, ap_ip, &addr) != 1) {
        return ESP_ERR_INVALID_ARG;
    }
    if (g.ended == nullptr && (g.ended = xSemaphoreCreateBinary()) == nullptr) {
        return ESP_ERR_NO_MEM;
    }
    std::memcpy(g.ip, &addr.s_addr, 4);
    g.sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_IP);
    if (g.sock < 0) {
        return ESP_FAIL;
    }
    // Bound to the access point's own address and to its interface, as the server's socket is, so a query that reaches
    // the Sticky on its station's network is not answered.
    sockaddr_in bind_to = {};
    bind_to.sin_family = AF_INET;
    bind_to.sin_port = htons(53);
    bind_to.sin_addr = addr;
    ifreq interface = {};
    std::strncpy(interface.ifr_name, if_name, sizeof(interface.ifr_name) - 1);
    timeval timeout = {.tv_sec = 0, .tv_usec = kReceiveTimeoutMs * 1000};
    if (setsockopt(g.sock, SOL_SOCKET, SO_BINDTODEVICE, &interface, sizeof(interface)) != 0 ||
        bind(g.sock, reinterpret_cast<sockaddr *>(&bind_to), sizeof(bind_to)) != 0 ||
        setsockopt(g.sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) != 0) {
        close(g.sock);
        g.sock = -1;
        return ESP_FAIL;
    }
    (void)xSemaphoreTake(g.ended, 0);  // a give left by a task that ended after its stop stopped waiting
    g.run.store(true);
    // Its stack in PSRAM: one packet's buffers and lwIP's socket calls, never flash (APP_ARCHITECTURE §11).
    if (xTaskCreateWithCaps(Serve, "portal_dns", kTaskStack, nullptr, kTaskPriority, nullptr,
                            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
        g.run.store(false);
        close(g.sock);
        g.sock = -1;
        return ESP_ERR_NO_MEM;
    }
    ESP_LOGI(kTag, "captive DNS answering every name with the access point on UDP 53");
    return ESP_OK;
}

void DnsStop()
{
    if (!g.run.load()) {
        return;
    }
    g.run.store(false);
    // The task sees it within one receive timeout, gives the semaphore and deletes itself; the socket closes after.
    // Past the wait (a task starved by busier ones), the socket closes anyway: the task's next call on it fails, it sees
    // the stop at the loop's top and ends, and the next start clears the give it leaves.
    xSemaphoreTake(g.ended, pdMS_TO_TICKS(2000));
    close(g.sock);
    g.sock = -1;
}

}  // namespace web_portal
