#pragma once
#include <Arduino.h>
#include <esp_now.h>
#include <WiFi.h>
#include <esp_ota_ops.h>

#define ENO_CHUNK_SIZE        200
#define ENO_PACKET_TYPE_INIT  0x01
#define ENO_PACKET_TYPE_DATA  0x02
#define ENO_PACKET_TYPE_DONE  0x03
#define ENO_PASSWORD_LEN      16

enum ENO_State {
  ENO_IDLE,
  ENO_RECEIVING,
  ENO_DONE_OK,
  ENO_DONE_FAIL,
  ENO_CURRENT
};

struct ENO_InitPacket {
  uint8_t  type;
  uint16_t version;
  uint32_t totalChunks;
  uint32_t firmwareSize;
  uint32_t crc32;
  char     password[ENO_PASSWORD_LEN];
};

struct ENO_DataPacket {
  uint8_t  type;
  uint32_t seqNum;
  uint16_t len;
  uint8_t  data[ENO_CHUNK_SIZE];
};

class ENO_Receiver {
public:
  // Standard begin — library owns the ESP-NOW callback
  bool begin(uint16_t currentVersion, const char* password = "");

  // Use this overload if your app already owns the ESP-NOW callback.
  // Pass registerCallback=false, then call handlePacket() from your own
  // callback for any packet where isOtaPacket() returns true.
  bool begin(uint16_t currentVersion, const char* password, bool registerCallback);

  // --- Callback setters ---
  void setHandleStart(void (*fn)(uint16_t version, uint32_t totalChunks)) { _onStart = fn; }
  void setHandleChunk(void (*fn)(uint32_t received, uint32_t total))      { _onChunk = fn; }
  void setHandleSuccess(void (*fn)())                                      { _onSuccess = fn; }
  void setHandleFail(void (*fn)(const char* reason))                       { _onFail = fn; }
  void setHandleCurrent(void (*fn)())                                      { _onCurrent = fn; }

  // Returns true if the packet is an OTA packet (type 0x01, 0x02, 0x03)
  static bool isOtaPacket(const uint8_t* data, int len) {
    if (len < 1) return false;
    return data[0] == ENO_PACKET_TYPE_INIT ||
           data[0] == ENO_PACKET_TYPE_DATA ||
           data[0] == ENO_PACKET_TYPE_DONE;
  }

  // Call from your own ESP-NOW callback when isOtaPacket() is true
  void handlePacket(const uint8_t* data, int len) { _handlePacket(data, len); }

  ENO_State getState() const { return _state; }
  bool      isDone()   const { return _state == ENO_DONE_OK || _state == ENO_DONE_FAIL || _state == ENO_CURRENT; }

  // Call in loop() — handles reboot after success
  void update(uint32_t rebootDelayMs = 2000);

private:
  static ENO_Receiver* _instance;
  static void _onReceive(const esp_now_recv_info_t* info, const uint8_t* data, int len);
  void        _handlePacket(const uint8_t* data, int len);
  void        _fail(const char* reason);

  uint16_t _currentVersion = 0;
  char     _password[ENO_PASSWORD_LEN] = {};

  void (*_onStart)(uint16_t version, uint32_t totalChunks) = nullptr;
  void (*_onChunk)(uint32_t received, uint32_t total)      = nullptr;
  void (*_onSuccess)()                                      = nullptr;
  void (*_onFail)(const char* reason)                       = nullptr;
  void (*_onCurrent)()                                      = nullptr;

  ENO_State _state           = ENO_IDLE;
  uint32_t  _totalChunks     = 0;
  uint32_t  _firmwareSize    = 0;
  uint32_t  _expectedCRC     = 0;
  uint32_t  _receivedChunks  = 0;
  uint32_t  _doneAt          = 0;

  esp_ota_handle_t       _otaHandle    = 0;
  const esp_partition_t* _otaPartition = nullptr;
};
