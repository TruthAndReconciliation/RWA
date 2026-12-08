#pragma once

// First motorcycle bench setting. Set to 100 to remove the software cap.
constexpr int MAX_THROTTLE_PERCENT = 25;

inline int limitedThrottle(int request) {
  if (request < 0) return 0;
  return request > MAX_THROTTLE_PERCENT ? MAX_THROTTLE_PERCENT : request;
}
