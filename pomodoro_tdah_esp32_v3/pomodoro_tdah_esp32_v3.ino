/*
  Pomodoro Físico para estudiantes con TDAH  (ESP32 + interfaz web) - versión 3
  Proyecto Final - Sistemas Programables

  Novedades de esta versión:
    - Los tiempos se manejan internamente en SEGUNDOS. La página web acepta
      minutos con decimales (por ejemplo 0.5 = 30 segundos).
    - Ya no hay que cambiar MS_POR_MIN para hacer pruebas rápidas.
    - El perfil 4 del botón MODO es un perfil de demostración (30 s / 15 s).
    - En pausa los LEDs parpadean (además del color ámbar), para que la pausa
      no dependa solo del color.

  Interfaces:
    - Física: 3 botones + LEDs WS2812 + motor de vibración.
    - Web (HTTP): el ESP32 crea su propia red WiFi y sirve una página para
      elegir los tiempos, iniciar, pausar y detener.

  Cómo usarla:
    1) Conecta el celular o la PC a la red WiFi "Pomodoro-TDAH" (clave: pomodoro123).
    2) Abre en el navegador: http://192.168.4.1

  Conexiones (ESP32 DevKit de 30 pines):
    GPIO13 -> Botón INICIO/PAUSA   (otro extremo a GND)
    GPIO14 -> Botón ME DISTRAJE    (otro extremo a GND)
    GPIO27 -> Botón MODO           (otro extremo a GND)
    GPIO26 -> DIN de los LEDs WS2812 (resistencia de 330 ohm en serie)
    GPIO25 -> Resistencia 1k -> base del transistor 2N2222 (maneja el motor)
    VIN (5V) -> riel (+); GND -> riel (-). LEDs a los rieles (capacitor 1000uF entre + y -)
    Motor de vibración: un cable al riel (+) (5V), el otro al colector del 2N2222;
    emisor al riel (-). Diodo 1N4007 en paralelo con el motor (raya hacia el +).

  Librería necesaria: Adafruit NeoPixel (Administrador de bibliotecas).
  Placa en el IDE: "ESP32 Dev Module" (paquete "esp32" de Espressif).
*/

#include <WiFi.h>
#include <WebServer.h>
#include <Adafruit_NeoPixel.h>

// ---------- Red WiFi propia del dispositivo (modo punto de acceso) ----------
const char* AP_SSID = "Pomodoro-TDAH";
const char* AP_PASS = "pomodoro123";  // mínimo 8 caracteres

// ---------- Pines ----------
const uint8_t PIN_START = 13;
const uint8_t PIN_DISTR = 14;
const uint8_t PIN_MODO  = 27;
const uint8_t PIN_LED   = 26;
const uint8_t PIN_MOTOR = 25;
const uint8_t MOTOR_FUERZA = 150;  // 0 a 255. El motor va a 5V; con ~60% el promedio queda cerca de 3V

const uint8_t NUM_LEDS = 12;  // ajusta al número de LEDs que uses
Adafruit_NeoPixel anillo(NUM_LEDS, PIN_LED, NEO_GRB + NEO_KHZ800);
WebServer server(80);

// ---------- Configuración (todo en segundos) ----------
struct Perfil {
  uint16_t trabajoSeg;
  uint16_t descansoSeg;
};
// 15/5 min, 25/5 min, 10/3 min y demostración 30 s / 15 s
const Perfil PERFILES[] = { {900, 300}, {1500, 300}, {600, 180}, {30, 15} };
const uint8_t N_PERFILES = 4;
const uint16_t DESCANSO_LARGO_SEG = 900;  // cada 4 ciclos

// ---------- Estado ----------
enum Estado { REPOSO, TRABAJO, DESCANSO, PAUSA };
Estado estado = REPOSO;
Estado estadoPrevio = REPOSO;

uint8_t perfil = 0;
uint32_t trabajoSeg = 900;   // valores actuales (se pueden cambiar desde la web)
uint32_t descansoSeg = 300;
uint8_t ciclos = 0;
uint16_t distracciones = 0;

unsigned long tInicio = 0;
unsigned long duracionMs = 0;
unsigned long restanteAlPausar = 0;
unsigned long ultimoDibujo = 0;

