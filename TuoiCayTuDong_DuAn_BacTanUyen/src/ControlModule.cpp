#include "ControlModule.h"
#include <esp_task_wdt.h>
#include <Preferences.h>
#include "Config.h"
#include "Globals.h"
#include "LoRaModule.h"
#include "BlynkModule.h" // Sử dụng wrapper thay vì include trực tiếp thư viện

// Định nghĩa các chân ảo (vì không include thư viện Blynk nên mất macro V*)
#define V0 0
#define V1 1
#define V10 10

void setupControl() {
  pinMode(RELAY_CAP_NGUON, OUTPUT);
  pinMode(RELAY_PHU, OUTPUT);
  digitalWrite(RELAY_CAP_NGUON, LOW);
  digitalWrite(RELAY_PHU, LOW);
}

// Hàm chờ đợi thông minh (có thể bị ngắt nếu tắt Auto)
bool smartDelay(unsigned long ms) {
  unsigned long start = millis();
  while (millis() - start < ms) {
    esp_task_wdt_reset(); // Báo cáo WDT khi đang delay
    if (!dangChayAuto) return false; // Nếu tắt Auto thì thoát ngay
    vTaskDelay(100 / portTICK_PERIOD_MS);
  }
  return true;
}

void controlTask(void *pvParameters) {
  esp_task_wdt_add(NULL); // Đăng ký task này với WDT
  Preferences preferences;
  while (1) {
    esp_task_wdt_reset(); // Báo cáo WDT ở vòng lặp chính
    if (dangChayAuto) {
      // Kiểm tra giờ: Nếu chưa đến giờ hoặc quá 5p thì đợi
      if (!isTimeForAuto()) {
        static unsigned long lastNotify = 0;
        if (millis() - lastNotify > 5000) {
          lastNotify = millis();
          blynkWrite(V1, "AUTO BẬT - ĐANG CHỜ ĐÚNG GIỜ...");
        }
        vTaskDelay(1000 / portTICK_PERIOD_MS);
        continue; // Quay lại đầu vòng lặp, chưa chạy quy trình tưới
      }

      Serial.println("BẮT ĐẦU CHU TRÌNH AUTO...");
      
      // === AN TOÀN: Gửi lệnh tắt toàn bộ van Manual trước khi chạy ===
      blynkWrite(V1, "AUTO: Đang đóng các van Manual...");
      for (int i = 1; i <= 10; i++) {
        sendLoRaCommand(String(i) + ":STOP");
        vTaskDelay(200 / portTICK_PERIOD_MS); // Delay nhỏ để lệnh đi kịp
      }
      // ==============================================================

      // Đọc trạng thái cũ từ bộ nhớ
      preferences.begin("water", false);
      int lastSlave = preferences.getInt("lastSlave", 0);
      preferences.end();

      if (lastSlave >= 10) {
        blynkWrite(V1, "ĐÃ HOÀN THÀNH HÔM NAY. CHỜ 00:00 RESET.");
        dangChayAuto = false;
        blynkWrite(V0, 0);
        continue;
      }

      for (int id = lastSlave + 1; id <= 10; id++) {
        if (!dangChayAuto) break; // Kiểm tra nếu đã bấm dừng
        
        currentSlave = id;
        blynkWrite(V10, currentSlave); // Cập nhật lên App
        
        // 1. Gửi lệnh LoRa với cơ chế Retry (Thử lại 3 lần)
        String cmd = String(id) + ":STEP1";
        bool slaveReady = false;

        for (int retry = 1; retry <= 3; retry++) {
          if (!dangChayAuto) break; // Thoát nếu đã bấm dừng

          sendLoRaCommand(cmd);
          blynkWrite(V1, "Slave " + String(id) + ": Gọi lần " + String(retry) + "...");

          // Chờ phản hồi trong 4 giây mỗi lần thử
          unsigned long waitStart = millis();
          newMsgAvailable = false; // Reset cờ

          while (millis() - waitStart < 4000) {
            esp_task_wdt_reset(); // Báo cáo WDT
            if (newMsgAvailable) {
              if (incomingMessage.indexOf(String(id) + ":OK") != -1) {
                slaveReady = true;
                break;
              }
              newMsgAvailable = false;
            }
            vTaskDelay(100 / portTICK_PERIOD_MS);
          }

          if (slaveReady) break; // Đã nhận phản hồi, thoát vòng lặp retry
          
          vTaskDelay(1000 / portTICK_PERIOD_MS); // Nghỉ 1s trước khi thử lại
        }

        if (slaveReady) {
          blynkWrite(V1, "Slave " + String(id) + " OK. Đợi 20s bơm...");
          
          // 3. Đợi 20 giây trước khi bơm
          if (!smartDelay(20000)) break;

          // 4. Bật bơm và chạy 30 phút
          digitalWrite(RELAY_CAP_NGUON, HIGH);
          blynkWrite(V1, "Đang bơm Slave " + String(id) + " (30p)...");
          
          // Gửi thông báo Telegram
          sendTelegramMessage("💧 Đang tưới Slave " + String(id) + "\n⏳ Thời gian: 30 phút\n📡 Tín hiệu (RSSI): " + String(lastRssi) + " dBm");
          
          // Cảnh báo nếu tín hiệu quá yếu (< -110 dBm)
          if (lastRssi < -110) {
            sendTelegramMessage("⚠️ CẢNH BÁO: Tín hiệu Slave " + String(id) + " rất yếu (" + String(lastRssi) + " dBm). Kiểm tra lại vị trí!");
          }
          
          // Chạy 30 phút (1800 giây)
          // Chia nhỏ delay để kiểm tra nút dừng mỗi giây
          for (int s = 0; s < 1800; s++) {
             esp_task_wdt_reset(); // Báo cáo WDT khi đang bơm
             if (!dangChayAuto) break;
             vTaskDelay(1000 / portTICK_PERIOD_MS);
             // Cập nhật thời gian còn lại lên App mỗi phút nếu cần
          }
          
          digitalWrite(RELAY_CAP_NGUON, LOW); // Tắt bơm
          preferences.begin("water", false);
          preferences.putInt("lastSlave", id); // Lưu trạng thái đã xong
          preferences.end();
          
        } else {
          // Timeout - Không phản hồi
          String err = "LỖI: Slave " + String(id) + " không phản hồi!";
          blynkLogEvent("slave_loi", err); // Gửi Email/Noti
          blynkWrite(V1, err + " -> Next");
          Serial.println(err);
          // Chuyển sang slave tiếp theo ngay
          preferences.begin("water", false);
          preferences.putInt("lastSlave", id); // Lưu trạng thái (coi như đã xử lý xong để không lặp lại)
          preferences.end();
        }
        
        vTaskDelay(2000 / portTICK_PERIOD_MS); // Nghỉ 2s trước khi qua Slave mới
      }

      // Kết thúc chu trình
      dangChayAuto = false;
      digitalWrite(RELAY_CAP_NGUON, LOW);
      blynkWrite(V0, 0);
      blynkWrite(V1, "HOÀN THÀNH AUTO");
      sendTelegramMessage("✅ ĐÃ HOÀN THÀNH CHU TRÌNH TƯỚI TỰ ĐỘNG");
    }
    else {
      // === XỬ LÝ PHẢN HỒI KHI Ở CHẾ ĐỘ MANUAL ===
      if (newMsgAvailable) {
        String msg = incomingMessage;
        newMsgAvailable = false; // Đánh dấu đã đọc

        // Kiểm tra các phản hồi từ Slave
        if (msg.indexOf("MANUAL_OK") != -1) {
          blynkWrite(V1, "✅ Slave phản hồi: Đã bật (" + msg + ") " + String(lastRssi) + "dBm");
        } else if (msg.indexOf("STOPPED") != -1) {
          blynkWrite(V1, "🛑 Slave phản hồi: Đã dừng (" + msg + ")");
        }
      }
    }
    
    vTaskDelay(100 / portTICK_PERIOD_MS); // Kiểm tra lại sau 100ms (nhanh hơn để nhận phản hồi)
  }
}
