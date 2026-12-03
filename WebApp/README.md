# WebApp — dashboard del nodo

Código del front que **sirve el ESP32** vía LittleFS (`data_dir = ../WebApp` en PlatformIO).

## Archivos

| Archivo | Rol |
|---------|-----|
| `esp32-monitor.html` | Monitor de temperatura, humedad, distancia y tiempo de cada `GET /datos`. El ESP lo sirve en `/` |

Tras cambiar el HTML:

```bash
cd ../ESP32
pio run -t uploadfs
```

## Uso

- Abrí `http://<IP_DEL_ESP>/`
- **Mock** — alterna datos de demostración
- **Actualizar** — una consulta espontánea a `GET /datos`. El cuarto panel anota cuántos milisegundos tardó
- **Auto** + N ms — consulta periódica cada N milisegundos, desde 50 ms (Detener para cortar)
- **HALT** — si el TCP no se establece (nodo apagado) el cartel dice capa 4. Si la conexión está hecha y `GET /datos` no responde en 4 s, dice capa 7. En los dos casos deja de consultar y conserva la última muestra
