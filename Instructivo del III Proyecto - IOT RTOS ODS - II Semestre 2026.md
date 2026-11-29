Instituto Tecnológico de Costa Rica Escuela de Ingeniería Electrónica Taller de Sistemas Embebidos II Semestre 2026 Ing. Johan Carvajal-Godínez

Valor 20%

## III Proyecto:

## Sistemas Embebidos para aplicaciones EDGE to Cloud

## 1. Motivación y Contexto de Vanguardia

Los sistemas embebidos de tiempo real (RTOS) y las tecnologías de la Internet de las Cosas (IoT) representan la columna vertebral de la automatización industrial, las redes inteligentes (smart grids) y los sistemas biomédicos modernos. En el panorama tecnológico actual, el procesamiento local en el extremo (Edge Computing) debe convivir con la orquestación, análisis y visualización de datos en la nube (Cloud Computing).

Este proyecto reta a los estudiantes del Taller de Sistemas Embebidos a diseñar, sintetizar y validar una arquitectura embebida completa utilizando el sistema operativo de tiempo real FreeRTOS sobre la plataforma ESP32, integrada bidireccionalmente con la plataforma de orquestación de IoT industrial ThingsBoard.

Con el fin de asegurar la relevancia socio-tecnológica de los desarrollos, cada propuesta deberá alinearse directamente con al menos uno de los Objetivos de Desarrollo Sostenible (ODS) de la Organización de las Naciones Unidas (ONU), resolviendo un reto crítico de calidad de vida en el contexto costarricense (e.g., gestión eficiente del agua, monitoreo de redes eléctricas locales, telemedicina de bajo costo o agricultura de precisión).

## 2. Objetivos del Proyecto

## Objetivo General

Desarrollar una solución de ingeniería de rango completo (Edge-to-Cloud) para solventar una problemática nacional vinculada a los ODS, utilizando un microcontrolador ESP32 gobernado por

FreeRTOS y sincronizado con un panel de control avanzado en ThingsBoard.


## Objetivos Específicos

- 1. Identificar y justificar un problema de calidad de vida o eficiencia productiva en Costa Rica, vinculándolo técnicamente a una meta específica de los ODS.

- 2. Sintetizar la arquitectura de software multihilo en FreeRTOS utilizando primitivas de sincronización (semáforos/mutexes) y comunicación (colas) para garantizar el determinismo temporal frente a tareas concurrentes de conectividad.

- 3. Establecer un canal de comunicación de baja latencia mediante el protocolo MQTT (o HTTP con justificación energética) para transmitir telemetría estructurada desde el nodo sensor hacia ThingsBoard.

- 4. Desarrollar una interfaz de control bidireccional (panel de ThingsBoard) que permita visualizar variables analíticas en tiempo real y emitir comandos de control remoto críticos (RPC) hacia la ESP32.

- 5. Validar experimentalmente el cumplimiento de las restricciones temporales del sistema, la robustez del enlace inalámbrico ante desconexiones y el comportamiento determinista de las tareas críticas frente a ráfagas de red.

## 3. Requerimientos Técnicos Obligatorios

Para garantizar el rigor académico y la viabilidad de la solución, la propuesta debe cumplir de

forma estricta con las siguientes especificaciones técnicas:

## A. Capa de Hardware (Edge)

- Plataforma: Sistema en Chip (SoC) ESP32 (procesador de doble núcleo Tensilica Xtensa LX6).

- Periféricos: Integración real (o emulación analógica mediante generadores de señal si el sensor es de difícil acceso) de al menos dos variables de telemetría física (e.g., flujo, temperatura, vibración, corriente, etc.) y al menos un actuador con retroalimentación de estado.


## B. Capa de Software de Tiempo Real (FreeRTOS)

La arquitectura de software debe declararse formalmente concurrente y contar con:

- 1. Multitarea Estricta (mínimo 5 tareas de usuario con prioridades diferenciadas):

- o Tarea A (Crítica/Alta Prioridad): Muestreo periódico de sensores y procesamiento local en el extremo. Su periodo de ejecución debe cumplirse de manera determinista. Ta

- o Tarea B (Control/Prioridad Media): Ejecución de algoritmos de control local y control de actuadores por comandos directos o remotos (RPC).

- o Tarea C (Comunicaciones/Baja Prioridad): Gestión de la pila TCP/IP, reconexión de Wi-Fi y publicación de datos por MQTT hacia ThingsBoard. Esta tarea no debe bloquear el procesador ni degradar el determinismo de la Tarea A.

