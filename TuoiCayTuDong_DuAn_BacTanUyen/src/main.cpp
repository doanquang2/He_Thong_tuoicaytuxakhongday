#include <Arduino.h>
#include <esp_task_wdt.h>
#include "Config.h"
#include "Globals.h"
#include "LoRaModule.h"
#include "BlynkModule.h"
#include "ControlModule.h"

TaskHandle_t TaskLoRaHandle;
TaskHandle_t TaskBlynkHandle;
TaskHandle_t TaskControlHandle;

void setup() {
  Serial.begin(115200);

  // Khởi tạo Mutex
  xLoRaMutex = xSemaphoreCreateMutex();

  // Khởi tạo Watchdog Timer
  esp_task_wdt_init(WDT_TIMEOUT, true); // true = reset khi timeout

  // Khởi tạo các module
  setupControl();
  setupLoRa();
  setupBlynk();

  xTaskCreatePinnedToCore(blynkTask,   "BlynkTask",   8192, NULL, 1, &TaskBlynkHandle,   1);
  xTaskCreatePinnedToCore(loRaTask,    "LoRaTask",    4096, NULL, 2, &TaskLoRaHandle,    1);
  xTaskCreatePinnedToCore(controlTask, "ControlTask", 8192, NULL, 1, &TaskControlHandle, 1);

}

void loop() {
  vTaskDelete(NULL); 
}