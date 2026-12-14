#include <Arduino.h>
#include <ConectividadeESP32.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ESP32Servo.h>
#include <LiquidCrystal_I2C.h>

//======================= LCD ========================

LiquidCrystal_I2C lcd(0x27, 20, 4);

//======================= CONFIGURAÇÃO DO PORTAL ========================

#define NOME_PORTAL "SENAI EDUCACIONAL"
#define SENHA_PORTAL "info@134"

const uint8_t TENTANTIVAS_FALHAS_PORTAL = 4;
const uint32_t TEMPO_PORTAL_MS = 120;

//======================= CONFIGURAÇÃO AWS ========================

#define BROKER "a1v5rtl6hcxl9m-ats.iot.us-east-1.amazonaws.com"
#define PORTA_BROKER 8883
#define CLIENT_ID "esp32-vitorino"
const time_t TS_MINIMO = 1767225600;

#define CERT_CA "/certs/AmazonRootCA1 (1).pem"
#define CERT_DISPOSITIVO "/certs/dispositivo.crt"
#define CERT_CHAVE "/certs/chaveFinal.key"

#define BASE_TOPICO "senai134/Projeto"

const uint32_t INTERVALO_ENVIO_MS = 5000;

const char* TOPICO_PUB[] = {
    BASE_TOPICO "/estacionamento",
    BASE_TOPICO "/resposta"
};

const char* TOPICO_SUB[] = {
    BASE_TOPICO "/comando"
};

ConfigTopicos topicos = {TOPICO_PUB, 2, TOPICO_SUB, 1};

//======================= API ========================

String pedirParaApi(String endereco);

String enderecoHora =
    "https://time.now/developer/api/time?timezone=America%2FSao_Paulo";

String horario;
String data;
String fuso;
String utcOffset;

int horaAtual = 0;
int minutoAtual = 0;
int segundoAtual = 0;

unsigned long tempoAnterior = 0;
const unsigned long intervalo = 60000;

unsigned long ultimoSegundo = 0;

//======================= PROTOTIPOS AWS ======================

void aoSalvarPortal(const String& ssid);
void iniciarConexao();
void aoConectarWiFi();
void aoDesconectarWiFi();
void aoConectarMQTT();
void aoDesconectarMQTT();
void aoReceberMensagemMQTT(const char* topico, const String& mensagem);
void enviarStatusEstacionamento();

//======================= PROTOTIPOS API ======================

void atualizarAPI();
void atualizarAPISeNecessario();
void atualizarSegundos();

//======================= SERVO E SENSORES ======================

const int SERVO_PIN = 18;
const int ENERGIA_SERVO_PIN = 17;

const int SENSOR_ENTRADA = 4;
const int SENSOR_SAIDA = 5;

// BOTÃO DE EMERGÊNCIA
const int BOTAO = 6;

const int ANGULO_FECHADO = 15;
const int ANGULO_ABERTO = 105;

const int TOTAL_VAGAS = 3;
int vagasLivres = TOTAL_VAGAS;

Servo cancela;

bool cancelaAberta = false;
int modoOperacao = 0;

//======================= CONTROLE DO BOTÃO ======================

int estadoBotao = HIGH;
int ultimaLeituraBotao = HIGH;
unsigned long ultimoDebounce = 0;
const unsigned long debounceDelay = 50;

//======================= FUNÇÕES ====================

void moverCancela(int angulo) {

    digitalWrite(ENERGIA_SERVO_PIN, HIGH);
    delay(30);

    cancela.setPeriodHertz(50);
    cancela.attach(SERVO_PIN, 600, 2300);
    cancela.write(angulo);

    delay(500);

    cancela.detach();

    pinMode(SERVO_PIN, OUTPUT);
    digitalWrite(SERVO_PIN, LOW);

    digitalWrite(ENERGIA_SERVO_PIN, LOW);
}

//======================= MOSTRAR ESTADO DA CANCELA ====================

void mostrarEstadoCancela() {

    lcd.setCursor(12, 1);

    if (cancelaAberta) {
        lcd.print("ABERTA ");
    } else {
        lcd.print("FECHADA");
    }
}

//======================= CONTROLAR BOTÃO ====================

