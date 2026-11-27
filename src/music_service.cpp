#include "music_service.h"
#include "config.h"

#include <Arduino.h>
#include <bluefruit.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

/* Apple Media Service, published by iOS on the reverse GATT side of the same
 * peripheral connection. The earring is a BLE peripheral and an AMS client. */
static BLEClientService ams("89D3502B-0F36-433A-8EF4-C502AD55F8DC");
static BLEClientCharacteristic ams_remote("9B3C81D8-57B1-4A8A-B8DF-0E56F7CA51C2");
static BLEClientCharacteristic ams_update("2F7CABCE-808D-411F-9A0C-BB92BA96C102");
static BLEClientCharacteristic ams_attribute("C6B2F38C-23AB-46D8-A6AB-A3A870BBD5D7");

/* Companion-app path. Nordic UART is deliberately also present: Android does
 * not expose system media metadata to a generic BLE accessory. */
static BLEUart ble_uart(384);

static volatile bool phone_connected;
static volatile bool link_secured;
static bool ams_ready;
static bool ams_subscribed;
static uint16_t phone_conn_handle = BLE_CONN_HANDLE_INVALID;
static uint32_t next_ams_retry_ms;
static uint8_t ams_retry_count;
static bool have_track;
static bool playing;
static float playback_rate;
static uint32_t elapsed_s;
static uint32_t duration_s;
static uint32_t elapsed_stamp_ms;
static char title[64];
static char artist[48];
static char album[48];
static char raw_title[80];
static char raw_artist[64];
static char raw_album[64];
static char uart_line[128];
static uint8_t uart_line_len;
static uint16_t artwork[64 * 64];
static bool artwork_valid;
static bool artwork_loading;
static uint16_t artwork_received;
static bool metadata_dirty;

static void copy_utf8(char *dst, size_t cap, const uint8_t *src, size_t len)
{
    if (!cap) return;
    size_t n = len < cap - 1 ? len : cap - 1;
    memcpy(dst, src, n);
    dst[n] = 0;
    for (size_t i = 0; i < n; i++)
        if (dst[i] == '\t' || dst[i] == '\r' || dst[i] == '\n') dst[i] = ' ';
}

static void copy_display_text(char *dst, size_t cap, const uint8_t *src, size_t len)
{
    if (!cap) return;
    size_t out = 0;
    for (size_t i = 0; i < len && out + 1 < cap; i++) {
        uint8_t c = src[i];
        if (c >= 'a' && c <= 'z') c = (uint8_t)(c - 'a' + 'A');
        /* The framebuffer font is printable ASCII through Z. Collapse a whole
         * UTF-8 codepoint to one '?' instead of leaking continuation bytes. */
        if (c >= 0x80) {
            if ((c & 0xC0) != 0x80) dst[out++] = '?';
            continue;
        }
        if (c < 32 || c > 'Z') c = ' ';
        dst[out++] = (char)c;
    }
    while (out && dst[out - 1] == ' ') out--;
    dst[out] = 0;
}

static void set_text(char *dst, size_t cap, const char *src)
{
    copy_display_text(dst, cap, (const uint8_t *)src, strlen(src));
}

static void parse_playback(const char *value)
{
    int state = 0;
    float rate = 0.0f, elapsed = 0.0f;
    if (sscanf(value, "%d,%f,%f", &state, &rate, &elapsed) == 3) {
        playing = (state == 1 || state == 2 || state == 3);
        playback_rate = rate;
        elapsed_s = elapsed > 0.0f ? (uint32_t)elapsed : 0;
        elapsed_stamp_ms = millis();
    }
}

