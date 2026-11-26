#include "thingProperties.h"
#include <ESP32Servo.h>
#include <WiFi.h>
#include <ArduinoHttpClient.h>

// CONFIGURACAO DO SITE
const char servidor[] = "10.43.118.93";
const int porta = 3000;

WiFiClient clienteSite;
HttpClient httpSite(clienteSite, servidor, porta);

unsigned long ultimoEnvioSite = 0;
const unsigned long intervaloSite = 3000;

// PINOS
#define TRIG1 18
#define ECHO1 19

#define TRIG2 25
#define ECHO2 26

#define PIR 27
#define SERVO_PIN 13

Servo motor;

// LIMITES DE DISTANCIA
const float limiteLixo = 15.0;
const float limiteCheio = 5.0;
const float limiteAlerta = 10.0;

// CONFIGURACOES DE TEMPO
const unsigned long tempoCalibracao = 60000;
const unsigned long tempoMotor = 1500;
const unsigned long intervaloSensor = 200;

// VARIAVEIS INTERNAS
bool acionado = false;
bool motorGirando = false;
bool lerSensor1 = true;

unsigned long inicioPIR = 0;
unsigned long inicioMotor = 0;
unsigned long ultimaLeitura = 0;

unsigned long pulso1 = 0;
unsigned long pulso2 = 0;

float lixo = -1;
float nivel = -1;

// ENVIAR DADOS PARA O SITE
void enviarSite(float distancia, bool alerta) {

  if (WiFi.status() != WL_CONNECTED) {

    Serial.println("SITE: WI-FI DESCONECTADO");
    return;
  }

  String json = "{\"distancia\":";

  json += String(distancia, 2);
  json += ",\"alerta\":";
  json += (alerta ? "true" : "false");
  json += "}";

  httpSite.setHttpResponseTimeout(1500);

  int envio = httpSite.post(
    "/api/bia",
    "application/json",
    json
  );

  if (envio != 0) {

    Serial.print("SITE: ERRO DE CONEXAO: ");
    Serial.println(envio);

    httpSite.stop();
    return;
  }

  int resposta = httpSite.responseStatusCode();

  Serial.print("Resposta do servidor: ");
  Serial.println(resposta);

  if (resposta == 200) {

    Serial.println("SITE: DADOS ENVIADOS COM SUCESSO");

  } else {

    Serial.println("SITE: FALHA NO ENVIO");
  }

  httpSite.stop();
}

// MEDIR DISTANCIA
float medirDistancia(int trig, int echo,
                     unsigned long &pulso) {

  digitalWrite(trig, LOW);
  delayMicroseconds(5);

  digitalWrite(trig, HIGH);
  delayMicroseconds(10);

  digitalWrite(trig, LOW);

  pulso = pulseIn(echo, HIGH, 40000);

  if (pulso == 0) {
    return -1;
  }

  float distancia = pulso * 0.0343 / 2.0;

  if (distancia < 2 || distancia > 400) {
    return -1;
  }

  return distancia;
}

// MOSTRAR SENSORES
void mostrarSensor(int numero, float distancia,
                   unsigned long pulso) {

  Serial.print("Ultrassonico ");
  Serial.print(numero);
  Serial.print(": ");

  if (distancia < 0) {
    Serial.println("SEM LEITURA VALIDA");
  } else {
    Serial.print(distancia);
    Serial.println(" cm");
  }

  Serial.print("Pulso ECHO: ");
  Serial.print(pulso);
  Serial.println(" us");
}

// CONFIGURACAO INICIAL
void setup() {

  Serial.begin(115200);

  pinMode(TRIG1, OUTPUT);
  pinMode(ECHO1, INPUT);

  pinMode(TRIG2, OUTPUT);
  pinMode(ECHO2, INPUT);

  pinMode(PIR, INPUT_PULLUP);

  digitalWrite(TRIG1, LOW);
  digitalWrite(TRIG2, LOW);

  // SERVO - TESTE DE BANCADA
  motor.setPeriodHertz(50);
  motor.attach(SERVO_PIN, 1000, 2000);
  motor.write(0);

  inicioPIR = millis();

  // ARDUINO CLOUD
  initProperties();

  distanciaCompartimento = -1;
  alertaCompartimento = false;

  ArduinoCloud.begin(
    ArduinoIoTPreferredConnection
  );

  setDebugMessageLevel(2);
  ArduinoCloud.printDebugInfo();

  Serial.println("B.I.A. INICIADO");
  Serial.println("CALIBRANDO PIR...");
  Serial.println("CONECTANDO AO ARDUINO CLOUD...");
}