bool controlarBotao() {

    int leitura = digitalRead(BOTAO);

    if (leitura != ultimaLeituraBotao) {
        ultimoDebounce = millis();
    }

    if ((millis() - ultimoDebounce) > debounceDelay) {

        if (leitura != estadoBotao) {

            estadoBotao = leitura;

            if (estadoBotao == LOW) {

                if (!cancelaAberta) {

                    Serial.println("BOTAO ACIONADO -> Abrindo cancela...");

                    moverCancela(ANGULO_ABERTO);

                    cancelaAberta = true;
                    modoOperacao = 0;

                } else {

                    Serial.println("BOTAO ACIONADO -> Fechando cancela...");

                    moverCancela(ANGULO_FECHADO);

                    cancelaAberta = false;
                    modoOperacao = 0;
                }

                mostrarEstadoCancela();

                return true;
            }
        }
    }

    ultimaLeituraBotao = leitura;

    return false;
}

//======================= MOSTRAR VAGAS ====================

void mostrarVagas() {

    Serial.println("\n========== ESTACIONAMENTO ==========");

    Serial.print("Vagas disponiveis: ");
    Serial.print(vagasLivres);
    Serial.print(" de ");
    Serial.println(TOTAL_VAGAS);

    Serial.print("Vagas ocupadas: ");
    Serial.println(TOTAL_VAGAS - vagasLivres);

    lcd.clear();

    lcd.setCursor(0, 0);
    lcd.print("ESTACIONAMENTO");

    lcd.setCursor(0, 1);
    lcd.print("Livres: ");
    lcd.print(vagasLivres);
    lcd.print("/");
    lcd.print(TOTAL_VAGAS);

    mostrarEstadoCancela();

    lcd.setCursor(0, 2);
    lcd.print("Ocupadas: ");
    lcd.print(TOTAL_VAGAS - vagasLivres);

    lcd.setCursor(0, 3);

    if (vagasLivres == 0) {
        Serial.println("ESTACIONAMENTO CHEIO!");
        lcd.print("ESTACIONAMENTO LOTADO");
    } else {
        Serial.println("Existem vagas disponiveis.");
        lcd.print("Vagas disponiveis");
    }

    Serial.println("====================================\n");
}

//======================= ATUALIZAR API ====================

void atualizarAPI() {

    if (!conectividade.wifiConectado()) {
        Serial.println("Sem WiFi. API nao pode ser consultada.");
        return;
    }

    JsonDocument docHora;
    JsonDocument filtroHora;

    filtroHora["datetime"] = true;
    filtroHora["abbreviation"] = true;
    filtroHora["utc_offset"] = true;

    String respostaHora = pedirParaApi(enderecoHora);

    if (respostaHora.isEmpty()) {
        Serial.println("Resposta da API vazia.");
        return;
    }

    DeserializationError erroHora = deserializeJson(
        docHora,
        respostaHora,
        DeserializationOption::Filter(filtroHora)
    );

    if (!erroHora) {

        String dataHora = docHora["datetime"].as<String>();

        data = dataHora.substring(8, 10) + "/";
        data += dataHora.substring(5, 7) + "/";
        data += dataHora.substring(0, 4);

        horaAtual = dataHora.substring(11, 13).toInt();
        minutoAtual = dataHora.substring(14, 16).toInt();
        segundoAtual = dataHora.substring(17, 19).toInt();

        horario = dataHora.substring(11, 19);

        fuso = docHora["abbreviation"].as<String>();
        utcOffset = docHora["utc_offset"].as<String>();

        ultimoSegundo = millis();

        Serial.println("\n========== API ATUALIZADA ==========");
        Serial.println("Data: " + data);
        Serial.println("Horario: " + horario);
        Serial.println("Fuso: " + fuso);
        Serial.println("UTC: " + utcOffset);
        Serial.println("====================================\n");

        // Atualiza data no LCD
        lcd.setCursor(0, 2);
        lcd.print("Data: ");
        lcd.print(data);

        lcd.setCursor(0, 3);
        lcd.print("Hora: ");
        lcd.print(horario);

    } else {

        Serial.println("Erro ao interpretar horario.");
        Serial.println(respostaHora);
    }
}

//======================= CONTROLE DA API ====================

void atualizarAPISeNecessario() {

    if (conectividade.wifiConectado() &&
        (tempoAnterior == 0 ||
         millis() - tempoAnterior >= intervalo)) {

        atualizarAPI();
        tempoAnterior = millis();
    }
}

//======================= ATUALIZAR SEGUNDOS ====================

