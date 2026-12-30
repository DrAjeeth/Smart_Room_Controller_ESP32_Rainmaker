#include "network_provisioning/manager.h"
#include "rainmaker_manager.h"
#include "config.h"
#include <Arduino.h>
#include "RMaker.h"
#include "WiFi.h"
#include "WiFiProv.h"

// Note: RMakerManager relies on Espressif's ESP RainMaker Classic Arduino API
// (arduino-esp32 v3.x, RainMaker 4MB partition scheme).
static LightBulb*         s_lightDevice   = nullptr;
static LightBulb*         s_bulbDevice    = nullptr;
static Device*            s_fanDevice     = nullptr;
static TemperatureSensor* s_climateDevice = nullptr;
static RainMakerCallbacks s_callbacks{};
static char               s_serviceName[16] = "";

bool RainMakerManager::initialized_ = false;

static void provEventCallback(arduino_event_t* sysEvent) {
    switch (sysEvent->event_id) {
        case ARDUINO_EVENT_PROV_START:
            Serial.printf("[RainMaker] Provisioning started (BLE). Name: \"%s\", PoP: \"%s\"\n",
                          s_serviceName, RM_POP);
            WiFiProv.printQR(s_serviceName, RM_POP, "ble");
            break;
        case ARDUINO_EVENT_PROV_CRED_RECV:
            Serial.println("[RainMaker] Wi-Fi credentials received.");
            break;
        case ARDUINO_EVENT_PROV_CRED_FAIL:
            Serial.println("[RainMaker] Provisioning failed! Check Wi-Fi credentials.");
            break;
        case ARDUINO_EVENT_PROV_CRED_SUCCESS:
            Serial.println("[RainMaker] Provisioning succeeded.");
            break;
        case ARDUINO_EVENT_PROV_END:
            Serial.println("[RainMaker] Provisioning ended.");
            break;
        case ARDUINO_EVENT_WIFI_STA_GOT_IP:
            Serial.print("[WiFi] Connected, IP: ");
            Serial.println(IPAddress(sysEvent->event_info.got_ip.ip_info.ip.addr));
            break;
        default:
            break;
    }
}

static void writeCallback(Device* device, Param* param, const param_val_t val, void* privData, write_ctx_t* ctx) {
    (void)privData;
    (void)ctx;

    const char* devName   = device->getDeviceName();
    const char* paramName = param->getParamName();

    if (strcmp(devName, RM_DEV_LIGHT_NAME) == 0 && strcmp(paramName, ESP_RMAKER_DEF_POWER_NAME) == 0) {
        if (s_callbacks.onLightSet != nullptr) {
            s_callbacks.onLightSet(val.val.b);
        }
        param->updateAndReport(val);
    } else if (strcmp(devName, RM_DEV_BULB_NAME) == 0 && strcmp(paramName, ESP_RMAKER_DEF_POWER_NAME) == 0) {
        if (s_callbacks.onBulbSet != nullptr) {
            s_callbacks.onBulbSet(val.val.b);
        }
        param->updateAndReport(val);
    } else if (strcmp(devName, RM_DEV_FAN_NAME) == 0) {
        if (strcmp(paramName, ESP_RMAKER_DEF_POWER_NAME) == 0) {
            if (s_callbacks.onFanPowerSet != nullptr) {
                s_callbacks.onFanPowerSet(val.val.b);
            }
            param->updateAndReport(val);
        } else if (strcmp(paramName, ESP_RMAKER_DEF_SPEED_NAME) == 0) {
            int spd = val.val.i;
            if (spd < 0) spd = 0;
            if (spd > 5) spd = 5;
            if (s_callbacks.onFanSpeedSet != nullptr) {
                s_callbacks.onFanSpeedSet(static_cast<uint8_t>(spd));
            }
            param->updateAndReport(value(spd));
        }
    }
}

