#include <Arduino.h>
#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <LittleFS.h>
#include <SD.h>
#include <RTClib.h>
#include "RelayController.h"
#include "GasSensors.h"
#include <ModbusIP_ESP8266.h> // <--- Este es el .h que te funciona

// Credenciales para conectarse a una red existente
const char* ST_SSID = "FiberCorp WiFi758";
const char* ST_PASS = "30716644789";

// Configuración de IP fija para la red existente (opcional pero recomendado para Modbus)
IPAddress st_ip(192, 168, 1, 100); 
IPAddress st_gw(192, 168, 1, 1);
IPAddress st_sub(255, 255, 255, 0);

// Instancia Modbus
ModbusIP mb;

// Direcciones de registros Modbus (puedes cambiarlas a tu gusto)
const int REG_CO2 = 100;
const int REG_CO  = 101;
const int REG_H2S = 102;
const int REG_O2  = 103; // Multiplicaremos por 10 para enviar el decimal (ej: 20.9 -> 209)
const int REG_CH4 = 104;
const int REG_RELE_ESTADO = 105;


// Instancias globales
RelayController rele(14); 
GasSensors sensores(Serial1, Serial2);
AsyncWebServer server(80); 
RTC_DS3231 rtc; 

// Variables para control de tiempos
uint32_t last_sd_log_ms = 0;
const uint32_t SD_LOG_INTERVAL_MS = 4000; // Registro cada 4 seg 

// Función para generar el nombre del archivo: /datos_YYYY-MM-DD.csv [cite: 51-52]
String getDailyFilename() {
    DateTime now = rtc.now();
    char filename[32];
    snprintf(filename, sizeof(filename), "/datos_%04d-%02d-%02d.csv", 
             now.year(), now.month(), now.day());
    return String(filename);
}

// Crea la cabecera del CSV si el archivo es nuevo [cite: 69-70]
void ensureHeader(String filename) {
    if (!SD.exists(filename)) {
        File f = SD.open(filename, FILE_WRITE);
        if (f) {
            f.println("TIEMPO;CO2;CO;H2S;O2;CH4;RELE;MODO"); 
            f.close();
        }
    }
}

// Escribe una fila de datos en la SD [cite: 71-78]
void logToSD() {
    if (!rtc.begin()) return; // No logueamos sin hora válida [cite: 72]

    String filename = getDailyFilename();
    ensureHeader(filename);

    File f = SD.open(filename, FILE_APPEND);
    if (f) {
        DateTime now = rtc.now();
        char ts[32];
        snprintf(ts, sizeof(ts), "%04d-%02d-%02d %02d:%02d:%02d", 
                 now.year(), now.month(), now.day(), 
                 now.hour(), now.minute(), now.second());

        f.print(ts); f.print(";");
        f.print(sensores.data.co2); f.print(";");
        f.print(sensores.data.co); f.print(";");
        f.print(sensores.data.h2s); f.print(";");
        f.print(sensores.data.o2, 1); f.print(";");
        f.print(sensores.data.ch4); f.print(";");
        f.print(rele.getState() ? 1 : 0); f.print(";");
        f.println(rele.getModeName()); 
        f.close();
        Serial.println("Dato guardado en SD: " + filename);
    }
}

//función de validación para asegurar que solo se descarguen archivos CSV y evitar problemas de seguridad con las rutas
bool validatePath(String path) {
    path.trim();
    if (path.length() == 0) return false;
    if (path.indexOf("..") >= 0) return false;
    if (!path.endsWith(".csv")) return false;
    return true;
}

