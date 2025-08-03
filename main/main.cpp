#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_log.h>

// DHT sensor (C library)
extern "C" {
    #include "dht.h"
}

// IRremoteESP8266 library
#include <IRremoteESP8266.h>
#include <IRsend.h>
#include <ir_MitsubishiHeavy.h>

// Pin Configuration
#define DHT_GPIO GPIO_NUM_5
#define IR_LED_GPIO GPIO_NUM_4
#define DHT_TYPE DHT_TYPE_DHT11

static const char *TAG = "MITSU_AC_CONTROLLER";

// Create IR sender and AC controller objects
IRsend irsend(IR_LED_GPIO);
IRMitsubishiHeavy152Ac ac(IR_LED_GPIO);

// Test modes for comprehensive AC testing
typedef enum {
    TEST_POWER_OFF = 0,
    TEST_COOL_24C,
    TEST_COOL_22C,
    TEST_HEAT_26C,      // Reverse-cycle heating
    TEST_AUTO_24C,      // Auto heat/cool
    TEST_DRY_MODE,      // Dehumidifier
    TEST_FAN_ONLY,
    TEST_MODES_COUNT
} ac_test_mode_t;

const char* test_mode_descriptions[] = {
    "Power OFF",
    "Cool to 24°C (Auto fan)",
    "Cool to 22°C (High fan)",
    "Heat to 26°C (Reverse-cycle)",
    "Auto mode at 24°C",
    "Dry/Dehumidify mode",
    "Fan only mode"
};

void setup_ac_state(ac_test_mode_t mode) {
    ESP_LOGI(TAG, "Setting up AC: %s", test_mode_descriptions[mode]);
    
    // Start with AC off and reset all settings
    ac.begin();
    
    switch (mode) {
        case TEST_POWER_OFF:
            ac.off();
            break;
            
        case TEST_COOL_24C:
            ac.on();
            ac.setMode(kMitsubishiHeavyCool);
            ac.setTemp(24);
            ac.setFan(kMitsubishiHeavy152FanAuto);
            ac.setSwingVertical(kMitsubishiHeavy152SwingVAuto);
            ac.setClean(false);
            break;
            
        case TEST_COOL_22C:
            ac.on();
            ac.setMode(kMitsubishiHeavyCool);
            ac.setTemp(22);
            ac.setFan(kMitsubishiHeavy152FanMax);  // High fan for quick cooling
            ac.setSwingVertical(kMitsubishiHeavy152SwingVAuto);
            ac.setClean(false);
            break;
            
        case TEST_HEAT_26C:
            ac.on();
            ac.setMode(kMitsubishiHeavyHeat);      // Reverse-cycle heating
            ac.setTemp(26);
            ac.setFan(kMitsubishiHeavy152FanAuto);
            ac.setSwingVertical(kMitsubishiHeavy152SwingVAuto);
            ac.setClean(false);
            ESP_LOGI(TAG, "🔥 Using reverse-cycle heating mode");
            break;
            
        case TEST_AUTO_24C:
            ac.on();
            ac.setMode(kMitsubishiHeavyAuto);      // Auto heat/cool
            ac.setTemp(24);
            ac.setFan(kMitsubishiHeavy152FanAuto);
            ac.setSwingVertical(kMitsubishiHeavy152SwingVAuto);
            ac.setClean(false);
            ESP_LOGI(TAG, "🤖 Auto mode - will heat or cool as needed");
            break;
            
        case TEST_DRY_MODE:
            ac.on();
            ac.setMode(kMitsubishiHeavyDry);       // Dehumidifier
            ac.setTemp(24);  // Temperature less important in dry mode
            ac.setFan(kMitsubishiHeavy152FanLow);  // Low fan for dry mode
            ac.setSwingVertical(kMitsubishiHeavy152SwingVOff);
            ac.setClean(false);
            ESP_LOGI(TAG, "💧 Dry mode - removing humidity");
            break;
            
        case TEST_FAN_ONLY:
            ac.on();
            ac.setMode(kMitsubishiHeavyFan);       // Fan only, no heating/cooling
            ac.setTemp(24);  // Temperature ignored in fan mode
            ac.setFan(kMitsubishiHeavy152FanMed);
            ac.setSwingVertical(kMitsubishiHeavy152SwingVAuto);
            ac.setClean(false);
            ESP_LOGI(TAG, "🌀 Fan only mode - air circulation");
            break;
            
        default:
            ESP_LOGE(TAG, "Unknown test mode: %d", mode);
            return;
    }
    
    // Display the complete AC state for debugging
    ESP_LOGI(TAG, "AC State Details:");
    ESP_LOGI(TAG, "  Power: %s", ac.getPower() ? "ON" : "OFF");
    ESP_LOGI(TAG, "  Mode: %s", ac.getModeString().c_str());
    ESP_LOGI(TAG, "  Temperature: %d°C", ac.getTemp());
    ESP_LOGI(TAG, "  Fan: %s", ac.getFanString().c_str());
    ESP_LOGI(TAG, "  Swing: %s", ac.getSwingVerticalString().c_str());
    ESP_LOGI(TAG, "  Clean: %s", ac.getClean() ? "ON" : "OFF");
}

