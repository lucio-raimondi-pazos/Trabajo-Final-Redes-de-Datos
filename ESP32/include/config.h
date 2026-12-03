#pragma once

// Credenciales de la LAN compartida (editar según el router del laboratorio)
#ifndef WIFI_SSID
#define WIFI_SSID "Juancito"
#endif

#ifndef WIFI_PASSWORD
#define WIFI_PASSWORD "9182736450"
#endif

// Pin de datos del DHT11
#ifndef DHT_PIN
#define DHT_PIN 4
#endif

// HC-SR04: TRIG es salida; ECHO es entrada (5 V → divisor resistivo antes del GPIO)
#ifndef TRIG_PIN
#define TRIG_PIN 5
#endif

#ifndef ECHO_PIN
#define ECHO_PIN 18
#endif

// IP estática (opcional). Dejar USE_STATIC_IP en 0 para DHCP.
#ifndef USE_STATIC_IP
#define USE_STATIC_IP 0
#endif

#if USE_STATIC_IP
#define STATIC_IP     10, 2, 217, 249
#define STATIC_GATEWAY 10, 2, 217, 1
#define STATIC_SUBNET  10, 2, 217, 0
#endif

#define HTTP_PORT 80    
