#pragma once
// Over-the-air firmware updates: Arduino IDE network upload and a web upload page at /update.

void otaBegin();            // start ArduinoOTA (also starts mDNS)
void otaRegisterRoutes();   // adds /update to the web server (call before webStart())
void otaLoop();             // call from loop()
