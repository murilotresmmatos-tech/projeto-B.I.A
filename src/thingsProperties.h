
#pragma once

#include <ArduinoIoTCloud.h>
#include <Arduino_ConnectionHandler.h>
#include "arduino_secrets.h"

// DEVICE ID
const char DEVICE_LOGIN_NAME[] =
  "86e1a15f-aa50-4dab-8739-33371973581b";

// CREDENCIAIS
const char SSID[] = SECRET_SSID;
const char PASS[] = SECRET_OPTIONAL_PASS;
const char DEVICE_KEY[] = SECRET_DEVICE_KEY;

// VARIAVEIS DO ARDUINO CLOUD
float distanciaCompartimento;
bool alertaCompartimento;

// CONFIGURACAO DAS VARIAVEIS
void initProperties() {

  ArduinoCloud.setBoardId(DEVICE_LOGIN_NAME);

  ArduinoCloud.setSecretDeviceKey(DEVICE_KEY);

  ArduinoCloud.addProperty(
    distanciaCompartimento,
    READ,
    ON_CHANGE,
    NULL,
    0.5
  );

  ArduinoCloud.addProperty(
    alertaCompartimento,
    READ,
    ON_CHANGE,
    NULL
  );
}

// CONEXAO WIFI
WiFiConnectionHandler
  ArduinoIoTPreferredConnection(SSID, PASS);
