#include "RelayController.h"

RelayController::RelayController(int pin) : _pin(pin), _state(false), _mode(MODE_STOP), _ton_ms(0), _toff_ms(0), _modeName("PARADO") {}

void RelayController::begin() {
    pinMode(_pin, OUTPUT);
    write(false);
} 

void RelayController::write(bool s) {
    _state = s;
    digitalWrite(_pin, _state ? LOW : HIGH); 
}

void RelayController::setStop() {
    _mode = MODE_STOP;
    _modeName = "PARADO";
    write(false); 
}

void RelayController::setClosed() {
    _mode = MODE_CLOSED;
    _modeName = "CONTINUIDAD";
    write(true); 
}

void RelayController::setCycle(uint32_t on_ms, uint32_t off_ms) {
    _mode = MODE_CYCLE;
    _ton_ms = on_ms;
    _toff_ms = off_ms;
    _modeName = "CICLO";
    _lastChange = millis();
    write(true);
}

void RelayController::update() {
    if (_mode != MODE_CYCLE) return; 
    uint32_t now = millis();
    uint32_t elapsed = now - _lastChange;
    if (_state && _ton_ms > 0 && elapsed >= _ton_ms) {
        write(false);
        _lastChange = now; 
    } else if (!_state && _toff_ms > 0 && elapsed >= _toff_ms) {
        write(true);
        _lastChange = now; 
    }
}