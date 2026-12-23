#pragma once
// Bluetooth (BLE) firmware updates. Use ble_ota.html (Chrome/Edge) to send a new .bin.
// Protected by the admin password (challenge-response, the password is never sent).

void bleOtaBegin();   // start the Bluetooth service and begin advertising (call after Wi-Fi is up)
