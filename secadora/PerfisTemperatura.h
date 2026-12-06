
#ifndef PERFIS_TEMPERATURA_H
#define PERFIS_TEMPERATURA_H

#include <Arduino.h>

// ================= PINOS =================

#define PINO_VOLTAR  D6
#define PINO_AVANCAR D7

#define PINO_LED1    D0
#define PINO_LED2    D4

#define TEMPO_DEBOUNCE 50UL

// ================= PERFIS =================

struct PerfilTemperatura {
  const char* nome;
  double alvoAr;
  float inicioRampa;
  float maxBloco;
};

static const PerfilTemperatura perfis[] = {
  {"PLA",  45.0, 65.0, 75.0},
  {"PETG", 60.0, 70.0, 80.0},
  {"ABS",  70.0, 75.0, 85.0}
};

#define TOTAL_PERFIS (sizeof(perfis) / sizeof(perfis[0]))

static uint8_t perfilAtual = 0;

// ================= PONTEIROS =================

static double* ptrAlvo = nullptr;
static float* ptrRampa = nullptr;
static float* ptrMaxBloco = nullptr;
static double* ptrSetpoint = nullptr;

// ================= ESTRUTURA BOTAO =================

struct BotaoPerfil {
  uint8_t pino;
  bool ultimaLeitura;
  bool estadoEstavel;
  unsigned long ultimaMudanca;
};

static BotaoPerfil botaoVoltar = {
  PINO_VOLTAR, HIGH, HIGH, 0
};

static BotaoPerfil botaoAvancar = {
  PINO_AVANCAR, HIGH, HIGH, 0
};

// ================= LEITURA DOS BOTOES =================

static bool verificarBotaoPerfil(
  BotaoPerfil &botao,
  unsigned long agora
) {

  bool leitura = digitalRead(botao.pino);

  // Detecta mudança elétrica
  if (leitura != botao.ultimaLeitura) {

    botao.ultimaLeitura = leitura;
    botao.ultimaMudanca = agora;
  }

  // Aguarda estabilização
  if (agora - botao.ultimaMudanca >= TEMPO_DEBOUNCE) {

    if (leitura != botao.estadoEstavel) {

      botao.estadoEstavel = leitura;

      // Aciona somente quando pressionado
      if (leitura == LOW) {

        Serial.print("CLIQUE DETECTADO: D");
        Serial.println(botao.pino);

        return true;
      }
    }
  }

  return false;
}

// ================= APLICAR PERFIL =================

static void aplicarPerfilTemperatura() {

  if (ptrAlvo == nullptr ||
      ptrRampa == nullptr ||
      ptrMaxBloco == nullptr ||
      ptrSetpoint == nullptr) {
    return;
  }

  *ptrAlvo = perfis[perfilAtual].alvoAr;

  *ptrRampa = perfis[perfilAtual].inicioRampa;

  *ptrMaxBloco = perfis[perfilAtual].maxBloco;

  *ptrSetpoint = *ptrAlvo;

  // Indicacao dos LEDs
  digitalWrite(PINO_LED1,
    (perfilAtual == 0 || perfilAtual == 2) ? HIGH : LOW);

  digitalWrite(PINO_LED2,
    (perfilAtual == 1 || perfilAtual == 2) ? HIGH : LOW);

  // Informacoes no monitor serial
  Serial.println();
  Serial.println("====== PERFIL ATIVO ======");

  Serial.print("Material: ");
  Serial.println(perfis[perfilAtual].nome);

  Serial.print("Alvo do ar: ");
  Serial.println(*ptrAlvo);

  Serial.print("Inicio da rampa: ");
  Serial.println(*ptrRampa);

  Serial.print("Maximo do bloco: ");
  Serial.println(*ptrMaxBloco);

  Serial.println("==========================");
}

// ================= INICIALIZACAO =================

static void iniciarPerfisTemperatura(
  double &alvo,
  float &rampa,
  float &maxBloco,
  double &setpoint
) {

  ptrAlvo = &alvo;
  ptrRampa = &rampa;
  ptrMaxBloco = &maxBloco;
  ptrSetpoint = &setpoint;

  // Entradas dos botoes
  pinMode(PINO_VOLTAR, INPUT_PULLUP);
  pinMode(PINO_AVANCAR, INPUT_PULLUP);

  // Saidas dos LEDs
  pinMode(PINO_LED1, OUTPUT);
  pinMode(PINO_LED2, OUTPUT);

  digitalWrite(PINO_LED1, LOW);
  digitalWrite(PINO_LED2, LOW);

  // Inicializa estados reais dos botoes
  unsigned long agora = millis();

  botaoVoltar.ultimaLeitura =
    digitalRead(PINO_VOLTAR);

  botaoVoltar.estadoEstavel =
    botaoVoltar.ultimaLeitura;

  botaoVoltar.ultimaMudanca = agora;

  botaoAvancar.ultimaLeitura =
    digitalRead(PINO_AVANCAR);

  botaoAvancar.estadoEstavel =
    botaoAvancar.ultimaLeitura;

  botaoAvancar.ultimaMudanca = agora;

  // Inicia com PLA
  perfilAtual = 0;

  aplicarPerfilTemperatura();

  Serial.println("BOTOES INICIALIZADOS");
  Serial.println("D6 = VOLTAR");
  Serial.println("D7 = AVANCAR");
}

// ================= ATUALIZACAO =================

static void atualizarPerfisTemperatura() {

  unsigned long agora = millis();

  // Verifica os dois botoes
  bool avancar = verificarBotaoPerfil(
    botaoAvancar, agora
  );

  bool voltar = verificarBotaoPerfil(
    botaoVoltar, agora
  );

  // Proximo perfil
  if (avancar && !voltar) {

    perfilAtual++;

    if (perfilAtual >= TOTAL_PERFIS) {
      perfilAtual = 0;
    }

    aplicarPerfilTemperatura();
  }

  // Perfil anterior
  else if (voltar && !avancar) {

    if (perfilAtual == 0) {
      perfilAtual = TOTAL_PERFIS - 1;
    } else {
      perfilAtual--;
    }

    aplicarPerfilTemperatura();
  }

  // Se os dois forem pressionados juntos,
  // nenhum perfil sera alterado.
}

#endif
