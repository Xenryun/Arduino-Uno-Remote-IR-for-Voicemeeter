#include <IRremote.hpp>
#include <avr/wdt.h>

// --- CODICI TASTI TELECOMANDO ELEGOO ---
const uint16_t TASTO_POWER = 0x45; // POWER -> Accende / Spegne (Standby)
const uint16_t TASTO_RESET = 0x19; // EQ -> Resetta il canaleAttivo
const uint16_t TASTO_STREPT= 0x0D; // STREPT -> Resetta TUTTI i canali e ARDUINO
const uint16_t TASTO_1     = 0x0C; // Seleziona Canale 1 (Microfono)
const uint16_t TASTO_2     = 0x18; // Seleziona Canale 2 (Soundboard)
const uint16_t TASTO_3     = 0x5E; // Seleziona Canale 3 (Virtual Input)
const uint16_t TASTO_0     = 0x16; // Isola (SOLO) il canale selezionato
const uint16_t TASTO_VOL_P = 0x46; // VOL+ (Alza volume)
const uint16_t TASTO_VOL_M = 0x15; // VOL- (Abbassa volume)
const uint16_t TASTO_MUTE  = 0x47; // MUTE (Silenzia canale)
const uint16_t TASTO_PLAY  = 0x40; // Tasto centrale >|| (Play/Pause)
const uint16_t TASTO_PREV  = 0x44; // Tasto << (Previous Media)
const uint16_t TASTO_NEXT  = 0x43; // Tasto >> (Next Media)

// --- PIN LED RGB ---
const uint8_t pin_R = 10;
const uint8_t pin_G = 5;
const uint8_t pin_B = 6;

// --- STATO SISTEMA E CANALI ---
bool sistemaAcceso = true;
uint8_t canaleAttivo = 0;
int8_t volCanale[3] = {0, 0, 0};
bool muteCanale[3] = {false, false, false};
bool soloCanale[3] = {false, false, false};

unsigned long ultimoLampeggio = 0;
bool statoLampeggio = true;

unsigned long ultimoContatore = 0;
uint8_t contatoreReset = 0;

unsigned long ultimoTasto = 0;

void setup() {
  wdt_disable(); // Disattiva il Watchdog appena Arduino riparte!
  Serial.begin(115200);
  IrReceiver.begin(11, ENABLE_LED_FEEDBACK);

  pinMode(pin_R, OUTPUT);
  pinMode(pin_G, OUTPUT);
  pinMode(pin_B, OUTPUT);
}

void loop() {
  leggiPC();                    // 1. LEGGE I VALORI DAL PC
  letturaTelecomando();         // 2. LETTURA TELECOMANDO
  aggiornamentoLedRGB();        // 3. AGGIORNAMENTO COLORE DEL LED RGB
}

// Funzione per il led RGB (da 0 a 255)
void impostaColore(uint8_t r, uint8_t g, uint8_t b) {
  analogWrite(pin_R, r);
  analogWrite(pin_G, g);
  analogWrite(pin_B, b);
}

// commandoPC BASE, manda il tipo di commando e il canale in cui viene effettuato
void commandoPC(const __FlashStringHelper* TIPO, uint8_t canale) {
  Serial.print(TIPO); Serial.print(':'); Serial.println(canale);
  Serial.flush();
}

// commandoPC SINGOLO, Manda solo il tipo di commando che deve essere eseguito
void commandoPC(const __FlashStringHelper* TIPO) {
  Serial.println(TIPO);
  Serial.flush();
}

// Legge dal PC i commandi che voicemeeter manda
void leggiPC() {
  while (Serial.available() > 0) {
    char buf[20];
    uint8_t  len = Serial.readBytesUntil('\n', buf, sizeof(buf) - 1);
    buf[len] = '\0'; // Terminatore obbligatorio delle stringhe C

    char* comando = strtok(buf, ":");
    char* strCan  = strtok(NULL, ":");
    char* strVal  = strtok(NULL, ":");

    if (comando != NULL && strCan != NULL && strVal != NULL) {
      uint8_t  canale = atoi(strCan);
      int8_t  valore = atoi(strVal);
      
      if (canale <= 2) {
        if (strcmp(comando, "VOL") == 0)       volCanale[canale]  = valore;
        else if (strcmp(comando, "MUTE") == 0) muteCanale[canale] = (valore == 1);
        else if (strcmp(comando, "SOLO") == 0) soloCanale[canale] = (valore == 1);
      }
    }
  }
}

