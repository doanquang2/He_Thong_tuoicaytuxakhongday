#include "BlynkModule.h"
#include <esp_task_wdt.h>
#include <Preferences.h>
#include "Config.h"
#include "Globals.h"
#include "LoRaModule.h"
#include <BlynkSimpleEsp32.h>
#include <WidgetRTC.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>

WidgetRTC rtc;

unsigned long manualPumpStartTime = 0;
bool manualPumpOn = false;
unsigned long manualPumpTimeout = 30 * 60 * 1000; // Mặc định 30 phút

void setupBlynk() {
  Blynk.begin(BLYNK_AUTH_TOKEN, WIFI_SSID, WIFI_PASS);
  rtc.begin();
}

// === CÁC HÀM WRAPPER ===
void blynkWrite(int pin, int val) {
  Blynk.virtualWrite(pin, val);
}

void blynkWrite(int pin, String val) {
  Blynk.virtualWrite(pin, val);
}

// Hàm gửi tin nhắn qua Telegram
void sendTelegramMessage(String msg) {
  if (WiFi.status() == WL_CONNECTED) {
    WiFiClientSecure client;
    client.setInsecure(); // Bỏ qua kiểm tra chứng chỉ SSL để chạy nhanh hơn
    
    HTTPClient http;
    String url = "https://api.telegram.org/bot" + String(TELEGRAM_BOT_TOKEN) + "/sendMessage";
    
    if (http.begin(client, url)) {
      http.addHeader("Content-Type", "application/json");
      // Tạo JSON payload
      String payload = "{\"chat_id\":\"" + String(TELEGRAM_CHAT_ID) + "\",\"text\":\"" + msg + "\"}";
      
      int httpCode = http.POST(payload);
      http.end();
    }
  }
}

void blynkLogEvent(String event, String msg) {
  // Blynk.logEvent(event, msg); // Tắt gửi Email cũ
  sendTelegramMessage(msg);      // Gửi qua Telegram
}

// Hàm kiểm tra giờ (cho phép trễ 5 phút)
bool isTimeForAuto() {
  int currentMins = hour() * 60 + minute();
  
  auto check = [&](String t) {
    if (t.length() != 5) return false;
    int h = t.substring(0, 2).toInt();
    int m = t.substring(3, 5).toInt();
    int target = h * 60 + m;
    return (currentMins >= target && currentMins <= target + 5);
  };

  return check(gioLan1) || check(gioLan2);
}

void blynkTask(void *pvParameters) {
  esp_task_wdt_add(NULL); // Đăng ký task này với WDT
  while (1) {
    esp_task_wdt_reset(); // Báo cáo WDT
    Blynk.run();

    // Xóa bộ nhớ lúc 12h đêm (00:00)
    static int lastDay = -1;
    if (hour() == 0 && minute() == 0 && day() != lastDay) {
      lastDay = day();
      Preferences preferences;
      preferences.begin("water", false);
      preferences.putInt("lastSlave", 0); // Reset về 0
      preferences.end();
      blynkWrite(V1, "ĐÃ XÓA BỘ NHỚ NGÀY MỚI (00:00)");
    }

    // Kiểm tra tự tắt bơm Master Manual sau 30 phút
    if (manualPumpOn && (millis() - manualPumpStartTime > manualPumpTimeout)) {
      digitalWrite(RELAY_CAP_NGUON, LOW);
      manualPumpOn = false;
      blynkWrite(V5, 0);
      blynkWrite(V1, "⚠️ BƠM MASTER: TỰ TẮT (QUÁ GIỜ)");
      sendTelegramMessage("⚠️ CẢNH BÁO: Bơm Master đã tự động tắt do chạy quá thời gian cài đặt!");
    }

    // Cập nhật giờ hiện tại lên Blynk mỗi giây (V2)
    static unsigned long lastTimeUpdate = 0;
    if (millis() - lastTimeUpdate >= 1000) {
      lastTimeUpdate = millis();
      char timeStr[9];
      sprintf(timeStr, "%02d:%02d:%02d", hour(), minute(), second());
      blynkWrite(V2, String(timeStr));
    }
    
    // Kiểm tra lịch tự động mỗi phút
    static unsigned long lastCheck = 0;
    if (millis() - lastCheck > 60000) {
      lastCheck = millis();
      if (isTimeForAuto() && !dangChayAuto) {
        dangChayAuto = true;
        // Tắt bơm Manual nếu đang bật để tránh xung đột với Auto
        if (manualPumpOn) {
          manualPumpOn = false;
          digitalWrite(RELAY_CAP_NGUON, LOW);
          blynkWrite(V5, 0);
        }
        Blynk.virtualWrite(V0, 1);
        String now = (hour() < 10 ? "0" : "") + String(hour()) + ":" + (minute() < 10 ? "0" : "") + String(minute());
        Blynk.virtualWrite(V1, "AUTO THEO LỊCH: " + now);
      }
    }
    
    vTaskDelay(10 / portTICK_PERIOD_MS);
  }
}

