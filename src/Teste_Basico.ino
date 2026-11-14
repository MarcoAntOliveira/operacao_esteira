#include <AccelStepper.h>

#define REVOLUCOES         50   // número de revoluções desejadas
#define PASSOS_POR_REV  200    // NEMA 17 padrão (1,8°/passo)
#define MICROPASSO      2      // 1/2 passo

// ===== PINOS =====
/*
#define M0_PIN    26
#define M1_PIN    27
#define M2_PIN    14
#define STEP_PIN  13
#define DIR_PIN   12
*/

#define M0_PIN    21
#define M1_PIN    19
#define M2_PIN    18
#define STEP_PIN  22
#define DIR_PIN   23

AccelStepper motor(AccelStepper::DRIVER, STEP_PIN, DIR_PIN);

void setup() {
  // Modo 1/2 passo no DRV8824: M0 = 1, M1 = 0, M2 = 0
  pinMode(M0_PIN, OUTPUT);
  pinMode(M1_PIN, OUTPUT);
  pinMode(M2_PIN, OUTPUT);
  digitalWrite(M0_PIN, HIGH);
  digitalWrite(M1_PIN, LOW);
  digitalWrite(M2_PIN, LOW);

  motor.setMinPulseWidth(2);    // DRV8824 exige pulso STEP de pelo menos 1,9 µs
  motor.setMaxSpeed(800);       // passos/s (= 2 rev/s em 1/2 passo)
  motor.setAcceleration(400);   // passos/s²

  long passosTotais = (long)REVOLUCOES * PASSOS_POR_REV * MICROPASSO;
  motor.moveTo(passosTotais);   // sinal negativo inverte o sentido
}

void loop() {
  motor.run();  // não bloqueia; para sozinho ao chegar no alvo
}