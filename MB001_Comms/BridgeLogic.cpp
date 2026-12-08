#include "BridgeLogic.h"
#include <string.h>

// ----------------------------- LineReader ---------------------------------

LineReader::LineReader(size_t maxLength) {
  // Never allow more than the buffer can hold (one byte is kept for '\0').
  this->maxLength = maxLength > MAX_REPLY_LINE ? MAX_REPLY_LINE : maxLength;
  buffer[0] = '\0';
}

// Start throwing away the current line. Only counts one error per bad line.
FeedResult LineReader::reject() {
  length = 0;
  if (discarding) return LINE_NOT_READY; // already counted this line
  discarding = true;
  errors++;
  return LINE_REJECTED;
}

FeedResult LineReader::feed(char c, uint32_t now) {
  lastByteMs = now;
  if (c != '\n' && trailingCR) {
    trailingCR = false;
    return reject();
  }
  trailingCR = c == '\r' && !discarding;
  if (trailingCR) return LINE_NOT_READY;

  if (c == '\n') {
    // End of line: hand it over unless it was bad or empty.
    bool ready = !discarding && length > 0;
    buffer[length] = '\0';
    length = 0;
    discarding = false; // a newline always resynchronizes
    return ready ? LINE_READY : LINE_NOT_READY;
  }

  if (discarding) return LINE_NOT_READY; // waiting for the next newline

  // Only plain printable ASCII (and tab) is allowed, like the control board.
  bool printable = (c >= 32 && c <= 126) || c == '\t';
  if (!printable || length >= maxLength) return reject();

  buffer[length++] = c;
  return LINE_NOT_READY;
}

bool LineReader::expire(uint32_t now) {
  // Unsigned subtraction still works when millis() rolls over.
  if ((length > 0 || trailingCR) && !discarding && uint32_t(now - lastByteMs) >= PARTIAL_TIMEOUT_MS) {
    reject(); // drop the partial line and skip to the next newline
    return true;
  }
  return false;
}

// ------------------------------ ClientGate --------------------------------

bool ClientGate::isFresh(uint32_t now) const {
  return hasClient && uint32_t(now - lastPacketMs) < TIMEOUT_MS;
}

bool ClientGate::accept(uint32_t senderIp, uint16_t senderPort, uint32_t now) {
  bool sameClient = hasClient && senderIp == ip && senderPort == port;
  // Someone else is in control and still active: refuse this sender.
  if (isFresh(now) && !sameClient) return false;

  // Same client, or the old one went quiet: this sender is now the client.
  hasClient = true;
  ip = senderIp;
  port = senderPort;
  lastPacketMs = now;
  return true;
}
