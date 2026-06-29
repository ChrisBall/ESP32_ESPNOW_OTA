#pragma once
#include <Arduino.h>
#include <esp_now.h>
#include <WiFi.h>
#include <FS.h>

#define ENO_CHUNK_SIZE        200
#define ENO_PACKET_TYPE_INIT  0x01
#define ENO_PACKET_TYPE_DATA  0x02
#define ENO_PACKET_TYPE_DONE  0x03
#define ENO_INIT_REPEATS      5
#define ENO_DONE_REPEATS      5
#define ENO_INIT_REPEAT_MS    50
#define ENO_PASSWORD_LEN      16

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

struct ENO_DonePacket {
  uint8_t type;
};

class ENO_Sender {
public:
  bool begin(const char* password = "");

  // Send firmware from a byte array (e.g. a firmware_data.h header)
  bool sendFromArray(const uint8_t* firmware, uint32_t size,
                     uint16_t version, uint16_t delayMs = 10,
                     void (*onProgress)(uint32_t, uint32_t) = nullptr,
                     uint32_t progressInterval = 100);

  // Send firmware from a file on LittleFS (or any FS)
  bool sendFromFile(fs::File& file, uint16_t version,
                    uint16_t delayMs = 10,
                    void (*onProgress)(uint32_t, uint32_t) = nullptr,
                    uint32_t progressInterval = 100);

private:
  bool _sendPackets(uint32_t firmwareSize, uint32_t totalChunks,
                    uint32_t crc, uint16_t version,
                    uint16_t delayMs,
                    void (*onProgress)(uint32_t, uint32_t),
                    uint32_t progressInterval,
                    const uint8_t* arrayData,
                    fs::File* fileData);
  static uint32_t _crc32FromArray(const uint8_t* data, size_t len);
  static uint32_t _crc32FromFile(fs::File& file);
  static void     _onSent(const wifi_tx_info_t* tx_info, esp_now_send_status_t status);
  uint8_t _broadcast[6] = {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF};
  char    _password[ENO_PASSWORD_LEN] = {};
};
