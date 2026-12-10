// ER Amostra de Sangue - firmware do esfregaço (versão corrigida)
// Placa: compilar como "Arduino Uno" (16 MHz).
// Fuses do ATmega328PB: Low = FF (cristal externo 16 MHz), High = D9, Extended = FD.
// Com o Low Fuse E2 (oscilador interno 8 MHz) todos os tempos e pulsos do servo dobram.

#include <Servo.h>

#if F_CPU != 16000000L
#error "Compile como Arduino Uno (16 MHz): a placa usa cristal de 16 MHz."
#endif

#define DEBUG 0   // 1 = mensagens na serial (PD0/PD1 precisam estar acessíveis)

#if DEBUG
  #define LOG(x)   Serial.print(x)
  #define LOGLN(x) Serial.println(x)
#else
  #define LOG(x)
  #define LOGLN(x)
#endif

Servo hemaprepServo;

// --- Pinos (Arduino -> ATmega) ---
const uint8_t PINO_SERVO     = 9;   // PB1  - net "motor"
const uint8_t PINO_BOTAO     = 2;   // PD2  - net "botão" (botão fecha para o GND)
const uint8_t PINO_POT_DELAY = A0;  // PC0  - potenciômetro de pausa (absorção)
const uint8_t PINO_POT_VELOC = A1;  // PC1  - potenciômetro de velocidade da volta

// --- Limites do MG995 ---
const int PULSO_INICIAL = 850;    // ~30 graus (repouso)
const int PULSO_FINAL   = 1780;   // ~120 graus (contato com a lâmina)

// --- Ida até o contato ---
// O MG995 leva ~0,25-0,3 s para girar 90 graus em 5 V. A rampa precisa ser
// mais lenta que isso para o servo acompanhar e não bater na lâmina.
const unsigned long TEMPO_IDA_MS   = 400;  // calibrar na bancada
const unsigned long ACOMODACAO_MS  = 100;  // folga para o braço assentar antes da pausa

// --- Pausa de absorção ---
const unsigned long PAUSA_MIN_MS = 500;    // pot no mínimo
const unsigned long PAUSA_MAX_MS = 1800;   // pot no máximo

// --- Volta (esfregaço): 90 graus = 1,571 rad, de 0,14 a 0,79 rad/s ---
const unsigned long VOLTA_LENTA_MS  = 11220;  // 1,571 / 0,14
const unsigned long VOLTA_RAPIDA_MS = 1990;   // 1,571 / 0,79

// Leitura do ADC com descarte da primeira conversão após trocar de canal
// (os potenciômetros de 100k têm impedância alta para o ADC).
int lerPot(uint8_t pino) {
  analogRead(pino);
  return analogRead(pino);
}

// Botão com pull-up: LOW = pressionado. Confirma depois do debounce.
bool botaoPressionado() {
  if (digitalRead(PINO_BOTAO) != LOW) return false;
  delay(30);
  return digitalRead(PINO_BOTAO) == LOW;
}

// Move o servo de "de" até "para" em "duracaoMs", calculando a posição
// pelo tempo decorrido. Não usa delayMicroseconds, que só é exato até 16383 us.
void moverServo(int de, int para, unsigned long duracaoMs) {
  if (duracaoMs == 0) {
    hemaprepServo.writeMicroseconds(para);
    return;
  }
  unsigned long inicio = millis();
  unsigned long decorrido;
  do {
    decorrido = millis() - inicio;
    if (decorrido > duracaoMs) decorrido = duracaoMs;
    long pulso = de + (long)(para - de) * (long)decorrido / (long)duracaoMs;
    hemaprepServo.writeMicroseconds((int)pulso);
  } while (decorrido < duracaoMs);
}

void setup() {
  pinMode(PINO_BOTAO, INPUT_PULLUP);

  // Define a posição antes do attach para o primeiro pulso já ser o de repouso
  // (sem isso o servo recebe 1500 us por um instante e dá um tranco ao ligar).
  hemaprepServo.writeMicroseconds(PULSO_INICIAL);
  hemaprepServo.attach(PINO_SERVO);

#if DEBUG
  Serial.begin(9600);
  LOGLN("--- Hemaprep (0,14 a 0,79 rad/s) ---");
#endif
}

void loop() {
  if (!botaoPressionado()) return;

  // Parâmetros lidos no início do ciclo
  unsigned long pausaMs = map(lerPot(PINO_POT_DELAY), 0, 1023, PAUSA_MIN_MS, PAUSA_MAX_MS);
  // Invertido: girar o pot para a direita deixa a volta mais rápida
  unsigned long voltaMs = map(lerPot(PINO_POT_VELOC), 0, 1023, VOLTA_LENTA_MS, VOLTA_RAPIDA_MS);

  LOGLN("\n[1/3] Ciclo iniciado");

  // Etapa 1: ida até o contato
  moverServo(PULSO_INICIAL, PULSO_FINAL, TEMPO_IDA_MS);
  delay(ACOMODACAO_MS);
  LOGLN(">> Contato realizado");

  // Etapa 2: pausa de absorção
  LOG(">> Pausa (ms): ");
  LOGLN(pausaMs);
  delay(pausaMs);

  // Etapa 3: volta controlada (esfregaço)
  LOG(">> Esfregaço (ms): ");
  LOGLN(voltaMs);
  moverServo(PULSO_FINAL, PULSO_INICIAL, voltaMs);

  LOGLN("[3/3] Ciclo finalizado");

  // Espera soltar o botão para não repetir o ciclo
  while (digitalRead(PINO_BOTAO) == LOW) {}
  delay(200);
}
