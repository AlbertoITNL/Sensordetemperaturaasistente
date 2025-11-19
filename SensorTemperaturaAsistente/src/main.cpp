#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <WiFiClientSecureBearSSL.h>
#include <DHT.h>

#define DHTPIN 14
#define DHTTYPE DHT11

DHT dht(DHTPIN, DHTTYPE);

const char* STA_SSID = "Mega_2.4G_4226";
const char* STA_PASS = "FP36Y3N7";
const char* GEMINI_API_KEY = "AIzaSyBWSf4vvQYkH1uKyf2IlOYNDNFbD_N3oGU";

const char* AP_SSID = "ESP8266-CONFIG-IP";
const char* AP_PASS = "12345678";

ESP8266WebServer server(80);
ESP8266WebServer apServer(80);

// ---------------------------------------------------------
// CONSULTAR GEMINI
// ---------------------------------------------------------
String consultarGemini(float temp) {
  WiFiClientSecure client;
  client.setInsecure();

  if (!client.connect("generativelanguage.googleapis.com", 443)) {
    return "🤖 Error conectando a Gemini";
  }

  String body = "{\"contents\":[{\"parts\":[{\"text\":\"La temperatura actual es "
                + String(temp) + "°C. Haz un comentario breve con emojis sobre si hace calor, frío o templado.\"}]}]}";

  String path = "/v1beta/models/gemini-pro:generateContent?key=" + String(GEMINI_API_KEY);

  String req =
    "POST " + path + " HTTP/1.1\r\n"
    "Host: generativelanguage.googleapis.com\r\n"
    "Content-Type: application/json\r\n"
    "Content-Length: " + String(body.length()) + "\r\n\r\n" +
    body;

  client.print(req);

  unsigned long t = millis();
  while (!client.available() && millis() - t < 5000) {
    delay(10);
  }

  if (!client.available()) return "🤖 Error leyendo respuesta";

  String resp = client.readString();

  int a = resp.indexOf("\"text\":");
  if (a < 0) return "🤖 Sin respuesta de Gemini";
  int b = resp.indexOf("\"", a + 7);
  int c = resp.indexOf("\"", b + 1);
  if (b < 0 || c < 0) return "🤖 Sin respuesta de Gemini";

  String out = resp.substring(b + 1, c);
  out.toLowerCase();

  return out;
}

// ---------------------------------------------------------
// COLOR DE FONDO SEGÚN TEMPERATURA
// ---------------------------------------------------------
String colorFondo(float temp) {
  if (temp < 18) return "#90e0ef"; // Azul frío
  if (temp > 28) return "#ffadad"; // Rojo calor
  return "#a0c4ff";                // Azul templado
}

// ---------------------------------------------------------
// GENERAR PAGINA HTML
// ---------------------------------------------------------
String generarPagina(float temp, String comentario, String ip) {
  String html = "<!DOCTYPE html><html lang='es'>";
  html += "<head>";
  html += "<meta charset='UTF-8'>";
  html += "<meta name='viewport' content='width=device-width, initial-scale=1.0'>";
  html += "<meta http-equiv='refresh' content='300'>"; // Auto-refresh 5 min
  html += "<title>Temperatura ESP8266</title>";
  html += "<style>";
  html += "body { font-family: 'Arial', sans-serif; text-align:center; margin:0; padding:0;";
  html += "background-color:" + colorFondo(temp) + "; color:#222; display:flex; flex-direction:column;";
  html += "justify-content:center; align-items:center; height:100vh; }";
  html += ".card { background: rgba(255,255,255,0.85); padding:30px; border-radius:20px;";
  html += "box-shadow: 0 8px 16px rgba(0,0,0,0.3); max-width:400px; }";
  html += "h1 { font-size:4em; margin:0; }";
  html += "h2 { font-size:1.8em; margin:10px 0; }";
  html += "p { font-size:1.2em; margin-top:5px; }";
  html += "</style>";
  html += "</head>";
  html += "<body>";
  html += "<div class='card'>";
  html += "<h1>" + String(temp) + " °C</h1>";
  html += "<h2>" + comentario + "</h2>";
  html += "<p>IP: " + ip + "</p>";
  html += "</div>";
  html += "</body></html>";
  return html;
}

// ---------------------------------------------------------
void handleRoot() {
  float temp = dht.readTemperature();
  if (isnan(temp)) {
    server.send(200, "text/plain", "Error leyendo DHT11");
    return;
  }

  String comentario = consultarGemini(temp);

  server.send(200, "text/html", generarPagina(temp, comentario, WiFi.localIP().toString()));
}

void handleAProot() {
  apServer.send(200, "text/html",
                String("<html><body>IP real: ") +
                WiFi.localIP().toString() +
                "</body></html>");
}

// ---------------------------------------------------------
void iniciarWiFi() {
  Serial.println("===== INICIANDO WIFI =====");
  WiFi.mode(WIFI_AP_STA);

  Serial.print("Conectando a red doméstica: ");
  Serial.println(STA_SSID);

  WiFi.begin(STA_SSID, STA_PASS);

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 12000) {
    delay(300);
    Serial.print(".");
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("✔ Conectado a tu red. IP asignada: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("✖ No se logró conectar al WiFi doméstico.");
  }

  WiFi.softAP(AP_SSID, AP_PASS);
  Serial.println("✔ Access Point activo.");
  Serial.println("   IP del AP (ESP8266): 192.168.4.1");
  Serial.println("=====================================");
}

// ---------------------------------------------------------
void setup() {
  Serial.begin(115200);
  delay(1000);
  dht.begin();
  iniciarWiFi();

  server.on("/", handleRoot);
  server.begin();

  apServer.on("/", handleAProot);
  apServer.begin();
}

// ---------------------------------------------------------
void loop() {
  server.handleClient();
  apServer.handleClient();
}
