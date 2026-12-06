
#include <OneWire.h>
#include <DallasTemperature.h>
#include <PID_v1.h>
#include <math.h>
#include "PerfisTemperatura.h"
#include "ServidorWeb.h"

// ================= PINOS =================

#define PINO_HEATER   D1
#define PINO_FAN      D5
#define PINO_DS18B20  D2
#define PINO_NTC      A0

// ================= TEMPERATURAS =================

double TEMP_ALVO_CAIXA = 45.0;
float TEMP_INICIO_RAMPA = 65.0;
float TEMP_MAX_BLOCO = 75.0;

uint8_t FAN_MIN_PWM = 128;
uint8_t FAN_MAX_PWM = 192;

#define HEATER_SLOT_MS 10UL

// ================= NTC CALIBRADO =================

const float R_FIXO = 60000.0;
const float R_INTERNO_NODEMCU = 320000.0;
const float NTC_NOMINAL = 25000.0;
const float TEMP_NOMINAL = 25.0;
const float COEF_BETA = 3950.0;
const float OFFSET_NTC = 0.0;

// ================= SENSOR DS18B20 =================

OneWire oneWire(PINO_DS18B20);
DallasTemperature sensorCaixa(&oneWire);

#define DS18B20_RESOLUCAO 12
#define DS18B20_TEMPO_CONVERSAO 750UL
#define DS18B20_TIMEOUT 5000UL

unsigned long tempoConversaoDS = 0;
unsigned long ultimaLeituraDSValida = 0;

bool conversaoDSPronta = false;
bool primeiraLeituraDSValida = false;

float leituraDSAtual = 999.0;

// ================= PID =================

double setpoint;
double inputCaixa;
double potenciaHeater = 0.0;

double Kp = 5.5;
double Ki = 0.18;
double Kd = 2.0;

PID meuPID(
  &inputCaixa,
  &potenciaHeater,
  &setpoint,
  Kp, Ki, Kd,
  DIRECT
);

// ================= VARIÁVEIS =================

uint32_t acumuladorPDM = 0;

unsigned long ultimoSlotPDM = 0;
unsigned long ultimaLeituraSensores = 0;

float tempCaixa = 0.0;
float tempBloco = 0.0;

int ultimoADC = 0;

uint8_t pwmFanAtual = 128;

bool sensorDSOK = false;
bool sensorNTCOK = false;

// ================= AQUECEDOR =================

inline void heaterAcionar() {
  digitalWrite(PINO_HEATER, LOW);
}

inline void heaterDesacionar() {
  digitalWrite(PINO_HEATER, HIGH);
}

// ================= PDM =================

void atualizarModuladorPDM(int potencia) {

  if (potencia <= 0) {

    acumuladorPDM = 0;
    heaterDesacionar();

  } else if (potencia >= 100) {

    acumuladorPDM = 0;
    heaterAcionar();

  } else {

    acumuladorPDM += (uint32_t)potencia;

    if (acumuladorPDM >= 100U) {

      acumuladorPDM -= 100U;
      heaterAcionar();

    } else {

      heaterDesacionar();
    }
  }
}

// ================= LEITURA DS18B20 =================

void atualizarLeituraDS18B20() {

  unsigned long agora = millis();

  // Aguarda conversão

  if (!conversaoDSPronta) {

    if (agora - tempoConversaoDS >= DS18B20_TEMPO_CONVERSAO) {

      float leitura = sensorCaixa.getTempCByIndex(0);

      // Validação da leitura

      if (leitura != DEVICE_DISCONNECTED_C &&
          !isnan(leitura) &&
          leitura > -50.0 &&
          leitura < 125.0 &&
          leitura != 85.0) {

        leituraDSAtual = leitura;

        ultimaLeituraDSValida = agora;

        primeiraLeituraDSValida = true;

      } else {

        // Mantém última leitura válida.
        // Não invalida imediatamente o sensor.

        Serial.println(
          "Falha momentanea DS18B20. Aguardando recuperacao."
        );
      }

      conversaoDSPronta = true;
    }

  } else {

    // Solicita nova conversão

    sensorCaixa.requestTemperatures();

    tempoConversaoDS = agora;

    conversaoDSPronta = false;
  }
}

