#include "DeviceModeConfig.h"

#include <ESP8266WiFi.h>
#include "constants.h"
#include "defines.h"
#include "EEPROMData.h"

extern EEPROMData saveData;
extern EDeviceMode pendingDeviceMode;

bool DeviceModeConfig::Start()
{
    IPAddress ip = IPAddress(192, 168, 0, 1);
	IPAddress subnetMask = IPAddress(255, 255, 255, 0);
	uint8_t macAddr[6];

	// AP+STA so the setup page stays reachable while the station retries the
	// saved network in the background.
	WiFi.mode(WIFI_AP_STA);

	WiFi.softAPmacAddress(macAddr);
	WiFi.softAPConfig(ip, ip, subnetMask);
	WiFi.softAP(deviceName->c_str());

	// Trigger the first retry immediately, then every retryIntervalMs.
	timeSinceLastAttemptMs = millis() - retryIntervalMs;
	attemptActive = false;

	#ifdef DISPLAYTYPE_IV4
		display->ShiftText("Configure me");
	#else
		display->ShiftText("Conf...");
	#endif

    return true;
}

bool DeviceModeConfig::Stop()
{
	// Leaving config mode: drop the setup AP, go station-only.
	WiFi.softAPdisconnect(true);
	WiFi.mode(WIFI_STA);
    return true;
}

void DeviceModeConfig::OnTick()
{
	// Nothing to retry until credentials have been saved.
	if (strlen(saveData.wifi_ssid) == 0)
		return;

	uint32_t now = millis();

	// Self-heal: if the station comes up, hand over to normal mode. The switch
	// itself is applied by the main loop after this returns.
	if (WiFi.status() == WL_CONNECTED)
	{
		Serial.printf("[config] station connected to \"%s\" (IP %s), switching to normal mode\n",
			WiFi.SSID().c_str(), WiFi.localIP().toString().c_str());
		pendingDeviceMode = EDeviceMode::Normal;
		return;
	}

	if (attemptActive)
	{
		if (now - timeInCurrentAttemptMs >= attemptTimeoutMs)
		{
			attemptActive = false;
			timeSinceLastAttemptMs = now;
			Serial.println("[config] connect attempt timed out, will retry");
		}
		return;
	}

	if (now - timeSinceLastAttemptMs >= retryIntervalMs)
	{
		Serial.printf("[config] retrying saved network \"%s\"...\n", saveData.wifi_ssid);
		WiFi.begin(String(saveData.wifi_ssid), String(saveData.wifi_pass));
		attemptActive = true;
		timeInCurrentAttemptMs = now;
	}
}
