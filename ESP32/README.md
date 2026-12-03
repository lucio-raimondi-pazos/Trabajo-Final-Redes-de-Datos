# ESP32 — servidor HTTP + DHT11 + HC-SR04

Firmware de la variante A: el nodo es el servidor; la PC (o el dashboard) hace `GET /datos`.

## Hardware

| Señal DHT11 | ESP32 |
|-------------|-------|
| VCC         | 3V3   |
| GND         | GND   |
| DATA        | GPIO4 |

Si el módulo no trae resistencia de pull-up, poner ~10 kΩ entre DATA y 3V3.

| Señal HC-SR04 | ESP32 |
|---------------|-------|
| VCC           | 5V (VIN, con el ESP alimentado por USB) |
| GND           | GND   |
| TRIG          | GPIO5 |
| ECHO          | GPIO18, a través de un divisor |

El pin ECHO entrega **5 V**. Los GPIO del ESP32 no lo toleran: poner 1 kΩ entre ECHO y GPIO18, y 2 kΩ entre GPIO18 y GND (el nodo del divisor va al GPIO). TRIG puede ir directo: el ESP lo maneja a 3,3 V y el HC-SR04 lo acepta como alto.

## Configuración

Editar [`include/config.h`](include/config.h):

- `WIFI_SSID` / `WIFI_PASSWORD` — red del laboratorio
- `DHT_PIN` — por defecto `4`
- `TRIG_PIN` / `ECHO_PIN` — por defecto `5` y `18`
- `USE_STATIC_IP` — poner en `1` y ajustar `STATIC_IP` / gateway / máscara cuando la cátedra asigne el plan de direcciones

## Build y flasheo

Requiere [PlatformIO](https://platformio.org/).

```bash
cd ESP32
pio run                 # compilar
pio run -t upload       # firmware
pio run -t uploadfs     # WebApp/ → LittleFS
pio device monitor      # Serial 115200 — muestra la IP
```

`platformio.ini` usa `data_dir = ../WebApp`: el contenido de `WebApp/` se sube al sistema de archivos del ESP.

## API

### `GET /datos`

Lee ambos sensores en ese momento, guarda la última lectura válida de cada uno en RAM y responde:

```json
{"temperatura": 24.5, "humedad": 55.0, "distancia": 42.3}
```

`distancia` está en centímetros. Se publica cualquier eco de hasta 400 cm, también por debajo de los 2 cm nominales del módulo. Por encima de eso, o si no hay eco, el campo va en `null`. Si un sensor falla, la respuesta sigue siendo HTTP 200. Si fallan los dos → HTTP 503 con los tres campos en `null`.

### `GET /`

Sirve el monitor [`WebApp/esp32-monitor.html`](../WebApp/esp32-monitor.html). También está en `/esp32-monitor.html`.

CORS está habilitado en `/datos` por si abrís el HTML fuera del ESP.

Cada pedido deja una línea en el serie (115200):

```text
HTTP 10.2.217.20:54321 GET /datos HTTP/1.1 -> 200 OK, 87 ms, 48 B
```

## Prueba rápida

```bash
curl http://<IP>/datos
```
