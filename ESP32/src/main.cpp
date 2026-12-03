#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>
#include <DHT.h>

#include "config.h"

DHT dht(DHT_PIN, DHT11);
WebServer server(HTTP_PORT);

float ultimaTemperatura = NAN;
float ultimaHumedad = NAN;
float ultimaDistancia = NAN;
bool lecturaValida = false;

// Sin eco el pin queda en alto ~38 ms; 30 ms alcanza para ~5 m. Más de 400 cm se descarta.
static const unsigned long ECHO_TIMEOUT_US = 30000;
static const float DIST_MAX_CM = 400.0f;
// El TRIG se acopla al ECHO durante ~10-20 µs (0,2-0,3 cm) aunque el objeto esté lejos.
static const unsigned long ECHO_SPIKE_US = 80;

static void conectarWiFi() {
  WiFi.mode(WIFI_STA);

#if USE_STATIC_IP
  IPAddress ip(STATIC_IP);
  IPAddress gateway(STATIC_GATEWAY);
  IPAddress subnet(STATIC_SUBNET);
  if (!WiFi.config(ip, gateway, subnet)) {
    Serial.println("Fallo al configurar IP estática");
  }
#endif

  Serial.printf("Conectando a WiFi \"%s\"...\n", WIFI_SSID);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print('.');
  }
  Serial.println();
  Serial.print("WiFi OK. IP: ");
  Serial.println(WiFi.localIP());
}

static bool leerDht() {
  float h = dht.readHumidity();
  float t = dht.readTemperature();

  if (isnan(h) || isnan(t)) {
    Serial.println("Error leyendo DHT11");
    return false;
  }

  ultimaTemperatura = t;
  ultimaHumedad = h;
  lecturaValida = true;
  Serial.printf("DHT11 -> T=%.1f C  H=%.1f %%\n", t, h);
  return true;
}

static bool esperarNivel(int nivel, unsigned long t0) {
  while (digitalRead(ECHO_PIN) != nivel) {
    if ((micros() - t0) > ECHO_TIMEOUT_US) {
      return false;
    }
  }
  return true;
}

static bool leerDistancia() {
  // El primer alto después del TRIG suele ser el acople del disparo (~15 µs),
  // siempre 0,2-0,3 cm. Se descarta y se espera el pulso siguiente, el eco.
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  unsigned long t0 = micros();
  unsigned long picoUs = 0;

  while (true) {
    if (!esperarNivel(HIGH, t0)) {
      if (picoUs > 0) {
        Serial.printf(
            "HC-SR04 solo vio el pico del disparo (%lu us). Sin eco: VCC a 5V y ECHO a GPIO%d con divisor (1k en serie, 2k a GND).\n",
            picoUs, ECHO_PIN);
      } else {
        Serial.println("Error leyendo HC-SR04 (timeout)");
      }
      return false;
    }

    unsigned long rise = micros();
    if (!esperarNivel(LOW, t0)) {
      Serial.println("Error leyendo HC-SR04 (timeout)");
      return false;
    }

    unsigned long us = micros() - rise;
    if (us < ECHO_SPIKE_US) {
      picoUs = us;
      continue;
    }

    float cm = us * 0.0343f / 2.0f;
    if (cm > DIST_MAX_CM) {
      Serial.printf("HC-SR04 fuera de rango: %.1f cm\n", cm);
      return false;
    }

    ultimaDistancia = cm;
    lecturaValida = true;
    Serial.printf("HC-SR04 -> %.1f cm\n", cm);
    return true;
  }
}

static void escribirNumeroONull(char *dst, size_t n, bool ok, float valor) {
  if (ok) {
    snprintf(dst, n, "%.1f", valor);
  } else {
    snprintf(dst, n, "null");
  }
}

static const char *nombreMetodo(HTTPMethod method) {
  if (method == HTTP_ANY) {
    return "ANY";
  }
  return http_method_str(method);
}

static bool loguearPedido(WebServer &srv, Middleware::Callback next) {
  const uint32_t t0 = millis();
  const bool procesado = next();
  const uint32_t ms = millis() - t0;

  const String cliente = srv.client().remoteIP().toString();
  const int code = srv.responseCode();
  const String razon = WebServer::responseCodeToString(code);
  const bool tieneLargo = srv.hasResponseHeader("Content-Length");
  const String largo = tieneLargo ? srv.responseHeader("Content-Length") : String("?");

  Serial.printf("HTTP %s:%u %s %s %s -> %d %s, %lu ms, %s B\n",
                cliente.c_str(), srv.client().remotePort(), nombreMetodo(srv.method()),
                srv.uri().c_str(), srv.version().c_str(), code, razon.c_str(),
                static_cast<unsigned long>(ms), largo.c_str());
  return procesado;
}

static void agregarCors() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "Content-Type");
}

static void handleDatos() {
  agregarCors();
  bool okDht = leerDht();
  bool okDist = leerDistancia();

  if (!okDht && !okDist) {
    server.send(503, "application/json",
                "{\"error\":\"lectura_sensores_fallida\",\"temperatura\":null,\"humedad\":null,\"distancia\":null}");
    return;
  }

  char tStr[16], hStr[16], dStr[16], body[160];
  escribirNumeroONull(tStr, sizeof(tStr), okDht, ultimaTemperatura);
  escribirNumeroONull(hStr, sizeof(hStr), okDht, ultimaHumedad);
  escribirNumeroONull(dStr, sizeof(dStr), okDist, ultimaDistancia);
  snprintf(body, sizeof(body),
           "{\"temperatura\":%s,\"humedad\":%s,\"distancia\":%s}",
           tStr, hStr, dStr);
  server.send(200, "application/json", body);
}

static bool servirArchivo(const char *path, const char *contentType) {
  if (!LittleFS.exists(path)) {
    return false;
  }
  File f = LittleFS.open(path, "r");
  if (!f) {
    return false;
  }
  server.streamFile(f, contentType);
  f.close();
  return true;
}

static void handleNotFound() {
  if (server.method() == HTTP_OPTIONS) {
    agregarCors();
    server.send(204);
    return;
  }

  String uri = server.uri();
  if (LittleFS.exists(uri)) {
    const char *contentType = "text/plain";
    if (uri.endsWith(".html")) contentType = "text/html";
    else if (uri.endsWith(".js")) contentType = "application/javascript";
    else if (uri.endsWith(".css")) contentType = "text/css";
    File f = LittleFS.open(uri, "r");
    server.streamFile(f, contentType);
    f.close();
    return;
  }
  server.send(404, "text/plain", "Not found");
}

static void configurarRutas() {
  server.addMiddleware(loguearPedido);

  server.on("/datos", HTTP_GET, handleDatos);
  server.on("/datos", HTTP_OPTIONS, []() {
    agregarCors();
    server.send(204);
  });

  server.on("/", HTTP_GET, []() {
    if (!servirArchivo("/esp32-monitor.html", "text/html")) {
      server.send(500, "text/plain", "esp32-monitor.html no encontrado en LittleFS");
    }
  });

  server.onNotFound(handleNotFound);
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println();
  Serial.println("ESP32 + DHT11 + HC-SR04 — variante A");

  dht.begin();
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  digitalWrite(TRIG_PIN, LOW);

  if (!LittleFS.begin(true)) {
    Serial.println("Error montando LittleFS");
  } else {
    Serial.println("LittleFS montado");
  }

  conectarWiFi();
  configurarRutas();
  server.begin();
  Serial.printf("HTTP en http://%s/\n", WiFi.localIP().toString().c_str());
  Serial.println("GET /datos — lectura a demanda");
}

void loop() {
  server.handleClient();
}
