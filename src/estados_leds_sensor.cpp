#include <Arduino.h>
#include <AccelStepper.h>

// =====================================================================
//  ESTEIRA - NEMA17 + DRV8825 (ESP32) - MAQUINA DE ESTADOS
//  Baseado no codigo que funcionou (pinos 21/19/18/22/23, 1/2 passo)
// =====================================================================

// ===== PINOS (os mesmos do codigo que funcionou) =====
#define M0_PIN    21
#define M1_PIN    19
#define M2_PIN    18
#define STEP_PIN  22
#define DIR_PIN   23

// ===== SENSOR CAPACITIVO (detecta a caixa -> libera ESPERA -> ACELERANDO) =====
#define SENSOR_CAPACITIVO_PIN  16     // GPIO livre, com pull-up interno
// Nivel do pino quando o sensor DETECTA a caixa:
//   LOW  -> sensor NPN (saida vai a GND ao detectar)  [padrao, usa INPUT_PULLUP]
//   HIGH -> sensor PNP ou modulo com saida ativa em alto
#define SENSOR_NIVEL_ATIVO     LOW
const unsigned long tempo_debounce_ms = 30;   // sinal precisa ficar estavel por este tempo

// ===== LEDS DE ESTADO (um LED por estado) =====
// Cada LED: GPIO -> resistor 220~330 ohm -> LED (anodo) -> GND (catodo)
#define LED_ESPERA        25
#define LED_ACELERANDO    26
#define LED_CONSTANTE     27
#define LED_DESACELERANDO 32
#define LED_PRONTO        33

// Ordem igual a do enum ESTADOS (ESPERA, ACELERANDO, VELOCIDADE_CONSTANTE,
// DESACELERANDO, PRONTO)
const int pinos_led[5] = {
  LED_ESPERA, LED_ACELERANDO, LED_CONSTANTE, LED_DESACELERANDO, LED_PRONTO
};

// ===== CONFIGURACOES DO MOVIMENTO =====
#define REVOLUCOES       10     // voltas por ciclo (use 50 no uso real; 10 deixa o teste rapido)
#define PASSOS_POR_REV   200    // NEMA 17 padrao (1,8 grau/passo)
#define MICROPASSO       2      // 1/2 passo (M0=1, M1=0, M2=0)

const float velocidade_maxima_steps_s = 800;   // passos/s (2 rev/s em 1/2 passo)
const float aceleracao_steps_s2       = 400;   // passos/s2

const long  passos_por_ciclo = (long)REVOLUCOES * PASSOS_POR_REV * MICROPASSO;

// Distancia (em passos) necessaria para frear a partir da velocidade maxima:
// d = v^2 / (2 * a). Com margem de 5% para garantir a rampa completa.
const long distancia_de_desaceleracao =
    (long)((velocidade_maxima_steps_s * velocidade_maxima_steps_s) /
           (2.0 * aceleracao_steps_s2) * 1.05);

// Mude para true para inverter o sentido a cada ciclo (ida e volta)
const bool ALTERNAR_SENTIDO = false;

// ===== SIMULACAO DOS SENSORES =====
// true  = caixa sempre disponivel, fim de curso e retirada simulados por tempo
// false = usa as funcoes de leitura dos sensores reais (preencha-as abaixo)
const bool USAR_SIMULACAO = true;
const unsigned long tempo_pronto_ms = 1000;   // pausa em PRONTO (simulacao)

// ===== OBJETO DO MOTOR =====
AccelStepper motor(AccelStepper::DRIVER, STEP_PIN, DIR_PIN);

// ===== ESTADOS =====
enum ESTADOS {
  ESPERA,
  ACELERANDO,
  VELOCIDADE_CONSTANTE,
  DESACELERANDO,
  PRONTO
};

ESTADOS ESTADO = ESPERA;

int  sentido = 1;                 // +1 ou -1
unsigned long t_inicio_pronto = 0;
unsigned long t_entrada_estado = 0;   // instante em que o estado atual comecou

// ===== PROTOTIPOS =====
void atualizarLeds();
void mudarEstado(ESTADOS novo, const char* nome);
void Espera(bool caixa_disponivel);
void Aceleracao(float velocidade_atual);
void VelocidadeConstante(long passos_restantes);
void Desaceleracao(long passos_restantes, bool caixa_final_do_curso);
void Pronto(bool caixa_pega);
bool  Caixa_Disponivel();
float Velocidade_Atual();
long  Passos_Restantes();
bool  Caixa_Final_do_Curso();
bool  Caixa_Pega();

// =====================================================================
//  SETUP E LOOP
// =====================================================================
void setup() {
  Serial.begin(115200);

  // Modo 1/2 passo no DRV8825: M0 = 1, M1 = 0, M2 = 0
  pinMode(M0_PIN, OUTPUT);
  pinMode(M1_PIN, OUTPUT);
  pinMode(M2_PIN, OUTPUT);
  digitalWrite(M0_PIN, HIGH);
  digitalWrite(M1_PIN, LOW);
  digitalWrite(M2_PIN, LOW);

  // Sensor capacitivo (pull-up interno se o sensor for NPN)
  pinMode(SENSOR_CAPACITIVO_PIN, (SENSOR_NIVEL_ATIVO == LOW) ? INPUT_PULLUP : INPUT);

  // LEDs de estado
  for (int i = 0; i < 5; i++) {
    pinMode(pinos_led[i], OUTPUT);
    digitalWrite(pinos_led[i], LOW);
  }
  atualizarLeds();                         // acende o LED do estado inicial

  motor.setMinPulseWidth(2);               // DRV8825 exige >= 1,9 us
  motor.setMaxSpeed(velocidade_maxima_steps_s);
  motor.setAcceleration(aceleracao_steps_s2);

  Serial.println("Esteira iniciada");
  Serial.print("Passos por ciclo: ");            Serial.println(passos_por_ciclo);
  Serial.print("Distancia de desaceleracao: ");  Serial.println(distancia_de_desaceleracao);
}

