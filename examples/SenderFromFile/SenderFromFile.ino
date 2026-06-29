#include <ENO_Sender.h>
#include <LittleFS.h>
#include <WebServer.h>
#include <WiFi.h>

// Use this approach when the firmware binary is stored in LittleFS,
// allowing it to be updated independently of the sender sketch.
// A button on the served webpage triggers the broadcast — well suited
// to a controller device that also serves a settings UI.
//
// Place your receiver firmware binary in your /data folder as
// "firmware.bin" and upload it to LittleFS using the Arduino IDE
// LittleFS upload tool before triggering the broadcast.

#define AP_NAME      "MyDevice"
#define AP_PASSWORD  "password123"
#define OTA_PASSWORD "my-ota-secret"  // must match receiver
#define OTA_VERSION  2                // must be higher than receiver's CURRENT_VERSION
#define FIRMWARE_PATH "/firmware.bin"

ENO_Sender  sender;
WebServer   server(80);
bool        otaPending = false;

void onProgress(uint32_t sent, uint32_t total) {
  Serial.printf("Progress: %d / %d chunks (%.1f%%)\n",
                sent, total, 100.0f * sent / total);
}

void handleOTA() {
  otaPending = true;
  server.send(200, "text/plain", "OTA broadcast starting...");
}

void handleRoot() {
  String html = "<html><body>";
  html += "<h2>Receiver OTA Update</h2>";
  html += "<p>Firmware: " FIRMWARE_PATH "</p>";
  html += "<button onclick=\"fetch('/ota',{method:'POST'}).then(r=>r.text()).then(t=>alert(t))\">";
  html += "Broadcast firmware to receivers</button>";
  html += "</body></html>";
  server.send(200, "text/html", html);
}

void setup() {
  Serial.begin(115200);
  delay(500);

  if (!LittleFS.begin()) {
    Serial.println("LittleFS mount failed");
    return;
  }

  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(AP_NAME, AP_PASSWORD);
  Serial.print("AP IP: ");
  Serial.println(WiFi.softAPIP());

  if (!sender.begin(OTA_PASSWORD)) {
    Serial.println("Sender init failed");
    return;
  }

  server.on("/",    HTTP_GET,  handleRoot);
  server.on("/ota", HTTP_POST, handleOTA);
  server.begin();

  Serial.println("Ready. Connect to AP and open 192.168.4.1");
}

void loop() {
  server.handleClient();

  if (otaPending) {
    otaPending = false;

    if (!LittleFS.exists(FIRMWARE_PATH)) {
      Serial.println("firmware.bin not found in LittleFS");
      return;
    }

    fs::File file = LittleFS.open(FIRMWARE_PATH, "r");
    if (!file) {
      Serial.println("Failed to open firmware.bin");
      return;
    }

    Serial.printf("Starting OTA broadcast from file (%d bytes)...\n", file.size());
    sender.sendFromFile(
      file,
      OTA_VERSION,
      /*delayMs=*/          10,
      onProgress,
      /*progressInterval=*/ 100
    );
    file.close();
    Serial.println("Broadcast complete.");
  }
}