void atualizarSegundos() {

    while (millis() - ultimoSegundo >= 1000) {

        ultimoSegundo += 1000;

        segundoAtual++;

        if (segundoAtual >= 60) {

            segundoAtual = 0;
            minutoAtual++;

            if (minutoAtual >= 60) {

                minutoAtual = 0;
                horaAtual++;

                if (horaAtual >= 24) {
                    horaAtual = 0;
                }
            }
        }

        char horaFormatada[9];

        snprintf(
            horaFormatada,
            sizeof(horaFormatada),
            "%02d:%02d:%02d",
            horaAtual,
            minutoAtual,
            segundoAtual
        );

        horario = String(horaFormatada);

        Serial.print("Horario atual: ");
        Serial.println(horario);

        // Atualiza somente a linha do horario
        lcd.setCursor(0, 3);
        lcd.print("Hora: ");
        lcd.print(horario);
        lcd.print("       ");
    }
}

//======================= SETUP ======================

void setup() {

    Serial.begin(115200);

    Serial.println("\nIniciando estacionamento inteligente...");

    // LCD
    lcd.init();
    lcd.backlight();
    lcd.clear();

    lcd.setCursor(0, 0);
    lcd.print("Estacionamento");
    lcd.setCursor(0, 1);
    lcd.print("Iniciando sistema...");

    // SENSORES
    pinMode(SENSOR_ENTRADA, INPUT);
    pinMode(SENSOR_SAIDA, INPUT);

    // BOTÃO
    pinMode(BOTAO, INPUT_PULLUP);
    ultimaLeituraBotao = digitalRead(BOTAO);
    estadoBotao = ultimaLeituraBotao;

    // SERVO
    pinMode(ENERGIA_SERVO_PIN, OUTPUT);
    digitalWrite(ENERGIA_SERVO_PIN, LOW);

    moverCancela(ANGULO_FECHADO);

    // CONEXÃO WIFI E AWS
    iniciarConexao();

    Serial.println("Sistema de estacionamento iniciado!");

    mostrarVagas();
}

//======================= LOOP =======================

void loop() {

    // ATUALIZAR CONECTIVIDADE E AWS
    conectividade.update();

    // BOTÃO DE EMERGÊNCIA
    if (controlarBotao()) {
        delay(20);
        return;
    }

    // ENVIO DA TELEMETRIA
    static uint32_t ultimoEnvio_ms = 0;

    if (millis() - ultimoEnvio_ms > INTERVALO_ENVIO_MS) {

        ultimoEnvio_ms = millis();
        enviarStatusEstacionamento();
    }

    // HORARIO
    atualizarAPISeNecessario();
    atualizarSegundos();

    // SENSORES
    bool detectouEntrada = (digitalRead(SENSOR_ENTRADA) == LOW);
    bool detectouSaida = (digitalRead(SENSOR_SAIDA) == LOW);

    // CANCELA FECHADA
    if (!cancelaAberta) {

        if (detectouEntrada) {

            if (vagasLivres > 0) {

                Serial.println("Entrada autorizada -> Abrindo cancela...");

                moverCancela(ANGULO_ABERTO);

                cancelaAberta = true;
                modoOperacao = 1;

                mostrarEstadoCancela();

                delay(300);

            } else {

                Serial.println(
                    "ESTACIONAMENTO LOTADO -> Acesso bloqueado!"
                );

                delay(1000);
            }
        }

        else if (detectouSaida) {

            Serial.println("Saida detectada -> Abrindo cancela...");

            moverCancela(ANGULO_ABERTO);

            cancelaAberta = true;
            modoOperacao = 2;

            mostrarEstadoCancela();

            delay(300);
        }
    }

    // CANCELA ABERTA
    if (cancelaAberta) {

        // VEICULO ENTRANDO
        if (modoOperacao == 1 && detectouSaida) {

            while (digitalRead(SENSOR_SAIDA) == LOW) {

                conectividade.update();
                atualizarAPISeNecessario();
                atualizarSegundos();

                if (controlarBotao()) {
                    break;
                }

                delay(20);
            }

            if (cancelaAberta && modoOperacao == 1) {

                delay(500);

                moverCancela(ANGULO_FECHADO);

                cancelaAberta = false;
                modoOperacao = 0;

                if (vagasLivres > 0) {
                    vagasLivres--;
                }

                mostrarEstadoCancela();

                Serial.println("Carro entrou -> Cancela fechada.");

                mostrarVagas();

                delay(300);
            }
        }

        // VEICULO SAINDO
        else if (modoOperacao == 2 && detectouEntrada) {

            while (digitalRead(SENSOR_ENTRADA) == LOW) {

                conectividade.update();
                atualizarAPISeNecessario();
                atualizarSegundos();

                if (controlarBotao()) {
                    break;
                }

                delay(20);
            }

            if (cancelaAberta && modoOperacao == 2) {

                delay(500);

                moverCancela(ANGULO_FECHADO);

                cancelaAberta = false;
                modoOperacao = 0;

                if (vagasLivres < TOTAL_VAGAS) {
                    vagasLivres++;
                }

                mostrarEstadoCancela();

                Serial.println("Carro saiu -> Vaga liberada e cancela fechada.");

                mostrarVagas();

                delay(300);
            }
        }
    }

    delay(20);
}

