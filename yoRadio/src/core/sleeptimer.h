#ifndef sleeptimer_h
#define sleeptimer_h
#pragma once
#include "Arduino.h"

/*
  SleepTimer implements the "sleep timer" feature: a simple countdown that
  stops playback (Player::sendCommand(PR_STOP)) once it expires.

  States:
    - off:  the user has not enabled the timer, nothing is counting.
    - on:   the user enabled the timer; a countdown towards _deadline runs and
            is restarted when the station changes (or on browseUrl). A reconnect
            to the same station does not restart it. Expiring stops playback and
            switches the timer off.

  The enabled flag is runtime only (not persisted); only the selected duration
  is stored in config.

  Deep sleep (Config::doSleep/doSleepW) is a separate, unrelated feature
  and is not touched by this module.
*/
class SleepTimer {
  public:
    void init();                  // called once from setup(), loads the stored duration
    void loop1();                 // called once per second from TimeKeeper::loop1
    void onStartPlay(uint16_t station); // called from Player on the PLAYING transition (0 = browseUrl)
    void start();                 // enable the timer and (re)start the countdown
    void cancel();                // disable the timer
    void setDuration(uint8_t minutes); // change selected duration, snapped to {30,60,90,120}
    bool isActive() { return _enabled; }
    uint8_t duration() { return _durationMinutes; }
    uint8_t remainingMinutes();        // minutes left while enabled (ceil, min 1), 0 otherwise
    void    statusText(char *buf, size_t size); // human readable state for the web UI
  private:
    bool     _enabled = false;
    uint8_t  _durationMinutes = 60;
    uint32_t _deadline = 0;
    uint8_t  _pushedMinutes = 0;  // last remaining value pushed to the web UI
    uint16_t _lastStation = 0;    // station the running countdown was started for
    static uint8_t _snap(uint8_t minutes); // nearest of {30,60,90,120}
    void _restart();
    void _fire();
};

extern SleepTimer sleeptimer;

#endif
