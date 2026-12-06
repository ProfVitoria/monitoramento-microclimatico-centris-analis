
#include <Wire.h>
#include <SPI.h>
#include <SD.h>
#include <math.h>
#include "Adafruit_SHT31.h"
#include "RTClib.h"

// =====================================
// CONFIGURACAO DO ESP32
// =====================================

#define SDA_PIN 32
#define SCL_PIN 33

#define TCA_ADDR 0x70
#define SHT31_ADDR 0x44

#define SD_CS 5

// Canais dos cinco sensores SHT31
uint8_t canais[] = {2, 3, 4, 5, 6};

const int numSensores = 5;

// Intervalo de coleta: 2 minutos
const unsigned long INTERVALO = 120000;

// Arquivo de armazenamento
const char* ARQUIVO = "/leituras.csv";

// =====================================
// OBJETOS
// =====================================

Adafruit_SHT31 sht31 = Adafruit_SHT31();
RTC_DS3231 rtc;

bool sensorAtivo[5] = {false, false, false, false, false};

unsigned long ultimaLeitura = 0;

// =====================================
// SELECIONAR CANAL DO MULTIPLEXADOR
// =====================================

bool tcaSelect(uint8_t channel) {

  if (channel > 7) return false;

  Wire.beginTransmission(TCA_ADDR);
  Wire.write(1 << channel);

  return Wire.endTransmission() == 0;
}

// =====================================
// CRIAR ARQUIVO CSV
// =====================================

void criarArquivo() {

  if (!SD.exists(ARQUIVO)) {

    File arquivo = SD.open(ARQUIVO, FILE_WRITE);

    if (arquivo) {

      arquivo.print("Data;Hora");

      for (int i = 0; i < numSensores; i++) {

        arquivo.print(";Temperatura_Canal_");
        arquivo.print(canais[i]);

        arquivo.print(";Umidade_Canal_");
        arquivo.print(canais[i]);
      }

      arquivo.println();
      arquivo.close();

      Serial.println("Arquivo CSV criado!");

    } else {

      Serial.println("Erro ao criar arquivo CSV!");
    }
  }
}

// =====================================
// GRAVAR NUMERO COM VIRGULA DECIMAL
// =====================================

void gravarNumero(File &arquivo, float valor) {

  char buffer[20];

  dtostrf(valor, 0, 2, buffer);

  for (int i = 0; buffer[i] != '\0'; i++) {

    if (buffer[i] == '.') {
      buffer[i] = ',';
    }
  }

  arquivo.print(buffer);
}

// =====================================
// INICIALIZAR SISTEMA
// =====================================

void setup() {

  Serial.begin(115200);
  delay(1000);

  // Inicializar I2C
  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.setClock(100000);

  Serial.println("\n================================");
  Serial.println(" SISTEMA DE MONITORAMENTO CENTRIS");
  Serial.println("================================");

  // Inicializar cartao SD
  Serial.println("Inicializando cartao SD...");

  if (!SD.begin(SD_CS)) {

    Serial.println("ERRO: Cartao SD nao encontrado!");

    while (1) delay(1000);
  }

  Serial.println("Cartao SD OK!");

  // Inicializar RTC
  Serial.println("Inicializando RTC DS3231...");

  if (!rtc.begin()) {

    Serial.println("ERRO: RTC DS3231 nao encontrado!");

    while (1) delay(1000);
  }

  // Ajustar horario somente se o RTC perdeu energia
  if (rtc.lostPower()) {

    Serial.println("RTC perdeu a hora.");

  

    Serial.println("Data e hora ajustadas pelo computador.");
  }

  // Mostrar data e hora atuais
  DateTime agora = rtc.now();

  Serial.print("Data: ");
  Serial.print(agora.day());
  Serial.print("/");
  Serial.print(agora.month());
  Serial.print("/");
  Serial.println(agora.year());

  Serial.print("Hora: ");
  Serial.print(agora.hour());
  Serial.print(":");
  Serial.print(agora.minute());
  Serial.print(":");
  Serial.println(agora.second());

  // Inicializar sensores SHT31
  Serial.println("\nInicializando sensores SHT31...");

  for (int i = 0; i < numSensores; i++) {

    if (tcaSelect(canais[i])) {

      delay(20);

      sensorAtivo[i] = sht31.begin(SHT31_ADDR);

      Serial.print("Canal ");
      Serial.print(canais[i]);

      if (sensorAtivo[i]) {
        Serial.println(": SENSOR OK");
      } else {
        Serial.println(": FALHA NO SENSOR");
      }

    } else {

      Serial.print("Falha no multiplexador - canal ");
      Serial.println(canais[i]);
    }
  }

  // Criar arquivo
  criarArquivo();

  Serial.println("\nSistema pronto!");
  Serial.println("Intervalo de coleta: 2 minutos");
  Serial.println("Arquivo: leituras.csv");

  // Primeira coleta imediata
  ultimaLeitura = millis() - INTERVALO;
}

// =====================================
// ROTINA PRINCIPAL DE COLETA
// =====================================

void loop() {

  unsigned long agoraMillis = millis();

  if (agoraMillis - ultimaLeitura >= INTERVALO) {

    ultimaLeitura = agoraMillis;

    DateTime agora = rtc.now();

    Serial.println("\n================================");
    Serial.println("NOVA COLETA DE DADOS");
    Serial.println("================================");

    // Abrir arquivo CSV
    File arquivo = SD.open(ARQUIVO, FILE_APPEND);

    if (!arquivo) {

      Serial.println("ERRO AO ABRIR ARQUIVO SD!");

      return;
    }

    // Gravar data
    char data[11];

    snprintf(data, sizeof(data), "%02d/%02d/%04d",
             agora.day(),
             agora.month(),
             agora.year());

    arquivo.print(data);

    // Gravar hora
    char hora[9];

    snprintf(hora, sizeof(hora), "%02d:%02d:%02d",
             agora.hour(),
             agora.minute(),
             agora.second());

    arquivo.print(";");
    arquivo.print(hora);

    // Ler os cinco sensores
    for (int i = 0; i < numSensores; i++) {

      Serial.print("\nSensor - Canal ");
      Serial.println(canais[i]);

      bool leituraOK = false;

      if (tcaSelect(canais[i])) {

        delay(20);

        // Tentar novamente inicializar se necessario
        if (!sensorAtivo[i]) {
          sensorAtivo[i] = sht31.begin(SHT31_ADDR);
        }

        if (sensorAtivo[i]) {

          float temperatura = sht31.readTemperature();
          float umidade = sht31.readHumidity();

          if (!isnan(temperatura) && !isnan(umidade)
              && umidade >= 0 && umidade <= 100) {

            leituraOK = true;

            Serial.print("Temperatura: ");
            Serial.print(temperatura, 2);
            Serial.println(" C");

            Serial.print("Umidade: ");
            Serial.print(umidade, 2);
            Serial.println(" %");

            arquivo.print(";");

            gravarNumero(arquivo, temperatura);

            arquivo.print(";");

            gravarNumero(arquivo, umidade);
          }
        }
      }

      if (!leituraOK) {

        Serial.println("ERRO NA LEITURA!");

        arquivo.print(";ERRO;ERRO");

        sensorAtivo[i] = false;
      }
    }

    // Finalizar registro
    arquivo.println();

    arquivo.flush();
    arquivo.close();

    Serial.println("\nDADOS SALVOS NO CARTAO SD!");
    Serial.println("Proxima coleta em 2 minutos.");

    Serial.println("================================");
  }
}
