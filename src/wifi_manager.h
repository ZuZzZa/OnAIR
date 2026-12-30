#pragma once
#include "globals.h"

/** Connect with the saved settings, or open the setup access point if there are none. */
void beginWiFi();

/** Call from loop(): keeps the connection alive for ever, never blocks for long. */
void serviceWiFi();
