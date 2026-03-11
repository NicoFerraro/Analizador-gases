#ifndef GAS_SENSORS_H
#define GAS_SENSORS_H

#include <Arduino.h>

struct GasData {
    int co2 = 0;
    int co = 0;
    int h2s = 0;
    float o2 = 0.0;
    int ch4 = 0;
};

class GasSensors {
public:
    GasSensors(HardwareSerial& uartMHZ, HardwareSerial& uartZCE);
    void begin(int rxMHZ, int txMHZ, int rxZCE, int txZCE);
    void readAll();
    GasData data;

private:
    HardwareSerial& _mhz;
    HardwareSerial& _zce;
    void leerMHZ16();
    void leerZCE04B();
};
#endif