- o Tareas D y E (Definidas por el grupo): Las tareas A, B y C son obligatorias; las demás (al menos dos) las define cada grupo según su aplicación (e.g., supervisión con watchdog, interfaz local o respaldo de telemetría durante desconexiones).

- 2. Mecanismos de Sincronización y Protección de Recursos:

- o Uso obligatorio de Colas (Queues) de FreeRTOS para pasar datos estructurados (telemetría procesada) desde la Tarea A hasta la Tarea C de comunicaciones.

- o Uso obligatorio de Semáforos o Mutexes para proteger el acceso a periféricos compartidos (e.g., bus I2C/SPI, transceptor de red o memoria) evitando condiciones de carrera e inversión de prioridades.

## 3. Mecanismo de Tolerancia a Fallos de Red:

- o El sistema debe ser capaz de reconectarse al Access Point y al Broker MQTT de forma asíncrona sin colgar el hilo del sistema principal. No se permite el uso de bucles de espera indefinidos (while(!connected)) dentro de las tareas principales.

## C. Capa de Red y Cloud (ThingsBoard)

- Protocolo de Enlace: Implementación de MQTT para el envío eficiente de JSON Payload.

- Telemetría: Publicación periódica estructurada de datos.


- Control Remoto (RPC - Remote Procedure Call): Configuración de un widget interactivo en ThingsBoard que envíe un comando inmediato hacia la ESP32 para cambiar el estado de un actuador físico o modificar una constante de umbral en tiempo real.

- Alarmas y Reglas: Programación de al menos una regla de negocio en el motor de reglas de ThingsBoard que genere un estado de alerta visual o notificación cuando una variable sobrepase un límite crítico definido.

## 4. Metodología de Diseño y Desarrollo

Los grupos de trabajo deberán ejecutar las siguientes fases bajo metodologías formales de ingeniería de sistemas embebidos:

- 1. Definición del Problema e Impacto (ODS): Seleccionar el ODS meta y estructurar la justificación de cómo la telemetría en tiempo real y el control en la nube mitigan el problema planteado en una región específica o población social de Costa Rica.

- 2. Definición de Requerimientos: Crear una matriz de trazabilidad con requerimientos funcionales (e.g., precisión de muestreo, visualización en la nube) y no funcionales (e.g., latencia máxima, consumo energético, determinismo del RTOS).


- 3. Modelado del Comportamiento (Casos de Uso & ConOps): Diagramar los casos de uso principales. Sintetizar un Concepto de Operaciones (ConOps) que explique de inicio a fin el flujo de los datos desde el sensor hasta la interfaz web del operador.

- 4. Modelado Estructural (BDD e IBD): Documentar la descomposición física y lógica del hardware mediante Diagramas de Definición de Bloques (BDD) y Diagramas de Bloques Internos (IBD) bajo SysML.

- 5. Modelado de Software (FreeRTOS Architecture): Diseñar un diagrama detallado que muestre las tareas, sus prioridades de ejecución, tiempos estimados de cómputo, pilas reservadas, recursos compartidos y los canales de comunicación de FreeRTOS.

- 6. Implementación y Pruebas en Laboratorio: Codificación modular y pruebas controladas de estrés sobre la red inalámbrica para evaluar la robustez del enlace a la nube.

## 5. Entregables y Cronograma de Evaluación

| Entregable | Modalidad | Semana | Porcentaje |
| --- | --- | --- | --- |
| E1: Propuesta y Diseño de Arquitectura | Presentación Oral & Repositorio | Semana 17 23–28 nov. | 5% |
| E2: Demostración Técnica y Validación | Defensa Presencial en Laboratorio | Semana 18 30 nov.–5 dic. | 10% |
| E3: Artículo Científico IEEE Documento Técnico | Digital (PDF) | Semana 19 7–10 dic. | 5% |
| Total |   |   | 20% |


Descripción Detallada de Entregables

E1: Propuesta y Diseño de Arquitectura (Semana 17, del 23 al 28 de noviembre - 5%)

Consiste en una exposición técnica donde cada grupo presentará su arquitectura antes de consolidar el código final. Debe incluir:

- Justificación del problema nacional y alineación ODS.

- Diagramas estructurales (BDD, IBD).

- Diagrama de arquitectura del software en FreeRTOS (tareas, colas, semáforos, prioridades).

