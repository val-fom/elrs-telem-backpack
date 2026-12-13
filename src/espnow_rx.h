#pragma once
#include <stddef.h>
#include <stdint.h>

// Listens for ExpressLRS backpack telemetry in the air.
//
// The Wi-Fi radio is put into "promiscuous" mode on channel 1: it hands us
// every 802.11 frame it hears. We keep only ESP-NOW frames whose payload is
// a valid MSP frame, and lock onto the first destination address (the bind
// UID) we see, so a second pilot nearby does not mix into our data.
//
// Because we listen to everything, we never need the bind phrase.
namespace rx {

// Returns false if the radio could not be set up (then nothing is heard).
bool begin();

// Copies the oldest unread MSP frame into buf. Returns its length, or 0 if
// there is nothing new. Call from loop().
size_t take(uint8_t* buf, size_t bufLen);

bool locked();             // true once a backpack was heard
const uint8_t* uid();      // its 6-byte address, valid when locked()
uint32_t framesSeen();     // MSP frames accepted since boot
uint32_t framesDropped();  // frames lost because loop() was too slow

}  // namespace rx
