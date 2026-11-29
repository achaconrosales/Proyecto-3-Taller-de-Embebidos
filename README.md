# Monitor de cadena de frío de vacunas — ESP32 + DHT22 + FreeRTOS + ThingsBoard

**Para montar, compilar y probar:** [guía del firmware y validación de laboratorio](LABORATORIO.md). **Para configurar la nube:** [panel, RPC y alarmas](cloud/README.md). Este documento conserva el diseño académico; la guía identifica el reparto final de tareas y las pruebas efectivamente realizadas. Es un prototipo educativo, no un monitor certificado para uso clínico.

**III Proyecto: Sistemas Embebidos para aplicaciones Edge to Cloud** · Taller de Sistemas Embebidos · Instituto Tecnológico de Costa Rica · II Semestre 2026

Este proyecto es un nodo IoT que monitorea y controla la cadena de frío de las refrigeradoras y los termos de vacunas en EBAIS rurales, alineado con el **ODS 3 (meta 3.8)**. Una ESP32 con FreeRTOS mide temperatura, humedad, apertura de puerta y volcamiento, controla un actuador con retroalimentación de estado y se sincroniza con ThingsBoard por MQTT.

- **Variables físicas:** temperatura y humedad (DHT22, DATA en GPIO21), luz para detectar la puerta abierta (fotosensor TO-18) e inclinación (SW-520D).
- **Actuador con retroalimentación:** un relé enciende un ventilador de 5 V, que representa el compresor; un divisor resistivo confirma que la carga recibió voltaje.
- **Alarma local:** buzzer y LEDs que funcionan aunque no haya red; un botón la silencia.
- **Nube:** telemetría JSON por MQTT, RPC para cambiar el umbral y forzar la ventilación, alarmas en el motor de reglas y un panel de control.

---

## Contenido

