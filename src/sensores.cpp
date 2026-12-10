/*

  Teste de 2 sensores capacitivos NF (normalmente fechado) no ESP32

  Em NF a saida conduz quando NAO ha objeto e abre quando detecta.

  Ligacao (cada sensor):
    Marrom -> +V (10 a 30 V, fonte externa)
    Azul   -> GND (comum com o GND do ESP32)
    Saida NF (fio branco ou preto, conforme o modelo):
      Sensor 1 -> GPIO 25
      Sensor 2 -> GPIO 26

  ATENCAO: o GPIO do ESP32 suporta no maximo 3,3 V.
  - PNP: saida entrega +V. Use divisor (ex.: 22k em serie + 3,3k para GND,
    lendo no meio) ou optoacoplador.
  - NPN: saida vai ao GND. Use o pull-up interno (3,3 V), sem 12/24 V no pino.
*/
 #include <Arduino.h>
// Tipo de saida dos sensores: true = PNP, false = NPN
#define SENSOR_PNP true

const int PIN_S1 = 25;
const int PIN_S2 = 26;
const int PIN_LED = 2;   // LED onboard

// NF: detectou = a saida deixou de conduzir
bool detectou(int pino) {
  int v = digitalRead(pino);
  bool conduzindo = SENSOR_PNP ? (v == HIGH) : (v == LOW);
  return !conduzindo;
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_LED, OUTPUT);

  if (SENSOR_PNP) {
    pinMode(PIN_S1, INPUT);
    pinMode(PIN_S2, INPUT);
  } else {
    pinMode(PIN_S1, INPUT_PULLUP);
    pinMode(PIN_S2, INPUT_PULLUP);
  }

  Serial.println("Teste de 2 sensores NF iniciado");
}

void loop() {
  static bool ult1 = false, ult2 = false;
  static bool primeira = true;

  bool s1 = detectou(PIN_S1);
  bool s2 = detectou(PIN_S2);

  // LED acende se qualquer sensor detectar
  digitalWrite(PIN_LED, (s1 || s2) ? HIGH : LOW);

  // Imprime so quando algum estado muda
  if (primeira || s1 != ult1 || s2 != ult2) {
    Serial.print("Sensor 1: ");
    Serial.print(s1 ? "DETECTADO" : "livre    ");
    Serial.print(" | Sensor 2: ");
    Serial.println(s2 ? "DETECTADO" : "livre");
    ult1 = s1;
    ult2 = s2;
    primeira = false;
  }

  delay(20);  // debounce simples
}