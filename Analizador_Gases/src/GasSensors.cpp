#include "GasSensors.h"

GasSensors::GasSensors(HardwareSerial& uartMHZ, HardwareSerial& uartZCE) : _mhz(uartMHZ), _zce(uartZCE) {}

void GasSensors::begin(int rxMHZ, int txMHZ, int rxZCE, int txZCE) {
    _mhz.begin(9600, SERIAL_8N1, rxMHZ, txMHZ); 
    _zce.begin(9600, SERIAL_8N1, rxZCE, txZCE); 
}

void GasSensors::readAll() {
    leerMHZ16();
    leerZCE04B();
}

void GasSensors::leerMHZ16() {
    uint8_t cmd[9] = {0xFF, 0x01, 0x86, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79}; 
    while (_mhz.available()) _mhz.read();
    _mhz.write(cmd, 9); 
    
    uint8_t resp[9];
    if (_mhz.readBytes(resp, 9) == 9 && resp[0] == 0xFF && resp[1] == 0x86) {
        uint8_t sum = 0;
        for (int i = 1; i <= 7; i++) sum += resp[i]; 
        if (resp[8] == (uint8_t)(0xFF - sum + 1)) { 
            data.co2 = ((uint16_t)resp[2] << 8) | (uint16_t)resp[3]; 
        }
    }
}

void GasSensors::leerZCE04B() {
    if (_zce.available() < 11) return; 
    uint8_t trama[11];
    if (_zce.read() == 0xFF) { 
        trama[0] = 0xFF;
        if (_zce.readBytes(&trama[1], 10) == 10) { 
            uint16_t suma = 0;
            for (int i = 1; i <= 9; i++) suma += trama[i]; 
            if (trama[10] == (((~suma & 0xFF) + 1) & 0xFF)) { 
                data.co = (trama[2] << 8) | trama[3]; 
                data.h2s = (trama[4] << 8) | trama[5]; 
                data.o2 = ((trama[6] << 8) | trama[7]) / 10.0f; 
                data.ch4 = (trama[8] << 8) | trama[9]; 
            }
        }
    }
}