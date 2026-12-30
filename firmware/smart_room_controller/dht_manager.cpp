#include "dht_manager.h"
#include "config.h"
#include <Arduino.h>
#include <DHT.h>
#include <math.h>

static DHT s_dht(PIN_DHT22, DHT22);

void DhtManager::begin() {
    s_dht.begin();
    lastPollMs_   = millis();
    lastReportMs_ = millis();
}

bool DhtManager::update(float& outTempC, float& outHumidityPct) {
    const uint32_t now = millis();
    if (static_cast<uint32_t>(now - lastPollMs_) < DHT_POLL_INTERVAL_MS) {
        return false;
    }
    lastPollMs_ = now;

    const float tempC = s_dht.readTemperature();
    const float hum   = s_dht.readHumidity();

    if (isnan(tempC) || isnan(hum)) {
        return false;
    }

    const bool changedEnough =
        !hasValidReading_ ||
        fabsf(tempC - lastTempC_) >= 0.2f ||
        fabsf(hum - lastHumidityPct_) >= 1.0f ||
        (static_cast<uint32_t>(now - lastReportMs_) >= DHT_REPORT_INTERVAL_MS);

    lastTempC_       = tempC;
    lastHumidityPct_ = hum;
    hasValidReading_ = true;

    if (changedEnough) {
        lastReportMs_  = now;
        outTempC       = tempC;
        outHumidityPct = hum;
        return true;
    }

    return false;
}
