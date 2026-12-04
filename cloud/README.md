# ThingsBoard Cloud

Crear el dispositivo `EBAIS-01` en **Entities → Devices**. Usar el token y el broker regional de *Check connectivity* en la configuración privada descrita en [la guía de laboratorio](../LABORATORIO.md). El token de dispositivo no es la contraseña de la cuenta.

Para generar el panel desde la raíz: `jq -n -f cloud/dashboard.jq > /tmp/ebais-dashboard.json`. En **Dashboards → Import dashboard** seleccionar el JSON generado. El alias `Nodo EBAIS` selecciona `EBAIS-01`; si cambia el nombre, editar el alias. El panel tiene doce widgets. **Modo** muestra `AUTO` o `MANUAL` según lo publicado por el nodo. **Puerta** muestra Abierto/Cerrado según `puerta`; **Transporte** muestra Inclinado si `inclinaciones` aumenta entre muestras, y Estable si no aumenta. Configurar como RPC de dos vías el interruptor (`getRele`, `setRele` booleano), la perilla (`setUmbral`, número entre 3 y 40) y el botón (`silenciarAlarma`, `{}`). La respuesta del interruptor refleja GPIO25, no la orden. El valor confirmado del umbral se muestra en su serie. Añadir referencias a 2 y 8 °C en la curva de temperatura.

## Alarmas de ThingsBoard

En **Alarmas del nodo**, una alarma activa indica que se cumplió su condición. Una alarma cerrada (*Cleared*) queda en el historial aunque la causa ya no esté presente.

| Alarma | Gravedad | Por qué se activa | Cuándo se cierra |
| --- | --- | --- | --- |
| Excursión alta | Crítica | La temperatura válida supera el `umbral` configurado durante 30 s seguidos. Por ejemplo, a 26 °C con el umbral en 8 °C, es esperable aunque el sensor funcione bien. | Una lectura válida vuelve al umbral o queda por debajo. |
| Excursión baja | Crítica | La temperatura válida permanece por debajo de 2 °C durante 30 s seguidos. | Una lectura válida alcanza o supera 2 °C. |
| Puerta abierta | Advertencia | El fotodiodo detecta luz suficiente para interpretar que la puerta está abierta durante al menos 10 s (`t_puerta_s >= 10`). Una linterna también puede provocarla. | `t_puerta_s < 10`; al detectar el cierre, el contador vuelve a cero. |
| Falla del actuador | Mayor | La orden al relé (`rele`) y el retorno de tensión (`rele_fb`, GPIO25) no coinciden durante 3 s. Puede faltar alimentación o fallar el cableado de retorno; no se mide el giro del ventilador. | La orden y el retorno vuelven a coincidir. |
| DHT22 sin lectura | Mayor | La ESP32 no obtiene una lectura válida del DHT22 (`dht_ok == 0`), por ejemplo, si se desconecta el cable de datos. | Llega una lectura válida (`dht_ok == 1`). |
| Volcamiento | Advertencia | El campo calculado `tilt_delta` es positivo: el contador `inclinaciones` aumentó entre muestras. Indica un movimiento detectado, no un ángulo sostenido. | `tilt_delta == 0`. Si el campo no tiene valor, no se puede confirmar la alarma solo con la tarjeta **Transporte**. |
| Nodo sin datos | Mayor | ThingsBoard detecta 60 s de inactividad. Puede deberse a falta de alimentación, Wi-Fi o conexión MQTT; no implica que el DHT22 esté averiado. | ThingsBoard vuelve a detectar actividad del nodo. |

Las dos **excursiones son de temperatura, no de humedad**. Ambas requieren `dht_ok == 1`; una lectura inválida tiene su propia alarma. Para recibir notificaciones de excursión, configurar en **Notification center** un destinatario y una regla de creación de alarma crítica.

### Qué hace sonar el buzzer

La ESP32 controla el buzzer localmente, incluso sin Wi-Fi. Lo activa por temperatura fuera de rango (sin esperar los 30 s de la nube), DHT22 inválido, puerta abierta durante 10 s, discrepancia del relé durante 3 s o inclinación sostenida. **Nodo sin datos** es un aviso de la nube, no una causa de sonido local.

Para **inclinación sostenida**, el SW-520D debe mantener el contacto cerrado durante 5 s consecutivos. Entonces el buzzer suena de forma continua, no cada 5 s. La causa se despeja tras 300 ms de contacto abierto estable. La tarjeta **Transporte** puede indicar *Estable* mientras el contacto sigue cerrado: compara el contador entre muestras, no la posición del sensor. **Silenciar** apaga el sonido sin borrar la causa; una causa nueva puede volver a activar el buzzer.

Verificar primero *Latest telemetry*: se esperan registros cada 2 s incluso con `dht_ok=0`, pero sin `temp` ni `hum` en ese caso. Luego provocar una excursión >30 s, verificar notificación y cierre, medir un RPC y ejecutar el ensayo de red de 30 s. La importación en una cuenta y los resultados de esta prueba requieren acceso real al tenant.

Referencia: [API MQTT de ThingsBoard Cloud](https://thingsboard.io/docs/paas/reference/mqtt-api/).