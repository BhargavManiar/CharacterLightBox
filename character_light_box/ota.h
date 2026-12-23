#pragma once
// Over-the-air firmware updates: Arduino IDE network upload, and the upload endpoint (POST /update)
// used by the Firmware update section of the Settings page.

void enterUpdateMode();                                    // stop animations, clear LEDs, mark an update as running
void showProgress(unsigned int done, unsigned int total);  // green progress bar across the matrix

void otaApplyPassword();                                   // use the current admin password for Arduino IDE updates

void otaBegin();            // start ArduinoOTA (also starts mDNS)
void otaRegisterRoutes();   // adds the /update upload endpoint (call before webStart())
void otaLoop();             // call from loop()
