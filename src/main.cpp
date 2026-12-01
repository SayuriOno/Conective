#include <Arduino.h>
#include <ConectividadeESP32.h>

void iniciarConexao();
void aoSalvarPortal(const String& ssid);
void aoConectarWiFi();
void aoDesconectarWiFi();
void verificarBotao();

#define NOME_PORTAL "Portal_SayuriOno" //nome da rede para configurar o WiFi
#define SENHA_PORTAL nullptr //ponteiro vazio -> Sem senha.
const uint8_t QNT_FALHAS_ABRIR_PORTAL = 3; //quantidade de tentativas de conexao para abrir o portal automaticamente
const uint32_t TEMPO_PORTAL_SEG = 120; //portal aberto pelo botao fecha apos 2min

//====== Broker MQTT======
#define BROKER "test.mosquitto.org"
#define PORTA_BROKER 1883
#define CLIENT_ID "esp32-sayuri-20070711"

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

  // Funcao que da a partida na conexao. Ela so liga o WiFi e precisa do parametro qual rede usar.
  conectividade.beginSomenteWiFi(WIFI_SALVO);
}

void aoSalvarPortal(const String& ssid)
{
  Serial.printf("Rede selecionada: %s", ssid.c_str());
}

void aoConectarWiFi()
{
  Serial.printf("Conectado a %s - IP %s", conectividade.ssidAtual().c_str(), WiFi.localIP().toString().c_str());
}

void aoDesconectarWiFi()
{
  Serial.printf("WiFi desconectado - tentando reconectar.");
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
