# Puesta en marcha y defensa E2

Usar PlatformIO Core y una ESP32 clásica de dos núcleos. Seguir el pinout del [diseño](README.md#2-hardware-capa-edge). Cablear sin alimentación, comprobar tensiones y polaridad del relé antes de conectar la carga. Usar una fuente de corriente suficiente para el ventilador, sin retroalimentar el USB. Este circuito conmuta únicamente 5 V, no equipos de red eléctrica. GPIO34 necesita polarización externa; su lectura no tiene significado en la placa desnuda.

```bash
pio run -e esp32dev
pio run -e esp32dev -t upload --upload-port /dev/ttyUSB0
pio device monitor -p /dev/ttyUSB0 -b 115200
```

Sin configuración el firmware opera localmente. Para la nube: crear el dispositivo, ejecutar `cp include/secrets.example.h include/secrets.h` y completar **localmente** SSID de 2,4 GHz, clave, token y broker regional indicado en *Check connectivity*. Recompilar y grabar. El archivo privado queda fuera de Git; tampoco distribuir el binario con credenciales. Se usa MQTT/TLS en 8883, con el token como usuario y validación del certificado después de SNTP. El relé es activo en bajo por defecto; ajustar `RELAY_ACTIVE_LOW` al módulo real. Comprobar el estado eléctrico durante reset.

En la placa de prueba falló el cargador auxiliar. **Solo para actualizar la aplicación si ya están grabadas las particiones de este proyecto**, funcionó el cargador ROM:

```bash
pio pkg exec -p tool-esptool -- esptool --chip esp32 --port /dev/ttyUSB0 --baud 115200 --no-stub write-flash --compress 0x10000 .pio/build/esp32dev/firmware.bin
```

## Arquitectura implementada

| Tarea | Núcleo / prioridad / pila (bytes) | Flujo efectivo |
|---|---|---|
| A, muestreo | 1 / 10 / 4096 | Cada 500 ms procesa luz, duración de puerta e inclinaciones. DHT22 solo a partir de 2 s del arranque y con mínimo de 2 s entre intentos. Cola de última muestra a B; registro a C cada 2 s, sin esperar espacio. |
| B, control | 1 / 8 / 4096 | Cola RPC o timeout de 50 ms; sondea B1/B2, aplica termostato y alarma. Tras conmutar espera 30 ms antes de leer GPIO25. Devuelve la respuesta por cola a C. |
| C, comunicaciones | 0 / 5 / 6144 | Reconexión Wi-Fi por plazos con retroceso hasta 8 s, eventos de red y cliente MQTT asíncrono. Entrega todos los registros a E y publica las respuestas RPC. |
| D, supervisor | 1 / 3 / 3072 | Cada segundo registra salud, heap y latidos; obtiene mínimos de pila. A, B y C alimentan el watchdog de 5 s. |
| E, historial | 0 / 4 / 6144 | Dueña exclusiva del historial de 300 registros. En línea y tras reconexión encola lotes de hasta 20 con QoS 1; retira del historial tras PUBACK. |

```mermaid
flowchart LR
  ISR[IRQ SW-520D] -->|Semáforo contador| A
  A -->|Cola última muestra| B
  A -->|Cola 20 registros| C -->|Cola respaldo 20| E
  E -->|Telemetría con ts| MQTT[Cliente MQTT]
  MQTT -->|Cola 10 comandos| B -->|Cola 10 respuestas| C --> MQTT
  B -->|Estado protegido por mutex| A
  A & B & C & E -->|Bits de actividad| D
```

Solo B escribe el estado del actuador y umbral; el mutex con herencia de prioridad protege la copia de estado y nunca encierra operaciones de red. esp-mqtt sincroniza internamente su API. AUTO enciende a 8 °C y apaga a 7 °C por defecto. Un fallo DHT22 reinicia el filtro y activa la alarma; MANUAL mantiene la orden explícita. B1 silencia el buzzer, no borra el LED ni la alarma Cloud. `setRele` entra en MANUAL; B2 permite volver a AUTO. El umbral RPC es volátil; el atributo compartido `umbral`, si existe, prevalece al reconectar.

La primera sincronización permite reconstruir las horas de muestras anteriores **del mismo arranque** desde el reloj monotónico. El búfer es RAM: reiniciar pierde el historial. En saturación se pierde lo más antiguo; QoS 1 admite duplicados tras un corte. `buf_pendientes` incluye el lote todavía no confirmado; con red normalmente se ve 1. Los mínimos de pila, RSSI y ocupación son diagnósticos al enviar el lote, no mediciones históricas de radio. `jitter_a_us` y `exec_a_us` son máximos de cuatro ciclos; el segundo mide adquisición/procesamiento hasta entregar la muestra, no tiempo puro de CPU.

## Evidencia y pruebas pendientes

**Ensayo con ThingsBoard Cloud, 27 de noviembre de 2026.** La ESP32-D0WD-V3 sin periféricos publicó telemetría por MQTT/TLS en `EBAIS-01`, visible en el [panel del proyecto](https://thingsboard.cloud/dashboards/6ae9a890-eaee-11f1-86e5-9755011de358). Se observó `dht_ok=0`, `rele=0`, `rele_fb=0`, sin temperatura inventada; se creó la alarma de DHT22 y se cerró la de inactividad al regresar la conexión. El perfil y el dispositivo tienen siete reglas en total. Las notificaciones predeterminadas de alarma están habilitadas por web para administradores, no por correo.

Con la radio sin ahorro de energía y respuesta MQTT directa desde C, 20/20 RPC `getRele` de dos vías devolvieron `false`: mínimo 341 ms, mediana 489,5 ms y máximo 2559 ms (19/20 bajo 1 s). Antes del ajuste solo 9/20 quedaron bajo 1 s. Se midió en el navegador, incluida la ida y vuelta por Internet; no es una medida aislada del firmware. `setUmbral(9)` y `setUmbral(8)` confirmaron el valor aplicado en 689 y 640 ms. El equipo quedó a 8 °C. **No se cumple todavía el máximo estricto de 1 s.** En el arranque con red también se observó un pico de jitter de 2 446 107 µs en la primera corrida; los valores bajos en régimen no certifican el arranque ni la reconexión. Falta el corte controlado del AP de 30 s sin reset y la validación física con sensores y carga. Una interrupción por regrabación no sustituye esa prueba.

**Ejecutado:** compilación PlatformIO para `esp32dev`, enlace del camino de red con credenciales ficticias y grabación verificada en ESP32-D0WD-V3. Sin circuito ni red, durante 34 s el supervisor indicó `dht=invalid relay=0 fb=0 alarm=1 heartbeat=f`; el respaldo subió de 8 a 25 sin pérdidas. La versión final volvió a arrancar con los mismos estados y alcanzó cuatro registros a los 8 s. Esto no es una prueba de reconexión ni de jitter bajo Wi-Fi.

```bash
g++ -std=c++17 -Wall -Wextra -Werror -Iinclude tests/control.cpp -o /tmp/control-test && /tmp/control-test
```

| Ensayo con montaje y cuenta Cloud | Evidencia y criterio de aceptación |
|---|---|
| Sensores y alarma local | Comparar DHT22 con referencia; abrir/cerrar puerta y accionar SW-520D. Desconectar DATA: `dht_ok=0`, sin temperatura inventada y ventilación AUTO apagada. Calibrar umbrales de luz con puerta abierta y cerrada. |
| Control y realimentación | Subir/bajar temperatura a ambos lados de la histéresis; silenciar con B1. Desconectar únicamente el positivo de alimentación de la carga antes del divisor para provocar discordancia ≥3 s. Confirmar con multímetro. |
| RPC y alarmas | Hacer al menos 20 RPC de dos vías, registrar tiempos desde el panel, verificar máximo <1 s y estado medido. Comprobar creación, notificación y cierre de alarma. Restaurar AUTO y 8 °C tras la demo. |
| Corte de red E2 | Con historial estable, apagar AP **30 s**, provocar un evento local y restablecerlo. Sin reset ni pausa en A; recuperación <15 s desde retorno del AP; ~15 registros recuperados a sus horas, sin pérdidas. Repetir con ráfaga RPC y verificar `max(jitter_a_us) < 1000`. |
| Memoria | Comparar mínimos `stack_min_A`…`stack_min_E` bajo TLS, reenvío y RPC contra las pilas de la tabla. Objetivo ≥20 % libre en cada tarea; observar `heap_min`. |
| Energía | Medir corriente media en la entrada de 5 V en muestreo, transmisión y ventilación. Sumar `5 × I_media(A) × duración(h)` por estado para estimar Wh; indicar si incluye el ventilador. |

Para E3 conservar trazas serie, historial exportado, distribución de latencias, corriente medida y condiciones de cada corrida. Las cifras objetivo no sustituyen resultados experimentales.