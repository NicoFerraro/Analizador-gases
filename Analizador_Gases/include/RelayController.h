#ifndef RELAY_CONTROLLER_H
#define RELAY_CONTROLLER_H

#include <Arduino.h>

enum RelayMode { MODE_STOP, MODE_CLOSED, MODE_CYCLE };

class RelayController {
public:
    RelayController(int pin);
    void begin();
    void setStop();
    void setClosed();
    void setCycle(uint32_t on_ms, uint32_t off_ms);
    void update(); 
    
    bool getState() { return _state; }
    const char* getModeName() { return _modeName; }
    uint32_t getOnMs() { return _ton_ms; }
    uint32_t getOffMs() { return _toff_ms; }

private:
    int _pin;
    bool _state;
    RelayMode _mode;
    uint32_t _ton_ms, _toff_ms, _lastChange;
    const char* _modeName;
    void write(bool s);
};
#endif