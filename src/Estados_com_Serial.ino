#include <AccelStepper.h>

// Pinos de conexão
const int MOTOR_STEP_PIN = 13;
const int MOTOR_DIRECTION_PIN = 12;
const int M0 = 26;
const int M1 = 27;
const int M2 = 14;

// Cria o objeto do motor de passo
AccelStepper stepper(AccelStepper::DRIVER, MOTOR_STEP_PIN, MOTOR_DIRECTION_PIN);
const  int microstep_resolution = 2;  // 1 = Full Step

// Estados do sistema
enum ESTADOS {
  ESPERA,
  ACELERANDO,
  VELOCIDADE_CONSTANTE,
  DESACELERANDO,
  PRONTO
};

ESTADOS ESTADO = ESPERA; // Estado inicial do sistema

// Declarações das variáveis de Sensores: eventos dos estados
bool caixa_disponivel = true;
float velocidade_atual = 0;
float distancia_de_proximidade = 100;
float distância_de_desaceleração = 500; 
bool caixa_final_do_curso = true;
bool caixa_pega = true;

// Configurações do motor de passo 200 = 1 revolução
float velocidade_maxima_steps_s = 8 * 200 * microstep_resolution; // Velocidade máxima em passos por segundo
float aceleracao_steps_s2 = 2 * 200 * microstep_resolution; // Aceleração em passos por segundo ao quadrado

void setup() 
{
  Serial.begin(115200);

  // Configura os pinos de micropasso como saída
  pinMode(M0, OUTPUT);
  pinMode(M1, OUTPUT);
  pinMode(M2, OUTPUT);
  //Seta passos por revolução do motor
  digitalWrite(M0, HIGH); // M0
  digitalWrite(M1, LOW); // M1
  digitalWrite(M2, LOW); // M2

  // Configuração de velocidade máxima e aceleração em passos
  stepper.setMaxSpeed(velocidade_maxima_steps_s);
  stepper.setAcceleration(aceleracao_steps_s2);
}


void loop() 
{
  stepper.run();

  switch (ESTADO) {
    case ESPERA:
      Espera(Caixa_Disponivel());
      break;

    case ACELERANDO:
      Aceleracao(Velocidade_Atual());
      break;

    case VELOCIDADE_CONSTANTE:
      VelocidadeConstante(Distancia_Proximidade());
      break;

    case DESACELERANDO:
      Desaceleracao(Velocidade_Atual(), Caixa_Final_do_Curso());
      break;

    case PRONTO:
      Pronto(Caixa_Pega());
      break;
  }
}

//IMPLEMENTAÇÕES DOS ESTADOS
void Espera(bool caixa_disponivel) {
  Serial.println("Estado: ESPERA");

  if (caixa_disponivel) {
    stepper.move(2000000000); // posição relativa para o motor de passo (muito grande para simular movimento contínuo)
    ESTADO = ACELERANDO;
  }
}

void Aceleracao(float velocidade_atual) {
  Serial.println("Estado: ACELERANDO");
  Serial.println(velocidade_atual);
  
  // Executa o movimento do motor tentando chegar na posição alvo

  if (velocidade_atual >= (velocidade_maxima_steps_s  * 0.95)) {
    ESTADO = VELOCIDADE_CONSTANTE;
  }
}

void VelocidadeConstante(float distancia_de_proximidade) {
  Serial.println("Estado: VELOCIDADE CONSTANTE");
  Serial.println(Velocidade_Atual());

  // Mantém o motor em movimento na velocidade constante

  if (distancia_de_proximidade >= distância_de_desaceleração) {
    ESTADO = DESACELERANDO;
  }
}

void Desaceleracao(float velocidade_atual, bool caixa_final_do_curso) {
  Serial.println("Estado: DESACELERANDO");
  Serial.println(velocidade_atual);

  stepper.stop(); // Para o motor de passo, iniciando a desaceleração

  if (velocidade_atual <= 1.0 && caixa_final_do_curso) {
    stepper.setCurrentPosition(0); // Reseta a posição atual do motor para 0
    ESTADO = PRONTO;
  }
}

void Pronto(bool caixa_pega) {
  Serial.println("Estado: PRONTO");

  if (caixa_pega) {
    ESTADO = ESPERA;
  } 
}

//RETORNO DOS SENSORES
bool Caixa_Disponivel() {
  return caixa_disponivel;
}

float Velocidade_Atual() {
  return stepper.speed(); // (passos/s) 
}


float Distancia_Proximidade() {
  return distancia_de_proximidade;
}

bool Caixa_Final_do_Curso() {
  return caixa_final_do_curso;
}

bool Caixa_Pega() {
  return caixa_pega;
}