
#ifndef SERVIDOR_WEB_H
#define SERVIDOR_WEB_H

#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>

// ================= REDE WIFI =================

#define WIFI_NOME "DryFilaBox"
#define WIFI_SENHA "dryfila123"

static ESP8266WebServer servidor(80);

// ================= DADOS RECEBIDOS DO INO =================

struct DadosWeb {
  float ar;
  float bloco;
  float alvo;
  float rampa;
  float maxBloco;

  float potencia;

  int adc;
  int fanPWM;
  int fanPercent;

  const char* material;

  bool dsOK;
  bool ntcOK;
  bool aquecedorLigado;
};

static DadosWeb dadosAtuais = {
  0, 0, 0, 0, 0,
  0,
  0, 0, 0,
  "Aguardando",
  false, false, false
};

// ================= PAGINA WEB =================

static const char PAGINA_WEB[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="pt-BR">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">

<title>DryFilaBox</title>

<style>

* {
  box-sizing: border-box;
}

body {
  margin: 0;
  padding: 16px;
  background: #10141c;
  color: white;
  font-family: Arial, sans-serif;
}

.container {
  max-width: 600px;
  margin: auto;
}

.topo {
  display: flex;
  justify-content: space-between;
  align-items: center;
  margin-bottom: 20px;
}

h1 {
  font-size: 25px;
  margin: 0;
}

.conectado {
  color: #4ade80;
  font-size: 12px;
}

.perfil {
  background: #202938;
  padding: 20px;
  border-radius: 15px;
  margin-bottom: 15px;
}

.perfil small {
  color: #9ca3af;
}

.material {
  font-size: 30px;
  font-weight: bold;
  color: #4ade80;
  margin-top: 8px;
}

.grid {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 12px;
}

.card {
  background: #202938;
  padding: 18px;
  border-radius: 15px;
}

.card small {
  color: #9ca3af;
  font-size: 12px;
}

.valor {
  font-size: 29px;
  font-weight: bold;
  margin-top: 10px;
}

.unidade {
  font-size: 14px;
  color: #9ca3af;
}

.info {
  background: #202938;
  padding: 18px;
  border-radius: 15px;
  margin-top: 15px;
}

.linha {
  display: flex;
  justify-content: space-between;
  padding: 10px 0;
  border-bottom: 1px solid #374151;
  font-size: 14px;
}

.linha:last-child {
  border: none;
}

.ok {
  color: #4ade80;
}

.erro {
  color: #f87171;
}

.atualizacao {
  text-align: center;
  color: #9ca3af;
  font-size: 11px;
  margin-top: 20px;
}

@media(max-width:350px) {
  .valor {
    font-size: 23px;
  }
}

</style>
</head>

<body>

<div class="container">

  <div class="topo">
    <h1>DryFilaBox</h1>
    <span class="conectado" id="conexao">● ONLINE</span>
  </div>

  <div class="perfil">
    <small>MATERIAL SELECIONADO</small>
    <div class="material" id="material">---</div>
    <small>Perfil de secagem ativo</small>
  </div>

  <div class="grid">

    <div class="card">
      <small>TEMPERATURA DO AR</small>
      <div class="valor">
        <span id="ar">--</span>
        <span class="unidade">°C</span>
      </div>
      <small>Alvo: <span id="alvo">--</span> °C</small>
    </div>

    <div class="card">
      <small>TEMPERATURA DO BLOCO</small>
      <div class="valor">
        <span id="bloco">--</span>
        <span class="unidade">°C</span>
      </div>
      <small>Máximo: <span id="maxBloco">--</span> °C</small>
    </div>

    <div class="card">
      <small>POTÊNCIA AQUECEDOR</small>
      <div class="valor">
        <span id="potencia">--</span>
        <span class="unidade">%</span>
      </div>
    </div>

    <div class="card">
      <small>VENTOINHA</small>
      <div class="valor">
        <span id="fan">--</span>
        <span class="unidade">%</span>
      </div>
    </div>

  </div>

  <div class="info">

    <strong>MONITORAMENTO</strong>

    <div class="linha">
      <span>DS18B20</span>
      <strong id="ds">---</strong>
    </div>

    <div class="linha">
      <span>NTC</span>
      <strong id="ntc">---</strong>
    </div>

    <div class="linha">
      <span>Aquecedor</span>
      <strong id="heater">---</strong>
    </div>

    <div class="linha">
      <span>ADC do NTC</span>
      <strong id="adc">---</strong>
    </div>

    <div class="linha">
      <span>Início da rampa</span>
      <strong><span id="rampa">--</span> °C</strong>
    </div>

    <div class="linha">
      <span>PWM da ventoinha</span>
      <strong id="fanPWM">---</strong>
    </div>

  </div>

  <div class="atualizacao">
    Atualização automática a cada 1 segundo
    <br>
    Última atualização: <span id="hora">--</span>
  </div>

</div>

<script>

function atualizar() {

  fetch('/dados', { cache: 'no-store' })

    .then(response => {
      if (!response.ok) {
        throw new Error('Falha HTTP');
      }

      return response.json();
    })

    .then(d => {

      // Conexão
      const conexao = document.getElementById('conexao');

      conexao.textContent = '● ONLINE';
      conexao.style.color = '#4ade80';

      // Material
      document.getElementById('material').textContent =
        d.material;

      // Temperatura do ar
      document.getElementById('ar').textContent =
        d.dsOK ? Number(d.ar).toFixed(1) : 'ERRO';

      document.getElementById('alvo').textContent =
        Number(d.alvo).toFixed(1);

      // Temperatura do bloco
      document.getElementById('bloco').textContent =
        d.ntcOK ? Number(d.bloco).toFixed(1) : 'ERRO';

      document.getElementById('maxBloco').textContent =
        Number(d.maxBloco).toFixed(1);

      // Potência
      document.getElementById('potencia').textContent =
        Number(d.potencia).toFixed(0);

      // Ventoinha
      document.getElementById('fan').textContent =
        d.fanPercent;

      document.getElementById('fanPWM').textContent =
        d.fanPWM;

      // ADC
      document.getElementById('adc').textContent =
        d.adc;

      // Rampa
      document.getElementById('rampa').textContent =
        Number(d.rampa).toFixed(1);

      // Sensores
      document.getElementById('ds').textContent =
        d.dsOK ? 'NORMAL' : 'FALHA';

      document.getElementById('ntc').textContent =
        d.ntcOK ? 'NORMAL' : 'FALHA';

      // Aquecedor
      document.getElementById('heater').textContent =
        d.aquecedorLigado ? 'LIGADO' : 'DESLIGADO';

      // Cores
      document.getElementById('ds').className =
        d.dsOK ? 'ok' : 'erro';

      document.getElementById('ntc').className =
        d.ntcOK ? 'ok' : 'erro';

      document.getElementById('heater').className =
        d.aquecedorLigado ? 'ok' : 'erro';

      // Horário da atualização
      document.getElementById('hora').textContent =
        new Date().toLocaleTimeString();

    })

    .catch(() => {

      const conexao = document.getElementById('conexao');

      conexao.textContent = '● SEM RESPOSTA';
      conexao.style.color = '#f87171';

    });
}

// Atualização automática
setInterval(atualizar, 1500);

// Primeira leitura imediata
atualizar();

</script>

</body>
</html>
)rawliteral";

