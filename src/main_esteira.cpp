/*
 * main_esteira.ino — Esteira industrial (ESP32) + UR10 CB3
 *
 * Função do ESP32: controlar a esteira e AVISAR o robô que há uma caixa
 * pronta, setando uma saída digital do robô (DO[UR_DO_LIBERA]) para HIGH.
 * O ESP não comanda nenhum movimento do robô.
 *
 * Handshake (o programa do robô no PolyScope deve seguir isto):
 *   1. ESP detecta caixa no fim da esteira -> para o motor -> DO[0] = HIGH
 *   2. Robô:  Wait digital_out[0] = HI
 *             ... pega a caixa ...
 *             Set digital_out[0] = LO      <- "já peguei, pode continuar"
 *             ... paletiza ...
 *   3. ESP lê DO[0] = LOW (porta 30003) e sensor livre -> religa a esteira
 *
 * Rede: ESP32 e robô na mesma sub-rede do laboratório (192.168.0.x).
 *   - USAR_ETHERNET 0 -> Wi-Fi (roteador do lab ligado ao mesmo switch do robô)
 *   - USAR_ETHERNET 1 -> cabo, placa WT32-ETH01 (PHY LAN8720)
 *
 * Arquivos (mesma pasta, que deve se chamar "main_esteira"):
 *   main_esteira.ino, ur_comm.h, ur_comm.cpp
 */
#include "ur_comm.h"
#include <Arduino.h>
// ============================ CONFIGURAÇÃO =================================
#define USAR_ETHERNET 0

// --- Wi-Fi (se USAR_ETHERNET = 0) ---
const char* WIFI_SSID  = "REDE_DO_LAB";
const char* WIFI_SENHA = "SENHA_DO_LAB";

// --- IPs (fixos, mesma sub-rede do robô) ---
IPAddress IP_ROBO (192, 168, 0, 10);
IPAddress IP_ESP  (192, 168, 0, 50);   // escolha um IP livre na rede
IPAddress GATEWAY (192, 168, 0, 1);
IPAddress MASCARA (255, 255, 255, 0);

// --- Pinos do ESP32 (ajuste ao seu hardware) ---
const uint8_t PINO_SENSOR_CAIXA = 33;    // sensor IR/indutivo no fim da esteira
const bool    SENSOR_ATIVO      = LOW;   // nível lido quando HÁ caixa
const uint8_t PINO_MOTOR        = 32;    // relé/driver do motor da esteira
const bool    MOTOR_LIGADO      = HIGH;

// --- Robô ---
const uint8_t  UR_DO_LIBERA       = 0;     // saída digital usada como flag
const uint32_t PERIODO_LEITURA_MS = 200;   // polling do estado do robô
const uint32_t DEBOUNCE_MS        = 50;
// ===========================================================================

#if USAR_ETHERNET
  #include <ETH.h>
  static volatile bool ethOk = false;
  static void eventoRede(arduino_event_id_t ev) {
    if (ev == ARDUINO_EVENT_ETH_GOT_IP)        ethOk = true;
    if (ev == ARDUINO_EVENT_ETH_DISCONNECTED)  ethOk = false;
  }
#endif

enum Estado { ESTEIRA_RODANDO, LIBERANDO_ROBO, AGUARDANDO_ROBO };
Estado estado = ESTEIRA_RODANDO;

// ------------------------------- Rede --------------------------------------
bool redeOk() {
#if USAR_ETHERNET
  return ethOk;
#else
  return WiFi.status() == WL_CONNECTED;
#endif
}

void iniciarRede() {
#if USAR_ETHERNET
  WiFi.onEvent(eventoRede);
  #if ESP_ARDUINO_VERSION_MAJOR >= 3
    ETH.begin(ETH_PHY_LAN8720, 1, 23, 18, 16, ETH_CLOCK_GPIO0_IN);
  #else
    ETH.begin(1, 16, 23, 18, ETH_PHY_LAN8720, ETH_CLOCK_GPIO0_IN);
  #endif
  ETH.config(IP_ESP, GATEWAY, MASCARA);
  Serial.print("Aguardando Ethernet");
#else
  WiFi.mode(WIFI_STA);
  WiFi.config(IP_ESP, GATEWAY, MASCARA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_SENHA);
  Serial.print("Conectando Wi-Fi");
#endif
  while (!redeOk()) { delay(500); Serial.print("."); }
  Serial.println("\nRede OK");
}

// ------------------------------ Esteira ------------------------------------
void motor(bool ligar) {
  digitalWrite(PINO_MOTOR, ligar ? MOTOR_LIGADO : !MOTOR_LIGADO);
}

// Sensor com debounce: só muda de estado após DEBOUNCE_MS estável
bool caixaPresente() {
  static bool estavel = false, ultimo = false;
  static uint32_t tMudanca = 0;
  bool agora = (digitalRead(PINO_SENSOR_CAIXA) == SENSOR_ATIVO);
  if (agora != ultimo) { ultimo = agora; tMudanca = millis(); }
  if (millis() - tMudanca >= DEBOUNCE_MS) estavel = ultimo;
  return estavel;
}

// ------------------------------- Setup -------------------------------------
void setup() {
  Serial.begin(115200);
  pinMode(PINO_SENSOR_CAIXA, INPUT_PULLUP);
  pinMode(PINO_MOTOR, OUTPUT);
  motor(false);

  iniciarRede();
  urBegin(IP_ROBO);

  // Garante a flag em LOW antes de começar
  while (!urSetDigitalOut(UR_DO_LIBERA, false)) {
    Serial.println("Robô não responde, tentando de novo...");
    delay(1000);
  }

  motor(true);
  Serial.println("Esteira rodando");
}

// -------------------------------- Loop -------------------------------------
void loop() {
  static uint32_t tUltimaLeitura = 0;
  bool caixa = caixaPresente();

  if (!redeOk()) {                       // perdeu a rede: para por segurança
    motor(false);
    Serial.println("Rede caiu — esteira parada");
    delay(1000);
    return;
  }

  switch (estado) {

    case ESTEIRA_RODANDO:
      motor(true);
      if (caixa) {
        motor(false);
        Serial.println("Caixa detectada -> esteira parada");
        estado = LIBERANDO_ROBO;
      }
      break;

    case LIBERANDO_ROBO:
      if (urSetDigitalOut(UR_DO_LIBERA, true)) {
        Serial.println("Robô liberado (DO = HIGH)");
        estado = AGUARDANDO_ROBO;
      } else {
        delay(1000);                     // tenta de novo no próximo loop
      }
      break;

    case AGUARDANDO_ROBO:
      if (millis() - tUltimaLeitura >= PERIODO_LEITURA_MS) {
        tUltimaLeitura = millis();
        bool flag;
        if (urLerDigitalOut(UR_DO_LIBERA, flag) && !flag && !caixa) {
          Serial.println("Robô pegou a caixa -> esteira religada");
          estado = ESTEIRA_RODANDO;
        }
      }
      break;
  }
}
