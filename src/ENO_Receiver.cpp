#include "ENO_Receiver.h"

ENO_Receiver* ENO_Receiver::_instance = nullptr;

bool ENO_Receiver::begin(uint16_t currentVersion, const char* password) {
  return begin(currentVersion, password, true);
}

bool ENO_Receiver::begin(uint16_t currentVersion, const char* password,
                         bool registerCallback) {
  _currentVersion = currentVersion;
  strncpy(_password, password, ENO_PASSWORD_LEN - 1);
  _password[ENO_PASSWORD_LEN - 1] = '\0';
  _instance = this;

  if (esp_now_init() != ESP_OK) return false;
  if (registerCallback)
    esp_now_register_recv_cb(_onReceive);
  return true;
}

void ENO_Receiver::update(uint32_t rebootDelayMs) {
  if (_state == ENO_DONE_OK && millis() - _doneAt >= rebootDelayMs)
    esp_restart();
}

void ENO_Receiver::_onReceive(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
  if (_instance) _instance->_handlePacket(data, len);
}

void ENO_Receiver::_fail(const char* reason) {
  esp_ota_abort(_otaHandle);
  _state = ENO_DONE_FAIL;
  if (_onFail) _onFail(reason);
}

void ENO_Receiver::_handlePacket(const uint8_t* data, int len) {
  if (len < 1) return;
  uint8_t type = data[0];

  if (type == ENO_PACKET_TYPE_INIT) {
    if (len < (int)sizeof(ENO_InitPacket)) return;
    if (_state == ENO_RECEIVING) return;

    const ENO_InitPacket* init = (const ENO_InitPacket*)data;

    if (strncmp(init->password, _password, ENO_PASSWORD_LEN) != 0) return;

    if (init->version <= _currentVersion) {
      _state = ENO_CURRENT;
      if (_onCurrent) _onCurrent();
      return;
    }

    _totalChunks    = init->totalChunks;
    _firmwareSize   = init->firmwareSize;
    _expectedCRC    = init->crc32;
    _receivedChunks = 0;

    _otaPartition = esp_ota_get_next_update_partition(nullptr);
    if (!_otaPartition) { _fail("No OTA partition"); return; }
    if (esp_ota_begin(_otaPartition, _firmwareSize, &_otaHandle) != ESP_OK) {
      _fail("ota_begin failed"); return;
    }

    _state = ENO_RECEIVING;
    if (_onStart) _onStart(init->version, _totalChunks);

  } else if (type == ENO_PACKET_TYPE_DATA) {
    if (_state != ENO_RECEIVING) return;
    if (len < (int)(sizeof(ENO_DataPacket) - ENO_CHUNK_SIZE)) return;

    const ENO_DataPacket* pkt = (const ENO_DataPacket*)data;
    if (esp_ota_write(_otaHandle, pkt->data, pkt->len) != ESP_OK) {
      _fail("ota_write failed"); return;
    }
    _receivedChunks++;
    if (_onChunk) _onChunk(_receivedChunks, _totalChunks);

  } else if (type == ENO_PACKET_TYPE_DONE) {
    if (_state != ENO_RECEIVING) return;

    if (_receivedChunks < _totalChunks) {
      _fail("Missing chunks"); return;
    }
    if (esp_ota_end(_otaHandle) != ESP_OK) {
      _fail("ota_end failed"); return;
    }
    if (esp_ota_set_boot_partition(_otaPartition) != ESP_OK) {
      _fail("set_boot_partition failed"); return;
    }

    _state = ENO_DONE_OK;
    _doneAt = millis();
    if (_onSuccess) _onSuccess();
  }
}
