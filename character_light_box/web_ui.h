#pragma once
#include <WebServer.h>

extern WebServer server;

void webRegisterRoutes();   // main page and control endpoints
void webStart();            // start listening
void webLoop();             // call from loop()
