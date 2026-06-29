#include "ENO_Sender.h"

void ENO_Sender::_onSent(const wifi_tx_info_t* tx_info, esp_now_send_status_t status) {
  // one-way: no retry logic needed
}

uint32_t ENO_Sender::_crc32FromArray(const uint8_t* data, size_t len) {
  uint32_t crc = 0xFFFFFFFF;
  for (size_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (int j = 0; j < 8; j++)
      crc = (crc >> 1) ^ (0xEDB88320 & -(crc & 1));
  }
  return ~crc;
}

uint32_t ENO_Sender::_crc32FromFile(fs::File& file) {
  uint32_t crc = 0xFFFFFFFF;
  uint8_t buf[64];
  file.seek(0);
  while (file.available()) {
    int n = file.read(buf, sizeof(buf));
    for (int i = 0; i < n; i++) {
      crc ^= buf[i];
      for (int j = 0; j < 8; j++)
        crc = (crc >> 1) ^ (0xEDB88320 & -(crc & 1));
    }
  }
  file.seek(0);
  return ~crc;
}

bool ENO_Sender::begin(const char* password) {
  strncpy(_password, password, ENO_PASSWORD_LEN - 1);
  _password[ENO_PASSWORD_LEN - 1] = '\0';

  if (esp_now_init() != ESP_OK) return false;
  esp_now_register_send_cb(_onSent);

  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, _broadcast, 6);
  peer.channel = 0;
  peer.encrypt = false;
  return esp_now_add_peer(&peer) == ESP_OK;
}

bool ENO_Sender::sendFromArray(const uint8_t* firmware, uint32_t size,
                               uint16_t version, uint16_t delayMs,
                               void (*onProgress)(uint32_t, uint32_t),
                               uint32_t progressInterval) {
  uint32_t totalChunks = (size + ENO_CHUNK_SIZE - 1) / ENO_CHUNK_SIZE;
  uint32_t crc = _crc32FromArray(firmware, size);
  return _sendPackets(size, totalChunks, crc, version, delayMs,
                      onProgress, progressInterval, firmware, nullptr);
}

bool ENO_Sender::sendFromFile(fs::File& file, uint16_t version,
                              uint16_t delayMs,
                              void (*onProgress)(uint32_t, uint32_t),
                              uint32_t progressInterval) {
  uint32_t size = file.size();
  uint32_t totalChunks = (size + ENO_CHUNK_SIZE - 1) / ENO_CHUNK_SIZE;
  uint32_t crc = _crc32FromFile(file);  // rewinds file after reading
  return _sendPackets(size, totalChunks, crc, version, delayMs,
                      onProgress, progressInterval, nullptr, &file);
}

bool ENO_Sender::_sendPackets(uint32_t firmwareSize, uint32_t totalChunks,
                              uint32_t crc, uint16_t version,
                              uint16_t delayMs,
                              void (*onProgress)(uint32_t, uint32_t),
                              uint32_t progressInterval,
                              const uint8_t* arrayData,
                              fs::File* fileData) {
  // 1. Init
  ENO_InitPacket init = {};
  init.type         = ENO_PACKET_TYPE_INIT;
  init.version      = version;
  init.totalChunks  = totalChunks;
  init.firmwareSize = firmwareSize;
  init.crc32        = crc;
  strncpy(init.password, _password, ENO_PASSWORD_LEN - 1);

  for (int r = 0; r < ENO_INIT_REPEATS; r++) {
    esp_now_send(_broadcast, (uint8_t*)&init, sizeof(init));
    delay(ENO_INIT_REPEAT_MS);
  }

  // 2. Chunks
  for (uint32_t seq = 0; seq < totalChunks; seq++) {
    ENO_DataPacket pkt = {};
    pkt.type   = ENO_PACKET_TYPE_DATA;
    pkt.seqNum = seq;

    if (arrayData) {
      uint32_t offset = seq * ENO_CHUNK_SIZE;
      pkt.len = min((uint32_t)ENO_CHUNK_SIZE, firmwareSize - offset);
      memcpy(pkt.data, arrayData + offset, pkt.len);
    } else {
      pkt.len = fileData->read(pkt.data, ENO_CHUNK_SIZE);
    }

    esp_now_send(_broadcast, (uint8_t*)&pkt, sizeof(pkt));
    delay(delayMs);

    if (onProgress && (seq % progressInterval == 0))
      onProgress(seq, totalChunks);
  }

  // 3. Done
  ENO_DonePacket done = { ENO_PACKET_TYPE_DONE };
  for (int r = 0; r < ENO_DONE_REPEATS; r++) {
    esp_now_send(_broadcast, (uint8_t*)&done, sizeof(done));
    delay(ENO_INIT_REPEAT_MS);
  }

  if (onProgress) onProgress(totalChunks, totalChunks);
  return true;
}
