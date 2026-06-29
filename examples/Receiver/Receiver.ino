#include <ENO_Receiver.h>

#define CURRENT_VERSION 1                // bump this to match the version you just flashed
#define OTA_PASSWORD    "my-ota-secret"  // must match sender

ENO_Receiver receiver;

// --- OTA callbacks ---

void onStart(uint16_t ver, uint32_t chunks) {
  Serial.printf("OTA started - v%d, expecting %d chunks\n", ver, chunks);
}
void onChunk(uint32_t received, uint32_t total) {
  if (received % 200 == 0)
    Serial.printf("  chunks: %d / %d\n", received, total);
}
void onSuccess()                { Serial.println("OTA success - rebooting..."); }
void onFail(const char* reason) { Serial.printf("OTA failed: %s\n", reason); }
void onCurrent()                { Serial.println("Firmware already current, ignoring update."); }

// ----------------------------------------------------------------
// OPTION A — library owns the ESP-NOW callback (simple, default)
//
// Use this if you are NOT using ESP-NOW for anything else.
// ----------------------------------------------------------------
void setupOptionA() {
  if (!receiver.begin(CURRENT_VERSION, OTA_PASSWORD))
    Serial.println("Receiver init failed");
  else
    Serial.printf("Receiver ready (running v%d)\n", CURRENT_VERSION);
}

// ----------------------------------------------------------------
// OPTION B — your app owns the ESP-NOW callback (shared use)
//
// Use this if you are ALSO using ESP-NOW for your own messages.
// Pass registerCallback=false, then route packets manually below.
// ----------------------------------------------------------------
void myAppReceiveCallback(const esp_now_recv_info_t* info,
                          const uint8_t* data, int len) {
  if (ENO_Receiver::isOtaPacket(data, len)) {
    receiver.handlePacket(data, len);
  } else {
    // handle your own application messages here
  }
}

void setupOptionB() {
  if (!receiver.begin(CURRENT_VERSION, OTA_PASSWORD, false))
    Serial.println("Receiver init failed");
  else {
    esp_now_register_recv_cb(myAppReceiveCallback);
    Serial.printf("Receiver ready (running v%d)\n", CURRENT_VERSION);
  }
}

// ----------------------------------------------------------------

void setup() {
  Serial.begin(115200);
  delay(500);
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();

  receiver.setHandleStart(onStart);
  receiver.setHandleChunk(onChunk);
  receiver.setHandleSuccess(onSuccess);
  receiver.setHandleFail(onFail);
  receiver.setHandleCurrent(onCurrent);

  setupOptionA();   // swap to setupOptionB() if sharing ESP-NOW
}

void loop() {
  receiver.update(/*rebootDelayMs=*/2000);
}