void loop() {
  motor.run();   // gera os pulsos; nao bloqueia

  switch (ESTADO) {
    case ESPERA:
      Espera(Caixa_Disponivel());
      break;

    case ACELERANDO:
      Aceleracao(Velocidade_Atual());
      break;

    case VELOCIDADE_CONSTANTE:
      VelocidadeConstante(Passos_Restantes());
      break;

    case DESACELERANDO:
      Desaceleracao(Passos_Restantes(), Caixa_Final_do_Curso());
      break;

    case PRONTO:
      Pronto(Caixa_Pega());
      break;
  }
}

// =====================================================================
//  IMPLEMENTACAO DOS ESTADOS
// =====================================================================

// Acende apenas o LED do estado atual
void atualizarLeds() {
  // Funciona mesmo com dois estados dividindo o mesmo pino:
  // primeiro apaga todos, depois acende so o pino do estado atual.
  for (int i = 0; i < 5; i++) {
    digitalWrite(pinos_led[i], LOW);
  }
  digitalWrite(pinos_led[(int)ESTADO], HIGH);
}

void mudarEstado(ESTADOS novo, const char* nome) {
  ESTADO = novo;
  t_entrada_estado = millis();
  atualizarLeds();
  Serial.print("Estado: ");
  Serial.println(nome);
}

// Aguarda uma caixa e inicia o movimento
void Espera(bool caixa_disponivel) {
  if (caixa_disponivel) {
    motor.move(sentido * passos_por_ciclo);   // posicao relativa
    mudarEstado(ACELERANDO, "ACELERANDO");
  }
}

// Acelera ate ~95% da velocidade maxima
void Aceleracao(float velocidade_atual) {
  if (fabs(velocidade_atual) >= velocidade_maxima_steps_s * 0.95) {
    mudarEstado(VELOCIDADE_CONSTANTE, "VELOCIDADE_CONSTANTE");
  }
  // Caso o percurso seja curto e nunca chegue na velocidade maxima,
  // vai direto para a desaceleracao quando faltar pouco.
  else if (labs(Passos_Restantes()) <= distancia_de_desaceleracao) {
    mudarEstado(DESACELERANDO, "DESACELERANDO");
  }
}

// Mantem a velocidade ate chegar no ponto de desaceleracao
// (a propria AccelStepper freia no ponto certo ao se aproximar do alvo)
void VelocidadeConstante(long passos_restantes) {
  if (labs(passos_restantes) <= distancia_de_desaceleracao) {
    mudarEstado(DESACELERANDO, "DESACELERANDO");
  }
}

// Espera o motor chegar ao alvo e parar
void Desaceleracao(long passos_restantes, bool caixa_final_do_curso) {
  if (passos_restantes == 0 && caixa_final_do_curso) {
    t_inicio_pronto = millis();
    mudarEstado(PRONTO, "PRONTO");
  }
}

// Caixa no destino: aguarda ser retirada para reiniciar o ciclo
void Pronto(bool caixa_pega) {
  bool liberado = USAR_SIMULACAO
                    ? (millis() - t_inicio_pronto >= tempo_pronto_ms)
                    : caixa_pega;

  if (liberado) {
    if (ALTERNAR_SENTIDO) sentido = -sentido;
    mudarEstado(ESPERA, "ESPERA");
  }
}

// =====================================================================
//  RETORNO DOS SENSORES
//  Troque o conteudo destas funcoes por leituras reais (digitalRead,
//  analogRead...) e ponha USAR_SIMULACAO = false.
// =====================================================================
bool Caixa_Disponivel() {
  // Sensor capacitivo com filtro (debounce): so muda quando o sinal
  // fica estavel por tempo_debounce_ms.
  static bool leitura_anterior = false;
  static bool leitura_estavel  = false;
  static unsigned long t_mudanca = 0;

  bool leitura = (digitalRead(SENSOR_CAPACITIVO_PIN) == SENSOR_NIVEL_ATIVO);

  if (leitura != leitura_anterior) {
    leitura_anterior = leitura;
    t_mudanca = millis();
  }
  if (millis() - t_mudanca >= tempo_debounce_ms) {
    leitura_estavel = leitura;
  }
  return leitura_estavel;          // true = caixa detectada
}

float Velocidade_Atual() {
  return motor.speed();            // passos/s
}

long Passos_Restantes() {
  return motor.distanceToGo();     // passos ate o alvo
}

bool Caixa_Final_do_Curso() {
  return true;                     // simulado: fim de curso ativado
}

bool Caixa_Pega() {
  return true;                     // simulado: caixa retirada
}