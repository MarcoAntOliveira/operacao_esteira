/*
 * ur_comm.h — Comunicação TCP/IP ESP32 <-> UR10 CB3 (Universal Robots)
 *
 * Duas interfaces do controlador CB3 são usadas (mesmas dos scripts Python):
 *   - 30002 (Secondary): recebe URScript em texto. O ESP envia um
 *     "secondary program" (sec ... end), que roda EM PARALELO ao programa
 *     principal do PolyScope, sem interrompê-lo. Só aceita comandos sem
 *     movimento (ex.: set_standard_digital_out) — exatamente o caso aqui.
 *     ATENÇÃO: um script comum (sem "sec") ABORTA o programa em execução.
 *   - 30003 (Real-time, 125 Hz): pacote binário big-endian (igual ao
 *     TCP_Telemtria.py). Usado só para LER o estado das saídas digitais
 *     (offset 1044) e confirmar o handshake com o robô.
 */
#pragma once
#include <Arduino.h>
#include <WiFi.h>   // WiFiClient também funciona sobre ETH (mesma pilha lwIP)

// ---------------- Portas e offsets (CB3, firmware >= 3.2) ----------------
#define UR_PORTA_SCRIPT        30002
#define UR_PORTA_REALTIME      30003
#define UR_TAM_MIN_PACOTE      1060   // 3.2–3.4: 1060 B | 3.5+: 1108 B
#define UR_OFS_DIGITAL_IN      684    // double: máscara de bits das entradas
#define UR_OFS_ROBOT_MODE      756    // double
#define UR_OFS_DIGITAL_OUT     1044   // double: máscara de bits das saídas
#define UR_OFS_PROGRAM_STATE   1052   // double: 1 = parado, 2 = rodando, ...

struct UrEstado {
  uint32_t digitalIn;     // bits 0–7 standard, 8–15 configurable, 16–17 tool
  uint32_t digitalOut;    // idem
  double   robotMode;
  double   programState;
};

// Define o IP do robô e o timeout (ms) das operações de socket
void urBegin(IPAddress ipRobo, uint32_t timeoutMs = 2000);

// Envia linhas de URScript empacotadas num "sec" program (não para o robô).
// 'corpo' pode ter várias linhas separadas por '\n'.
bool urEnviarSec(const String& corpo);

// Seta uma saída digital padrão (0–7) do robô. Se 'verificar' = true,
// relê o estado pela porta 30003 e tenta até 'tentativas' vezes.
bool urSetDigitalOut(uint8_t pino, bool valor, bool verificar = true,
                     uint8_t tentativas = 3);

// Lê um pacote da interface real-time (30003) e extrai o estado
bool urLerEstado(UrEstado& estado);

// Atalho: lê uma saída digital do robô. Retorna false se falhou a leitura.
bool urLerDigitalOut(uint8_t pino, bool& valor);
