#include "sleeptimer.h"
#include "options.h"
#include "config.h"
#include "player.h"
#include "netserver.h"

SleepTimer sleeptimer;

uint8_t SleepTimer::_snap(uint8_t minutes){
  const uint8_t allowed[] = {30, 60, 90, 120};
  uint8_t best = allowed[0];
  uint8_t bestDiff = 255;
  for(uint8_t i=0; i<sizeof(allowed); i++){
    uint8_t diff = minutes > allowed[i] ? minutes - allowed[i] : allowed[i] - minutes;
    if(diff < bestDiff){ bestDiff = diff; best = allowed[i]; }
  }
  return best;
}

void SleepTimer::init(){
  _durationMinutes = _snap(config.store.sleepTimerDuration);
  _enabled = config.store.sleepTimerEnabled;
  _deadline = 0;                 // the countdown starts with the first stream
  _pushedMinutes = 0;
}

void SleepTimer::_restart(){
  _deadline = millis() + (uint32_t)_durationMinutes * 60000UL;
  if(_deadline == 0) _deadline = 1;      // 0 is the "not counting" marker
  _pushedMinutes = 0;
}

void SleepTimer::_fire(){
  // onStartPlay()/onStopPlay() may have moved or cleared the deadline from another
  // task between the check in loop1() and this call - never stop a fresh stream
  if(_deadline == 0 || (int32_t)(millis() - _deadline) < 0) return;
  _deadline = 0;                 // the setting stays on: the next stream counts again
  _pushedMinutes = 0;
  if(player.status()==PLAYING) player.sendCommand({PR_STOP, 0});
  netserver.requestOnChange(GETSYSTEM, 0);
}

void SleepTimer::loop1(){
  if(!_enabled || _deadline == 0) return;
  if((int32_t)(millis() - _deadline) >= 0){ _fire(); return; }
  uint8_t left = remainingMinutes();
  if(left != _pushedMinutes){            // push the readout once per minute, not once per second
    _pushedMinutes = left;
    netserver.requestOnChange(GETSYSTEM, 0);
  }
}

uint8_t SleepTimer::remainingMinutes(){
  if(!_enabled) return 0;
  if(_deadline == 0) return _durationMinutes;   // armed, waiting for a stream to start
  int32_t left = (int32_t)(_deadline - millis());
  if(left < 0) left = 0;
  uint32_t m = ((uint32_t)left + 59999UL) / 60000UL;   // ceil
  if(m < 1) m = 1;
  if(m > 255) m = 255;
  return (uint8_t)m;
}

void SleepTimer::statusText(char *buf, size_t size){
  if(!_enabled)        snprintf(buf, size, "off");
  else if(_deadline==0) snprintf(buf, size, "%u min", (unsigned)_durationMinutes);
  else                 snprintf(buf, size, "counting \xC2\xB7 %u min left", (unsigned)remainingMinutes());
}

void SleepTimer::onStartPlay(){
  if(!_enabled) return;
  _restart();                    // every stream gets the full duration
}

// Any exit from PLAYING clears the countdown - including a lost stream and the
// following auto-reconnect. This is intentional (user requirement: "no stream plays
// longer than the set time"), so a station reconnecting more often than the duration
// never reaches the deadline. Tracking a station id to keep the deadline across a
// reconnect to the same station was considered and deliberately rejected.
void SleepTimer::onStopPlay(){
  if(_deadline == 0) return;
  _deadline = 0;                 // the setting is untouched
  _pushedMinutes = 0;
  netserver.requestOnChange(GETSYSTEM, 0);
}

void SleepTimer::start(){
  _enabled = true;
  config.saveValue(&config.store.sleepTimerEnabled, true);
  if(player.status()==PLAYING) _restart(); else { _deadline = 0; _pushedMinutes = 0; }
  netserver.requestOnChange(GETSYSTEM, 0);
}

void SleepTimer::cancel(){
  _enabled = false;
  config.saveValue(&config.store.sleepTimerEnabled, false);
  _deadline = 0;
  _pushedMinutes = 0;
  netserver.requestOnChange(GETSYSTEM, 0);
}

void SleepTimer::setDuration(uint8_t minutes){
  minutes = _snap(minutes);
  _durationMinutes = minutes;
  config.saveValue(&config.store.sleepTimerDuration, minutes);
  if(_enabled && _deadline != 0) _restart();   // restart from the full new duration
}