// Legge il telecomando infrarossi e manda al PC vari commandi tramite seriale
void letturaTelecomando() {
  if (IrReceiver.decode()) {
    uint16_t tasto = IrReceiver.decodedIRData.command;
    bool isRepeat  = (IrReceiver.decodedIRData.flags & IRDATA_FLAGS_IS_REPEAT);

    // Tempo minimo tra un comando e l'altro: 100ms per il volume continuo, 250ms per i tasti singoli
    unsigned long attesaMinima = (tasto == TASTO_VOL_P || tasto == TASTO_VOL_M) ? 100 : 250;

    if (millis() - ultimoContatore > 1000) contatoreReset = 0;

    if (tasto != 0 && (millis() - ultimoTasto > attesaMinima) && (!isRepeat || tasto == TASTO_VOL_P || tasto == TASTO_VOL_M)) {
      ultimoTasto = millis();

      // Se il sistema è in standby e NON hai premuto POWER o ST/REPT -> esci subito!
      if (!sistemaAcceso && tasto != TASTO_POWER && tasto != TASTO_STREPT) {
        IrReceiver.resume();
        return;
      }

      // UNICO SWITCH PIATTO PER TUTTI I TASTI
      switch (tasto) {
        
        // Mette in STANDBY o esce dallo STANDBY con il tasto di accensione (Spegne il led)
        case TASTO_POWER:
          sistemaAcceso = !sistemaAcceso;
          if (!sistemaAcceso) impostaColore(0, 0, 0);
          break;

        // Fa un reset forzato riavviando pure la scheda arduino
        case TASTO_STREPT:
          if (contatoreReset < 1) {
            contatoreReset++;
            ultimoContatore = millis();
          } else {
            commandoPC(F("HARD_RESET"));
            impostaColore(255, 255, 255);
            wdt_enable(WDTO_15MS);
            while (true) {}
          }
          break;

        // Selezione dei canali attivi
        case TASTO_1:     canaleAttivo = 0; break;
        case TASTO_2:     canaleAttivo = 1; break;
        case TASTO_3:     canaleAttivo = 2; break;

        // Tasti per modificare lo stato di voicemeeter, mutare, alzare o abbassare il volume, mettere la modalità solo
        case TASTO_VOL_P: commandoPC(F("VOL_UP"), canaleAttivo);      break;
        case TASTO_VOL_M: commandoPC(F("VOL_DOWN"), canaleAttivo);    break;
        case TASTO_MUTE:  commandoPC(F("MUTE_TOGGLE"), canaleAttivo); break;
        case TASTO_0:     commandoPC(F("SOLO"), canaleAttivo);        break;

        // Tasto per resettare il canale attuale riportandolo alle impostazioni di base
        case TASTO_RESET:
          commandoPC(F("RESET"), canaleAttivo);
          impostaColore(255, 255, 255);
          break;

        // Tasti per andare avanti o indietro o far partire il media di windows corrente
        case TASTO_PLAY:
        case TASTO_PREV:
        case TASTO_NEXT:
          commandoPC(tasto == TASTO_PLAY ? F("PLAY") : (tasto == TASTO_PREV ? F("PREV") : F("NEXT")));
          impostaColore(255, 75, 75);
          break;
      }
    }
    IrReceiver.resume();
  }
}

// Aggiorna in tempo reale il led in base a cosa è selezionato su ARDUINO e sulle impostazioni correnti di voicemeeter
void aggiornamentoLedRGB() {
  if (sistemaAcceso && millis() - ultimoLampeggio > 250) {
    statoLampeggio = !statoLampeggio;
    ultimoLampeggio = millis();

    // Controlla se c'è un altro canale mutato oppure in SOLO
    bool altroCanaleMutato = false;
    bool qualcunoInSolo = false;

    for (int i = 0; i < 3; i++) {
      if (soloCanale[i]) qualcunoInSolo = true;
      if (i != canaleAttivo && muteCanale[i]) altroCanaleMutato = true;
    }

    // Il canale attuale è silenzioso se è mutato OPPURE se c'è almeno un Solo attivo ma NON su questo canale
    bool canaleAttivoBloccato = muteCanale[canaleAttivo] || (qualcunoInSolo && !soloCanale[canaleAttivo]);

    // Se il canale ATTIVO è mutato o tagliato fuori dal Solo -> Rosso lampeggiante
    if (canaleAttivoBloccato) impostaColore(statoLampeggio ? 255 : 0, 0, 0);

    // Se un ALTRO canale è mutato in background -> Breve lampo rosso ogni ~2 secondi
    else if (!qualcunoInSolo && altroCanaleMutato && (millis() % 2000 < 250)) impostaColore(255, 0, 0);

    // Se il canale è in modalità SOLO -> Giallo lampeggiante
    else if (soloCanale[canaleAttivo]) impostaColore(statoLampeggio ? 255 : 0, statoLampeggio ? 255 : 0, 0);

    // Altrimenti mostra il colore del canale attivo
    else if (canaleAttivo == 0) impostaColore(0, map(volCanale[canaleAttivo], -60, 12, 15, 255), 0);                                                // Canale 1: Verde
    else if (canaleAttivo == 1) impostaColore(0, 0, map(volCanale[canaleAttivo], -60, 12, 15, 255));                                                // Canale 2: Blu
    else if (canaleAttivo == 2) impostaColore(map(volCanale[canaleAttivo], -60, 12, 15, 180), 0, map(volCanale[canaleAttivo], -60, 12, 15, 255));   // Canale 3: Viola
  }
}
