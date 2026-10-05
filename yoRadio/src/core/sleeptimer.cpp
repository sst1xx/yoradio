#include "sleeptimer.h"
#include "options.h"
#include "config.h"
#include "player.h"
#include "netserver.h"

SleepTimer sleeptimer;

void SleepTimer::init(){
  uint8_t minutes = config.store.sleepTimerDuration;
  if(minutes < 1) minutes = 1;
  if(minutes > 120) minutes = 120;
  _durationMinutes = minutes;
  if(config.store.sleepTimerAutoArm) _arm();
}

void SleepTimer::_arm(){
  _armed = true;
  _active = false;
  _deadline = 0;
}

void SleepTimer::_activate(){
  _armed = false;
  _active = true;
  _deadline = millis() + (uint32_t)_durationMinutes * 60000UL;
  _pushedMinutes = 0;
}

void SleepTimer::_fire(){
  _active = false;
  _deadline = 0;
  _pushedMinutes = 0;
  if(player.status()==PLAYING) player.sendCommand({PR_STOP, 0});
  // If already STOPPED, the fired timer is simply consumed/disarmed.
  netserver.requestOnChange(GETSYSTEM, 0);
}

void SleepTimer::loop1(){
  if(!_active) return;
  if((int32_t)(millis() - _deadline) >= 0){ _fire(); return; }
  uint8_t left = remainingMinutes();
  if(left != _pushedMinutes){            // push the readout once per minute, not once per second
    _pushedMinutes = left;
    netserver.requestOnChange(GETSYSTEM, 0);
  }
}

uint8_t SleepTimer::remainingMinutes(){
  if(!_active) return 0;
  int32_t left = (int32_t)(_deadline - millis());
  if(left < 0) left = 0;
  uint32_t m = ((uint32_t)left + 59999UL) / 60000UL;   // ceil
  if(m < 1) m = 1;
  if(m > 255) m = 255;
  return (uint8_t)m;
}

void SleepTimer::statusText(char *buf, size_t size){
  if(_active)      snprintf(buf, size, "counting \xC2\xB7 %u min left", (unsigned)remainingMinutes());
  else if(_armed)  snprintf(buf, size, "waiting for playback");
  else             snprintf(buf, size, "off");
}

void SleepTimer::onStartPlay(){
  if(_armed && !_active) _activate();
}

void SleepTimer::start(){
  if(player.status()==PLAYING) _activate();
  else _arm();
  netserver.requestOnChange(GETSYSTEM, 0);
}

void SleepTimer::cancel(){
  _armed = false;
  _active = false;
  _deadline = 0;
  netserver.requestOnChange(GETSYSTEM, 0);
}

void SleepTimer::setDuration(uint8_t minutes){
  if(minutes < 1) minutes = 1;
  if(minutes > 120) minutes = 120;
  _durationMinutes = minutes;
  config.saveValue(&config.store.sleepTimerDuration, minutes);
  if(_active) _deadline = millis() + (uint32_t)_durationMinutes * 60000UL; // restart from full duration
}