static void ams_notify(BLEClientCharacteristic *, uint8_t *data, uint16_t len)
{
    if (len < 3) return;
    uint8_t entity = data[0], attribute = data[1];
    char value[96];
    size_t n = len - 3;
    if (n >= sizeof(value)) n = sizeof(value) - 1;
    memcpy(value, data + 3, n);
    value[n] = 0;

    if (entity == 0 && attribute == 1) {
        parse_playback(value);
    } else if (entity == 2) {
        if (attribute == 0) {
            copy_utf8(raw_artist, sizeof(raw_artist), data + 3, len - 3);
            copy_display_text(artist, sizeof(artist), data + 3, len - 3);
        } else if (attribute == 1) {
            copy_utf8(raw_album, sizeof(raw_album), data + 3, len - 3);
            copy_display_text(album, sizeof(album), data + 3, len - 3);
        }
        else if (attribute == 2) {
            char previous[sizeof(raw_title)];
            strncpy(previous, raw_title, sizeof(previous));
            previous[sizeof(previous) - 1] = 0;
            copy_utf8(raw_title, sizeof(raw_title), data + 3, len - 3);
            copy_display_text(title, sizeof(title), data + 3, len - 3);
            have_track = title[0] != 0;
            if (strcmp(previous, raw_title)) {
                artwork_valid = artwork_loading = false;
                artwork_received = 0;
                metadata_dirty = true;
            }
        } else if (attribute == 3) {
            float seconds = atof(value);
            duration_s = seconds > 0.0f ? (uint32_t)seconds : 0;
        }
    }
}

static bool discover_ams(uint16_t conn_handle)
{
    if (!ams.discover(conn_handle)) return false;
    uint8_t found = Bluefruit.Discovery.discoverCharacteristic(
        conn_handle, ams_remote, ams_update, ams_attribute);
    return found >= 2 && ams_update.discovered();
}

static void subscribe_ams(void)
{
    if (!ams_ready || ams_subscribed) return;
    if (!ams_update.enableNotify()) {
        LOG_E("MUSIC", "AMS notify enable failed");
        return;
    }
    /* Player: app name + playback info. Track: artist, album, title, duration. */
    const uint8_t player_attrs[] = {0, 0, 1};
    const uint8_t track_attrs[] = {2, 0, 1, 2, 3};
    uint16_t player_written = ams_update.write_resp(player_attrs, sizeof(player_attrs));
    uint16_t track_written = ams_update.write_resp(track_attrs, sizeof(track_attrs));
    ams_subscribed = player_written == sizeof(player_attrs) &&
                     track_written == sizeof(track_attrs);
    if (ams_subscribed) LOG_I("MUSIC", "iOS AMS subscribed and waiting for Now Playing");
    else LOG_E("MUSIC", "AMS attribute request failed player=%u track=%u",
               player_written, track_written);
}

static bool try_setup_ams(uint32_t now_ms)
{
    if (!phone_connected || !link_secured || ams_subscribed ||
        phone_conn_handle == BLE_CONN_HANDLE_INVALID) return ams_subscribed;
    if ((int32_t)(now_ms - next_ams_retry_ms) < 0) return false;

    if (!ams_ready) {
        ams_retry_count++;
        LOG_I("MUSIC", "discovering iOS AMS (attempt %u)", ams_retry_count);
        ams_ready = discover_ams(phone_conn_handle);
        if (ams_ready) LOG_I("MUSIC", "iOS AMS service found");
    }
    if (ams_ready) subscribe_ams();
    if (!ams_subscribed) {
        /* Apple documents AMS as dynamically published. Retrying also covers
         * the common case where iOS exposes it shortly after encryption. */
        next_ams_retry_ms = now_ms + 2000;
        LOG_E("MUSIC", "iOS AMS setup incomplete; retry scheduled");
    }
    return ams_subscribed;
}

static void on_connect(uint16_t conn_handle)
{
    phone_connected = true;
    link_secured = false;
    ams_ready = ams_subscribed = false;
    ams_retry_count = 0;
    phone_conn_handle = conn_handle;
    BLEConnection *conn = Bluefruit.Connection(conn_handle);
    LOG_I("MUSIC", "phone connected; requesting encrypted pairing");
    /* Pair unconditionally. The old flow only paired after discovering AMS,
     * but iOS may not publish AMS until the link is encrypted. */
    if (!conn || !conn->requestPairing())
        LOG_E("MUSIC", "pairing request could not be started");
}

