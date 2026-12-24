// Wi-Fi (access point or join a network), mDNS, web page and WebSocket control.
// Everything here is called from the UI loop; WebSocket callbacks only queue messages.
#pragma once
#include <stdint.h>

namespace net {
enum class Conn : uint8_t { IDLE, CONNECTING, OK, FAILED };

struct ScanEntry { char ssid[33]; int8_t rssi; bool lock; };

void begin();
void loop(uint32_t now);           // mode changes, connect progress, web traffic

// Device Wi-Fi screens
void scanStart();
bool scanBusy();
int scanCount();
const ScanEntry &scanAt(int i);
void connect(const char *ssid, const char *pass);
void cancelConnect();
Conn connState();
bool knownNetwork(const char *ssid);   // saved network with a password: connect without the keyboard

// Status for the screens and the web page
bool apActive();
bool staConnected();
const char *apSsid();
const char *apPass();
const char *staSsid();
const char *ipText();
int rssi();
int apClients();
bool heldOff();      // Wi-Fi not started because the last reset was a brownout
}
