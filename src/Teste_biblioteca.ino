#include <AccelStepper.h>

// ===== DEFINIÇÃO DOS PINOS =====
const int MOTOR_STEP_PIN = 13;      // Pino ligado ao STEP do DRV8825
const int MOTOR_DIRECTION_PIN = 12; // Pino ligado ao DIR do DRV8825

// Cria o objeto do motor usando o modo DRIVER (Step/Dir)
AccelStepper stepper(AccelStepper::DRIVER, MOTOR_STEP_PIN, MOTOR_DIRECTION_PIN);
const  int microstep_resolution = 2;  // 1 = Full Step

void setup() {

  Serial.begin(115200);   // Inicializa a Comunicação Serial para mensagens de depuração
 
  // Configura os pinos de micropasso como saída
  pinMode(26, OUTPUT);
  pinMode(27, OUTPUT);
  pinMode(14, OUTPUT);
  //Seta motor para 200 passos por revolução
  digitalWrite(26, HIGH); // M0
  digitalWrite(27, LOW); // M1
  digitalWrite(14, LOW); // M2
  // ===== CONFIGURAÇÃO DE VELOCIDADE E ACELERAÇÃO =====
  stepper.setMaxSpeed(200*microstep_resolution);      // Velocidade máxima em passos por segundo
  stepper.setAcceleration(200*microstep_resolution);  // Taxa de aceleração em passos/s²
}

void loop() {
  // 1. Sentido Horário (Frente)
  
  // stepper.move() define um deslocamento relativo a partir da posição atual
  stepper.move(200*microstep_resolution);    // Uma volta completa
  
  // runToPosition() trava o código e executa o movimento aplicando 
  // automaticamente as rampas de aceleração e desaceleração.
  stepper.runToPosition(); 
  
  // Pausa de 1 segundo com o motor parado
  delay(100);

  // 2. Sentido Anti-horário (Trás)
  // Valor negativo inverte o sentido de rotação do motor
  stepper.move(-200*microstep_resolution); 
  stepper.runToPosition(); 
  
  // Pausa de 1 segundo antes de reiniciar o ciclo no loop
  delay(100);
}