// ================= LEITURA NTC =================

float lerTemperaturaBloco() {

  long soma = 0;

  for (int i = 0; i < 10; i++) {
    soma += analogRead(PINO_NTC);
    delayMicroseconds(200);
  }

  float adc = soma / 10.0;

  ultimoADC = (int)adc;

  if (adc <= 5 || adc >= 1020) {
    return 999.0;
  }

  float r_paralelo =
    R_FIXO / ((1023.0 / adc) - 1.0);

  if (r_paralelo >= R_INTERNO_NODEMCU) {
    return 999.0;
  }

  float r_ntc =
    1.0 / (
      (1.0 / r_paralelo) -
      (1.0 / R_INTERNO_NODEMCU)
    );

  if (r_ntc <= 0.0) {
    return 999.0;
  }

  float steinhart = r_ntc / NTC_NOMINAL;

  steinhart = log(steinhart);
  steinhart /= COEF_BETA;
  steinhart += 1.0 / (TEMP_NOMINAL + 273.15);
  steinhart = 1.0 / steinhart;
  steinhart -= 273.15;

  return steinhart + OFFSET_NTC;
}

// ================= SETUP =================

void setup() {

  Serial.begin(9600);
  delay(1000);

  // Aquecedor

  pinMode(PINO_HEATER, OUTPUT);
  heaterDesacionar();

  // DS18B20

  pinMode(PINO_DS18B20, INPUT_PULLUP);

  sensorCaixa.begin();

  sensorCaixa.setResolution(DS18B20_RESOLUCAO);

  sensorCaixa.setWaitForConversion(false);

  // Primeira conversão

  sensorCaixa.requestTemperatures();

  tempoConversaoDS = millis();

  conversaoDSPronta = false;
  primeiraLeituraDSValida = false;

  // Ventoinha

  pinMode(PINO_FAN, OUTPUT);

  analogWriteFreq(2000);
  analogWriteRange(255);
  analogWrite(PINO_FAN, FAN_MIN_PWM);

  // PID

  setpoint = TEMP_ALVO_CAIXA;

  meuPID.SetOutputLimits(0, 100);
  meuPID.SetMode(AUTOMATIC);
  meuPID.SetSampleTime(740);

  // Inicializa seletor de materiais

  iniciarPerfisTemperatura(
    TEMP_ALVO_CAIXA,
    TEMP_INICIO_RAMPA,
    TEMP_MAX_BLOCO,
    setpoint
  );

  // Inicializa servidor web

  iniciarServidorWeb();

  Serial.println();
  Serial.println("Dry Fila Box iniciada!");
  Serial.println("Perfis PLA / PETG / ABS ativados.");
  Serial.println("DS18B20: conversao assincrona 12 bits.");
  Serial.println("Protecao de leitura DS18B20: 5 segundos.");

  Serial.flush();
}

// ================= LOOP =================

