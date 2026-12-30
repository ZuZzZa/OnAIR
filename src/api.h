#pragma once
#include "globals.h"

/** Take the addresses from the config. */
void beginApi();

/** Ask one computer if its turn has come. Blocks for up to a second when it is away. */
void serviceApi();
