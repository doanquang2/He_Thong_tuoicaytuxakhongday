#include "LoRaModule.h"
#include <esp_task_wdt.h>
#include "Config.h"
#include "Globals.h"
#include <LoRa.h>
#include <SPI.h>

void setupLoRa() {
  LoRa.setPins(LORA_NSS, LORA_RST, LORA_DIO0);
  if (!LoRa.begin(LORA_FREQ)) {
    Serial.println("LoRa Init Failed!");
    while (1);
  }
  LoRa.setSpreadingFactor(12);
  LoRa.setSignalBandwidth(62.5E3);
  LoRa.setCodingRate4(8);
  LoRa.setTxPower(20);
  Serial.println("LoRa Init OK");
}

void sendLoRaCommand(String cmd) {
  // Dùng Mutex để đảm bảo không bị xung đột với việc nhận
  if (xSemaphoreTake(xLoRaMutex, portMAX_DELAY) == pdTRUE) {
    LoRa.beginPacket();
    LoRa.print(cmd);
    LoRa.endPacket();
    LoRa.idle(); // Chuyển về chế độ chờ
    xSemaphoreGive(xLoRaMutex);
    Serial.println("Gửi LoRa: " + cmd);
  }
}

// Task chạy nền chuyên để nhận dữ liệu
void loRaTask(void *pvParameters) {
  esp_task_wdt_add(NULL); // Đăng ký task này với WDT
  while (1) {
    esp_task_wdt_reset(); // Báo cáo WDT
    if (xSemaphoreTake(xLoRaMutex, 100 / portTICK_PERIOD_MS) == pdTRUE) {
      int packetSize = LoRa.parsePacket();
      if (packetSize) {
        String msg = "";
        while (LoRa.available()) {
          msg += (char)LoRa.read();
        }
        incomingMessage = msg;
        lastRssi = LoRa.packetRssi(); // Lưu RSSI của gói tin vừa nhận
        newMsgAvailable = true;
        Serial.println("Nhận LoRa: " + msg);
      }
      xSemaphoreGive(xLoRaMutex);
    }
    vTaskDelay(10 / portTICK_PERIOD_MS); // Nghỉ ngắn để nhường CPU
  }
}
