#pragma once
#include "track.h"
#include "trail.h"

// The board's own Wi-Fi network plus a tiny web server.
//
// The phone joins the network and Guru Maps fetches http://192.168.4.1/ ,
// which answers with the trail and the last good position as GeoJSON.
//
// The access point is on channel 1, the same channel the backpack uses, so
// one radio can serve the phone and listen to the air at the same time.
namespace ap {

void begin(const track::LastFix* fix, const trail::Trail* trail);

// Handles pending HTTP requests. Call from loop().
void poll();

}  // namespace ap
