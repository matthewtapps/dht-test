#include <Arduino.h>
#include <IRremoteESP8266.h>
#include <IRsend.h>
#include <ir_MitsubishiHeavy.h>
#include <IRac.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_log.h>
#include "dht.h"

// Pin definitions
#define DHT_GPIO GPIO_NUM_5
#define DHT_TYPE DHT_TYPE_DHT11  // Change to DHT_TYPE_DHT11 if using DHT11
#define IR_LED_PIN 4

// Constants
static const char* TAG = "AC_CONTROL";

// Global objects
IRMitsubishiHeavy88Ac ac(IR_LED_PIN);
const uint16_t kIrLed = 4;
IRsend irsend(kIrLed);

// Global temperature/humidity values
float current_temperature = 22.0;
float current_humidity = 50.0;

// Test variables
bool ac_power_state = false;
unsigned long last_ir_test = 0;
const unsigned long IR_TEST_INTERVAL = 5000; // 5 seconds

// Helper function to convert mode to string
const char* getModeString(uint8_t mode) {
    switch(mode) {
        case kMitsubishiHeavyCool: return "Cool";
        case kMitsubishiHeavyHeat: return "Heat";
        case kMitsubishiHeavyDry: return "Dry";
        case kMitsubishiHeavyFan: return "Fan";
        case kMitsubishiHeavyAuto: return "Auto";
        default: return "Unknown";
    }
}

void setup_sensors() {
    ESP_LOGI(TAG, "Initializing sensors...");
    
    // Initialize IR sender
    irsend.begin();
    
    ESP_LOGI(TAG, "IR sender initialized");
    ESP_LOGI(TAG, "DHT sensor on GPIO %d", DHT_GPIO);
}

void test_ir_power_cycle() {
    unsigned long current_time = millis();
    
    if (current_time - last_ir_test >= IR_TEST_INTERVAL) {
        // Toggle power state
        ac_power_state = !ac_power_state;
        
        ESP_LOGI(TAG, "=== IR TEST ===");
        ESP_LOGI(TAG, "Testing AC Power: %s", ac_power_state ? "ON" : "OFF");
        
        if (ac_power_state) {
            // Turn AC ON with specific settings
            ac.on();
            ac.setMode(kMitsubishiHeavyCool);
            ac.setTemp(24);
            ac.setFan(kMitsubishiHeavy88FanMed);
            ac.setSwingVertical(kMitsubishiHeavy88SwingVAuto);
        } else {
            // Turn AC OFF
            ac.off();
        }
        
        // Log the current state
        ESP_LOGI(TAG, "AC State:");
        ESP_LOGI(TAG, "  Power: %s", ac.getPower() ? "On" : "Off");
        ESP_LOGI(TAG, "  Mode: %s", getModeString(ac.getMode()));
        ESP_LOGI(TAG, "  Temp: %d°C", ac.getTemp());
        
        // Send the command
        ESP_LOGI(TAG, "Sending IR command...");
        ac.send();
        ESP_LOGI(TAG, "✓ Mitsubishi Heavy command sent");
        
        delay(500);
        
        // Also send some generic IR test codes
        ESP_LOGI(TAG, "Sending generic IR test codes...");
        irsend.sendNEC(0xFFE01FUL);    // Generic power toggle
        delay(100);
        irsend.sendSony(0xa90, 12, 2); // Sony power code
        
        ESP_LOGI(TAG, "✓ All IR commands sent");
        ESP_LOGI(TAG, "===============");
        
        last_ir_test = current_time;
    }
}

void dht_task(void *pvParameters) {
    ESP_LOGI(TAG, "DHT task started");
    
    while (1) {
        // Read temperature and humidity using esp-idf-lib/dht
        esp_err_t res = dht_read_float_data(DHT_TYPE, DHT_GPIO, &current_humidity, &current_temperature);
        
        if (res == ESP_OK) {
            ESP_LOGI(TAG, "Temperature: %.1f°C, Humidity: %.1f%%", current_temperature, current_humidity);
        } else {
            ESP_LOGE(TAG, "DHT read failed: %s", esp_err_to_name(res));
        }
        
        // Wait 5 seconds between readings
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}

void ir_test_task(void *pvParameters) {
    ESP_LOGI(TAG, "IR test task started");
    
    while (1) {
        test_ir_power_cycle();
        vTaskDelay(pdMS_TO_TICKS(100)); // Check every 100ms
    }
}

void setup() {
    Serial.begin(115200);
    ESP_LOGI(TAG, "ESP32 AC IR Tester starting...");
    
    // Initialize sensors and IR
    setup_sensors();
    
    ESP_LOGI(TAG, "=== IR TEST MODE ===");
    ESP_LOGI(TAG, "Will cycle AC Power ON/OFF every 5 seconds");
    ESP_LOGI(TAG, "Watch your AC unit for any response");
    ESP_LOGI(TAG, "Use phone camera to see IR LED flashing");
    ESP_LOGI(TAG, "==================");
    
    ESP_LOGI(TAG, "Setup complete");
}

void loop() {
    // Keep Arduino loop minimal since we're using FreeRTOS tasks
    vTaskDelay(pdMS_TO_TICKS(1000));
}

// Arduino main function wrappers
extern "C" void app_main() {
    initArduino();
    setup();
    
    // Create FreeRTOS tasks
    xTaskCreate(dht_task, "dht_task", 4096, NULL, 5, NULL);
    xTaskCreate(ir_test_task, "ir_test", 4096, NULL, 5, NULL);
    
    while (true) {
        loop();
    }
}