// ---------- Página web ----------
const char PAGINA[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html lang="es"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Pomodoro</title>
<style>
body{font-family:system-ui,sans-serif;background:#f4f7fb;color:#1e2a3a;margin:0;padding:16px;display:flex;justify-content:center}
main{max-width:420px;width:100%}
h1{font-size:1.3rem;text-align:center}
.card{background:#fff;border-radius:16px;padding:16px;margin:12px 0;box-shadow:0 1px 4px rgba(0,0,0,.08)}
#estado{text-align:center;font-weight:600;font-size:1.1rem}
#tiempo{text-align:center;font-size:3rem;font-weight:700;margin:6px 0}
progress{width:100%;height:14px}
label{display:block;margin:8px 0 4px}
small{color:#5b6b80}
input[type=number]{width:100%;padding:10px;font-size:1.1rem;box-sizing:border-box}
button{padding:12px;font-size:1rem;border:0;border-radius:12px;background:#2f6fed;color:#fff;margin:4px 0;width:100%}
button.sec{background:#e3e9f3;color:#1e2a3a}
.fila{display:flex;gap:8px}
.fila button{flex:1}
</style></head><body><main>
<h1>Pomodoro para estudiar</h1>
<div class="card">
  <div id="estado">Conectando...</div>
  <div id="tiempo">--:--</div>
  <progress id="barra" value="0" max="100"></progress>
  <p>Ciclos: <b id="ciclos">0</b> &middot; Distracciones: <b id="dist">0</b></p>
</div>
<div class="card">
  <label>Minutos de trabajo (0.1 a 120)</label>
  <input id="t" type="number" min="0.1" max="120" step="any" value="25">
  <label>Minutos de descanso (0.1 a 60)</label>
  <input id="d" type="number" min="0.1" max="60" step="any" value="5">
  <small>Puedes usar decimales: 0.5 = 30 segundos.</small>
  <div class="fila">
    <button class="sec" onclick="preset(15,5)">15/5</button>
    <button class="sec" onclick="preset(25,5)">25/5</button>
    <button class="sec" onclick="preset(10,3)">10/3</button>
    <button class="sec" onclick="preset(0.5,0.25)">Demo</button>
  </div>
  <button onclick="guardar()">Guardar tiempos</button>
  <p id="msg"></p>
</div>
<div class="card">
  <button onclick="accion('iniciar')">Iniciar</button>
  <button class="sec" onclick="accion('pausa')">Pausar / Reanudar</button>
  <button class="sec" onclick="accion('detener')">Detener</button>
</div>
</main>
<script>
let primera=true;
const $=id=>document.getElementById(id);
function fmt(s){const m=Math.floor(s/60),r=s%60;return String(m).padStart(2,'0')+':'+String(r).padStart(2,'0');}
async function actualizar(){
  try{
    const d=await (await fetch('/estado')).json();
    const nombres={REPOSO:'En reposo',TRABAJO:'Trabajando',DESCANSO:'Descansando',PAUSA:'En pausa'};
    $('estado').textContent=nombres[d.estado]||d.estado;
    $('tiempo').textContent=d.estado==='REPOSO'?'--:--':fmt(d.restante);
    $('barra').value=(d.estado==='REPOSO'||!d.duracion)?0:100*(d.duracion-d.restante)/d.duracion;
    $('ciclos').textContent=d.ciclos;
    $('dist').textContent=d.distracciones;
    if(primera){
      $('t').value=+(d.trabajoSeg/60).toFixed(2);
      $('d').value=+(d.descansoSeg/60).toFixed(2);
      primera=false;
    }
  }catch(e){$('estado').textContent='Sin conexion con el dispositivo';}
}
function preset(t,d){$('t').value=t;$('d').value=d;}
async function guardar(){
  try{
    const r=await fetch('/config?trabajo='+encodeURIComponent($('t').value)+'&descanso='+encodeURIComponent($('d').value),{method:'POST'});
    const j=await r.json();
    $('msg').textContent=j.ok?'Tiempos guardados':(j.error||'Error');
  }catch(e){$('msg').textContent='Error de conexion';}
}
async function accion(a){await fetch('/'+a,{method:'POST'});actualizar();}
setInterval(actualizar,1000);actualizar();
</script></body></html>
)rawliteral";

// ---------- Botones con antirrebote ----------
struct Boton {
  uint8_t pin;
  bool previo;
  unsigned long t;
};
Boton bStart = {PIN_START, HIGH, 0};
Boton bDistr = {PIN_DISTR, HIGH, 0};
Boton bModo  = {PIN_MODO,  HIGH, 0};

bool pulsado(Boton &b) {
  bool lectura = digitalRead(b.pin);
  if (lectura != b.previo && millis() - b.t > 40) {
    b.t = millis();
    b.previo = lectura;
    if (lectura == LOW) return true;  // flanco de bajada = botón presionado
  }
  return false;
}

// ---------- Salidas ----------
void vibrar(uint8_t veces, uint16_t ms = 200) {
  for (uint8_t i = 0; i < veces; i++) {
    analogWrite(PIN_MOTOR, MOTOR_FUERZA);
    delay(ms);
    analogWrite(PIN_MOTOR, 0);
    delay(150);
  }
}

void apagarAnillo() {
  anillo.clear();
  anillo.show();
}

// Enciende los LEDs proporcionales al tiempo restante (como un Time Timer)
void dibujar(unsigned long restante, uint32_t color) {
  uint8_t n = (restante * NUM_LEDS + duracionMs - 1) / duracionMs;  // redondeo hacia arriba
  anillo.clear();
  for (uint8_t i = 0; i < n && i < NUM_LEDS; i++) {
    anillo.setPixelColor(i, color);
  }
  anillo.show();
}

uint32_t colorTrabajo()  { return anillo.Color(0, 90, 255); }   // azul calmado
uint32_t colorDescanso() { return anillo.Color(0, 255, 90); }   // verde
uint32_t colorPausa()    { return anillo.Color(255, 140, 0); }  // ámbar (parpadea)

// ---------- Lógica ----------
const char* nombreEstado(Estado e) {
  switch (e) {
    case REPOSO:   return "REPOSO";
    case TRABAJO:  return "TRABAJO";
    case DESCANSO: return "DESCANSO";
    default:       return "PAUSA";
  }
}

unsigned long restanteAhora() {
  if (estado == REPOSO) return 0;
  if (estado == PAUSA) return restanteAlPausar;
  unsigned long t = millis() - tInicio;
  return (t >= duracionMs) ? 0 : duracionMs - t;
}

void iniciarFase(Estado e, unsigned long segundos) {
  estado = e;
  duracionMs = segundos * 1000UL;
  tInicio = millis();
  Serial.print(e == TRABAJO ? F("TRABAJO ") : F("DESCANSO "));
  Serial.print(segundos);
  Serial.println(F(" s"));
}

void terminarFase() {
  if (estado == TRABAJO) {
    ciclos++;
    Serial.print(F("Ciclo ")); Serial.print(ciclos);
    Serial.print(F(" completado. Distracciones: ")); Serial.println(distracciones);
    vibrar(10);
    unsigned long desc = (ciclos % 4 == 0) ? DESCANSO_LARGO_SEG : descansoSeg;
    iniciarFase(DESCANSO, desc);
  } else {
    vibrar(5);
    estado = REPOSO;
    apagarAnillo();
    Serial.println(F("Descanso terminado. Presiona INICIO cuando estes listo."));
  }
}

void accionInicio() {
  if (estado == REPOSO) {
    distracciones = 0;
    iniciarFase(TRABAJO, trabajoSeg);
  } else if (estado == TRABAJO || estado == DESCANSO) {
    restanteAlPausar = duracionMs - (millis() - tInicio);
    estadoPrevio = estado;
    estado = PAUSA;
    Serial.println(F("PAUSA"));
  } else if (estado == PAUSA) {
    tInicio = millis() - (duracionMs - restanteAlPausar);
    estado = estadoPrevio;
    Serial.println(F("REANUDA"));
  }
}

void accionDetener() {
  estado = REPOSO;
  apagarAnillo();
  Serial.println(F("DETENIDO"));
}

void accionDistraccion() {
  if (estado == TRABAJO) {
    distracciones++;
    Serial.print(F("Distraccion #")); Serial.println(distracciones);
    anillo.setPixelColor(0, anillo.Color(255, 255, 255));
    anillo.show();
    vibrar(1, 60);
  }
}

void accionModo() {
  if (estado == REPOSO) {
    perfil = (perfil + 1) % N_PERFILES;
    trabajoSeg = PERFILES[perfil].trabajoSeg;
    descansoSeg = PERFILES[perfil].descansoSeg;
    anillo.clear();
    for (uint8_t i = 0; i <= perfil; i++) anillo.setPixelColor(i, anillo.Color(255, 200, 0));
    anillo.show();
    delay(700);
    apagarAnillo();
    Serial.print(F("Perfil ")); Serial.print(perfil + 1);
    Serial.print(F(": ")); Serial.print(trabajoSeg);
    Serial.print(F(" s / ")); Serial.print(descansoSeg);
    Serial.println(F(" s"));
  }
}

// ---------- Servidor HTTP ----------
String jsonEstado() {
  String s = "{";
  s += "\"estado\":\"" + String(nombreEstado(estado)) + "\",";
  s += "\"fase\":\"" + String(nombreEstado(estado == PAUSA ? estadoPrevio : estado)) + "\",";
  s += "\"restante\":" + String(restanteAhora() / 1000) + ",";
  s += "\"duracion\":" + String(duracionMs / 1000) + ",";
  s += "\"trabajoSeg\":" + String(trabajoSeg) + ",";
  s += "\"descansoSeg\":" + String(descansoSeg) + ",";
  s += "\"ciclos\":" + String(ciclos) + ",";
  s += "\"distracciones\":" + String(distracciones) + "}";
  return s;
}

void hPagina()   { server.send(200, "text/html", PAGINA); }
void hEstado()   { server.send(200, "application/json", jsonEstado()); }

void hConfig() {
  if (estado != REPOSO) {
    server.send(409, "application/json", "{\"ok\":false,\"error\":\"Solo se puede cambiar en reposo\"}");
    return;
  }
  float t = server.arg("trabajo").toFloat();   // minutos, admite decimales
  float d = server.arg("descanso").toFloat();
  if (t < 0.1 || t > 120 || d < 0.1 || d > 60) {
    server.send(400, "application/json", "{\"ok\":false,\"error\":\"Valores fuera de rango\"}");
    return;
  }
  trabajoSeg = (uint32_t)(t * 60.0 + 0.5);
  descansoSeg = (uint32_t)(d * 60.0 + 0.5);
  Serial.print(F("Config web: ")); Serial.print(trabajoSeg);
  Serial.print(F(" s / ")); Serial.print(descansoSeg); Serial.println(F(" s"));
  server.send(200, "application/json", "{\"ok\":true}");
}

void hIniciar() { if (estado == REPOSO) accionInicio(); hEstado(); }
void hPausa()   { if (estado != REPOSO) accionInicio(); hEstado(); }
void hDetener() { accionDetener(); hEstado(); }

// ---------- Arduino ----------
void setup() {
  pinMode(PIN_START, INPUT_PULLUP);
  pinMode(PIN_DISTR, INPUT_PULLUP);
  pinMode(PIN_MODO, INPUT_PULLUP);
  pinMode(PIN_MOTOR, OUTPUT);
  analogWrite(PIN_MOTOR, 0);

  anillo.begin();
  anillo.setBrightness(40);  // brillo bajo: menos estímulo visual
  apagarAnillo();

  Serial.begin(115200);

  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);
  Serial.print(F("Red WiFi: ")); Serial.println(AP_SSID);
  Serial.print(F("Abre http://")); Serial.println(WiFi.softAPIP());

  server.on("/", hPagina);
  server.on("/estado", hEstado);
  server.on("/config", hConfig);
  server.on("/iniciar", hIniciar);
  server.on("/pausa", hPausa);
  server.on("/detener", hDetener);
  server.begin();

  Serial.println(F("Pomodoro TDAH listo."));
}

void loop() {
  server.handleClient();

  if (pulsado(bStart)) accionInicio();
  if (pulsado(bDistr)) accionDistraccion();
  static unsigned long modoDesde = 0;
  static bool modoLargoHecho = false;
  if (digitalRead(PIN_MODO) == LOW) {
  if (modoDesde == 0) modoDesde = millis();
  if (estado != REPOSO && !modoLargoHecho && millis() - modoDesde > 1500) {
    accionDetener();
    vibrar(2, 100);          // confirma con dos vibraciones
    modoLargoHecho = true;
  }
} else {
  if (modoDesde != 0 && !modoLargoHecho && millis() - modoDesde > 40) accionModo();
  modoDesde = 0;
  modoLargoHecho = false;
}

  if (estado == TRABAJO || estado == DESCANSO) {
    unsigned long transcurrido = millis() - tInicio;
    if (transcurrido >= duracionMs) {
      terminarFase();
    } else if (millis() - ultimoDibujo > 100) {
      ultimoDibujo = millis();
      dibujar(duracionMs - transcurrido, estado == TRABAJO ? colorTrabajo() : colorDescanso());
    }
  } else if (estado == PAUSA && millis() - ultimoDibujo > 100) {
    ultimoDibujo = millis();
    dibujar(restanteAlPausar, colorPausa());
  }
}