void RainMakerManager::begin(const AppState& initialState, const RainMakerCallbacks& cb) {
    s_callbacks = cb;

    Node myNode = RMaker.initNode(RM_NODE_NAME, RM_NODE_TYPE);

    // Create devices (classic ESP RainMaker device types)
    s_lightDevice = new LightBulb(RM_DEV_LIGHT_NAME, nullptr, initialState.lightPower);
    s_bulbDevice  = new LightBulb(RM_DEV_BULB_NAME, nullptr, initialState.bulbPower);

    // Note: arduino-esp32's Fan wrapper passes raw nullptr instead of &private_data,
    // which causes a LoadProhibited panic in RMakerDevice.cpp write_callback.
    // Constructing Fan via Device(name, ESP_RMAKER_DEVICE_FAN) avoids that bug.
    s_fanDevice = new Device(RM_DEV_FAN_NAME, ESP_RMAKER_DEVICE_FAN);
    s_fanDevice->addNameParam();
    s_fanDevice->addPowerParam(initialState.fanPower);
    if (param_handle_t* pwrParam = s_fanDevice->getParamByName(ESP_RMAKER_DEF_POWER_NAME)) {
        esp_rmaker_device_assign_primary_param(s_fanDevice->getDeviceHandle(), pwrParam);
    }

    // Add standard Speed slider parameter (0..5, where 0 = OFF)
    Param speedParam(ESP_RMAKER_DEF_SPEED_NAME, ESP_RMAKER_PARAM_SPEED, value(static_cast<int>(initialState.fanSpeed)),
                     PROP_FLAG_READ | PROP_FLAG_WRITE);
    speedParam.addBounds(value(0), value(5), value(1));
    speedParam.addUIType(ESP_RMAKER_UI_SLIDER);
    s_fanDevice->addParam(speedParam);

    s_lightDevice->addCb(writeCallback);
    s_bulbDevice->addCb(writeCallback);
    s_fanDevice->addCb(writeCallback);

    myNode.addDevice(*s_lightDevice);
    myNode.addDevice(*s_bulbDevice);
    myNode.addDevice(*s_fanDevice);

    // Room Climate (DHT22: Temperature + Humidity read-only parameters)
    s_climateDevice = new TemperatureSensor(RM_DEV_CLIMATE_NAME, nullptr, 0.0f);
    Param humidityParam("Humidity", nullptr, value(0.0f), PROP_FLAG_READ);
    s_climateDevice->addParam(humidityParam);
    myNode.addDevice(*s_climateDevice);

    // RainMaker services (OTA omitted on rainmaker_4MB_no_ota.csv to save heap/flash)
    RMaker.setTimeZone(IST_TZ_RMAKER);
    RMaker.enableTZService();
    RMaker.enableSchedule();
    RMaker.enableScenes();

    // Unique BLE service name from MAC suffix (AJMO_XXXXXX)
    uint64_t chipMac = ESP.getEfuseMac();
    snprintf(s_serviceName, sizeof(s_serviceName), "%s%04X%02X",
             RM_SERVICE_NAME_PFX,
             static_cast<unsigned int>((chipMac >> 16) & 0xFFFF),
             static_cast<unsigned int>((chipMac >> 8) & 0xFF));

    WiFiProv.initProvision(
        NETWORK_PROV_SCHEME_BLE,
        NETWORK_PROV_SCHEME_HANDLER_FREE_BTDM
    );

    RMaker.start();

    WiFi.onEvent(provEventCallback);

#if defined(CONFIG_ESP_PROTOCOMM_SUPPORT_SECURITY_VERSION_1) && CONFIG_ESP_PROTOCOMM_SUPPORT_SECURITY_VERSION_1
    WiFiProv.beginProvision(
        NETWORK_PROV_SCHEME_BLE,
        NETWORK_PROV_SCHEME_HANDLER_FREE_BTDM,
        NETWORK_PROV_SECURITY_1,
        RM_POP,
        s_serviceName
    );
#else
    // Security 2 requires SRP6a salt+verifier instead of a plain PoP string;
    // fall back to Security 0 if Security 1 is disabled in this core's sdkconfig.
    WiFiProv.beginProvision(
        NETWORK_PROV_SCHEME_BLE,
        NETWORK_PROV_SCHEME_HANDLER_FREE_BTDM,
        NETWORK_PROV_SECURITY_0,
        nullptr,
        s_serviceName
    );
#endif

    initialized_ = true;
}

void RainMakerManager::syncState(const AppState& state) {
    if (!initialized_) {
        return;
    }

    if (s_lightDevice != nullptr) {
        s_lightDevice->updateAndReportParam(ESP_RMAKER_DEF_POWER_NAME, state.lightPower);
    }
    if (s_bulbDevice != nullptr) {
        s_bulbDevice->updateAndReportParam(ESP_RMAKER_DEF_POWER_NAME, state.bulbPower);
    }
    if (s_fanDevice != nullptr) {
        s_fanDevice->updateAndReportParam(ESP_RMAKER_DEF_POWER_NAME, state.fanPower);
        s_fanDevice->updateAndReportParam(ESP_RMAKER_DEF_SPEED_NAME, static_cast<int>(state.fanSpeed));
    }
}

void RainMakerManager::syncClimate(float tempC, float humidityPct) {
    if (!initialized_ || s_climateDevice == nullptr) {
        return;
    }

    s_climateDevice->updateAndReportParam(ESP_RMAKER_DEF_TEMPERATURE_NAME, tempC);
    s_climateDevice->updateAndReportParam("Humidity", humidityPct);
}
