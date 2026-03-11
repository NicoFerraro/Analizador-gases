#include <Arduino.h>
#include <SPI.h>
#include <LoRa.h>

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
  SPI.begin(18, 19, 23, 5);
  LoRa.setPins(5, 14, 2);
  if (!LoRa.begin(433E6)) while (1);
  Serial.println(">>> GATEWAY RECEPTOR INDUSTRIAL INICIADO <<<");
}

void loop() {
  int packetSize = LoRa.parsePacket();
  
  if (packetSize == 17) {
    byte frame[17];
    int idx = 0;
    while (LoRa.available()) frame[idx++] = LoRa.read();

    Serial.println("\n[LORA] Nuevo paquete detectado.");
    
    // VERIFICACION CRC
    uint16_t receivedCRC = (frame[16] << 8) | frame[15];
    uint16_t calculatedCRC = modbus_crc(frame, 15);

    if (receivedCRC == calculatedCRC) {
      Serial.println("[CRC] Verificacion Exitosa (Dato Integro)");
      
      // PROCESAMIENTO DE DATOS RECIBIDOS
      int id = frame[0];
      int co2 = (frame[3] << 8) | frame[4];
      float o2 = ((frame[9] << 8) | frame[10]) / 10.0;
      int rele = (frame[13] << 8) | frame[14];

      Serial.print("[DATOS] Sensor ID: "); Serial.println(id);
      Serial.print("        CO2: "); Serial.print(co2); Serial.println(" ppm");
      Serial.print("        O2:  "); Serial.print(o2);  Serial.println(" %");
      Serial.print("        RELE: "); Serial.println(rele == 1 ? "ON" : "OFF");

      // ENVÍO DE ACK (CHECK DE COMUNICACIÓN)
      delay(150); // Tiempo para que el emisor pase a modo escucha
      LoRa.beginPacket();
      LoRa.write(frame[0]); // Respondemos al ID enviado
      LoRa.write(0x06);      // Código ACK
      LoRa.endPacket();
      Serial.println("[ACK] Enviada confirmacion de recepcion al emisor.");
      
    } else {
      Serial.println("[ERR] Error de CRC: El ruido corrompio el dato. Descartando...");
    }
  }
}