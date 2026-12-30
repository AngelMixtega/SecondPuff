// Diagnostico SWD para la FT03. Solo pide la identificacion del chip: no borra ni escribe nada.
// Conexion: C (SWCLK) -> D25, D (SWDIO) -> D26, R (reset) -> D27, G -> GND. Monitor serie: 115200
const int PIN_C = 25, PIN_D = 26, PIN_R = 27;
int CK, IO;

static void espera() { delayMicroseconds(2); }

static void escribir(uint32_t v, int n) {
  for (int i = 0; i < n; i++) {
    digitalWrite(CK, LOW);
    digitalWrite(IO, (v >> i) & 1);
    espera();
    digitalWrite(CK, HIGH);
    espera();
  }
}

static uint32_t leer(int n) {
  uint32_t v = 0;
  for (int i = 0; i < n; i++) {
    digitalWrite(CK, LOW);
    espera();
    if (digitalRead(IO)) v |= 1UL << i;
    digitalWrite(CK, HIGH);
    espera();
  }
  return v;
}

// Devuelve el ACK (1 = OK) y deja la identificacion en id
static uint32_t pedirID(int ck, int io, uint32_t &id, bool &paridadOk) {
  CK = ck; IO = io;
  pinMode(CK, OUTPUT); pinMode(IO, OUTPUT);
  escribir(0xFFFFFFFF, 32); escribir(0xFFFFFFFF, 28);  // reset de linea
  escribir(0xE79E, 16);                                // JTAG -> SWD
  escribir(0xFFFFFFFF, 32); escribir(0xFFFFFFFF, 28);
  escribir(0, 8);
  escribir(0xA5, 8);                                   // leer DPIDR
  pinMode(IO, INPUT);
  leer(1);                                             // cambio de direccion
  uint32_t ack = leer(3);
  id = leer(32);
  uint32_t p = leer(1);
  paridadOk = (__builtin_popcount(id) & 1) == (int)p;
  leer(1);
  pinMode(CK, INPUT); pinMode(IO, INPUT);
  return ack;
}

// La placa tiene 5 kohm a GND en C y en D.
//  - con el pull-up interno (~45 kohm) deben leer BAJO; si leen ALTO el cable no llega.
//  - empujando ALTO con la salida mas debil deben subir; si no suben hay un corto a GND.
static bool revisarCable(const char *nombre, int pin) {
  pinMode(pin, INPUT_PULLUP); delay(5);
  bool suelto = digitalRead(pin);
  pinMode(pin, INPUT_PULLUP | OUTPUT);
  gpio_set_drive_capability((gpio_num_t)pin, GPIO_DRIVE_CAP_0);
  digitalWrite(pin, HIGH); delayMicroseconds(50);
  bool sube = digitalRead(pin);
  digitalWrite(pin, LOW);
  gpio_set_drive_capability((gpio_num_t)pin, GPIO_DRIVE_CAP_DEFAULT);
  pinMode(pin, INPUT);
  Serial.printf("  %s: %s\n", nombre,
                !sube ? "EN CORTO CON G" : suelto ? "NO LLEGA A LA PLACA" : "bien");
  return sube && !suelto;
}

// R tiene 10 kohm a los 3.3 V de la placa: si lee ALTO contra el pull-down interno, hay energia.
static bool hayEnergia() {
  pinMode(PIN_R, INPUT_PULLDOWN); delay(20);
  int altos = 0;
  for (int i = 0; i < 50; i++) { altos += digitalRead(PIN_R); delayMicroseconds(100); }
  pinMode(PIN_R, INPUT);
  return altos > 45;
}

static uint32_t okN = 0, okI = 0, ultimoID = 0;
static uint32_t rafaga(uint32_t ms) {
  uint32_t ok = 0, id; bool par, t0ok; uint32_t t0 = millis();
  while (millis() - t0 < ms) {
    t0ok = pedirID(PIN_C, PIN_D, id, par) == 1 && par && id && id != 0xFFFFFFFF;
    if (t0ok) { ok++; okN++; ultimoID = id; }
    t0ok = pedirID(PIN_D, PIN_C, id, par) == 1 && par && id && id != 0xFFFFFFFF;
    if (t0ok) { ok++; okI++; ultimoID = id; }
  }
  return ok;
}

void setup() { Serial.begin(115200); delay(500); Serial.println("\nDiagnostico SWD FT03 v3"); }

void loop() {
  static int n = 0;
  Serial.printf("\n--- v3 prueba %d ---\n", ++n);
  bool energia = hayEnergia();
  Serial.printf("  R (D27): %s\n", energia ? "3.3 V presentes" : "SIN 3.3 V, o el cable no toca R");
  bool c = revisarCable("C (D25)", PIN_C);
  bool d = revisarCable("D (D26)", PIN_D);

  uint32_t normal = rafaga(100), durante = 0, despues = 0;
  bool bajo = false;
  if (energia) {                       // reset en colector abierto: nunca empuja voltaje hacia R
    for (int i = 0; i < 5; i++) {
      digitalWrite(PIN_R, LOW); pinMode(PIN_R, OUTPUT_OPEN_DRAIN); digitalWrite(PIN_R, LOW);
      delay(20); bajo = digitalRead(PIN_R) == LOW;
      durante += rafaga(60);
      pinMode(PIN_R, INPUT);
      despues += rafaga(120);
    }
  }
  Serial.printf("  respuestas: sin reset %lu | durante reset %lu | al soltar %lu\n",
                (unsigned long)normal, (unsigned long)durante, (unsigned long)despues);
  if (okN || okI)
    Serial.printf("  <<< CHIP DETECTADO (normal %lu, invertido %lu) ID=0x%08lX\n",
                  (unsigned long)okN, (unsigned long)okI, (unsigned long)ultimoID);
  else if (energia && c && d && bajo)
    Serial.println("  TODO BIEN CONECTADO, PERO EL CHIP NO RESPONDE NI EN RESET");
  delay(1500);
}
