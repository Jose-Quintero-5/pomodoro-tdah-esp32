# Pomodoro físico para estudiantes con TDAH

Temporizador pomodoro físico basado en ESP32 con interfaz hombre-máquina: tres botones, anillo de 12 LED, motor de vibración y una página web por HTTP para elegir los tiempos. Proyecto final de Sistemas Programables.

> Es una herramienta de apoyo para organizar el tiempo de estudio. No es un tratamiento ni sustituye la atención de un profesional de la salud.

## Qué hace

- Ciclos automáticos de trabajo y descanso; cada 4 ciclos el descanso es largo (15 minutos).
- El tiempo restante se ve como un anillo de luz que se apaga poco a poco, sin números.
- Colores calmados: azul para trabajo, verde para descanso y ámbar para pausa.
- Aviso por vibración suave al cambiar de fase, sin alarma sonora.
- Botón para registrar distracciones durante la sesión.
- Página web en el propio ESP32 (sin internet) para elegir minutos de trabajo y descanso, con decimales.

## Hardware

| Cantidad | Componente |
| --- | --- |
| 1 | ESP32 DevKit de 30 pines |
| 1 | Protoboard de 830 puntos |
| 3 | Botones pulsadores de 4 patas |
| 1 | Anillo de 12 LED WS2812 |
| 1 | Motor de vibración |
| 1 | Transistor 2N2222A |
| 1 | Diodo 1N4007 |
| 1 | Resistencia de 1 kΩ y 1 de 330 Ω |
| 1 | Capacitor de 1000 µF |

### Conexiones

| Elemento | Pin del ESP32 | Detalle |
| --- | --- | --- |
| Botón INICIO / PAUSA | GPIO13 | INPUT_PULLUP, otro extremo a GND |
| Botón DISTRACCIÓN | GPIO14 | INPUT_PULLUP, otro extremo a GND |
| Botón MODO / PERFIL | GPIO27 | INPUT_PULLUP, otro extremo a GND |
| Anillo LED (DIN) | GPIO26 | A través de resistencia de 330 Ω |
| Motor de vibración | GPIO25 | Base del 2N2222A por 1 kΩ; motor entre riel + y colector |
| Alimentación | VIN (5 V) | Riel +; GND al riel −; capacitor de 1000 µF entre rieles |

El diodo 1N4007 va en paralelo con el motor, con la franja hacia el riel positivo. El emisor del transistor va al riel negativo.

## Software

- Arduino IDE 2.x
- Core esp32 de Espressif (placa **ESP32 Dev Module**); en este proyecto se usó la v4.0.0
- Librería **Adafruit NeoPixel**
- `WiFi.h` y `WebServer.h` (incluidas en el core)

## Cómo usarlo

1. Abre `firmware/pomodoro_tdah_esp32_v3/pomodoro_tdah_esp32_v3.ino` en Arduino IDE.
2. Selecciona la placa **ESP32 Dev Module** y el puerto; sube el programa. Si falla, mantén presionado BOOT durante la carga o baja la velocidad de carga a 115200.
3. Conéctate a la red WiFi **Pomodoro-TDAH** (contraseña `pomodoro123`).
4. Abre `http://192.168.4.1` en el navegador.

### Botones

| Botón | Acción |
| --- | --- |
| INICIO / PAUSA | Inicia la sesión; durante la sesión pausa y reanuda |
| DISTRACCIÓN | Suma una distracción mientras se trabaja |
| MODO | Toque corto en reposo: cambia de perfil. Toque largo (1.5 s) durante la sesión: la detiene |

Perfiles (trabajo/descanso): 15/5, 25/5, 10/3 minutos y una demostración de 30/15 segundos.

### Rutas HTTP

| Ruta | Función |
| --- | --- |
| `/` | Página de control |
| `/estado` | JSON con estado, fase, tiempo restante, ciclos y distracciones |
| `/config?trabajo=&descanso=` | Fija los tiempos en minutos; solo en reposo (409 si hay sesión, 400 si está fuera de rango) |
| `/iniciar` | Inicia la sesión |
| `/pausa` | Pausa o reanuda |
| `/detener` | Detiene y regresa a reposo |

## Estructura del repositorio

```
firmware/   código del ESP32 (.ino)
docs/       reporte, diagramas, fotos y video
README.md
```

## Limitaciones

- Prototipo en protoboard, sin carcasa.
- Probado por el propio equipo, no por estudiantes con TDAH.
- La red WiFi no tiene un cifrado adecuado para un producto comercial.

## Equipo

- José de Jesús Quintero Noris
- Jiménez Duarte Daniel
- Rodrigo Villegas Valdez
- Miriam Alejandra Bazaldua Machado

Materia: Sistemas Programables. Profesor: Juan Manuel Ferreiro Torres