// ================= INICIALIZAR SERVIDOR =================

static void iniciarServidorWeb() {

  WiFi.mode(WIFI_AP);

  WiFi.softAP(
    WIFI_NOME,
    WIFI_SENHA
  );

  servidor.on("/", HTTP_GET, []() {

    servidor.sendHeader("Cache-Control", "no-store");

    servidor.send_P(
      200,
      "text/html",
      PAGINA_WEB
    );
  });

  // ================= API DOS SENSORES =================

  servidor.on("/dados", HTTP_GET, []() {

    String json;
    json.reserve(350);

    json = "{";

    json += "\"ar\":" + String(dadosAtuais.ar, 2) + ",";
    json += "\"bloco\":" + String(dadosAtuais.bloco, 2) + ",";
    json += "\"alvo\":" + String(dadosAtuais.alvo, 2) + ",";
    json += "\"rampa\":" + String(dadosAtuais.rampa, 2) + ",";
    json += "\"maxBloco\":" + String(dadosAtuais.maxBloco, 2) + ",";

    json += "\"potencia\":" + String(dadosAtuais.potencia, 1) + ",";

    json += "\"adc\":" + String(dadosAtuais.adc) + ",";
    json += "\"fanPWM\":" + String(dadosAtuais.fanPWM) + ",";
    json += "\"fanPercent\":" + String(dadosAtuais.fanPercent) + ",";

    json += "\"material\":\"";
    json += dadosAtuais.material ? dadosAtuais.material : "Aguardando";
    json += "\",";

    json += "\"dsOK\":";
    json += dadosAtuais.dsOK ? "true" : "false";
    json += ",";

    json += "\"ntcOK\":";
    json += dadosAtuais.ntcOK ? "true" : "false";
    json += ",";

    json += "\"aquecedorLigado\":";
    json += dadosAtuais.aquecedorLigado ? "true" : "false";

    json += "}";

    servidor.sendHeader("Cache-Control", "no-store");

    servidor.send(
      200,
      "application/json",
      json
    );
  });

  servidor.begin();

  Serial.println();
  Serial.println("Servidor web iniciado!");
  Serial.print("WiFi: ");
  Serial.println(WIFI_NOME);
  Serial.print("Senha: ");
  Serial.println(WIFI_SENHA);
  Serial.println("Endereco: http://192.168.4.1");
}

// ================= ATUALIZAR DADOS =================

static void atualizarDadosWeb(
  const DadosWeb &dados
) {

  dadosAtuais = dados;
}

// ================= ATENDER CLIENTES =================

static void processarServidorWeb() {

  servidor.handleClient();
}

#endif