// PROGRAMA PRINCIPAL
void loop() {

  ArduinoCloud.update();

  Serial.print("Wi-Fi conectado: ");
  Serial.println(WiFi.status() == WL_CONNECTED ? "SIM" : "NAO");

  Serial.print("IP do ESP32: ");
  Serial.println(WiFi.localIP());

  Serial.print("Rede Wi-Fi: ");
  Serial.println(WiFi.SSID());

  unsigned long agora = millis();

  int estadoPIR = digitalRead(PIR);

  bool movimento = estadoPIR == HIGH;

  bool pirCalibrado =
    agora - inicioPIR >= tempoCalibracao;

  // RETORNO DO SERVO DE BANCADA
  if (motorGirando &&
      agora - inicioMotor >= tempoMotor) {

    motor.write(0);
    motorGirando = false;

    Serial.println("Motor: RETORNO A 0 GRAUS");
  }

  // INTERVALO ENTRE LEITURAS
  if (agora - ultimaLeitura < intervaloSensor) {
    return;
  }

  ultimaLeitura = agora;

  // ULTRASSONICO 1
  if (lerSensor1) {

    lixo = medirDistancia(
      TRIG1, ECHO1, pulso1
    );

    lerSensor1 = false;
    return;

  } else {

    // ULTRASSONICO 2
    nivel = medirDistancia(
      TRIG2, ECHO2, pulso2
    );

    lerSensor1 = true;
  }

  bool lixoDetectado =
    lixo >= 2 && lixo <= limiteLixo;

  bool compartimentoCheio =
    nivel >= 2 && nivel <= limiteCheio;

  // ENVIAR DISTANCIA PARA A NUVEM
  distanciaCompartimento = nivel;

  // ALERTA DE COLETA
  // Mantem o ultimo alerta em caso de falha.
  if (nivel >= 2) {

    alertaCompartimento =
      nivel <= limiteAlerta;
  }

  // MONITOR SERIAL
  Serial.println("==========================");

  mostrarSensor(1, lixo, pulso1);
  mostrarSensor(2, nivel, pulso2);

  Serial.print("Valor do PIR: ");
  Serial.println(estadoPIR);

  if (!pirCalibrado) {

    Serial.println("PIR: CALIBRANDO");

  } else if (movimento) {

    Serial.println("PIR: MOVIMENTO DETECTADO");

  } else {

    Serial.println("PIR: SEM MOVIMENTO");
  }

  // STATUS DO COMPARTIMENTO
  if (nivel < 0) {

    Serial.println("Compartimento: SEM LEITURA");

  } else if (compartimentoCheio) {

    Serial.println("Compartimento: CHEIO");

  } else if (alertaCompartimento) {

    Serial.println("Compartimento: QUASE LOTADO");

  } else {

    Serial.println("Compartimento: DISPONIVEL");
  }

  // STATUS DO ALERTA
  if (nivel < 0) {

    Serial.println("ALERTA: LEITURA INDISPONIVEL");

  } else if (alertaCompartimento) {

    Serial.println("ALERTA: RETIRAR O LIXO");

  } else {

    Serial.println("ALERTA: DESATIVADO");
  }

  // STATUS DO ARDUINO CLOUD
  if (ArduinoCloud.connected()) {

    Serial.println("Arduino Cloud: CONECTADO");

  } else {

    Serial.println("Arduino Cloud: DESCONECTADO");
  }

  // CONTROLE DO SERVO DE BANCADA
  if (lixoDetectado) {

    Serial.println("LIXO DETECTADO");

    if (!pirCalibrado) {

      Serial.println("Motor: BLOQUEADO - CALIBRACAO");

    } else if (movimento) {

      Serial.println("Motor: BLOQUEADO - MOVIMENTO");

    } else if (nivel < 0) {

      Serial.println("Motor: BLOQUEADO - SENSOR 2");

    } else if (compartimentoCheio) {

      Serial.println("Motor: BLOQUEADO - CHEIO");

    } else if (!acionado && !motorGirando) {

      motor.write(90);

      inicioMotor = millis();
      motorGirando = true;
      acionado = true;

      Serial.println("Motor: COMANDO 90 GRAUS");

    } else {

      Serial.println("Objeto ja detectado");
    }

  } else if (lixo > 18) {

    acionado = false;
    Serial.println("SEM LIXO");

  } else if (lixo < 0) {

    Serial.println("DETECCAO INDISPONIVEL");
  }

  if (motorGirando) {

    Serial.println("Motor: ACIONADO");

  } else {

    Serial.println("Motor: PARADO");
  }

  // ENVIAR DADOS PARA O SITE
  // A CADA 3 SEGUNDOS
  if (!motorGirando &&
      millis() - ultimoEnvioSite >= intervaloSite) {

    ultimoEnvioSite = millis();

    bool alertaSite =
      nivel >= 2 && nivel <= limiteAlerta;

    enviarSite(nivel, alertaSite);
  }

  Serial.println("==========================");
}
