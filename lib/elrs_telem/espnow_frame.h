#pragma once
#include <stddef.h>
#include <stdint.h>

// An ESP-NOW datagram as it appears on the air: an 802.11 "action" frame.
//
//   0..23   802.11 header: frame control (0xD0 = action), duration,
//           addr1 = DESTINATION, addr2 = SOURCE, addr3, sequence
//   24      category code 0x7F  (vendor specific)
//   25..27  Espressif OUI 18:FE:34
//   28..31  4 random bytes
//   32      element id 0xDD     (vendor specific element)
//   33      element length = 5 + payload size
//   34..36  OUI 18:FE:34 again
//   37      type 0x04           (ESP-NOW)
//   38      version
//   39..    PAYLOAD             <- for the ELRS backpack, one MSP frame
//
// The ELRS backpack sends to a "MAC address" equal to its bind UID, so the
// destination address of these frames is the UID. That lets us find the right
// pilot without knowing the bind phrase.

namespace espnow {

constexpr size_t HEADER_LEN = 24;
constexpr size_t PAYLOAD_OFFSET = 39;

enum class ParseResult : uint8_t { Ok, TooShort, NotEspNow, BadLength };

struct Packet {
  uint8_t dest[6];
  uint8_t src[6];
  const uint8_t* payload;  // points INTO the buffer given to parse()
  size_t size;
};

// Checks that `frame` is an ESP-NOW action frame and splits it.
ParseResult parse(const uint8_t* frame, size_t len, Packet& out);

const char* resultName(ParseResult r);

}  // namespace espnow
