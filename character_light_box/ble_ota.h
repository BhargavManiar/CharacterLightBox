#pragma once
// Bluetooth (BLE) firmware updates. Use ble_ota.html (Chrome/Edge) to send a new .bin.
// Protected by OTA_PASSWORD from secrets.h (challenge-response, the password is never sent).

void bleOtaBegin();   // start the Bluetooth service and begin advertising (call after WiFi is up)
