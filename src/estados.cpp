#include <Arduino.h>
#include <ESP_FlexyStepper.h>
#include <micro_ros_platformio.h>
#include <rcl/rcl.h>
#include <rcl/error_handling.h>
#include <rclc/rclc.h>
#include <std_msgs/msg/float32.h>

// ---------------------------------------------------------------
// IMPORTANTE: o transporte micro-ROS usa a Serial (USB).
// Por isso NENHUM Serial.print pode ser usado para debug.
// O debug sai pela Serial2 (RX2=16, TX2=17) -> use um adaptador USB-serial.
// ---------------------------------------------------------------
#define DEBUG Serial2

// Pinos de conexão
const int MOTOR_STEP_PIN = 19;
const int MOTOR_DIRECTION_PIN = 18;

// Objetos do motor e do micro-ROS
ESP_FlexyStepper stepper;

rcl_publisher_t publisher;
std_msgs__msg__Float32 msg;
rclc_support_t support;
rcl_allocator_t allocator;
rcl_node_t node;
bool microros_ok = false;

// Estados do sistema
enum ESTADOS {
  ESPERA,
  ACELERANDO,
  VELOCIDADE_CONSTANTE,
  DESACELERANDO,
  PRONTO
};

ESTADOS ESTADO = ESPERA;
ESTADOS ESTADO_ANTERIOR = PRONTO;  // diferente de ESTADO para imprimir o primeiro estado

// Parâmetros de movimento
const float velocidade_mm_por_s = 20;
const float aceleracao_mm_por_s2 = 10;
const float distancia_de_parada = 200;  // mm percorridos desde o início do ciclo

// Variáveis de sensores (simulados)
bool caixa_disponivel = true;
float velocidade_atual = 0;
float distancia_de_proximidade = 0;
bool caixa_pega = true;

// Publicação periódica (não bloqueia a máquina de estados)
const unsigned long PERIODO_PUBLICACAO_MS = 100;
unsigned long ultima_publicacao = 0;

// Protótipos
void Espera(bool caixa_disponivel);
void Aceleracao(float velocidade_atual);
void VelocidadeConstante(float distancia_de_proximidade);
void Desaceleracao();
void Pronto(bool caixa_pega);

float Velocidade_Atual();
bool Caixa_Disponivel();
float Distancia_Proximidade();
bool Caixa_Pega();

void MudaEstado(ESTADOS novo);
void PublicaVelocidade();

void setup()
{
  // DEBUG.begin(115200, SERIAL_8N1, 16, 17);

  // Transporte micro-ROS pela Serial USB
  Serial.begin(115200);
  set_microros_serial_transports(Serial);
  delay(2000);  // dá tempo para o agente micro-ROS conectar

  // Motor
  stepper.connectToPins(MOTOR_STEP_PIN, MOTOR_DIRECTION_PIN);

  const float passo_por_revolucao = 200.0;
  const float milimetro_por_revolucao = 8.0;
  stepper.setStepsPerMillimeter(passo_por_revolucao / milimetro_por_revolucao);

  stepper.setSpeedInMillimetersPerSecond(velocidade_mm_por_s);
  stepper.setAccelerationInMillimetersPerSecondPerSecond(aceleracao_mm_por_s2);

  // Task em segundo plano no Core 1 do ESP32
  stepper.startAsService(1);

  // micro-ROS
  allocator = rcl_get_default_allocator();
  rcl_ret_t rc = rclc_support_init(&support, 0, NULL, &allocator);
  if (rc == RCL_RET_OK) rc = rclc_node_init_default(&node, "stepper_node", "", &support);
  if (rc == RCL_RET_OK) {
    rc = rclc_publisher_init_default(
      &publisher, &node,
      ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, Float32),
      "stepper/velocity_mm_s");
  }
  microros_ok = (rc == RCL_RET_OK);
  DEBUG.println(microros_ok ? "micro-ROS OK" : "micro-ROS FALHOU");
}

void loop()
{
  switch (ESTADO) {
    case ESPERA:
      caixa_disponivel = Caixa_Disponivel();
      Espera(caixa_disponivel);
      break;

    case ACELERANDO:
      velocidade_atual = Velocidade_Atual();
      Aceleracao(velocidade_atual);
      break;

    case VELOCIDADE_CONSTANTE:
      distancia_de_proximidade = Distancia_Proximidade();
      VelocidadeConstante(distancia_de_proximidade);
      break;

    case DESACELERANDO:
      Desaceleracao();
      break;

    case PRONTO:
      caixa_pega = Caixa_Pega();
      Pronto(caixa_pega);
      break;
  }

  PublicaVelocidade();
}

// ---------------- Utilitários ----------------
void MudaEstado(ESTADOS novo) {
  ESTADO = novo;
}

void PublicaVelocidade() {
  // Imprime o estado apenas quando ele muda
  if (ESTADO != ESTADO_ANTERIOR) {
    ESTADO_ANTERIOR = ESTADO;
    const char* nomes[] = {"ESPERA", "ACELERANDO", "VELOCIDADE CONSTANTE", "DESACELERANDO", "PRONTO"};
    DEBUG.print("Estado: ");
    DEBUG.println(nomes[ESTADO]);
  }

  if (!microros_ok) return;

  unsigned long agora = millis();
  if (agora - ultima_publicacao >= PERIODO_PUBLICACAO_MS) {
    ultima_publicacao = agora;
    msg.data = stepper.getCurrentVelocityInMillimetersPerSecond();
    rcl_publish(&publisher, &msg, NULL);
  }
}

// ---------------- Implementação dos estados ----------------
void Espera(bool caixa_disponivel) {
  if (caixa_disponivel) {
    // Zera a posição no início de cada ciclo para a distância ser relativa
    stepper.setCurrentPositionInMillimeters(0);
    stepper.startJogging(1);  // 1 = frente
    MudaEstado(ACELERANDO);
  }
}

void Aceleracao(float velocidade_atual) {
  if (velocidade_atual >= (velocidade_mm_por_s * 0.95)) {
    MudaEstado(VELOCIDADE_CONSTANTE);
  }
}

void VelocidadeConstante(float distancia_de_proximidade) {
  if (distancia_de_proximidade >= distancia_de_parada) {
    stepper.stopJogging();  // desacelera até parar
    MudaEstado(DESACELERANDO);
  }
}

void Desaceleracao() {
  // motionComplete() é mais confiável que comparar float com 0.0
  if (stepper.motionComplete()) {
    MudaEstado(PRONTO);
  }
}

void Pronto(bool caixa_pega) {
  if (caixa_pega) {
    MudaEstado(ESPERA);
  }
}

// ---------------- Retorno dos sensores ----------------
float Velocidade_Atual() {
  return stepper.getCurrentVelocityInMillimetersPerSecond();
}

bool Caixa_Disponivel() {
  return caixa_disponivel;  // TODO: ler sensor real
}

float Distancia_Proximidade() {
  return stepper.getCurrentPositionInMillimeters();
}

bool Caixa_Pega() {
  return caixa_pega;  // TODO: ler sensor real
}