1. [Problema nacional y alineación con el ODS](#1-problema-nacional-y-alineación-con-el-ods)
2. [Hardware (capa Edge)](#2-hardware-capa-edge)
3. [Requerimientos y trazabilidad](#3-requerimientos-y-trazabilidad)
4. [Casos de uso y ConOps](#4-casos-de-uso-y-conops)
5. [Modelado estructural (SysML)](#5-modelado-estructural-sysml)
6. [Arquitectura FreeRTOS](#6-arquitectura-freertos)
7. [Tolerancia a fallos de red](#7-tolerancia-a-fallos-de-red)
8. [ThingsBoard (capa Cloud)](#8-thingsboard-capa-cloud)
9. [Fuentes](#fuentes)

---

## 1. Problema nacional y alineación con el ODS

**ODS 3, Salud y bienestar – meta 3.8:** lograr la cobertura sanitaria universal, incluido el acceso a vacunas seguras y eficaces. Una vacuna que pasa tiempo fuera de 2–8 °C pierde eficacia sin que se note a simple vista, así que mantener la cadena de frío es una condición directa para cumplir esa meta.

**Contexto costarricense:** en octubre de 2021 la CCSS investigó la pérdida de 996 dosis de Pfizer en el Hospital Max Peralta (Cartago). Los viales superaron el tiempo máximo permitido en refrigeración a 2–8 °C, y la institución no precisó si la causa fue la falta de pacientes o un error de conservación. El caso muestra que hace falta un registro continuo, con hora, de la temperatura y del tiempo de exposición, y no solo lecturas manuales.

**Población y región objetivo:** EBAIS y puestos de visita periódica en zonas rurales con conectividad intermitente, que guardan vacunas en refrigeradoras domésticas o de uso médico y las transportan en termos.

**Cómo lo mitiga el sistema:**

- La telemetría en tiempo real deja un historial auditable de la temperatura y de la puerta.
- La alarma remota avisa al supervisor regional, y la alarma local avisa al personal aunque la red esté caída.
- El control local reacciona antes de que una excursión de temperatura dañe los biológicos.
- El respaldo durante las desconexiones evita huecos en el registro, justamente la condición típica de una zona rural.

---

## 2. Hardware (capa Edge)

### Diagrama de cableado para protoboard

**Vista de Wokwi:** [abrir la imagen completa](wokwi/completo/montaje.png) o [abrir el diagrama editable](wokwi/completo/diagram.json). Para recuperar el montaje en el navegador, abrir un [proyecto ESP32 nuevo](https://wokwi.com/projects/new/esp32) y reemplazar el contenido de su pestaña `diagram.json` por el del archivo editable. El ventilador y la etapa del transistor se representan mediante bornes rotulados.

Cablear **con el USB desconectado**. Los números son GPIO, no posiciones en la hilera. El USB alimenta la placa: **3V3** para sensores, **5V** para bobina, ventilador y buzzer; todos los GND son comunes. Antes de conectar las cargas, verificar en el esquema de la placa que el pin entrega 5 V desde USB y que el puerto, cable y camino de alimentación admiten la corriente total. El ventilador (160 mA nominales) y la bobina (unos 72 mA) ya suman 232 mA, sin ESP32, buzzer ni pico de arranque. Medir 5 V en vacío no demuestra capacidad de corriente. Si no se conoce el límite, no alimentar las cargas desde la placa.

**1. Sensores y pulsadores** (el punto `o` indica una unión eléctrica):

```text
ESP32 / alimentación                       Componente

3V3 -------------------------------------- DHT22 pin 1: VCC
3V3 ----[4,7 kΩ]----o--------------------- DHT22 pin 2: DATA
GPIO21 -------------'                      DHT22 pin 3: sin conectar
GND -------------------------------------- DHT22 pin 4: GND

3V3 ---- K (cátodo) [fotodiodo] A (ánodo) ----o---- GPIO34 (ADC)
                                             |
                                                                                     [100 kΩ]
                                             |
                                            GND

GPIO27 --------[SW-520D, dos terminales]----------- GND
GPIO32 --------[B1, normalmente abierto: silencio]- GND
GPIO33 --------[B2, normalmente abierto: modo]----- GND
```

El orden del **DHT22 suelto** es de izquierda a derecha con la rejilla hacia ti y las patas hacia abajo. Si es un módulo de tres pines, seguir sus etiquetas `+`, `DATA/OUT`, `−`; no duplicar el pull-up si ya está instalado. El **LED blanco** rotulado **Fotodiodo TO-18** representa las dos patas del fotodiodo: cátodo (`C` en Wokwi, `K` en el esquema) a 3V3; ánodo (`A`) a GPIO34 y a un extremo de la resistencia de 100 kΩ. El otro extremo va a GND. Es solo un símbolo de cableado: no simula la respuesta a la luz ni sustituye al fotodiodo real. Confirmar la polaridad del componente real: TO-18 identifica el encapsulado, no el patillaje. El SW-520D y los botones usan los pull-ups internos del firmware.

**2. Relé, ventilador y confirmación de tensión:**

```text
5V de la placa ---- VCC del módulo
GND --------------- GND del módulo
GPIO26 ------------ IN del módulo (activo en bajo; compatible con 3,3 V)

5V de la placa ---- COM     NO ----o---- rojo (+) del ventilador
                            NC     |     negro (-) del ventilador ---- GND
                         sin usar  |
                                   '----[10 kΩ]----o----[15 kΩ]---- GND
                                                   |
                                                 GPIO25
```

Este montaje requiere un **módulo** con etapa de control incorporada. Su entrada IN debe ser activa en bajo, admitir lógica de 3,3 V y no aplicar 5 V al GPIO. El Songle suelto no tiene IN: no conectar su bobina a GPIO26. Probar primero sin ventilador: el punto medio del divisor, aún separado de GPIO25, debe medir unos 0 V apagado y 3,0 V activado. El retorno mide tensión, no giro.

**3. Buzzer y LEDs:**

```text
5V de la placa --o---- (+) buzzer activo (−) ----o---- colector NPN
                 |                               |
                 '---- K [diodo 1N4148] A --------'
GPIO13 ----[1 kΩ]---- base NPN
GND ----------------- emisor NPN

GPIO4  ----[330 Ω]---- ánodo LED rojo     cátodo ---- GND
GPIO16 ----[330 Ω]---- ánodo LED verde    cátodo ---- GND
GPIO17 ----[330 Ω]---- ánodo LED amarillo cátodo ---- GND
```

La **banda del diodo (K, cátodo) va al +5 V**; el ánodo va al colector. Identificar base, colector y emisor con la hoja de datos del transistor concreto. Cada LED lleva su propia resistencia.

| Componente | Función en el sistema | Interfaz | Pin ESP32 |
| --- | --- | --- | --- |
| ESP32 (ESP32-D0WD, doble núcleo LX6, Wi-Fi) | Controlador, FreeRTOS, cliente MQTT | — | — |
| DHT22 / AM2302 (3,3 V) | Temperatura (variable crítica) y humedad | Digital de un hilo, captura RMT | DATA 21; GPIO22 libre |
| Fotosensor TO-18 | Luz dentro del compartimento = puerta abierta y su duración | ADC1_CH6 | 34 |
| SW-520D | Volcamiento o movimiento del termo o la refrigeradora | GPIO con interrupción, pull-up interno | 27 |
| Módulo de relé de 5 V con IN compatible con 3,3 V | Enciende el ventilador (compresor simulado) | GPIO salida, activo bajo | 26 |
| Divisor 10 kΩ / 15 kΩ desde el + del ventilador | Retroalimentación: confirma que la carga recibió voltaje | GPIO entrada | 25 |
| Ventilador 5 V | Actuador físico | Contacto NO del relé | — |
| Buzzer activo TMB12A05 (5 V) + NPN (base con 1 kΩ) + diodo 1N4148 en antiparalelo | Alarma local sonora | GPIO salida | 13 |
| LED rojo | Alarma local visual | GPIO salida | 4 |
| LED verde | Estado de red (fijo = MQTT conectado, parpadeo = reconectando) | GPIO salida | 16 |
| LED amarillo | Latido de la Tarea A (cambia en cada muestra) | GPIO salida | 17 |
| Botón B1 | Silenciar o reconocer la alarma local | GPIO, pull-up interno | 32 |
| Botón B2 | Alternar el modo del ventilador AUTO/MANUAL | GPIO, pull-up interno | 33 |

**Notas eléctricas:**

- El fotosensor va en el ADC1 (GPIO32–39), porque el ADC2 no se puede usar mientras el Wi-Fi está activo.
- **Fotosensor:** si es fototransistor, colector a 3V3 y emisor a GPIO34, con 10–47 kΩ a GND. Si es fotodiodo, cátodo a 3V3 y ánodo a GPIO34, con 100 kΩ–1 MΩ a GND.
- **DHT22:** alimentar a 3V3, GND común y pull-up de 4,7–10 kΩ de DATA a 3V3 si el módulo no lo incorpora. En el sensor suelto visto desde la rejilla: VCC, DATA, NC, GND. En un módulo respetar la serigrafía. No alimentar DATA a 5 V.
- **Divisor de retroalimentación:** 5 V × 15/(10+15) = 3,0 V en GPIO25.
- **Relé:** GPIO26 controla IN; la etapa incorporada en el módulo alimenta la bobina.
- **Buzzer TMB12A05:** es magnético, así que el diodo 1N4148 protege al transistor del pico de voltaje de la bobina. La pata "+" va a 5 V.
- Se evitan los pines de arranque (0, 2, 5, 12, 15) y el GPIO14, que emite PWM al arrancar.

**Materiales:** ESP32, DHT22 y su pull-up, fotodiodo TO-18 con 100 kΩ, SW-520D, módulo de relé de 5 V; ventilador de 5 V y divisor de 10 kΩ y 15 kΩ; buzzer activo con NPN, 1 kΩ y 1N4148; 3 LEDs con resistencias de 220–330 Ω y 2 pulsadores.

---

## 3. Requerimientos y trazabilidad

Cada requerimiento se traza a un objetivo específico (OE1–OE5) del instructivo o a la tarea de FreeRTOS que lo implementa. Los valores numéricos son metas de diseño que se confirman en el laboratorio.

| ID | Requerimiento | Tipo | Traza |
| --- | --- | --- | --- |
| RF-01 | Ejecutar A cada 500 ms; adquirir temperatura y humedad con un intervalo mínimo de 2 s y señalar lectura inválida | Funcional | OE2, Tarea A |
| RF-02 | Detectar la puerta abierta (con histéresis) y acumular su duración en segundos | Funcional | OE1 |
| RF-03 | Contar eventos de volcamiento, con antirrebote | Funcional | OE1 |
| RF-04 | Publicar telemetría JSON por MQTT cada 2 s | Funcional | OE3 |
| RF-05 | Atender los RPC setRele, getRele, setUmbral y silenciarAlarma | Funcional | OE4 |
| RF-06 | Generar alarmas en el motor de reglas de ThingsBoard y notificar | Funcional | OE4 |
| RF-07 | Controlar el ventilador con un termostato de histéresis (modo AUTO) | Funcional | OE2, Tarea B |
| RF-08 | Confirmar el estado real del actuador y generar una alarma si no coincide con la orden | Funcional | Requisito de hardware |
| RF-09 | Activar la alarma local (buzzer + LED) sin depender de la red | Funcional | OE1 |
| RF-10 | Guardar la telemetría durante una desconexión y reenviarla con su marca de tiempo | Funcional | Tolerancia a fallos, Tarea E |
| RNF-01 | Periodo de la Tarea A de 500 ms con jitter menor a 1 ms, incluso con carga de red | No funcional | OE5 |
| RNF-02 | Responder a un RPC en menos de 1 s, con el estado real del actuador | No funcional | OE4 |
| RNF-03 | Reconectarse al AP y al broker sin reset, en menos de 15 s desde que vuelve la red | No funcional | OE5 |
| RNF-04 | Ningún bucle de espera indefinido; la Tarea A nunca se bloquea por la red | No funcional | Tolerancia a fallos |
| RNF-05 | Búfer de respaldo de al menos 10 min (300 registros a 2 s) | No funcional | OE5 |
| RNF-06 | Al menos 20 % de pila libre en cada tarea | No funcional | OE2 |
| RNF-07 | Estimar el consumo energético del nodo | No funcional | OE5 |

---

## 4. Casos de uso y ConOps

**Actores:** personal del EBAIS (local), supervisor regional de vacunas (remoto, en ThingsBoard) y red Wi-Fi / broker (sistema externo).

| Caso de uso | Actor | Resultado |
| --- | --- | --- |
| CU-1 Monitorear la cadena de frío | Supervisor | Ve temperatura, humedad, puerta y volcamientos en tiempo real y en el historial |
| CU-2 Recibir una alarma de excursión | Supervisor, personal | Alarma en el panel y notificación; buzzer y LED rojo en el sitio |
| CU-3 Silenciar la alarma local | Personal | B1 apaga el buzzer; la alarma en la nube sigue activa hasta que se resuelva |
| CU-4 Ajustar el umbral a distancia | Supervisor | RPC setUmbral; el nodo responde con el valor aplicado |
| CU-5 Forzar la ventilación a distancia | Supervisor | RPC setRele; el nodo responde con el estado medido del ventilador |
| CU-6 Operar sin red | Sistema | Sigue midiendo y alarmando localmente; al volver la red, reenvía el historial |

**ConOps – flujo de los datos de extremo a extremo:**

```mermaid
sequenceDiagram
    autonumber
    participant S as Sensores
    participant A as Tarea A
    participant B as Tarea B
    participant C as Tarea C
    participant E as Tarea E
    participant TB as ThingsBoard
    actor Sup as Supervisor

    loop Cada 500 ms
        A->>S: Lee luz y eventos; consulta DHT22 si han pasado al menos 2 s
        A->>A: Filtra, detecta puerta y excursión
        A-->>B: Excursión detectada (si aplica)
    end
    B->>B: Termostato: relé, retroalimentación, buzzer y LED
    A->>C: Registro en qTelemetria (cada 2 s)
    alt MQTT conectado
        C->>TB: Publica JSON en v1/devices/me/telemetry
        TB->>TB: Guarda, muestra en el panel, evalúa reglas de alarma
        TB-->>Sup: Alarma y notificación
    else Sin red
        C->>E: Registro en qRespaldo
        E->>E: Guarda en el búfer circular
        E->>TB: Al reconectar, reenvía en lotes con su ts original
    end
    Sup->>TB: Widget RPC (setRele / setUmbral)
    TB->>C: v1/devices/me/rpc/request/{id}
    C->>B: Comando en qComandos
    B->>B: Ejecuta y lee la retroalimentación
    B->>TB: v1/devices/me/rpc/response/{id} con el estado real
```

1. Cada 500 ms la Tarea A lee el fotosensor y los eventos del SW-520D; si han pasado al menos 2 s, lee el DHT22. Verifica checksum y rango, y calcula el estado de la puerta.
2. La Tarea A evalúa los umbrales y, si hay excursión, avisa a la Tarea B. Cada 2 s pone un registro de telemetría en la cola.
3. La Tarea B aplica el termostato: enciende o apaga el relé, lee la retroalimentación y maneja el buzzer y el LED rojo.
4. La Tarea C toma el registro de la cola, lo convierte a JSON y lo publica en `v1/devices/me/telemetry`.
5. ThingsBoard guarda los datos y los muestra en el panel; si se cruza un límite, el motor de reglas genera la alarma y la notificación.
6. El supervisor envía un RPC desde un widget. Llega a la ESP32 por `v1/devices/me/rpc/request/+`, pasa a la cola de comandos y la Tarea B lo ejecuta.
7. La Tarea B responde por `v1/devices/me/rpc/response/{id}` con el estado real medido por la retroalimentación.
8. Si cae la red, la Tarea C entrega los registros a la Tarea E, que los guarda; al reconectar, E los reenvía en lote con su `ts` original.

---

## 5. Modelado estructural (SysML)

### BDD – descomposición del sistema

Las flechas representan relaciones de composición (el bloque superior está formado por los inferiores).

```mermaid
flowchart TD
    SYS["Sistema de monitoreo<br/>de cadena de frío"]
    SYS --> EDGE["Nodo Edge"]
    SYS --> RED["Red<br/>Router / AP Wi-Fi"]
    SYS --> CLOUD["Plataforma Cloud<br/>ThingsBoard"]

    EDGE --> CTRL["Controlador<br/>ESP32-D0WD"]
    EDGE --> SENS["Sensado<br/>DHT22, fotosensor TO-18, SW-520D"]
    EDGE --> ACT["Actuación<br/>Relé 5 V, ventilador 5 V,<br/>divisor de retroalimentación"]
    EDGE --> UI["Interfaz local<br/>Buzzer, LEDs, botones B1 y B2"]
    EDGE --> PWR["Alimentación<br/>USB 5 V, regulador 3,3 V"]
    EDGE --> FW["Firmware (bloque lógico)<br/>Tareas A–E, colas, mutex,<br/>event groups"]

    CLOUD --> DEV["Dispositivo y perfil<br/>Reglas de alarma"]
    CLOUD --> RC["Cadena de reglas<br/>Notificación"]
    CLOUD --> DASH["Panel de control<br/>Widgets y RPC"]
```

### IBD – conexiones e interfaces del nodo

Todo el nodo converge en la ESP32, y la nube solo se alcanza por Wi-Fi y MQTT.

```mermaid
flowchart LR
    subgraph EDGE["Nodo Edge"]
        direction LR
        ESP["ESP32-D0WD<br/>FreeRTOS<br/>Núcleo 0: Wi-Fi, C, E<br/>Núcleo 1: A, B, D"]
        DHT["DHT22<br/>Temperatura y humedad"] <-->|"DATA GPIO21"| ESP
        FOTO["Fotosensor TO-18<br/>Luz: puerta abierta"] -->|"ADC1 GPIO34"| ESP
        TILT["SW-520D<br/>Volcamiento"] -->|"GPIO27 IRQ"| ESP
        BTN["Botones B1 y B2<br/>Silenciar, modo"] -->|"GPIO32/33"| ESP
        ESP -->|"GPIO26 a IN"| RELE["Módulo de relé 5 V<br/>Contacto NO"]
        RELE --> FAN["Ventilador 5 V<br/>Compresor simulado"]
        FAN --> DIV["Divisor 10k/15k<br/>Retroalimentación"]
        DIV -->|"GPIO25"| ESP
        ESP -->|"GPIO 13, 4, 16, 17"| ALR["Buzzer y LEDs<br/>Alarma y estado local"]
    end
    ESP <-->|"Wi-Fi"| AP["Router Wi-Fi<br/>Access Point"]
    AP <-->|"MQTT"| TB["ThingsBoard<br/>Broker, reglas, panel"]

    style ESP stroke-width:3px
```

Los sensores entran a la ESP32 por DATA con captura RMT, ADC1 y GPIO con interrupción. El relé enciende el ventilador, y el divisor devuelve a GPIO25 el nivel de tensión de la carga; no mide el giro del ventilador.

---

## 6. Arquitectura FreeRTOS

Las tareas críticas (A y B) van fijadas al núcleo 1, y las de red (C y E) al núcleo 0, junto a la pila Wi-Fi y lwIP. Así la Tarea A ni siquiera comparte CPU con las ráfagas de red, y se comunica con C solo a través de una cola, sin bloquearse.

```mermaid
flowchart LR
    subgraph N1["Núcleo 1 (APP)"]
        A["Tarea A · prio 10<br/>Muestreo cada 500 ms"]
        B["Tarea B · prio 8<br/>Control, RPC, alarma"]
        D["Tarea D · prio 3<br/>Supervisor, watchdog"]
    end

    subgraph OBJ["Objetos FreeRTOS"]
        QT[["qTelemetria<br/>Cola, 20 registros"]]
        QC[["qComandos<br/>Cola, 10 comandos"]]
    end

    subgraph N0["Núcleo 0 (PRO, con Wi-Fi)"]
        C["Tarea C · prio 5<br/>MQTT y reconexión"]
        MM{{"mtxMqtt<br/>Mutex del cliente MQTT"}}
        E["Tarea E · prio 4<br/>Respaldo sin red"]
    end

    CFG{{"mtxConfig<br/>Umbrales e histéresis"}}
    ISR1(["ISR SW-520D"])
    ISR2(["ISR botones"])

    ISR1 -->|"sTilt"| A
    ISR2 --> QC
    A --> QT --> C
    C -->|"RPC"| QC --> B
    C -->|"qRespaldo (sin red)"| E
    C -.- MM
    E -.- MM
    A -.-|"lee"| CFG
    B -.-|"escribe"| CFG
    C -.-|"escribe"| CFG

    style A stroke-width:3px
```

Los rectángulos dobles son colas, los hexágonos son mutex y los óvalos son rutinas de interrupción. La Tarea A va resaltada porque es la única con periodo estricto.

**Tareas** (las pilas y los tiempos son estimaciones de diseño que se confirman en el laboratorio):

| Tarea | Prioridad | Núcleo | Activación | Pila (bytes) | Tiempo estimado | Función |
| --- | --- | --- | --- | --- | --- | --- |
| A – Muestreo | 10 | 1 | `vTaskDelayUntil` cada 500 ms | 4096 | Inicio DHT22 de 1,2 ms y espera acotada de captura RMT de hasta 20 ms cuando corresponde | Lee sensores, filtra y envía a la cola |
| B – Control | 8 | 1 | Llega algo a `qComandos`, o cada 100 ms | 3072 | < 1 ms | Termostato con histéresis, relé y retroalimentación, alarma local, respuesta RPC |
| C – Comunicaciones | 5 | 0 | Llega algo a `qTelemetria` (espera máxima 100 ms) | 6144 | 2–5 ms por publicación | JSON, publicación MQTT, eventos de reconexión, RPC hacia `qComandos` |
| E – Respaldo | 4 | 0 | Cada 1 s, o al activarse `MQTT_OK` | 4096 | Según el lote | Búfer circular de 300 registros, reenvío en lotes con `ts` |
| D – Supervisor | 3 | 1 | Cada 1 s | 2048 | < 1 ms | Revisa latidos y pilas, mide el heap, reporta la salud del sistema |

Las tareas del sistema de Wi-Fi y lwIP corren en el núcleo 0 con prioridad alta, y la tarea de esp-mqtt usa prioridad 5 por defecto. Por eso las tareas de red del grupo también van en ese núcleo.

**Objetos de sincronización:**

| Objeto | Tipo | Quién escribe → quién lee | Contenido |
| --- | --- | --- | --- |
| `qTelemetria` | Cola, 20 | A → C | `telemetria_t`: ts, temp, hum, luz, puerta, t_puerta_s, inclinaciones, rele, rele_fb, alarma, jitter |
| `qComandos` | Cola, 10 | Callback MQTT (RPC) e ISR de botones → B | `cmd_t`: tipo, valor, id del RPC |
| `qRespaldo` | Cola, 20 | C → E | `telemetria_t` sin publicar |
| `mtxMqtt` | Mutex | C y E | Acceso exclusivo al cliente MQTT, para no mezclar publicaciones en vivo con las del búfer |
| `mtxConfig` | Mutex | B y C escriben, A lee | Umbral alto y bajo, histéresis, tiempo máximo de puerta, modo |
| `sTilt` | Semáforo contador | ISR del SW-520D → A | Un evento de volcamiento por cada señal |
| `egRed` | Event group | Eventos de Wi-Fi/MQTT → C y E | `WIFI_OK`, `MQTT_OK` |
| `egSalud` | Event group | A, B, C, E → D | Un bit de latido por tarea |

**Por qué mutex y no semáforo binario:** si C (prioridad 5) tiene tomado `mtxConfig` y A (10) lo pide, A queda esperando. Con un semáforo binario, cualquier tarea de prioridad intermedia podría desplazar a C y alargar esa espera: eso es la inversión de prioridad. El mutex de FreeRTOS le presta a C la prioridad de A mientras lo tiene, así que C termina rápido y lo libera. Además, las secciones críticas solo copian la estructura, de modo que la espera máxima es de microsegundos.

---

## 7. Tolerancia a fallos de red

La red se maneja solo con eventos y temporizadores. Ninguna tarea espera en un bucle a que vuelva la conexión.

- **Wi-Fi:** el manejador del evento `WIFI_EVENT_STA_DISCONNECTED` borra el bit `WIFI_OK` del event group y arma un `esp_timer` de un solo disparo que llama a `esp_wifi_connect()`. Los reintentos esperan cada vez más: 1, 2, 4 y como máximo 8 s. `IP_EVENT_STA_GOT_IP` vuelve a poner el bit y reinicia la espera.
- **MQTT:** el cliente `esp-mqtt` se reconecta solo (`reconnect_timeout_ms`). Sus eventos `MQTT_EVENT_CONNECTED` y `MQTT_EVENT_DISCONNECTED` actualizan el bit `MQTT_OK`. Al reconectar, vuelve a suscribirse a los RPC y pide los atributos compartidos (umbrales) para sincronizar la configuración.
- **Tarea A:** envía a la cola con `xQueueSend(..., 0)`. Si la cola está llena, descarta el registro más viejo y aumenta un contador de pérdidas; nunca se bloquea.
- **Tarea C:** espera en la cola con un tiempo límite de 100 ms. Si `MQTT_OK` está apagado, le pasa el registro a la Tarea E en vez de publicarlo.
- **Tarea E:** guarda los registros en un búfer circular en RAM de 300 registros (unos 12 KB). Cuando vuelve `MQTT_OK`, los publica en lotes de 20 con el formato `[{"ts":..., "values":{...}}]`, así ThingsBoard los ubica en su hora real y la gráfica no queda con hueco.
- **Hora:** SNTP sincroniza el reloj al conectar. Sin red, el reloj interno sigue avanzando, así que las marcas de tiempo del búfer siguen siendo válidas.
- **Alarma local:** la Tarea B la maneja sin consultar la red, así que el personal recibe el aviso aunque ThingsBoard no esté disponible.
- **Watchdog:** las tareas A, B y C están suscritas al watchdog de tareas de ESP-IDF; si una se cuelga, el sistema se reinicia solo en vez de quedarse congelado.

---

## 8. ThingsBoard (capa Cloud)

El dispositivo se conecta por MQTT con su token de acceso, publica telemetría cada 2 s y recibe RPC desde el panel.

**Telemetría (JSON):**

| Clave | Unidad | Origen |
| --- | --- | --- |
| `temp` | °C | DHT22, media móvil de hasta 3 lecturas válidas |
| `hum` | % HR | DHT22 |
| `dht_ok` | 0–1 | Si vale 0, se omiten `temp` y `hum`, se alarma y se apaga el relé en AUTO |
| `luz` | cuentas ADC | Fotosensor |
| `puerta` / `t_puerta_s` | 0–1 / s | Tarea A, con histéresis |
| `inclinaciones` | eventos | SW-520D |
| `rele` / `rele_fb` | 0–1 | Orden de la Tarea B / retroalimentación medida |
| `modo` | AUTO / MANUAL | Tarea B |
| `alarma_local` | 0–1 | Tarea B |
| `rssi` | dBm | Wi-Fi |
| `jitter_a_us`, `exec_a_us` | µs | Métricas de la Tarea A |
| `buf_pendientes`, `perdidos` | registros | Tarea E / cola |
| `heap_min`, `stack_min_*` | bytes | Supervisor (Tarea D) |

**RPC (widgets de control):**

| Método | Parámetro | Widget | Respuesta |
| --- | --- | --- | --- |
| `setRele` | true / false | Interruptor de dos vías | Estado medido por `rele_fb` |
| `getRele` | — | El mismo interruptor (al cargar) | Estado medido |
| `setUmbral` | °C | Perilla | Umbral aplicado |
| `silenciarAlarma` | — | Botón | Confirmación |

**Alarmas y reglas:** se definen en las reglas de alarma del perfil del dispositivo. Además, la cadena de reglas tiene un nodo que envía una notificación (correo o Telegram) cuando se crea una alarma crítica.

| Alarma | Condición | Severidad |
| --- | --- | --- |
| Excursión alta | `temp` > umbral durante 30 s | Crítica |
| Excursión baja (congelamiento) | `temp` < 2 °C durante 30 s | Crítica |
| Puerta abierta | `t_puerta_s` > 60 | Advertencia |
| Volcamiento | `inclinaciones` aumenta | Advertencia |
| Falla de actuador | `rele` ≠ `rele_fb` durante 3 s | Mayor |
| Nodo sin datos | Sin telemetría por 60 s (inactividad) | Mayor |

En el sistema real el umbral alto es 8 °C. Para la demostración se usa uno cercano a la temperatura ambiente (por ejemplo 30 °C), así la excursión se provoca calentando el sensor con la mano.

**Panel:** gráfica de temperatura con la banda de 2–8 °C sombreada, indicador de la temperatura actual, indicador de puerta, contador de volcamientos, LEDs de `rele` y `rele_fb`, interruptor RPC, perilla de umbral, tabla de alarmas y una gráfica de métricas del RTOS (jitter de la Tarea A, RSSI, registros en búfer).

---

## Fuentes

- Instructivo del III Proyecto – IoT RTOS ODS, II Semestre 2026 (documento del curso).
- [OMS – Seguimiento de la cobertura sanitaria universal: informe de monitoreo global 2017](https://www.who.int/es/publications/i/item/WHO-HIS-HGF-17.2)
- [Teletica – CCSS investiga pérdida de casi mil vacunas por mal manejo de temperatura (15 de octubre de 2021)](https://www.teletica.com/297195_ccss-investiga-perdida-de-casi-mil-vacunas-por-mal-manejo-de-temperatura)