static void on_secured(uint16_t conn_handle)
{
    BLEConnection *conn = Bluefruit.Connection(conn_handle);
    if (!conn) return;
    if (!conn->secured()) conn->requestPairing();
    else {
        link_secured = true;
        next_ams_retry_ms = 0;
        LOG_I("MUSIC", "BLE link encrypted; AMS discovery enabled");
        try_setup_ams(millis());
    }
}

static void on_pair_complete(uint16_t, uint8_t auth_status)
{
    if (auth_status == BLE_GAP_SEC_STATUS_SUCCESS)
        LOG_I("MUSIC", "pairing completed");
    else
        LOG_E("MUSIC", "pairing failed status=0x%02X", auth_status);
}

static void on_disconnect(uint16_t, uint8_t reason)
{
    phone_connected = false;
    link_secured = false;
    ams_ready = false;
    ams_subscribed = false;
    phone_conn_handle = BLE_CONN_HANDLE_INVALID;
    playing = false;
    playback_rate = 0.0f;
    LOG_I("MUSIC", "phone disconnected 0x%02X", reason);
}

static void parse_companion_line(char *line)
{
    char *sep = strchr(line, '\t');
    char *value = sep ? sep + 1 : (char *)"";
    if (sep) *sep = 0;

    if (!strcmp(line, "TITLE")) {
        copy_utf8(raw_title, sizeof(raw_title), (uint8_t *)value, strlen(value));
        set_text(title, sizeof(title), value); have_track = title[0] != 0;
        artwork_valid = false; metadata_dirty = true;
    } else if (!strcmp(line, "ARTIST")) {
        copy_utf8(raw_artist, sizeof(raw_artist), (uint8_t *)value, strlen(value));
        set_text(artist, sizeof(artist), value);
    } else if (!strcmp(line, "ALBUM")) {
        copy_utf8(raw_album, sizeof(raw_album), (uint8_t *)value, strlen(value));
        set_text(album, sizeof(album), value);
    }
    else if (!strcmp(line, "STATE")) {
        playing = !strcmp(value, "PLAYING") || !strcmp(value, "1");
        playback_rate = playing ? 1.0f : 0.0f;
        elapsed_stamp_ms = millis();
    } else if (!strcmp(line, "POS")) {
        char *duration = strchr(value, '\t');
        if (duration) { *duration++ = 0; duration_s = strtoul(duration, NULL, 10); }
        elapsed_s = strtoul(value, NULL, 10);
        elapsed_stamp_ms = millis();
    } else if (!strcmp(line, "CLEAR")) {
        title[0] = artist[0] = album[0] = 0;
        raw_title[0] = raw_artist[0] = raw_album[0] = 0;
        have_track = playing = false;
        elapsed_s = duration_s = 0;
        artwork_valid = artwork_loading = false;
    } else if (!strcmp(line, "ARTBEGIN")) {
        artwork_valid = false;
        artwork_loading = true;
        artwork_received = 0;
    } else if (!strcmp(line, "ART")) {
        char *hex = strchr(value, '\t');
        if (!artwork_loading || !hex) return;
        *hex++ = 0;
        uint32_t offset = strtoul(value, NULL, 10);
        size_t hex_len = strlen(hex);
        size_t pixels = hex_len / 4;
        if (offset >= 64u * 64u) return;
        if (offset + pixels > 64u * 64u) pixels = 64u * 64u - offset;
        for (size_t i = 0; i < pixels; i++) {
            char word[5] = {hex[i*4], hex[i*4+1], hex[i*4+2], hex[i*4+3], 0};
            artwork[offset + i] = (uint16_t)strtoul(word, NULL, 16);
        }
        uint32_t end = offset + pixels;
        if (end > artwork_received) artwork_received = (uint16_t)end;
    } else if (!strcmp(line, "ARTEND")) {
        artwork_loading = false;
        artwork_valid = artwork_received == 64u * 64u;
        LOG_I("MUSIC", "artwork transfer %s (%u pixels)",
              artwork_valid ? "complete" : "incomplete", artwork_received);
    }
}

static void uart_notify(uint16_t, bool enabled)
{
    if (enabled) metadata_dirty = true;
}

