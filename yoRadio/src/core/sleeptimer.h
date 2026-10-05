#ifndef sleeptimer_h
#define sleeptimer_h
#pragma once
#include "Arduino.h"

/*
  SleepTimer implements the "sleep timer" feature: a duration countdown
  that stops playback (Player::sendCommand(PR_STOP)) once it expires.

  States:
    - idle:   nothing armed, nothing counting.
    - armed:  waiting for the first PLAYING edge to start the countdown
              (set by auto-arm-on-boot or by a manual Start issued while
              the player is STOPPED).
    - active: counting down towards a deadline; expiring calls Stop.

  Deep sleep (Config::doSleep/doSleepW) is a separate, unrelated feature
  and is not touched by this module.
*/
class SleepTimer {
  public:
    void init();                 // called once from setup(), applies autoArmOnBoot
    void loop1();                 // called once per second from TimeKeeper::loop1
    void onStartPlay();           // called from Player on the PLAYING transition
    void start();                 // manual Start (armed or active depending on player state)
    void cancel();                // manual Cancel
    void setDuration(uint8_t minutes); // change selected duration (restarts active countdown)
    bool isArmed()  { return _armed; }
    bool isActive() { return _active; }
    bool isEngaged(){ return _armed || _active; } // reflects the Start/Cancel toggle state in UI
    uint8_t duration() { return _durationMinutes; }
    uint8_t remainingMinutes();        // minutes left while active (ceil, min 1), 0 otherwise
    void    statusText(char *buf, size_t size); // human readable state for the web UI
  private:
    bool     _armed  = false;
    bool     _active = false;
    uint8_t  _durationMinutes = 30;
    uint32_t _deadline = 0;
    uint8_t  _pushedMinutes = 0;  // last remaining value pushed to the web UI
    void _arm();
    void _activate();
    void _fire();
};

extern SleepTimer sleeptimer;

#endif