//======================= FUNÇÃO API ====================

String pedirParaApi(String endereco) {

    HTTPClient http;

    http.begin(endereco);

    int codigoHTTP = http.GET();

    String resposta;

    if (codigoHTTP == 200) {

        resposta = http.getString();

    } else {

        Serial.printf("Erro na API. Codigo HTTP: %d\n", codigoHTTP);
    }

    http.end();

    return resposta;
}

//======================= CONEXÃO AWS ====================

void iniciarConexao() {

    conectividade.definirPortalAutomatico(
        true,
        NOME_PORTAL,
        SENHA_PORTAL,
        TENTANTIVAS_FALHAS_PORTAL
    );

    conectividade.registrarCallbackPortalSalvo(aoSalvarPortal);
    conectividade.registrarCallbackWiFiConectado(aoConectarWiFi);
    conectividade.registrarCallbackWiFiDesconectado(aoDesconectarWiFi);

    conectividade.registrarCallbackMQTTConectado(aoConectarMQTT);
    conectividade.registrarCallbackMQTTDesconectado(aoDesconectarMQTT);
    conectividade.registrarCallbackMensagem(aoReceberMensagemMQTT);

    conectividade.configurarStatus(BASE_TOPICO, "/status");

    ConfigAWS awsConfig = {
        BROKER,
        PORTA_BROKER,
        CLIENT_ID,
        CERT_CA,
        CERT_DISPOSITIVO,
        CERT_CHAVE
    };

    conectividade.beginAWS(WIFI_SALVO, awsConfig, topicos);
}

//======================= CALLBACKS ====================

void aoSalvarPortal(const String& ssid) {

    Serial.printf("Rede selecionada: %s\n", ssid.c_str());
}

void aoConectarWiFi() {

    Serial.printf(
        "Conectado ao WiFi: %s - IP: %s\n",
        conectividade.ssidAtual().c_str(),
        WiFi.localIP().toString().c_str()
    );

    atualizarAPI();
    tempoAnterior = millis();
}

void aoDesconectarWiFi() {

    Serial.println("WiFi desconectado - tentando reconectar.");
}

void aoConectarMQTT() {

    Serial.printf(
        "Conectado ao broker %s:%d como %s\n",
        BROKER,
        PORTA_BROKER,
        CLIENT_ID
    );
}

void aoDesconectarMQTT() {

    Serial.println("Broker desconectado, tentando reconectar...");
}

void aoReceberMensagemMQTT(const char* topico, const String& mensagem) {

    Serial.printf("Recebido em %s: %s\n", topico, mensagem.c_str());
}

//======================= ENVIAR STATUS PARA AWS ====================

void enviarStatusEstacionamento()
{
    JsonDocument docEstacionamento;

    
    int vagasOcupadas = TOTAL_VAGAS - vagasLivres;

   
    docEstacionamento["vagas_totais"] = TOTAL_VAGAS;
    docEstacionamento["vagas_ocupadas"] = vagasOcupadas;
    docEstacionamento["vagas_disponiveis"] = vagasLivres;

    
    docEstacionamento["estacionamento_cheio"] = (vagasLivres == 0);
    docEstacionamento["led_vermelho"] = (vagasLivres == 0);

    
docEstacionamento["dispositivo"] = CLIENT_ID;
docEstacionamento["timestamp_esp32"] = uint32_t(tempoAgora_posix);

    String mensagem;
    serializeJson(docEstacionamento, mensagem);

    
    conectividade.publicar(
        BASE_TOPICO "/estacionamento",
        mensagem
    );

    Serial.println("Status do estacionamento enviado:");
    Serial.println(mensagem);
}


time_t tempoAgora_posix()
{
  time_t agora = time(nullptr);

  if(agora < TS_MINIMO) return 0;

  return agora;
}
