#include <Arduino.h>
#include <ConectividadeESP32.h>
#include <ArduinoJson.h>
#include <time.h>


void iniciarConexao();
void aoSalvarPortal(const String& ssid);
void aoConectarWiFi();
void aoDesconectarWiFi();
void verificarBotao();
void aoConectarMQTT();
void aoDesconectarMQTT();
void enviarTelemetria();
void aoReceberMensagemMQTT(const char* topico, const Sring & mensagem);
void confirmarRecebimentoMensagem(const char* id, bool ok, const String & texto);
time_t tempoAgora_posix();

#define NOME_PORTAL "Portal_SayuriOno" //nome da rede para configurar o WiFi
#define SENHA_PORTAL nullptr //ponteiro vazio -> Sem senha.
const uint8_t QNT_FALHAS_ABRIR_PORTAL = 3; //quantidade de tentativas de conexao para abrir o portal automaticamente
const uint32_t TEMPO_PORTAL_SEG = 120; //portal aberto pelo botao fecha apos 2min

//====== Broker MQTT======
#define BROKER "test.mosquitto.org"
#define PORTA_BROKER 1883
#define CLIENT_ID "esp32-sayuri-20070711"
#define BASE_TOPICO "senai134/sayuri"
const uint32_t INTERVALO_ENVIO_MS = 5000LU ;
//------RELOGIO-----------
#define FUSO_HORARIO "<-03>3"
#define SERVIDOR_NTP_1 "pool.ntp.org"
#define SERVIDOR_NTP_2 "time.google.com"
//Em C, o #define cria um "atalho" que troca um nome por um valor ou trecho de código antes de o programa ser compilado.
const time_t TS_MINIMO = 1767225600LL; // refere-se ao dia 1/1/2026 as 00:00 

// --- TOPICOS GLOBAIS ---( a biblioteca so guarda o enderaco)
const char* TOPICO_PUB[] = {
  BASE_TOPICO "/telemetria", //indice 0 -> envia os dados
  BASE_TOPICO "/resposta" //indice 1 -> confirma o comando
};

const char* TOPICO_SUB [] = {
  BASE_TOPICO "/comando" //indice 0 -> recebe o comando
};
ConfigTopicos topicos = {TOPICO_PUB,2,TOPICO_SUB,1};

//====== Hardware ======
const int PINO_BOOT = 0;
const uint32_t TEMPO_BOTAO_ABRIR_PORTAL_MS = 3000; //quando o botao for apertado por 3s abre o portal.

void setup() 
{
  Serial.begin(115200);

  pinMode(PINO_BOOT, INPUT_PULLUP);
  iniciarConexao();
}

void loop() 
{
  conectividade.update();
  verificarBotao();
static uint32_t ultimoEnvio_ms = 0;

  if(millis() - ultimoEnvio_ms > INTERVALO_ENVIO_MS )
  {
    ultimoEnvio_ms = millis();
    enviarTelemetria();
  }
}

void iniciarConexao()
{
  // Diz para a biblioteca quando abrir o portal sozinha e com nome e senha.
  // conectividade.definirPortalAutomatico(ativo, nome, senha, falhas).
  // Ativo -> liga ou desliga a abertura automatica por falhas(Obrigatorio).
  // Nome -> nome da rede do portal.
  // Senha -> senha do portal. Use nullptr para rede aberta.
  // Falhas -> quantas tentativas seguidas sem sucesso antes de abrir o portal.
  conectividade.definirPortalAutomatico(true, NOME_PORTAL, SENHA_PORTAL, QNT_FALHAS_ABRIR_PORTAL);
  
  // Registra a funcao que a biblioteca chama quando alguem clica em "Salvar e conectar" na pagina do portal.
  conectividade.registrarCallbackPortalSalvo(aoSalvarPortal);

  // Registra a funcao chamada toda vez que o WiFi conecta.
  conectividade.registrarCallbackWiFiConectado(aoConectarWiFi);

  // Registra a funcao chamada quando a conexao que existia cai.
  conectividade.registrarCallbackWiFiDesconectado(aoDesconectarWiFi);

   conectividade.registrarCallbackMQTTconetado(aoConectarMQTT);

  // Registra a funcao chamada quando a conexao que existia cai.
  conectividade.registrarCallbackMQTTDesconectado(aoDesconectarMQTT);

  conectividade.configurarStatus(BASE_TOPICO "/status");

  conectividade.registrarCallbackMensagem(aoReceberMensagemMQTT);

  // Funcao que da a partida na conexao. Ela so liga o WiFi e precisa do parametro qual rede usar.
  conectividade.beginSimples(WIFI_SALVO, {BROKER, PORTA_BROKER, CLIENT_ID, "",""}, topicos);
}

void aoSalvarPortal(const String& ssid)
{
  Serial.printf("Rede selecionada: %s", ssid.c_str());
}

void aoConectarWiFi()
{
  Serial.printf("Conectado a %s - IP %s", conectividade.ssidAtual().c_str(), WiFi.localIP().toString().c_str());
  configTzTime(FUSO_HORARIO,SERVIDOR_NTP_1, SERVIDOR_NTP_2);
}

void aoDesconectarWiFi()
{
  Serial.printf("WiFi desconectado - tentando reconectar.");
}

void aoConectarMQTT()
{
  Serial.printf("conectado ao broker %s:%d como %s\n\r", BROKER,PORTA_BROKER, CLIENT_ID);
}

void aoDesconectarMQTT()
{
  Serial.println("broker desconectado - as mensagens vao ser salvas em fila");
}

void enviarTelemetria()
{
  static uint16_t sequencia = 0;
  JsonDocument doc;
  doc["dispositivo"] = CLIENT_ID;
  doc["seq"] = sequencia ++;
  doc["temp"] = 35.4;
  doc["rssi"] = WiFi.RSSI();
  doc["timestamp"] = (uint32_t)tempoAgora_posix();

  String json;
  serializeJson(doc,json);

  bool enviou = conectividade.publicar(0, json); //publica no topico do indice 0
  Serial.printf("telemetria %s: %S\n", enviou? "enviada":"na fila", json.c_str());
  
}

void aoReceberMensagemMQTT(const char* topico, const Sring & mensagem);
{
  Serial.printf("recebido")
}
time_t tempoAgora_posix()
{
  time_t agora = time(nullptr);//variavel de tipo time
  //mesma coisa que time(agora)
  if(agora < TS_MINIMO) return 0;//clasura de guarda = nao retorna hora que for menor que o minimo 

  return agora;
}


void verificarBotao()
{
  static uint32_t tempoInicioAperto_ms = 0;
  bool estadoBotaoBoot = digitalRead(PINO_BOOT);

  //* guarda 1: botao solto zera a contagem e sai 
  if(estadoBotaoBoot == HIGH)
  {
    tempoInicioAperto_ms = 0;
    return;
  }

  if(tempoInicioAperto_ms == 0) tempoInicioAperto_ms = millis ();


 //* guarda 2: ainda nao deu o tempo necessario para execultar a acao
 uint32_t duracaoAperto = millis() - tempoInicioAperto_ms;
 if(duracaoAperto < TEMPO_BOTAO_ABRIR_PORTAL_MS) return;

 //*guarda 3: se o portal ja esta aberto
 if(conectividade.portalAtivo())return;

 conectividade.iniciarPortalConfiguracao(NOME_PORTAL, SENHA_PORTAL, TEMPO_PORTAL_SEG);
}