void send_ir_command() {
    ESP_LOGI(TAG, "📡 Sending IR command...");
    
    // Send the command
    ac.send();
    
    ESP_LOGI(TAG, "✅ IR command transmitted");
    ESP_LOGI(TAG, "📄 Raw state: %s", ac.toString().c_str());
    
    // Small delay to ensure IR LED finishes
    delay(100);
}

void ir_test_task(void *pvParameters) {
    ESP_LOGI(TAG, "=== Mitsubishi Heavy Reverse-Cycle AC Test ===");
    ESP_LOGI(TAG, "IR LED: GPIO %d", IR_LED_GPIO);
    
    // Initialize IR transmitter
    irsend.begin();
    ESP_LOGI(TAG, "IRremoteESP8266 initialized");
    
    ESP_LOGI(TAG, "🎯 Point IR LED at your Mitsubishi Heavy indoor unit");
    ESP_LOGI(TAG, "⏱️  Starting test cycle in 5 seconds...");
    vTaskDelay(pdMS_TO_TICKS(5000));
    
    ac_test_mode_t current_mode = TEST_POWER_OFF;
    const uint32_t test_interval_ms = 12000; // 12 seconds between commands
    
    while (1) {
        ESP_LOGI(TAG, "\n🧪 === TEST %d/%d ===", current_mode + 1, TEST_MODES_COUNT);
        ESP_LOGI(TAG, "Mode: %s", test_mode_descriptions[current_mode]);
        
        // Configure AC for this test
        setup_ac_state(current_mode);
        
        // Send the IR command
        send_ir_command();
        
        // Move to next test mode
        current_mode = (ac_test_mode_t)((current_mode + 1) % TEST_MODES_COUNT);
        
        // Wait before next test
        ESP_LOGI(TAG, "⏳ Waiting %d seconds for next test...", test_interval_ms / 1000);
        vTaskDelay(pdMS_TO_TICKS(test_interval_ms));
    }
}

void dht_sensor_task(void *pvParameters) {
    float temperature = 0.0;
    float humidity = 0.0;
    
    ESP_LOGI(TAG, "🌡️  DHT11 monitoring started on GPIO %d", DHT_GPIO);
    
    while (1) {
        esp_err_t result = dht_read_float_data(DHT_TYPE, DHT_GPIO, &humidity, &temperature);
        
        if (result == ESP_OK) {
            ESP_LOGI(TAG, "🌡️  Temp: %.1f°C, Humidity: %.1f%%", temperature, humidity);
            
            // Provide smart suggestions for reverse-cycle system
            if (temperature > 26.0) {
                ESP_LOGI(TAG, "💡 Suggestion: COOL mode (it's hot!)");
            } else if (temperature < 18.0) {
                ESP_LOGI(TAG, "💡 Suggestion: HEAT mode (reverse-cycle for warmth)");
            } else if (humidity > 75.0) {
                ESP_LOGI(TAG, "💡 Suggestion: DRY mode (high humidity)");
            } else if (temperature >= 20.0 && temperature <= 24.0) {
                ESP_LOGI(TAG, "💡 Suggestion: AUTO mode or OFF (comfortable)");
            } else {
                ESP_LOGI(TAG, "💡 Suggestion: AUTO mode (let AC decide heat/cool)");
            }
            
        } else {
            ESP_LOGE(TAG, "❌ DHT11 read failed: %s", esp_err_to_name(result));
        }
        
        // Read sensor every 25 seconds
        vTaskDelay(pdMS_TO_TICKS(25000));
    }
}

extern "C" void app_main(void) {
    ESP_LOGI(TAG, "🏠 Mitsubishi Heavy Reverse-Cycle AC Controller");
    ESP_LOGI(TAG, "🌡️  DHT11 Sensor: GPIO %d", DHT_GPIO);
    ESP_LOGI(TAG, "📡 IR LED: GPIO %d", IR_LED_GPIO);
    ESP_LOGI(TAG, "🔄 Features: Heat, Cool, Auto, Dry, Fan modes");
    ESP_LOGI(TAG, "📚 Using IRremoteESP8266 library v2.8.6");
    
    // Create sensor monitoring task (lower priority)
    xTaskCreate(dht_sensor_task, "dht_sensor", 4096, NULL, 4, NULL);
    
    // Create IR testing task (higher priority)
    xTaskCreate(ir_test_task, "ir_test", 8192, NULL, 5, NULL);
    
    ESP_LOGI(TAG, "🚀 System started - monitoring and IR testing active");
}
