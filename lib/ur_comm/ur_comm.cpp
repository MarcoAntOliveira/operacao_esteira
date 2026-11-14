/*
 * ur_comm.cpp — Implementação das funções de comunicação com o UR10 CB3
 */
#include "ur_comm.h"

static IPAddress s_ipRobo;
static uint32_t  s_timeoutMs = 2000;
static uint8_t   s_buf[1200];   // pacote real-time (1060 ou 1108 bytes)

void urBegin(IPAddress ipRobo, uint32_t timeoutMs) {
  s_ipRobo = ipRobo;
  s_timeoutMs = timeoutMs;
}

// ---------------------------------------------------------------------------
// Utilitários
// ---------------------------------------------------------------------------

// Equivalente ao struct.unpack('!d', ...) do Python: double big-endian.
// O ESP32 é little-endian, então os bytes são invertidos.
static double beDouble(const uint8_t* p) {
  uint64_t v = 0;
  for (int i = 0; i < 8; i++) v = (v << 8) | p[i];
  double d;
  memcpy(&d, &v, sizeof(d));
  return d;
}

static uint32_t beUint32(const uint8_t* p) {
  return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
         ((uint32_t)p[2] << 8)  |  (uint32_t)p[3];
}

// Lê exatamente n bytes (TCP pode entregar o pacote em pedaços — o
// recv(1060) do Python funciona "por sorte"; aqui garantimos o tamanho).
static bool lerExato(WiFiClient& c, uint8_t* dst, size_t n) {
  size_t lidos = 0;
  uint32_t t0 = millis();
  while (lidos < n) {
    if (millis() - t0 > s_timeoutMs) return false;
    int disp = c.available();
    if (disp > 0) {
      size_t pedir = min((size_t)disp, n - lidos);
      int r = (dst != nullptr) ? c.read(dst + lidos, pedir)
                               : c.read(s_buf, min(pedir, sizeof(s_buf)));
      if (r > 0) lidos += r;
    } else if (!c.connected()) {
      return false;
    } else {
      delay(1);
    }
  }
  return true;
}

// ---------------------------------------------------------------------------
// Envio de URScript (porta 30002) — equivalente ao TCP_Movimento.py
// ---------------------------------------------------------------------------
bool urEnviarSec(const String& corpo) {
  WiFiClient cli;
  if (!cli.connect(s_ipRobo, UR_PORTA_SCRIPT, s_timeoutMs)) {
    Serial.println("[UR] Falha ao conectar na porta 30002");
    return false;
  }

  // Monta o secondary program, indentando cada linha do corpo
  String prog = "sec esp_esteira():\n  ";
  for (size_t i = 0; i < corpo.length(); i++) {
    prog += corpo[i];
    if (corpo[i] == '\n') prog += "  ";
  }
  prog += "\nend\n";

  size_t enviados = cli.print(prog);
  cli.flush();
  delay(200);          // dá tempo ao controlador de processar antes de fechar
  cli.stop();

  if (enviados != prog.length()) {
    Serial.println("[UR] Envio incompleto do script");
    return false;
  }
  return true;
}

// ---------------------------------------------------------------------------
// Leitura real-time (porta 30003) — equivalente ao TCP_Telemtria.py
// ---------------------------------------------------------------------------
bool urLerEstado(UrEstado& e) {
  WiFiClient cli;
  if (!cli.connect(s_ipRobo, UR_PORTA_REALTIME, s_timeoutMs)) {
    Serial.println("[UR] Falha ao conectar na porta 30003");
    return false;
  }

  // 1) Cabeçalho: tamanho total da mensagem (int32 big-endian)
  if (!lerExato(cli, s_buf, 4)) { cli.stop(); return false; }
  uint32_t tam = beUint32(s_buf);
  if (tam < UR_TAM_MIN_PACOTE || tam > 4096) {
    Serial.printf("[UR] Tamanho de pacote inesperado: %u\n", tam);
    cli.stop();
    return false;
  }

  // 2) Resto do pacote (guarda até o tamanho do buffer, descarta o excesso)
  size_t guardar = min((size_t)tam, sizeof(s_buf)) - 4;
  bool ok = lerExato(cli, s_buf + 4, guardar);
  cli.stop();
  if (!ok) return false;

  // 3) Desempacota os campos de interesse
  e.digitalIn    = (uint32_t)beDouble(s_buf + UR_OFS_DIGITAL_IN);
  e.robotMode    = beDouble(s_buf + UR_OFS_ROBOT_MODE);
  e.digitalOut   = (uint32_t)beDouble(s_buf + UR_OFS_DIGITAL_OUT);
  e.programState = beDouble(s_buf + UR_OFS_PROGRAM_STATE);
  return true;
}

bool urLerDigitalOut(uint8_t pino, bool& valor) {
  UrEstado e;
  if (!urLerEstado(e)) return false;
  valor = (e.digitalOut >> pino) & 0x1;
  return true;
}

// ---------------------------------------------------------------------------
// Seta saída digital do robô (com confirmação opcional)
// ---------------------------------------------------------------------------
bool urSetDigitalOut(uint8_t pino, bool valor, bool verificar,
                     uint8_t tentativas) {
  String cmd = "set_standard_digital_out(" + String(pino) + ", " +
               (valor ? "True" : "False") + ")";

  for (uint8_t t = 1; t <= tentativas; t++) {
    if (urEnviarSec(cmd)) {
      if (!verificar) return true;
      delay(100);
      bool lido;
      if (urLerDigitalOut(pino, lido) && lido == valor) {
        Serial.printf("[UR] DO[%u] = %s confirmado\n", pino, valor ? "HIGH" : "LOW");
        return true;
      }
    }
    Serial.printf("[UR] Tentativa %u/%u falhou (DO[%u])\n", t, tentativas, pino);
    delay(300);
  }
  return false;
}
