#ifndef telnet_h
#define telnet_h
#include <WiFi.h>

#define MAX_TLN_CLIENTS 5
#define BOOTLOG( ... ) { char buf[120]; sprintf( buf, __VA_ARGS__ ) ; telnet.printf("##[BOOT]#\t%s\n",buf); }

class Telnet {
  public:
    Telnet() {};
    bool begin(bool quiet=false);
    void loop();
    void start();
    void stop();
    void toggle();
    void print(uint8_t id, const char *buf);
    void print(const char *buf);
    void printf(uint8_t id, const char *format, ...);
    void printf(const char *format, ...);
    void cleanupClients();
    void info();
  protected:
    WiFiServer server = WiFiServer(23);
    WiFiClient clients[MAX_TLN_CLIENTS];
    void emptyClientStream(WiFiClient client);
    void on_connect(const char* str, uint8_t clientId);
    void on_input(const char* str, uint8_t clientId);
  private:
    char cmBuf[220];
    bool _isIPSet(IPAddress ip);
    void handleSerial();
    void printHeapFragmentationInfo(uint8_t id);
    /* asynchronous WiFi scan state: a synchronous WiFi.scanNetworks() takes
       2-5 seconds and telnet.loop() runs in the audio loop (core1) */
    bool     _scanPending = false;
    uint8_t  _scanClientId = 0;
    uint32_t _wifiDownThrottle = 0;
    void pollWifiScan();
};

extern Telnet telnet;

#endif
