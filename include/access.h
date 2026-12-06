#pragma once
#include <stddef.h>
#include <stdint.h>

enum class AccessLockState : int {
  Unavailable = -1,
  Unlocked = 0,
  Locked = 1,
};

void access_setup();
void access_update();
AccessLockState access_lock_state();
uint32_t access_event_sequence();
// Age 0 is the latest event. Returns nullptr when the requested entry is absent.
const char* access_event(size_t age);
