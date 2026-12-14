# 🚗 Smart Park — Estacionamento Inteligente IoT

Projeto desenvolvido durante o curso Técnico em Desenvolvimento de Sistemas do SENAI, com o objetivo de criar um sistema de estacionamento inteligente utilizando IoT (Internet das Coisas), ESP32 e serviços da AWS.

## 📌 Sobre o Projeto

O **Smart Park** é um sistema de monitoramento e controle de estacionamento com três vagas. Utilizando sensores infravermelhos, o sistema identifica a entrada e saída de veículos, controla automaticamente uma cancela e atualiza a quantidade de vagas disponíveis.

As informações são enviadas por MQTT para a AWS IoT Core e armazenadas no Amazon DynamoDB.

## ⚙️ Funcionalidades

- Monitoramento de três vagas de estacionamento.
- Identificação de entrada e saída de veículos por sensores infravermelhos.
- Controle automático da cancela por servo motor.
- Exibição das informações em um display LCD I2C.
- Indicação de estacionamento cheio por LED.
- Botão de emergência.
- Consulta de data e horário por uma API externa.
- Comunicação entre ESP32 e AWS IoT Core utilizando MQTT.
- Armazenamento dos dados no Amazon DynamoDB.

## 🛠️ Tecnologias Utilizadas

### Hardware
- ESP32
- Sensores infravermelhos (IR)
- Servo motor
- Display LCD I2C
- LED
- Botão

### Software e Bibliotecas
- C++ / Arduino
- PlatformIO
- ConectividadeESP32
- ArduinoJson
- ESP32Servo
- LiquidCrystal_I2C
- HTTPClient

### Serviços AWS
- AWS IoT Core
- AWS IoT Rules
- Amazon DynamoDB

## ☁️ Arquitetura AWS

A comunicação entre o ESP32 e a AWS acontece por meio do protocolo MQTT, utilizando conexão segura TLS com certificados digitais.

O fluxo de comunicação é:

1. O ESP32 coleta as informações dos sensores.
2. Os dados do estacionamento são organizados em formato JSON.
3. O ESP32 publica os dados no AWS IoT Core por MQTT.
4. Uma regra do AWS IoT Core identifica as mensagens recebidas.
5. Os dados são encaminhados para uma tabela do Amazon DynamoDB.

### Tópicos MQTT

| Tópico | Função |
|---|---|
| `senai134/Projeto/estacionamento` | Envio dos dados do estacionamento |
| `senai134/Projeto/resposta` | Envio de respostas |
| `senai134/Projeto/comando` | Recebimento de comandos |

### Exemplo de dados enviados

```json
{
  "vagas_totais": 3,
  "vagas_ocupadas": 1,
  "vagas_disponiveis": 2,
  "estacionamento_cheio": false,
  "led_vermelho": false,
  "dispositivo": "esp32-vitorino",
  "timestamp_esp32": 1797350000
}
```

O campo `timestamp_esp32` representa o horário em formato Unix Timestamp.

## 🔄 Funcionamento

O sistema inicia com as três vagas disponíveis.

Quando um veículo é identificado pelo sensor de entrada, a cancela é aberta pelo servo motor. Após a passagem, a quantidade de vagas disponíveis é atualizada.

O mesmo processo acontece na saída dos veículos, liberando uma vaga.

Quando todas as vagas estão ocupadas, o sistema identifica que o estacionamento está cheio e ativa a sinalização correspondente.

As informações são exibidas no LCD e enviadas periodicamente para a AWS.

## 📚 Objetivo Educacional

O projeto tem como objetivo aplicar conhecimentos de:

- Sistemas embarcados com ESP32.
- Internet das Coisas (IoT).
- Comunicação MQTT.
- APIs externas.
- Manipulação de dados JSON.
- Segurança na comunicação com certificados TLS.
- Integração com serviços em nuvem da AWS.
- Armazenamento de dados em banco NoSQL.

---

**Projeto desenvolvido para fins educacionais.**