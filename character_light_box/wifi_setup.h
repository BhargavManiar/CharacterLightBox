#pragma once
// Wi-Fi connection and the setup network (access point + captive portal).
#include <Arduino.h>

bool   networkConnect();            // try the saved/default Wi-Fi for a while. false = not connected
void   networkStartSetupMode();     // open the "<hostname>-setup" network with a setup page
void   networkLoop();               // call from loop(): reconnects, serves the portal, leaves setup mode when online
bool   networkInSetupMode();
bool   networkViaAp();              // true if the current web request came in through the setup network
String networkApSsid();