- Prototipo conceptual de la interfaz en ThingsBoard (diseño de Dashboards, variables críticas identificadas).

## E2: Demostración Técnica y Validación (Semana 18, del 30 de noviembre al 5 de diciembre - 10%)

Defensa de laboratorio donde se someterá el sistema a pruebas de funcionamiento en tiempo real.

- Se verificará el envío continuo de datos al panel de ThingsBoard.

- Se demostrará el control mediante RPC (comando remoto desde ThingsBoard que active una respuesta inmediata y medible en la ESP32).

- Prueba de Resiliencia de Red: El profesor desconectará el enrutador de red durante 30 segundos. El sistema en FreeRTOS debe seguir ejecutando sus tareas críticas locales (lectura de sensores de alta prioridad) y reconectarse de manera limpia y automática cuando la red retorne, sin requerir un reset físico del microcontrolador.

## E3: Artículo Científico IEEE (Semana 19, del 7 al 10 de diciembre - 5%)

Redacción de un reporte final de ingeniería riguroso utilizando estrictamente la plantilla de IEEE (formato de doble columna). El artículo no debe ser un reporte de laboratorio convencional; debe redactarse como un Paper de conferencia científica enfocado en:

- 1. Resumen e Introducción: Presentación científica de la problemática e importancia del ODS abordado.


- 2. Trabajos Relacionados: Breve estado del arte de soluciones similares basadas en IoT y RTOS.

- 3. Diseño del Sistema: Descripción profunda de la arquitectura propuesta (incluyendo los diagramas estructurales, de secuencia de tareas en FreeRTOS y del firmware desarrollado).

- 4. Análisis de Resultados y Discusión: Métricas reales de desempeño. Por ejemplo, estadísticas de latencia de red, análisis de tiempos de ejecución de tareas críticas en presencia de carga de red, o perfiles de consumo energético estimados.

- 5. Conclusiones y Trabajo Futuro: Reflexión crítica sobre la viabilidad de escalabilidad industrial del prototipo.

## 6. Rúbrica de Evaluación de la Demostración Técnica (E2 - 10%)

| Criterio | Excelente (100%- 90%) | Aceptable (89%- 70%) | Insuficiente (69%-0%) | Peso |
| --- | --- | --- | --- | --- |
| Arquitectura FreeRTOS | Tareas claramente asignadas por prioridades. Uso de colas para comunicación y semáforos/mutexes para protección de recursos sin interbloqueos (deadlocks). | Tareas implementadas, pero con mala asignación de prioridades. Comunicación mediante variables globales en lugar de colas, o uso ineficiente de delays críticos. | El firmware no utiliza FreeRTOS o se reduce a un bucle secuencial clásico void loop() con delay() bloqueantes. | 35% |
| Integración con ThingsBoard | Envío de telemetría estable por MQTT. Comando RPC | Telemetría inestable, retrasos | Sin conexión a ThingsBoard o el flujo es | 35% |


|   | desde la nube responde en menos de 1 segundo de forma determinista y activa alarmas en eventos extremos. | significativos en la respuesta RPC o paneles sin consistencia visual de los datos históricos. | estrictamente unidireccional (solo envía datos, no procesa comandos remotos). |   |
| --- | --- | --- | --- | --- |
| Resiliencia de Red y Robustez | Al interrumpir la red, las tareas críticas siguen operando de forma determinista. La ESP32 se reconecta de manera asíncrona en cuanto vuelve la señal sin intervención manual. | El sistema sobrevive a la desconexión pero bloquea temporalmente las tareas locales críticas, o requiere varios minutos para reconectarse asíncronamente. | La desconexión satura la memoria del dispositivo, bloquea indefinidamente el microcontrolador o requiere un reset físico manual para revivir. | 20% |
| Defensa Oral y Preguntas | Respuestas técnicas fundamentadas en conceptos del curso (concurrencia, inversión de prioridades, colas de mensajes, protocolos). Dominio absoluto de todos los integrantes. | Explicaciones vagas. Algún miembro del equipo no demuestra dominio del firmware o no sabe justificar el uso de los hilos de FreeRTOS. | Los estudiantes no logran explicar la lógica detrás del código implementado ni fundamentar las decisiones de diseño arquitectónico. | 10% |

“La excelencia en la ingeniería no se mide por la cantidad de código escrito, sino por el determinismo de su ejecución ante las condiciones más adversas del entorno real.”
