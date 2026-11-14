
#define DIR 12
#define STEP 13

// ===== CONFIGURACOES =====

// Velocidades em RPM
const float velocidadeInicialRPM = 60.0;
const float velocidadeMaximaRPM = 320.0;

// Tempos em segundos
const float tempoAceleracao = 1.5;
const float tempoVelocidadeMaxima = 3.0;
const float tempoDesaceleracao = 1.5;
const float tempoParado = 1.0;

// Motor NEMA17 e DRV8825
const int passosPorVolta = 200;
const int microstepping = 32;

// ===== CALCULO DA VELOCIDADE =====

float calcularRPM(float tempo) {

  // Aceleracao
  if (tempo < tempoAceleracao) {
    float progresso = tempo / tempoAceleracao;

    return velocidadeInicialRPM +
      (velocidadeMaximaRPM - velocidadeInicialRPM)
      * progresso;
  }

  // Velocidade maxima constante
  if (tempo < tempoAceleracao +
              tempoVelocidadeMaxima) {
    return velocidadeMaximaRPM;
  }

  // Desaceleracao
  float tempoDecorrido = tempo -
    tempoAceleracao - tempoVelocidadeMaxima;

  float progresso = tempoDecorrido /
    tempoDesaceleracao;

  return velocidadeMaximaRPM -
    (velocidadeMaximaRPM - velocidadeInicialRPM)
    * progresso;
}

// ===== CONTROLE DO MOTOR =====

void girar(bool sentido) {

  digitalWrite(DIR, sentido);
  digitalWrite(STEP, LOW);

  delayMicroseconds(10);

  float tempoTotal =
    tempoAceleracao +
    tempoVelocidadeMaxima +
    tempoDesaceleracao;

  unsigned long duracao =
    (unsigned long)(tempoTotal * 1000000.0);

  unsigned long inicio = micros();
  unsigned long proximoPulso = inicio;

  while ((unsigned long)(micros() - inicio)
          < duracao) {

    unsigned long agora = micros();

    if ((long)(agora - proximoPulso) >= 0) {

      float tempo =
        (agora - inicio) / 1000000.0;

      float rpm = calcularRPM(tempo);

      float frequencia =
        rpm * passosPorVolta *
        microstepping / 60.0;

      unsigned long intervalo =
        (unsigned long)(1000000.0 / frequencia);

      // Pulso STEP
      digitalWrite(STEP, HIGH);
      delayMicroseconds(3);
      digitalWrite(STEP, LOW);

      proximoPulso = agora + intervalo;
    }
  }
}

// ===== INICIALIZACAO =====

void setup() {
  pinMode(DIR, OUTPUT);
  pinMode(STEP, OUTPUT);

  digitalWrite(STEP, LOW);
}

// ===== CICLO PRINCIPAL =====

void loop() {

  // Gira no primeiro sentido
  girar(HIGH);

  // Pausa
  delay((unsigned long)(tempoParado * 1000));

  // Gira no sentido contrario
  girar(LOW);

  // Pausa
  delay((unsigned long)(tempoParado * 1000));
}