BLYNK_CONNECTED() {
  rtc.begin();
  Blynk.syncAll();
}

// Nút AUTO (V0)
BLYNK_WRITE(V0) {
  int val = param.asInt();
  if (val == 1) {
    if (!dangChayAuto) {
      dangChayAuto = true;
      // Tắt bơm Manual nếu đang bật để tránh xung đột với Auto
      if (manualPumpOn) {
        manualPumpOn = false;
        digitalWrite(RELAY_CAP_NGUON, LOW);
        blynkWrite(V5, 0);
      }
      Blynk.virtualWrite(V1, "BẮT ĐẦU AUTO (MANUAL START)");
    }
  } else {
    dangChayAuto = false; // Ngắt ngay lập tức trong ControlTask
    digitalWrite(RELAY_CAP_NGUON, LOW);
    // Gửi lệnh STOP cho Slave hiện tại nếu đang chạy
    if (currentSlave > 0) {
      sendLoRaCommand(String(currentSlave) + ":STOP");
    }
    Blynk.virtualWrite(V1, "ĐÃ DỪNG KHẨN CẤP");
  }
}

// Cài giờ
BLYNK_WRITE(V13) { gioLan1 = param.asStr(); }
BLYNK_WRITE(V14) { gioLan2 = param.asStr(); }

// Bơm Master Manual (V5)
BLYNK_WRITE(V5) {
  int val = param.asInt();
  if (dangChayAuto) {
    blynkWrite(V1, "⚠️ ĐANG AUTO - KHÔNG THỂ MANUAL BƠM!");
    blynkWrite(V5, 0); // Reset nút về 0
    return;
  }
  digitalWrite(RELAY_CAP_NGUON, val ? HIGH : LOW);
  blynkWrite(V1, val ? "BƠM MASTER: BẬT" : "BƠM MASTER: TẮT");

  if (val) {
    manualPumpOn = true;
    manualPumpStartTime = millis();
  } else {
    manualPumpOn = false;
  }
}

// Cài đặt thời gian tắt bơm Manual (V6 - Input số phút)
BLYNK_WRITE(V6) {
  String strInput = param.asStr();
  int minutes = strInput.toInt(); // Chuyển chuỗi Text sang số
  if (minutes > 0) {
    manualPumpTimeout = minutes * 60 * 1000UL;
    blynkWrite(V1, "Đã cài thời gian tắt bơm: " + String(minutes) + " phút");
  } else {
    blynkWrite(V1, "Lỗi: Vui lòng nhập số phút hợp lệ!");
  }
}

// ================== MANUAL CONTROL (V20 -> V49) ==================
// Hàm xử lý chung cho các nút Manual
void xuLyManual(int slave, int van, int pin) {
  if (dangChayAuto) {
    blynkWrite(V1, "⚠️ ĐANG AUTO - KHÔNG THỂ MANUAL!");
    blynkWrite(pin, 0); // Reset nút về 0
    return;
  }
  
  // Gửi lệnh Manual kèm ID (Ví dụ: 1:MANUAL1) để Slave nhận diện đúng
  String cmd = String(slave) + ":MANUAL" + String(van);
  sendLoRaCommand(cmd);
  
  String msg = "Manual: Slave " + String(slave) + " - Van " + String(van);
  blynkWrite(V1, msg);
  blynkWrite(pin, 0); // Tự nhả nút (Chế độ Push)
}

// Macro tạo nhanh các hàm BLYNK_WRITE
#define MBTN(s, v, p) BLYNK_WRITE(p) { if(param.asInt()) xuLyManual(s, v, p); }

// Tạo nút nhấn cho 10 Slave (Mỗi Slave 3 Van)
MBTN(1, 1, V20) MBTN(1, 2, V21) MBTN(1, 3, V22) // Slave 1
MBTN(2, 1, V23) MBTN(2, 2, V24) MBTN(2, 3, V25) // Slave 2
MBTN(3, 1, V26) MBTN(3, 2, V27) MBTN(3, 3, V28) // Slave 3
MBTN(4, 1, V29) MBTN(4, 2, V30) MBTN(4, 3, V31) // Slave 4
MBTN(5, 1, V32) MBTN(5, 2, V33) MBTN(5, 3, V34) // Slave 5
MBTN(6, 1, V35) MBTN(6, 2, V36) MBTN(6, 3, V37) // Slave 6
MBTN(7, 1, V38) MBTN(7, 2, V39) MBTN(7, 3, V40) // Slave 7
MBTN(8, 1, V41) MBTN(8, 2, V42) MBTN(8, 3, V43) // Slave 8
MBTN(9, 1, V44) MBTN(9, 2, V45) MBTN(9, 3, V46) // Slave 9
MBTN(10, 1, V47) MBTN(10, 2, V48) MBTN(10, 3, V49) // Slave 10