static void uart_rx(uint16_t)
{
    while (ble_uart.available()) {
        int c = ble_uart.read();
        if (c == '\n' || c == '\r') {
            if (uart_line_len) {
                uart_line[uart_line_len] = 0;
                parse_companion_line(uart_line);
                uart_line_len = 0;
            }
        } else if (c >= 0 && (size_t)uart_line_len + 1 < sizeof(uart_line)) {
            uart_line[uart_line_len++] = (char)c;
        }
    }
}

void music_service_init(void)
{
    title[0] = artist[0] = album[0] = 0;
    raw_title[0] = raw_artist[0] = raw_album[0] = 0;
    artwork_valid = artwork_loading = metadata_dirty = false;
    elapsed_stamp_ms = millis();

    /* 128-byte ATT MTU keeps a 64x64 cover transfer to ~172 writes instead
     * of thousands of 20-byte writes, while leaving ample framebuffer RAM. */
    Bluefruit.configPrphBandwidth(BANDWIDTH_HIGH);
    Bluefruit.begin(1, 0);
    Bluefruit.setName("AURA Earring");
    Bluefruit.setTxPower(4);
    Bluefruit.Periph.setConnectCallback(on_connect);
    Bluefruit.Periph.setDisconnectCallback(on_disconnect);
    Bluefruit.Security.setIOCaps(false, false, false); /* Just Works */
    Bluefruit.Security.setMITM(false);
    Bluefruit.Security.setPairCompleteCallback(on_pair_complete);
    Bluefruit.Security.setSecuredCallback(on_secured);

    ams.begin();
    ams_remote.begin(&ams);
    ams_update.begin(&ams);
    ams_attribute.begin(&ams);
    ams_update.setNotifyCallback(ams_notify);

    ble_uart.begin();
    ble_uart.setRxCallback(uart_rx);
    ble_uart.setNotifyCallback(uart_notify);

    Bluefruit.Advertising.addFlags(BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE);
    Bluefruit.Advertising.addTxPower();
    Bluefruit.Advertising.addService(ams);
    Bluefruit.ScanResponse.addName();
    Bluefruit.Advertising.restartOnDisconnect(true);
    Bluefruit.Advertising.setInterval(32, 244);
    Bluefruit.Advertising.setFastTimeout(30);
    Bluefruit.Advertising.start(0);
    LOG_I("MUSIC", "BLE advertising as AURA Earring");
}

void music_service_tick(uint32_t now_ms)
{
    try_setup_ams(now_ms);
    /* RX normally arrives through the deferred callback; polling also drains
     * bytes if a core version invokes callbacks immediately. */
    if (ble_uart.available()) uart_rx(0);
    if (metadata_dirty && raw_title[0] && ble_uart.notifyEnabled()) {
        char message[224];
        int n = snprintf(message, sizeof(message), "META\t%s\t%s\t%s\n",
                         raw_title, raw_artist, raw_album);
        if (n > 0) {
            if (n >= (int)sizeof(message)) n = sizeof(message) - 1;
            ble_uart.write((const uint8_t *)message, (size_t)n);
            metadata_dirty = false;
            LOG_I("MUSIC", "metadata sent to cover companion");
        }
    }
}

bool music_service_connected(void) { return phone_connected; }
bool music_service_ready(void) { return ams_subscribed; }
bool music_service_has_track(void) { return have_track; }
bool music_service_playing(void) { return playing; }
const char *music_service_title(void) { return title; }
const char *music_service_artist(void) { return artist; }
const char *music_service_album(void) { return album; }

uint32_t music_service_elapsed_s(uint32_t now_ms)
{
    uint32_t value = elapsed_s;
    if (playing && playback_rate > 0.0f)
        value += (uint32_t)(((now_ms - elapsed_stamp_ms) / 1000.0f) * playback_rate);
    if (duration_s && value > duration_s) value = duration_s;
    return value;
}

uint32_t music_service_duration_s(void) { return duration_s; }
bool music_service_has_artwork(void) { return artwork_valid; }
const uint16_t *music_service_artwork(void) { return artwork; }
