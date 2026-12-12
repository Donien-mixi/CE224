#include <WiFi.h>
#ifndef BOARD_HAS_PSRAM
#error "Hardware logging needs PSRAM: choose ESP32S3 Dev Module, PSRAM = OPI PSRAM (N16R8), then rebuild."
#endif
#include <WebServer.h>
#include <WebSocketsServer.h>
#include <DNSServer.h>
#include "firmware_build.h"
#include "dashboard_html_gz.h"
#define DASHBOARD_ETAG "rt47-20261129a"
#include <esp_heap_caps.h>
#include <lwip/sockets.h>
#include <errno.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
WebServer server(80);
DNSServer dnsServer;
WebSocketsServer webSocket(81);
struct __attribute__((packed))TestFrame {
    uint16_t sync;
    uint32_t sequence, t_ms;
    uint16_t dt_us;
    int16_t gx, gy, gz, ax, ay, az;
    int32_t ticks_l, ticks_r;
    int16_t pwm_l, pwm_r;
    uint8_t stage, flags;
    uint16_t dropped, crc;
};
static_assert(sizeof(TestFrame) == 42, "STM32 test protocol v1");
#include "balance_wire.h"
static BalanceFrame balanceLatest, *balanceFrames;
static size_t balanceCount, balanceCapacity;
static uint32_t balanceReceived, balanceCRC, balanceGaps, balanceOverflow, balanceResets, balancePostUntil;
static bool balanceSeen, balanceDownloading;
static char balanceMeta[256] = {};
void setupBalanceRoutes();
static void setupNetworkRoutes();
uint8_t testPacket[sizeof(BalanceFrame)];
unsigned packetLength = 42;
unsigned testPacketUsed = 0;
void receiveSTM32();
#ifdef ARDUINO
SemaphoreHandle_t captureMutex;
char pendingTelemetry[256] = "";
static void captureTask(void * ) {
    for (; ; ) {
        receiveSTM32();
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}
#endif
uint16_t testCRC(const uint8_t *bytes, unsigned length) {
    uint16_t crc = 0xffff;
    while (length--) {
        crc ^= (uint16_t) * bytes++ << 8;
        for (unsigned i = 0; i < 8; i++)
            crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021) : (uint16_t)(crc << 1);
    }
    return crc;
}
bool acceptBalanceFrame() {
    BalanceFrame f;
    memcpy(&f, testPacket, sizeof(f));
    if (f.sync != 0x60a5 || f.controller != 12 || testCRC(testPacket, sizeof(f) - 2) != f.crc) {
        balanceCRC++;
        return false;
    }
    if (balanceSeen) {
        if (f.sequence > balanceLatest.sequence + 1)
            balanceGaps += f.sequence - balanceLatest.sequence - 1;
        if (f.sequence <= balanceLatest.sequence)
            balanceResets++;
    }
    balanceLatest = f;
    balanceSeen = true;
    balanceReceived = millis();
    if (f.state == 3 || f.state == 7)
        balancePostUntil = millis() + 2000;
    if ((f.state == 3 || f.state == 7 || (balancePostUntil && (int32_t)(balancePostUntil - millis()) > 0))) {
        if (balanceFrames && balanceCount < balanceCapacity)
            balanceFrames[balanceCount++] = f;
        else
             balanceOverflow++;
    }
    return true;
}
#include "network_health.h"
#include "balance_archive.h"
const char *AP_SSID = "TWIP_RACER_S3";
const char *AP_PASS = "12345678";
#ifndef GATEWAY_AP_CHANNEL_SCAN
#define GATEWAY_AP_CHANNEL_SCAN 1
#endif
#ifndef GATEWAY_AP_CHANNEL
#define GATEWAY_AP_CHANNEL 6
#endif
#ifndef GATEWAY_AP_SCAN_MS_PER_CHANNEL
#define GATEWAY_AP_SCAN_MS_PER_CHANNEL 60
#endif
static uint8_t gatewayApChannel = GATEWAY_AP_CHANNEL;
#define STM32_RX_PIN  18
#define STM32_TX_PIN  17
#ifndef STM32_BAUD
#define STM32_BAUD    921600
#endif
#define STM32_LINE_MAX 256
char stm32LineBuf[STM32_LINE_MAX];
uint8_t stm32LineIdx = 0;
#include "control_session.h"
void webSocketEvent(uint8_t num, WStype_t type, uint8_t *payload, size_t length) {
    switch (type) {
        case WStype_DISCONNECTED:
        gatewayWsDisconnected++;
        Serial.printf("[WS] Client #%u ngat ket noi\n", num);
        controlDisconnected(num);
        break;
        case WStype_CONNECTED:
         {
            gatewayWsConnected++;
            controlConnected(num);
            IPAddress ip = webSocket.remoteIP(num);
            Serial.printf("[WS] Client #%u ket noi tu IP: %s\n", num, ip.toString().c_str());
            break;
        }
        case WStype_TEXT:
         {
            for (size_t i = 0; i + 6 <= length; i++) if (!memcmp(payload + i, "$TEST,", 6) || !memcmp(payload + i, "$TPING", 6))
                return;
            if (length > 256)
                return;
            String command;
            command.reserve(length);
            for (size_t i = 0; i < length; i++)
                command += (char)payload[i];
            if (!controlMessage(num, command))
                return;
            Serial1.write(payload, length);
            Serial1.print("\r\n");
            break;
        }
        default:
        break;
    }
}
void setup() {
    Serial.begin(115200);
    delay(500);
    Serial.println("\n==========================================");
    Serial.println("   TWIP RACER S3 — WIRELESS IOT GATEWAY   ");
    Serial.println("==========================================");
    Serial1.setRxBufferSize(16384);
    Serial1.begin(STM32_BAUD, SERIAL_8N1, STM32_RX_PIN, STM32_TX_PIN);
    gatewayHealthBegin();
    balanceCapacity = 30000;
    balanceFrames = (BalanceFrame * )heap_caps_malloc(balanceCapacity * sizeof(BalanceFrame), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!balanceFrames)
        balanceCapacity = 0;
    captureMutex = xSemaphoreCreateMutex();
    if (!captureMutex || xTaskCreatePinnedToCore(captureTask, "uartCapture", 6144, nullptr, 3, nullptr, 1) != pdPASS) {
        Serial.println("ERROR: UART capture task unavailable; restart gateway.");
        while (true)
            delay(1000);
    }
    Serial.printf("[UART] Da mo ket noi voi STM32 tren RX: GPIO%d, TX: GPIO%d @ %d bps\n", STM32_RX_PIN, STM32_TX_PIN, STM32_BAUD);
    WiFi.mode(WIFI_AP);
    WiFi.setSleep(false);
    uint8_t apChannel = GATEWAY_AP_CHANNEL;
#if GATEWAY_AP_CHANNEL_SCAN
     {
        int found = WiFi.scanNetworks(false, false, false, GATEWAY_AP_SCAN_MS_PER_CHANNEL);
        static const uint8_t candidate[3] = {1, 6, 11};
        int cost[3] = {0, 0, 0};
        if (found > 0) {
            for (int n = 0; n < found; n++) {
                int ch = WiFi.channel(n);
                for (int k = 0; k < 3; k++) {
                    int d = ch - (int)candidate[k];
                    if (d < 0)
                        d = -d;
                    if (d == 0)
                        cost[k] += 3;
                    else  if (d == 1)
                        cost[k] += 1;
                }
            }
            int best = 0;
            for (int k = 1; k < 3; k++) if (cost[k] < cost[best])
                best = k;
            apChannel = candidate[best];
        }
        gatewayApChannel = apChannel;
        Serial.printf("[NET41] scan=%d ch1=%d ch6=%d ch11=%d -> AP ch%u\n", found, cost[0], cost[1], cost[2], (unsigned)apChannel);
    }
#endif
    bool apOK = WiFi.softAP(AP_SSID, AP_PASS, apChannel, false, 4);
    esp_err_t bwOK = esp_wifi_set_bandwidth(WIFI_IF_AP, WIFI_BW_HT20);
     {
        wifi_config_t apcfg;
        if (esp_wifi_get_config(WIFI_IF_AP, &apcfg) == ESP_OK) {
            apcfg.ap.beacon_interval = 100;
            apcfg.ap.dtim_period = 1;
            esp_wifi_set_config(WIFI_IF_AP, &apcfg);
        }
    }
    bool powerOK = WiFi.setTxPower(WIFI_POWER_11dBm);
    dnsServer.start(53, "*", WiFi.softAPIP());
    esp_err_t inactOK = esp_wifi_set_inactive_time(WIFI_IF_AP, 3600);
    Serial.printf("[NET1] AP=%d HT20=%d TX11=%d boot=%lu reset=%s\n", apOK, (int)bwOK, powerOK, (unsigned long)gatewayBootId, gatewayResetText(gatewayResetReason));
    archiveBegin();
    Serial.printf("[LOG] archive_mounted=%d error=%lu saved=%lu\n", archiveMounted ? 1 : 0, (unsigned long)archiveError, (unsigned long)archiveSaved);
    IPAddress myIP = WiFi.softAPIP();
    Serial.print("[Wi-Fi] SoftAP SSID : ");
    Serial.println(AP_SSID);
    Serial.print("[Wi-Fi] Mat khau    : ");
    Serial.println(AP_PASS);
    Serial.print("[Wi-Fi] Dia chi IP  : http://");
    Serial.println(myIP);
    auto serveDashboard = []() {
        String inm = server.header("If-None-Match");
        if (inm.length() && inm == String("\"" DASHBOARD_ETAG "\"")) {
            server.send(304);
            return;
        }
        server.sendHeader("ETag", "\"" DASHBOARD_ETAG "\"");
        server.sendHeader("Cache-Control", "no-cache");
        server.sendHeader("X-TWIP-Build", TWIP_WEB_BUILD);
        server.sendHeader("Content-Encoding", "gzip");
        server.send_P(200, "text/html", (PGM_P)DASHBOARD_GZ, (size_t)DASHBOARD_GZ_LEN);
    };
    server.on("/ui/bal-r6", HTTP_GET, serveDashboard);
    server.on("/ping", HTTP_GET, []() {
        server.send(200, "text/plain", "pong");
    }
    );
    server.on("/generate_204", HTTP_GET, []() {
        server.send(204);
    }
    );
    server.on("/gen_204", HTTP_GET, []() {
        server.send(204);
    }
    );
    server.on("/hotspot-detect.html", HTTP_GET, []() {
        server.send(200, "text/html", "<HTML><HEAD><TITLE>Success</TITLE></HEAD><BODY>Success</BODY></HTML>");
    }
    );
    server.on("/library/test/success.html", HTTP_GET, []() {
        server.send(200, "text/html", "<HTML><HEAD><TITLE>Success</TITLE></HEAD><BODY>Success</BODY></HTML>");
    }
    );
    server.on("/connecttest.txt", HTTP_GET, []() {
        server.send(200, "text/plain", "Microsoft Connect Test");
    }
    );
    server.on("/ncsi.txt", HTTP_GET, []() {
        server.send(200, "text/plain", "Microsoft NCSI");
    }
    );
    server.on("/diag", HTTP_GET, []() {
        char b[256]; snprintf(b, sizeof b, "{\"gz_len\":%u,\"heap\":%u,\"min_heap\":%u,\"uptime\":%lu,\"boot\":%lu,\"reset\":\"%s\"}", (unsigned)DASHBOARD_GZ_LEN, (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMinFreeHeap(), (unsigned long)millis(), (unsigned long)gatewayBootId, gatewayResetText(gatewayResetReason)); server.send(200, "application/json", b);
    }
    );
    server.on("/", HTTP_GET, serveDashboard);
    server.on(TWIP_WEB_PATH, HTTP_GET, serveDashboard);
    server.on("/ui/bal-r7-r12", HTTP_GET, serveDashboard);
    server.on("/ui/bal-r1", HTTP_GET, serveDashboard);
    server.on("/ui/bal-r2", HTTP_GET, serveDashboard);
    server.on("/ui/bal-r3", HTTP_GET, serveDashboard);
    server.on("/ui/bal-r4", HTTP_GET, serveDashboard);
    server.on("/ui/bal-r5", HTTP_GET, serveDashboard);
    server.on("/firmware-info", HTTP_GET, []() {
        server.sendHeader("Cache-Control", "no-store"); server.sendHeader("X-TWIP-Build", TWIP_WEB_BUILD); server.send(200, "application/json", String("{\"build\":\"") + TWIP_WEB_BUILD + "\",\"compiled\":\"" + __DATE__ + " " + __TIME__ + "\",\"speed_presets_cmps\":[50,72,80],\"ui\":\"" + TWIP_WEB_PATH + "\"}");
    }
    );
    server.begin();
    setupBalanceRoutes();
    setupNetworkRoutes();
    Serial.println("[HTTP] Web Server port 80 da khoi dong");
    webSocket.begin();
    webSocket.onEvent(webSocketEvent);
    webSocket.enableHeartbeat(20000, 8000, 2);
    Serial.println("[WS] WebSockets Server port 81 da khoi dong");
    Serial.println("------------------------------------------");
    Serial.println("HE THONG SAN SANG! HAY KET NOI WI-FI & MO TRINH DUYET!");
}
void loop() {
    static uint32_t previous = 0, lastLegacy = 0;
    uint32_t tick = millis();
    if (previous && tick - previous > gatewayLoopGapMax)
        gatewayLoopGapMax = tick - previous;
    previous = tick;
    char telemetry[256];
    bool liveBalance;
    xSemaphoreTake(captureMutex, portMAX_DELAY);
    memcpy(telemetry, pendingTelemetry, sizeof(telemetry));
    pendingTelemetry[0] = 0;
    liveBalance = balanceSeen && millis() - balanceReceived <= 1000;
    xSemaphoreGive(captureMutex);
    if (telemetry[0] && !liveBalance && tick - lastLegacy >= 200) {
        webSocket.broadcastTXT(telemetry);
        lastLegacy = tick;
    }
    dnsServer.processNextRequest();
    webSocket.loop();
    server.handleClient();
    webSocket.loop();
    receiveSTM32();
    static uint32_t lastKeepalive = 0, lastWsBeat = 0;
    if (tick - lastKeepalive >= 400) {
        bool balancing;
        xSemaphoreTake(captureMutex, portMAX_DELAY);
        balancing = balanceSeen && (uint32_t)(millis() - balanceReceived) <= 1000 && balanceLatest.state == 3;
        xSemaphoreGive(captureMutex);
        if (balancing) {
            Serial1.print("$PING*\r\n");
            lastKeepalive = tick;
        }
    }
    static uint32_t lastRadio = 0;
    if (tick - lastRadio >= 2000) {
        lastRadio = tick;
        gatewayPollClient();
    }
    if (tick - lastWsBeat >= 1000) {
        lastWsBeat = tick;
        if (webSocket.connectedClients())
            webSocket.broadcastTXT("{\"hb\":1}");
    }
}
static bool strictNumber(const String & s, long & value) {
    if (!s.length() || s.length() > 11)
        return false;
    char *end;
    errno = 0;
    value = strtol(s.c_str(), &end, 10);
    return * end == 0 && errno != ERANGE;
}
static bool sendMeasurementBytes(WiFiClient & client, const char *bytes, size_t n) {
    uint32_t progress = millis();
    for (size_t sent = 0; sent < n && client.connected(); ) {
        int written = ::send(client.fd(), bytes + sent, n - sent, MSG_DONTWAIT);
        if (written > 0) {
            sent += written;
            progress = millis();
        } else  if (written < 0 && errno != EAGAIN && errno != EWOULDBLOCK)
            return false;
        if (millis() - progress > 5000)
            return false;
        webSocket.loop();
        yield();
        if (sent == n)
            return true;
    }
    return false;
}
#include "balance_web.h"
#include "network_routes.h"
void receiveSTM32() {
#ifdef ARDUINO
    if (!captureMutex)
        return;
    xSemaphoreTake(captureMutex, portMAX_DELAY);
#endif
    while (Serial1.available()) {
        uint8_t b = (uint8_t)Serial1.read();
        if (testPacketUsed || b == 0xa5) {
            if (!testPacketUsed)
                stm32LineIdx = 0;
            testPacket[testPacketUsed++] = b;
            for (; ; ) {
                if (!testPacketUsed)
                    break;
                if (testPacket[0] != 0xa5 || (testPacketUsed >= 2 && testPacket[1] != 0x5a && testPacket[1] != 0x60)) {
                    memmove(testPacket, testPacket + 1, --testPacketUsed);
                    continue;
                }
                if (testPacketUsed < 2)
                    break;
                packetLength = testPacket[1] == 0x60 ? sizeof(BalanceFrame) : sizeof(TestFrame);
                if (testPacketUsed < packetLength)
                    break;
                bool ok = testPacket[1] == 0x60 ? acceptBalanceFrame() : false;
                unsigned consumed = ok ? packetLength : 1;
                testPacketUsed -= consumed;
                memmove(testPacket, testPacket + consumed, testPacketUsed);
            }
            continue;
        }
        char c = (char)b;
        if (c == '\n' || c == '\r') {
            if (stm32LineIdx > 0) {
                stm32LineBuf[stm32LineIdx] = '\0';
                if (!strncmp(stm32LineBuf, "$BINFO,", 7)) {
                    snprintf(balanceMeta, sizeof(balanceMeta), "%s", stm32LineBuf);
                } else  if (!strncmp(stm32LineBuf, "$TEL,", 5)) {
#ifdef ARDUINO
                    strncpy(pendingTelemetry, stm32LineBuf, sizeof(pendingTelemetry) - 1);
                    pendingTelemetry[sizeof(pendingTelemetry) - 1] = 0;
#else
                    webSocket.broadcastTXT(stm32LineBuf);
#endif
                }
                stm32LineIdx = 0;
            }
        } else  {
            if (stm32LineIdx < (STM32_LINE_MAX - 1)) {
                stm32LineBuf[stm32LineIdx++] = c;
            } else  {
                stm32LineIdx = 0;
            }
        }
    }
#ifdef ARDUINO
    xSemaphoreGive(captureMutex);
#endif
}
