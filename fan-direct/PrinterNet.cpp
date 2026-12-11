#include "PrinterNet.h"

#include <Arduino.h>
#include <WiFi.h>
#include <cJSON.h>
#include <esp_idf_version.h>
#include <mbedtls/sha256.h>
#include <mbedtls/ssl.h>
#include <mbedtls/x509_crt.h>
#include <mqtt_client.h>
#include <nvs.h>
#include <sdkconfig.h>

#if ESP_IDF_VERSION_MAJOR != 4 || !CONFIG_MBEDTLS_CERTIFICATE_BUNDLE || !CONFIG_ESP_TLS_USING_MBEDTLS
#error PrinterNet requires Arduino-ESP32 2.x / ESP-IDF 4.x with the mbedTLS bundle hook
#endif

namespace {
constexpr uint32_t kFreshMs = 90000, kSyncMs = 30000, kWifiRetryMs = 20000;
constexpr size_t kMaxReport = 16384, kStateSize = 32, kQueueSize = 16;
constexpr char kNvsName[] = "printer-net", kNvsKey[] = "v1";
constexpr char kPushAll[] = "{\"pushing\":{\"sequence_id\":\"0\",\"command\":\"pushall\"}}";

struct Config {
  char ssid[33], wifiKey[65], ip[16], serial[33], access[65];
  uint8_t pin[32];
};
struct Line { char text[448]; };
struct Report { char state[kStateSize]; int progress; };
constexpr Report kEmpty = {"", -1};

// Only the network worker writes cfg; it never changes it while MQTT is alive.
Config cfg{};
char reportTopic[64], requestTopic[64];
esp_mqtt_client_handle_t mqtt = nullptr;
QueueHandle_t lines = nullptr;

// Shared between networking, MQTT and Arduino loop contexts. No I/O under mux.
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
bool configured = false, acceptingEvents = false, mqttConnected = false, subscribed = false;
bool haveReport = false;
uint32_t lastReport = 0, dropped = 0;
Report merged = kEmpty, pending[kQueueSize];
size_t head = 0, count = 0;
const char *mqttStatus = "idle";

// MQTT event-task state only; the worker resets/frees it after destroy joins.
char *packet = nullptr;
size_t packetCap = 0, received = 0, expected = 0;
int subscribeId = -1;

// Arduino loop state only.
Line input{};
size_t lineLen = 0;
bool discardLine = false;

bool isFresh(uint32_t now) { // mux held
  return mqttConnected && haveReport && uint32_t(now - lastReport) < kFreshMs;
}
void clearReports() { // mux held
  haveReport = false;
  merged = kEmpty;
  head = count = 0;
}
void clearLink(const char *status) {
  portENTER_CRITICAL(&mux);
  clearReports();
  mqttConnected = subscribed = false;
  mqttStatus = status;
  portEXIT_CRITICAL(&mux);
}
bool terminal(const char *state) {
  return !strcmp(state, "IDLE") || !strcmp(state, "FINISH") || !strcmp(state, "FAILED") ||
         !strcmp(state, "CANCELLED") || !strcmp(state, "CANCELED");
}
bool alnumHyphenUnderscore(char ch) {
  return (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
         (ch >= '0' && ch <= '9') || ch == '-' || ch == '_';
}

void mergeReport(const char *state, int progress) {
  portENTER_CRITICAL(&mux);
  if (mqttConnected) {
    const uint32_t now = millis();
    if (!isFresh(now)) clearReports();
    const bool stateChanged = state && strcmp(state, merged.state) != 0;
    if (stateChanged) {
      if (terminal(merged.state) && !terminal(state)) merged.progress = -1;
      strcpy(merged.state, state); // length checked by caller
    }
    if (progress >= 0) merged.progress = progress;
    haveReport = true;
    lastReport = now;
    mqttStatus = "reporting";
    if (count && !stateChanged) {
      pending[(head + count - 1) % kQueueSize] = merged;
    } else {
      if (count == kQueueSize) {
        head = (head + 1) % kQueueSize;
        --count;
        ++dropped;
      }
      pending[(head + count++) % kQueueSize] = merged;
    }
  }
  portEXIT_CRITICAL(&mux);
}

bool boundedJson(const char *data, size_t length) {
  // cJSON parses recursively. Bound nesting before handing it a report;
  // actual JSON syntax and matching bracket types are checked by cJSON.
  bool quoted = false, escaped = false;
  int depth = 0;
  for (size_t i = 0; i < length; ++i) {
    const char ch = data[i];
    if (!ch) return false;
    if (quoted) {
      if (escaped) escaped = false;
      else if (ch == '\\') escaped = true;
      else if (ch == '"') quoted = false;
    } else if (ch == '"') quoted = true;
    else if ((ch == '{' || ch == '[') && ++depth > 32) return false;
    else if ((ch == '}' || ch == ']') && --depth < 0) return false;
  }
  return !quoted && depth == 0;
}

void parseReport(const char *data, size_t length) {
  // Require one complete JSON object, not a JSON prefix or an embedded NUL.
  if (!boundedJson(data, length)) return;
  cJSON *root = cJSON_ParseWithLengthOpts(data, length + 1, nullptr, true);
  const cJSON *print = cJSON_GetObjectItemCaseSensitive(root, "print");
  if (cJSON_IsObject(print)) {
    const cJSON *s = cJSON_GetObjectItemCaseSensitive(print, "gcode_state");
    const cJSON *p = cJSON_GetObjectItemCaseSensitive(print, "mc_percent");
    const char *state = cJSON_IsString(s) ? s->valuestring : nullptr;
    if (state) {
      const size_t n = strnlen(state, kStateSize);
      if (!n || n == kStateSize) state = nullptr;
      else {
        for (size_t i = 0; i < n; ++i) {
          if (!alnumHyphenUnderscore(state[i])) { state = nullptr; break; }
        }
      }
    }
    int progress = -1;
    if (cJSON_IsNumber(p) && p->valuedouble >= 0 && p->valuedouble <= 100 &&
        p->valuedouble == p->valueint) progress = p->valueint;
    if (state || progress >= 0) mergeReport(state, progress);
  }
  cJSON_Delete(root);
}

void onData(const esp_mqtt_event_t &e) {
  if (e.current_data_offset == 0) {
    received = expected = 0;
    if (e.retain || !e.topic || e.topic_len != int(strlen(reportTopic)) ||
        memcmp(e.topic, reportTopic, e.topic_len) != 0 || e.total_data_len <= 0 ||
        e.total_data_len > int(kMaxReport)) return;
    const size_t need = size_t(e.total_data_len) + 1;
    if (need > packetCap) {
      // Grow geometrically for incrementally larger reports, bounded at 16 KiB.
      size_t cap = packetCap ? packetCap : 1025;
      while (cap < need) cap = (cap - 1) * 2 + 1;
      void *p = realloc(packet, cap);
      if (!p) return;
      packet = static_cast<char *>(p);
      packetCap = cap;
    }
    expected = e.total_data_len;
  }
  if (!expected || e.current_data_offset < 0 || size_t(e.current_data_offset) != received ||
      e.data_len < 0 || size_t(e.data_len) > expected - received || (!e.data && e.data_len)) {
    received = expected = 0;
    return;
  }
  if (e.data_len) memcpy(packet + received, e.data, e.data_len);
  received += e.data_len;
  if (received == expected) {
    packet[expected] = '\0';
    parseReport(packet, expected);
    received = expected = 0;
  }
}

// Install a custom verifier through ESP-TLS's per-config bundle hook. The
// mbedTLS dummy CA is the same mechanism the stock ESP-IDF 4.x bundle uses.
// TLS stays VERIFY_REQUIRED, with the exact DER leaf hash as the trust anchor
// instead of Web PKI/hostname/date. TLS itself still checks possession of its key.
mbedtls_x509_crt dummyCa{};
int verifyPin(void *context, mbedtls_x509_crt *cert, int depth, uint32_t *flags) {
  if (depth == 0) {
    uint8_t digest[32];
    if (!context || !cert || !cert->raw.p || !cert->raw.len ||
        mbedtls_sha256_ret(cert->raw.p, cert->raw.len, digest, 0) != 0 ||
        memcmp(digest, context, sizeof(digest)) != 0) return MBEDTLS_ERR_X509_FATAL_ERROR;
  }
  *flags = 0; // Parent chain is irrelevant when the leaf is directly pinned.
  return 0;
}
esp_err_t attachPin(void *context) {
  auto *tls = static_cast<mbedtls_ssl_config *>(context);
  mbedtls_ssl_conf_authmode(tls, MBEDTLS_SSL_VERIFY_REQUIRED);
  mbedtls_ssl_conf_ca_chain(tls, &dummyCa, nullptr);
  mbedtls_ssl_conf_verify(tls, verifyPin, cfg.pin);
  mbedtls_ssl_conf_min_version(tls, MBEDTLS_SSL_MAJOR_VERSION_3, MBEDTLS_SSL_MINOR_VERSION_3);
#ifdef MBEDTLS_SSL_RENEGOTIATION
  mbedtls_ssl_conf_renegotiation(tls, MBEDTLS_SSL_RENEGOTIATION_DISABLED);
#endif
  return ESP_OK;
}

void mqttEvent(void *, esp_event_base_t, int32_t eventId, void *eventData) {
  auto &e = *static_cast<esp_mqtt_event_t *>(eventData);
  switch (eventId) {
    case MQTT_EVENT_CONNECTED:
      portENTER_CRITICAL(&mux);
      if (!acceptingEvents) {
        portEXIT_CRITICAL(&mux);
        break;
      }
      clearReports();
      mqttConnected = true;
      subscribed = false;
      mqttStatus = "waiting-report";
      portEXIT_CRITICAL(&mux);
      subscribeId = esp_mqtt_client_subscribe(e.client, reportTopic, 0);
      if (subscribeId < 0) {
        portENTER_CRITICAL(&mux);
        mqttStatus = "subscribe-error";
        portEXIT_CRITICAL(&mux);
      }
      break;
    case MQTT_EVENT_SUBSCRIBED:
      if (subscribeId >= 0 && e.msg_id == subscribeId) {
        portENTER_CRITICAL(&mux);
        subscribed = acceptingEvents && e.data && e.data_len == 1 && e.data[0] == 0;
        if (!subscribed) mqttStatus = "subscribe-refused";
        portEXIT_CRITICAL(&mux);
      }
      break;
    case MQTT_EVENT_DATA:
      onData(e);
      break;
    case MQTT_EVENT_DISCONNECTED:
      received = expected = 0;
      subscribeId = -1;
      portENTER_CRITICAL(&mux);
      clearReports();
      mqttConnected = subscribed = false;
      // Preserve a more useful prior error until a successful reconnect.
      if (strcmp(mqttStatus, "waiting-report") == 0 || strcmp(mqttStatus, "reporting") == 0)
        mqttStatus = "disconnected";
      portEXIT_CRITICAL(&mux);
      break;
    case MQTT_EVENT_ERROR:
      clearLink(e.error_handle && e.error_handle->error_type == MQTT_ERROR_TYPE_CONNECTION_REFUSED
                    ? "broker-refused" : "tls-or-transport-error");
      break;
    default: break;
  }
}

void stopMqtt() {
  portENTER_CRITICAL(&mux);
  acceptingEvents = mqttConnected = subscribed = false;
  clearReports();
  portEXIT_CRITICAL(&mux);
  if (mqtt) {
    esp_mqtt_client_destroy(mqtt);
    mqtt = nullptr;
  }
  free(packet);
  packet = nullptr;
  packetCap = received = expected = 0;
  subscribeId = -1;
  clearLink("idle");
}

bool startMqtt() {
  esp_mqtt_client_config_t options{};
  options.host = cfg.ip;
  options.port = 8883;
  options.transport = MQTT_TRANSPORT_OVER_SSL;
  options.protocol_ver = MQTT_PROTOCOL_V_3_1_1;
  options.username = "bblp";
  options.password = cfg.access;
  options.crt_bundle_attach = attachPin;
  options.skip_cert_common_name_check = true; // Exact leaf pin authenticates the peer.
  options.keepalive = 20;
  options.network_timeout_ms = 5000;
  options.reconnect_timeout_ms = 5000;
  options.buffer_size = 2048;
  options.out_buffer_size = 512;
  options.task_stack = 8192;
  options.task_prio = 1;
  mqtt = esp_mqtt_client_init(&options);
  portENTER_CRITICAL(&mux);
  acceptingEvents = true;
  portEXIT_CRITICAL(&mux);
  if (mqtt && esp_mqtt_client_register_event(mqtt, MQTT_EVENT_ANY, mqttEvent, nullptr) == ESP_OK &&
      esp_mqtt_client_start(mqtt) == ESP_OK) return true;
  stopMqtt();
  clearLink("mqtt-start-error");
  return false;
}

bool validIp(const char *p) {
  // Require canonical dotted-decimal IPv4. No DNS/SNI, URI or port injection.
  uint8_t addr[4]{};
  for (size_t i = 0; i < 4; ++i) {
    const char *start = p;
    int value = 0;
    while (*p >= '0' && *p <= '9' && p - start < 3) value = value * 10 + *p++ - '0';
    if (p == start || (p - start > 1 && *start == '0') || value > 255) return false;
    addr[i] = value;
    if (i < 3 && *p++ != '.') return false;
  }
  return !*p && addr[0] != 0 && addr[0] != 127 && addr[0] < 224;
}

bool validate(const Config &c) {
  if (!memchr(c.ssid, 0, sizeof(c.ssid)) || !*c.ssid ||
      !memchr(c.wifiKey, 0, sizeof(c.wifiKey)) ||
      !memchr(c.ip, 0, sizeof(c.ip)) || !validIp(c.ip) ||
      !memchr(c.serial, 0, sizeof(c.serial)) || !*c.serial ||
      !memchr(c.access, 0, sizeof(c.access)) || !*c.access) return false;
  for (const char *p = c.serial; *p; ++p) {
    if (!alnumHyphenUnderscore(*p)) return false;
  }
  return true;
}

int nibble(char ch) {
  if (ch >= '0' && ch <= '9') return ch - '0';
  if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
  if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
  return -1;
}
bool decodeHex(const char *text, uint8_t *out, size_t bytes, bool allowZero) {
  if (strlen(text) != bytes * 2) return false;
  for (size_t i = 0; i < bytes; ++i) {
    const int a = nibble(text[i * 2]), b = nibble(text[i * 2 + 1]);
    if (a < 0 || b < 0 || (!allowZero && !a && !b)) return false;
    out[i] = (a << 4) | b;
  }
  return true;
}
bool decodeString(const char *text, char *out, size_t cap) {
  const size_t n = strlen(text);
  if (!n || n % 2 || n / 2 >= cap) return false;
  return decodeHex(text, reinterpret_cast<uint8_t *>(out), n / 2, false);
}
bool parseConfig(char *params, Config &out) {
  char *save = nullptr;
  const char *v[6];
  for (size_t i = 0; i < 6; ++i) {
    v[i] = strtok_r(i == 0 ? params : nullptr, " ", &save);
    if (!v[i]) return false;
  }
  if (strtok_r(nullptr, " ", &save) || strlen(v[2]) >= sizeof(out.ip) ||
      strlen(v[3]) >= sizeof(out.serial)) return false;
  strcpy(out.ip, v[2]);
  strcpy(out.serial, v[3]);
  return decodeString(v[0], out.ssid, sizeof(out.ssid)) &&
         (!strcmp(v[1], "-") || decodeString(v[1], out.wifiKey, sizeof(out.wifiKey))) &&
         decodeString(v[4], out.access, sizeof(out.access)) &&
         decodeHex(v[5], out.pin, sizeof(out.pin), true) && validate(out);
}

bool loadConfig() {
  nvs_handle_t nvs;
  if (nvs_open(kNvsName, NVS_READONLY, &nvs) != ESP_OK) return false;
  size_t size = sizeof(cfg);
  const esp_err_t err = nvs_get_blob(nvs, kNvsKey, &cfg, &size);
  nvs_close(nvs);
  return err == ESP_OK && size == sizeof(cfg) && validate(cfg);
}
bool saveConfig(const Config *candidate) {
  nvs_handle_t nvs;
  if (nvs_open(kNvsName, NVS_READWRITE, &nvs) != ESP_OK) return false;
  esp_err_t err = candidate ? nvs_set_blob(nvs, kNvsKey, candidate, sizeof(*candidate))
                            : nvs_erase_key(nvs, kNvsKey);
  if (!candidate && err == ESP_ERR_NVS_NOT_FOUND) err = ESP_OK;
  if (err == ESP_OK) err = nvs_commit(nvs);
  nvs_close(nvs);
  return err == ESP_OK;
}

// Network worker only from here to the end of the namespace.
uint32_t wifiTriedAt, mqttTriedAt, syncAt;
bool wifiStarted = false, mqttTried = false, syncSent = false;

void applyConfig(const Config *candidate) {
  // Invalidate immediately, even if destroying the previous client takes a timeout.
  portENTER_CRITICAL(&mux);
  configured = candidate != nullptr;
  clearReports();
  acceptingEvents = mqttConnected = subscribed = false;
  dropped = 0;
  portEXIT_CRITICAL(&mux);
  stopMqtt();
  if (wifiStarted) WiFi.mode(WIFI_OFF);
  wifiStarted = mqttTried = syncSent = false;
  if (candidate) {
    cfg = *candidate;
    snprintf(reportTopic, sizeof(reportTopic), "device/%s/report", cfg.serial);
    snprintf(requestTopic, sizeof(requestTopic), "device/%s/request", cfg.serial);
  } else {
    cfg = {};
  }
}

void command(Line &line) {
  if (!strcmp(line.text, "NET STATUS")) {
    portENTER_CRITICAL(&mux);
    const bool fresh = isFresh(millis()), enabled = configured;
    const char *status = mqttStatus;
    const uint32_t overflow = dropped;
    portEXIT_CRITICAL(&mux);
    const bool wifi = enabled && wifiStarted && WiFi.status() == WL_CONNECTED;
    Serial.printf("NET STATUS configured=%d wifi=%d online=%d mqtt=%s dropped=%lu\n",
                  enabled, wifi, fresh, status, static_cast<unsigned long>(overflow));
  } else if (!strcmp(line.text, "NET OFF")) {
    if (!saveConfig(nullptr)) Serial.println("NET ERR storage");
    else {
      applyConfig(nullptr);
      Serial.println("NET OK offline");
    }
  } else if (!strncmp(line.text, "NET SET ", 8)) {
    Config next{};
    if (!parseConfig(line.text + 8, next)) Serial.println("NET ERR invalid-config");
    else if (!saveConfig(&next)) Serial.println("NET ERR storage");
    else {
      applyConfig(&next);
      Serial.println("NET OK saved");
    }
  } else if (!strcmp(line.text, "NET HELP")) {
    Serial.println("NET OK use USB printer-provision.py or NET STATUS / NET OFF");
  } else if (!strncmp(line.text, "NET", 3)) {
    Serial.println("NET ERR unknown-command");
  }
}

void serviceNetwork() {
  const uint32_t now = millis();
  if (!configured) return;
  if (!wifiStarted || WiFi.status() != WL_CONNECTED) {
    if (mqtt) stopMqtt();
    mqttTried = syncSent = false;
    if (!wifiStarted || uint32_t(now - wifiTriedAt) >= kWifiRetryMs) {
      WiFi.mode(WIFI_STA);
      WiFi.setAutoReconnect(false);
      WiFi.begin(cfg.ssid, *cfg.wifiKey ? cfg.wifiKey : nullptr);
      wifiStarted = true;
      wifiTriedAt = now;
    }
    return;
  }
  if (!mqtt) {
    if (!mqttTried || uint32_t(now - mqttTriedAt) >= 5000) {
      mqttTried = true;
      mqttTriedAt = now;
      startMqtt();
    }
    return;
  }
  portENTER_CRITICAL(&mux);
  const bool ready = subscribed, fresh = isFresh(millis());
  if (!fresh && haveReport) {
    clearReports();
    mqttStatus = "waiting-report";
  }
  portEXIT_CRITICAL(&mux);
  if (!ready) syncSent = false;
  if (ready && (!syncSent || (!fresh && uint32_t(now - syncAt) >= kSyncMs))) {
    syncSent = true;
    syncAt = now;
    esp_mqtt_client_enqueue(mqtt, requestTopic, kPushAll, 0, 0, 0, true);
  }
}

void worker(void *) {
  WiFi.persistent(false); // Our versioned NVS blob is the only credential store.
  if (loadConfig()) applyConfig(&cfg);
  else cfg = {};
  Line line{};
  for (;;) {
    if (xQueueReceive(lines, &line, pdMS_TO_TICKS(40)) == pdPASS) {
      command(line);
      memset(&line, 0, sizeof(line));
    }
    serviceNetwork();
  }
}
} // namespace

void netBegin() {
  if (lines) return;
  lines = xQueueCreate(1, sizeof(Line));
  if (lines && xTaskCreate(worker, "printer-net", 6144, nullptr, 1, nullptr) != pdPASS) {
    vQueueDelete(lines);
    lines = nullptr;
  }
}

void netPoll() {
  if (!lines || !uxQueueSpacesAvailable(lines)) return;
  for (int i = 0; i < 96 && Serial.available() > 0; ++i) {
    const int ch = Serial.read();
    if (ch < 0) break;
    if (ch == '\n') {
      if (!discardLine && lineLen) {
        xQueueSend(lines, &input, 0);
        memset(&input, 0, sizeof(input));
        lineLen = 0;
        return;
      }
      memset(&input, 0, sizeof(input));
      discardLine = false;
      lineLen = 0;
    } else if (ch != '\r' && !discardLine) {
      if (ch < ' ' || ch > '~' || lineLen == sizeof(input.text) - 1) discardLine = true;
      else input.text[lineLen++] = ch;
    }
  }
}

bool netConfigured() {
  portENTER_CRITICAL(&mux);
  const bool result = configured;
  portEXIT_CRITICAL(&mux);
  return result;
}

bool netOnline() {
  portENTER_CRITICAL(&mux);
  const bool result = isFresh(millis());
  portEXIT_CRITICAL(&mux);
  return result;
}

bool netRead(char *state, size_t len, int &progress) {
  Report report = kEmpty;
  portENTER_CRITICAL(&mux);
  const bool result = count && isFresh(millis());
  if (result) {
    report = pending[head];
    head = (head + 1) % kQueueSize;
    --count;
  }
  portEXIT_CRITICAL(&mux);
  if (state && len) {
    const size_t n = min(len - 1, strlen(report.state));
    memcpy(state, report.state, n);
    state[n] = '\0';
  }
  progress = report.progress;
  return result;
}