void setup() {
    Serial.begin(115200);
    delay(1000); // Estabilización de energía

    // 1. INICIAR HARDWARE BASE (I2C Y SENSORES)
    Wire.begin(22, 21); // [cite: 5, 58]
    if (!rtc.begin()) { // [cite: 58]
        Serial.println("RTC no encontrado");
    } else if (rtc.lostPower()) {
        rtc.adjust(DateTime(F(__DATE__), F(__TIME__))); // [cite: 60-61]
    }

    sensores.begin(27, 26, 33, 32); // [cite: 22, 188]
    rele.begin(); // [cite: 189]

    // 2. INICIAR SISTEMAS DE ARCHIVOS
    if (!LittleFS.begin(true)) Serial.println("LittleFS Error");
    if (!SD.begin(5)) { // [cite: 64]
        Serial.println("Fallo en SD");
    }

    // --- CONFIGURACIÓN DE RED DUAL ---
    Serial.println("Iniciando WiFi Modo Dual...");
    WiFi.mode(WIFI_AP_STA); // Activa ambos modos: Punto de Acceso y Estación

    // A. Configurar el Punto de Acceso (La red propia del ESP32) 
    WiFi.softAPConfig(IPAddress(192,168,2,2), IPAddress(192,168,2,2), IPAddress(255,255,255,0));
    WiFi.softAP("NARIZ_2", "EinstedBio");

    // B. Intentar conectar a red existente
    WiFi.begin(ST_SSID, ST_PASS);
    // WiFi.config(st_ip, st_gw, st_sub); // Descomenta si quieres IP fija en tu red

    Serial.print("Conectando a WiFi externo..");
    int retry = 0;
    while (WiFi.status() != WL_CONNECTED && retry < 10) {
        delay(500);
        Serial.print(".");
        retry++;
    }

    if(WiFi.status() == WL_CONNECTED) {
        Serial.print("\nConectado a red externa. IP: ");
        Serial.println(WiFi.localIP());
    } else {
        Serial.println("\nNo se pudo conectar a WiFi externo. Operando solo en modo AP.");
    }

    // 4. RUTAS DEL SERVIDOR (EL ORDEN ES VITAL)
    
    // Ruta Raíz (Panel)
    server.on("/", HTTP_GET, [](AsyncWebServerRequest *request){
        request->send(LittleFS, "/index.html", "text/html");
    });

    // Endpoint de datos en vivo
    server.on("/status", HTTP_GET, [](AsyncWebServerRequest *req){
        String json = "{";
        json += "\"CO2\":" + String(sensores.data.co2);
        json += ",\"CO\":"  + String(sensores.data.co);
        json += ",\"H2S\":" + String(sensores.data.h2s);
        json += ",\"O2\":"  + String(sensores.data.o2, 1);
        json += ",\"CH4\":" + String(sensores.data.ch4);
        json += ",\"sd\":{\"ok\":" + String(SD.cardSize() > 0 ? 1 : 0) + ",\"file\":\"" + getDailyFilename() + "\"}";
        json += ",\"rele\":{\"mode\":\"" + String(rele.getModeName()) + "\",\"rele_estado\":" + String(rele.getState() ? 1 : 0) + "}";
        json += "}";
        req->send(200, "application/json", json);
    });

    // Listado de archivos
    server.on("/files", HTTP_GET, [](AsyncWebServerRequest *req){
        File root = SD.open("/");
        String html = "<html><head><meta charset='utf-8'></head><body><h1>Archivos</h1><ul>";
        File file = root.openNextFile();
        while(file){
            if(!file.isDirectory()){
                String n = String(file.name());
                html += "<li><a href='/download?file=" + n + "'>" + n + "</a></li>";
            }
            file = root.openNextFile();
        }
        html += "</ul><a href='/'>Volver</a></body></html>";
        req->send(200, "text/html", html);
    });

    // --- PRIORIDAD DE DESCARGAS ---
    
    // A. Primero la ruta específica de HOY [cite: 170-171]
    server.on("/download/today", HTTP_GET, [](AsyncWebServerRequest *req){
        String path = getDailyFilename();
        if (SD.exists(path)) {
            req->send(SD, path, "text/csv");
        } else {
            req->send(404, "text/plain", "Archivo de hoy no encontrado");
        }
    });

    // B. Segundo la descarga genérica por nombre [cite: 185-186]
    server.on("/download", HTTP_GET, [](AsyncWebServerRequest *req){
        if (req->hasParam("file")) {
            String f = req->getParam("file")->value();
            if (!f.startsWith("/")) f = "/" + f;
            if (validatePath(f) && SD.exists(f)) {
                req->send(SD, f, "text/csv");
            } else {
                req->send(404, "text/plain", "Archivo no encontrado");
            }
        } else {
            req->send(400, "text/plain", "Falta parámetro file");
        }
    });

    // 5. INICIAR SERVIDOR
    server.begin(); // [cite: 187]
    Serial.println("Servidor Web iniciado");

    // 6. INICIAR MODBUS TCP
    mb.server();
    mb.addHreg(REG_CO2);
    mb.addHreg(REG_CO);
    mb.addHreg(REG_H2S);
    mb.addHreg(REG_O2);
    mb.addHreg(REG_CH4);
    mb.addHreg(REG_RELE_ESTADO);
    Serial.println("Servidor Modbus TCP listo");
}

void loop() {
  
    uint32_t now = millis();

    // Lectura de sensores cada 100ms
    static uint32_t lastSense = 0;
    if (millis() - lastSense >= 100) { 
      lastSense = millis();
      sensores.readAll(); 
    }
    
    // Actualizar registros Modbus con los datos de los objetos
    mb.Hreg(REG_CO2, sensores.data.co2);
    mb.Hreg(REG_CO,  sensores.data.co);
    mb.Hreg(REG_H2S, sensores.data.h2s);
    mb.Hreg(REG_O2,  (uint16_t)(sensores.data.o2 * 10)); // Enviamos 20.9 como 209
    mb.Hreg(REG_CH4, sensores.data.ch4);
    mb.Hreg(REG_RELE_ESTADO, rele.getState() ? 1 : 0);

    // Procesar peticiones Modbus
    mb.task();

    // Grabado en SD cada 4000ms [cite: 10, 87]
    if (now - last_sd_log_ms >= SD_LOG_INTERVAL_MS) {
        last_sd_log_ms = now;
        logToSD(); 

    rele.update();
    } 

    yield(); // Ayuda a la estabilidad del stack WiFi
}