void loop() {

  unsigned long agora = millis();

  // Atualiza DS18B20 sem bloquear

  atualizarLeituraDS18B20();

  // Seleção de material

  atualizarPerfisTemperatura();

  // Modulador PDM

  if (agora - ultimoSlotPDM >= HEATER_SLOT_MS) {

    ultimoSlotPDM = agora;

    atualizarModuladorPDM((int)potenciaHeater);
  }

  // Controle térmico

  if (agora - ultimaLeituraSensores >= 750) {

    ultimaLeituraSensores = agora;

    // Utiliza última leitura válida

    float leituraDS = leituraDSAtual;

    tempBloco = lerTemperaturaBloco();

    // ================= ESTADO DOS SENSORES =================

    sensorDSOK =
      primeiraLeituraDSValida &&
      !isnan(leituraDS) &&
      leituraDS != 999.0 &&
      leituraDS > -50.0 &&
      leituraDS < 125.0 &&
      (agora - ultimaLeituraDSValida <= DS18B20_TIMEOUT);

    sensorNTCOK =
      !isnan(tempBloco) &&
      tempBloco != 999.0 &&
      tempBloco >= 0.0;

    // ================= SEGURANÇA DS18B20 =================

    if (!sensorDSOK) {

      potenciaHeater = 0;
      acumuladorPDM = 0;
      heaterDesacionar();

      pwmFanAtual = FAN_MAX_PWM;

      Serial.println(
        "ERRO DS18B20! AQUECEDOR DESLIGADO."
      );
    }

    // ================= SEGURANÇA NTC =================

    else if (!sensorNTCOK ||
             tempBloco >= TEMP_MAX_BLOCO) {

      tempCaixa = leituraDS;

      potenciaHeater = 0;
      acumuladorPDM = 0;
      heaterDesacionar();

      pwmFanAtual = 255;

      Serial.println(
        "ALERTA NTC/BLOCO! AQUECEDOR DESLIGADO."
      );
    }

    // ================= CONTROLE NORMAL =================

    else {

      tempCaixa = leituraDS;

      inputCaixa = tempCaixa;

      meuPID.Compute();

      // Limitação de potência pela temperatura do bloco

      if (tempBloco > TEMP_INICIO_RAMPA) {

        float fatorLimite =
          (TEMP_MAX_BLOCO - tempBloco) /
          (TEMP_MAX_BLOCO - TEMP_INICIO_RAMPA);

        float tetoPotencia = constrain(
          fatorLimite * 100.0,
          0.0,
          100.0
        );

        if (potenciaHeater > tetoPotencia) {
          potenciaHeater = tetoPotencia;
        }
      }

      // Controle da ventoinha

      if (tempBloco <= 55.0) {

        pwmFanAtual = FAN_MIN_PWM;

      } else if (tempBloco >= TEMP_MAX_BLOCO) {

        pwmFanAtual = FAN_MAX_PWM;

      } else {

        pwmFanAtual = map(
          (long)tempBloco,
          55,
          (long)TEMP_MAX_BLOCO,
          FAN_MIN_PWM,
          FAN_MAX_PWM
        );
      }
    }

    // Atualiza ventoinha

    analogWrite(PINO_FAN, pwmFanAtual);

    // ================= ATUALIZA SERVIDOR WEB =================

    DadosWeb dados;

    dados.ar = tempCaixa;
    dados.bloco = tempBloco;

    dados.alvo = TEMP_ALVO_CAIXA;
    dados.rampa = TEMP_INICIO_RAMPA;
    dados.maxBloco = TEMP_MAX_BLOCO;

    dados.potencia = potenciaHeater;

    dados.adc = ultimoADC;

    dados.fanPWM = pwmFanAtual;

    dados.fanPercent = map(
      pwmFanAtual, 0, 255, 0, 100
    );

    dados.material = perfis[perfilAtual].nome;

    dados.dsOK = sensorDSOK;
    dados.ntcOK = sensorNTCOK;

    dados.aquecedorLigado =
      (digitalRead(PINO_HEATER) == LOW);

    atualizarDadosWeb(dados);

    // ================= SERIAL =================

    Serial.print("Material: ");
    Serial.print(perfis[perfilAtual].nome);

    Serial.print(" | Ar: ");
    Serial.print(tempCaixa, 1);

    Serial.print(" C | Alvo: ");
    Serial.print(TEMP_ALVO_CAIXA, 1);

    Serial.print(" C | Bloco: ");
    Serial.print(tempBloco, 1);

    Serial.print(" C (ADC: ");
    Serial.print(ultimoADC);

    Serial.print(") | PDM: ");
    Serial.print((int)potenciaHeater);

    Serial.print("% | Fan: ");
    Serial.print(map(pwmFanAtual, 0, 255, 0, 100));

    Serial.println("%");
  }

  // Processa requisições do servidor

  processarServidorWeb();

  yield();
}
