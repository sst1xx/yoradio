#ifndef sleeptimer_h
#define sleeptimer_h
#pragma once
#include "Arduino.h"

/*
  SleepTimer implements the "sleep timer" feature: while it is switched on,
  every stream plays no longer than the selected duration, then playback is
  stopped (Player::sendCommand(PR_STOP)).

  Two independent things:
    - the setting (config.store.sleepTimerEnabled): persistent, survives a
      reboot, and is only ever changed by the user (web UI toggle / command).
      Expiring does NOT switch it off.
    - the countdown (_deadline): ephemeral, exists only while a stream plays.
      Every transition into PLAYING restarts it from the full duration, every
      transition out of PLAYING (user stop, pause, lost stream, the timer
      itself) clears it.

  Deep sleep (Config::doSleep/doSleepW) is a separate, unrelated feature
  and is not touched by this module.
*/
class SleepTimer {
  public:
    void init();                  // called once from setup(), loads the stored setting
    void loop1();                 // called once per second from TimeKeeper::loop1
    void onStartPlay();           // called from Player on the PLAYING transition
    void onStopPlay();            // called from Player when leaving PLAYING
    void start();                 // switch the setting on
    void cancel();                // switch the setting off
    void setDuration(uint8_t minutes); // change selected duration, snapped to {30,60,90,120}
    bool isActive() { return _enabled; }
    uint8_t duration() { return _durationMinutes; }
    uint8_t remainingMinutes();        // minutes left (full duration while not counting), 0 when off
    void    statusText(char *buf, size_t size); // human readable state for the web UI
  private:
    bool     _enabled = false;
    uint8_t  _durationMinutes = 60;
    uint32_t _deadline = 0;       // 0 = not counting
    uint8_t  _pushedMinutes = 0;  // last remaining value pushed to the web UI
    static uint8_t _snap(uint8_t minutes); // nearest of {30,60,90,120}
    void _restart();
    void _fire();
};

extern SleepTimer sleeptimer;

#endif
