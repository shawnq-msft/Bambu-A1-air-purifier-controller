#pragma once
#include <stddef.h>

// Call after Serial.begin(115200); netPoll owns USB serial RX. All networking
// and flash writes run in background tasks. Call netPoll and drain netRead in loop().
void netBegin();
void netPoll();
bool netConfigured(); // Valid persistent configuration; not proof of connection.
bool netOnline();     // MQTT connected with a recent usable report.
// Pop one merged snapshot (state changes stay FIFO; adjacent updates coalesce).
// On false, or when fields aren't known: state="" and/or progress=-1.
// The state buffer, when supplied, is always NUL terminated if len > 0.
bool netRead(char *state, size_t len, int &progress);
