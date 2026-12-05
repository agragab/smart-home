#pragma once

enum class IntrusionState {
  Disarmed,
  Armed,
  Alarm,
  Silenced,
};

void intrusion_setup();
void intrusion_update();
IntrusionState intrusion_state();
bool intrusion_motion_detected();
bool intrusion_door_open();
bool intrusion_window_open();
bool intrusion_arm();
void intrusion_disarm();
void intrusion_silence();
bool intrusion_reset();
