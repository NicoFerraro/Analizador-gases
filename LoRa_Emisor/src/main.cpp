#include <Arduino.h>
#include <SPI.h>
#include <LoRa.h>

const byte SLAVE_ID = 0x01;
const int TIMEOUT_MS = 2000;

// Función CRC-16 Modbus
uint16_t modbus_crc(byte* buf, int len) {
  uint16_t crc = 0xFFFF;
  for (int pos = 0; pos < len; pos++) {
    crc ^= (uint16_t)buf[pos];
    for (int i = 8; i != 0; i--) {
      if ((crc & 0x0001) != 0) { crc >>= 1; crc ^= 0xA001; }
      else crc >>= 1;
    }
  }
  return crc;
}

void setup() {
  Serial.begin(115200);
  SPI.begin(18, 19, 23);
  LoRa.setPins(15, 14, 2);
  if (!LoRa.begin(433E6)) {
    Serial.println("Fallo al iniciar LoRa");
    while (1);
  }
  Serial.println(">>> EMISOR INDUSTRIAL SIMULADOR INICIADO <<<");
}

void loop() {
  // --- 1. GENERACIÓN DE VALORES ALEATORIOS ---
  uint16_t co2 = random(400, 1000);  // 400-1000 ppm
  uint16_t co  = random(0, 50);     // 0-50 ppm
  uint16_t h2s = random(0, 10);     // 0-10 ppm
  uint16_t o2  = random(190, 215);  // 19.0 - 21.5 % (enviamos x10)
  uint16_t ch4 = random(0, 5);      // 0-5 %LEL
  uint16_t rele = random(0, 2);     // 0 o 1

  Serial.println("\n[SISTEMA] Generando nuevas lecturas de sensores...");
  Serial.printf("CO2:%d, CO:%d, H2S:%d, O2:%.1f%%, CH4:%d, RELE:%d\n", co2, co, h2s, o2/10.0, ch4, rele);

  // --- 2. ARMADO DE TRAMA INDUSTRIAL ---
  byte frame[17];
  frame[0] = SLAVE_ID;
  frame[1] = 0x03; // Función de lectura (Modbus)
  frame[2] = 12;   // 12 bytes de datos (6 registros x 2 bytes)
  
  // Llenar trama con Big Endian
  uint16_t regs[6] = {co2, co, h2s, o2, ch4, rele};
  for(int i=0; i<6; i++) {
    frame[3+(i*2)] = highByte(regs[i]);
    frame[4+(i*2)] = lowByte(regs[i]);
  }

  uint16_t crc = modbus_crc(frame, 15);
  frame[15] = lowByte(crc);
  frame[16] = highByte(crc);

  // --- 3. ENVÍO ---
  Serial.print("[LORA] Enviando paquete a Gateway... ");
  LoRa.beginPacket();
  LoRa.write(frame, 17);
  LoRa.endPacket();
  Serial.println("ENVIADO.");

  // --- 4. ESPERA DE CHECK (ACK) ---
  unsigned long startWait = millis();
  bool checkOk = false;
  Serial.print("[CHECK] Esperando confirmacion del receptor... ");

  while (millis() - startWait < TIMEOUT_MS) {
    int packetSize = LoRa.parsePacket();
    if (packetSize == 2) { // El ACK son 2 bytes: [ID][STATUS]
      byte id = LoRa.read();
      byte status = LoRa.read();
      if (id == SLAVE_ID && status == 0x06) {
        checkOk = true;
        break;
      }
    }
  }

  if (checkOk) {
    Serial.println("RECIBIDA (COMUNICACION OK)");
  } else {
    Serial.println("FALLIDA (SIN RESPUESTA)");
  }

  delay(5000); // Pausa para ver los datos en el monitor
}