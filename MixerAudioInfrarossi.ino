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
const int pin_R = 10;
const int pin_G = 5;
const int pin_B = 6;

// --- STATO SISTEMA E CANALI ---
bool sistemaAcceso = true;
int canaleAttivo = 0;
int volCanale[3] = {0, 0, 0};
bool muteCanale[3] = {false, false, false};
bool soloCanale[3] = {false, false, false};

unsigned long ultimoLampeggio = 0;
bool statoLampeggio = true;

unsigned long ultimoContatore = 0;
int contatoreReset = 0;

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
void impostaColore(int r, int g, int b) {
  analogWrite(pin_R, r);
  analogWrite(pin_G, g);
  analogWrite(pin_B, b);
}

// commandoPC COMPLETO, manda il tipo di commando, il canale e il valore che deve assumere (INT)
void commandoPC(const char* TIPO, int canale, int valore) {
  Serial.print(TIPO); Serial.print(":"); Serial.print(canale); Serial.print(":"); Serial.println(valore); 
  Serial.flush();
}

// commandoPC COMPLETO, manda il tipo di commando, il canale e il valore che deve assumere (BOOL)
void commandoPC(const char* TIPO, int canale, bool valore) {
  Serial.print(TIPO); Serial.print(":"); Serial.print(canale); Serial.print(":"); Serial.println(valore); 
  Serial.flush();
}

// commandoPC BASE, manda il tipo di commando e il canale in cui viene effettuato
void commandoPC(const char* TIPO, int canale) {
  Serial.print(TIPO); Serial.print(":"); Serial.println(canale);
  Serial.flush();
}

// commandoPC SINGOLO, Manda solo il tipo di commando che deve essere eseguito
void commandoPC(const char* TIPO) {
  Serial.println(TIPO);
  Serial.flush();
}

// Legge dal PC i commandi che voicemeeter manda
void leggiPC() {
  while (Serial.available() > 0) {
    String riga = Serial.readStringUntil('\n');
    riga.trim(); // Toglie spazi o caratteri invisibili a fine riga

    // Trova la posizione dei due ':' (es. "VOL:0:-6")
    int primoDuePunti   = riga.indexOf(':');
    int secondoDuePunti = riga.indexOf(':', primoDuePunti + 1);

    if (primoDuePunti != -1 && secondoDuePunti != -1) {
      String comando = riga.substring(0, primoDuePunti);                            // "VOL", "MUTE" o "SOLO"
      int canale     = riga.substring(primoDuePunti + 1, secondoDuePunti).toInt();  // 0, 1 o 2
      int valore     = riga.substring(secondoDuePunti + 1).toInt();                 // Il valore

      if (canale >= 0 && canale <= 2) {
        if (comando == "VOL")       volCanale[canale]  = valore;
        else if (comando == "MUTE") muteCanale[canale] = (valore == 1);
        else if (comando == "SOLO") soloCanale[canale] = (valore == 1);
      }
    }
  }
}

// Legge il telecomando infrarossi e manda al PC vari commandi tramite seriale
void letturaTelecomando() {
  if (IrReceiver.decode()) {
    uint16_t tasto = IrReceiver.decodedIRData.command;

    if (millis() - ultimoContatore > 1000) contatoreReset = 0;

    if (tasto != 0) {
      
      // TASTO POWER: funziona sempre (accende o mette in standby)
      if (tasto == TASTO_POWER) {
        sistemaAcceso = !sistemaAcceso;

        if (!sistemaAcceso) {
          impostaColore(0, 0, 0); // Spegne subito il LED
        }

        delay(300);
      }

      // TASTO RESET (ST/REPT): resetta tutto e riavvia Arduino
      else if (tasto == TASTO_STREPT) {

        if (contatoreReset < 2) {

          contatoreReset++;
          ultimoContatore = millis();
          delay(150);

        } else {

          commandoPC("HARD_RESET");

          // Flash bianco di conferma
          impostaColore(255, 255, 255);
          delay(300);
          
          // Attiva il Watchdog a 15ms e aspetta il reset hardware completo
          wdt_enable(WDTO_15MS);
          while (true) {}
        }
      }

      // Tutti gli altri tasti funzionano SOLO se il sistema è acceso
      else if (sistemaAcceso) {

        // TASTO RESET (EQ): resetta il canaleAttivo e rimuove solo o il mute
        if (tasto == TASTO_RESET) {
          volCanale[canaleAttivo] = 0;
          muteCanale[canaleAttivo] = false;
          soloCanale[canaleAttivo] = false;
          
          commandoPC("RESET", canaleAttivo);
          
          impostaColore(255, 255, 255);
          delay(250);
        }

        // Selezione canale (1, 2, 3)
        else if (tasto == TASTO_1) { canaleAttivo = 0; delay(250); }
        else if (tasto == TASTO_2) { canaleAttivo = 1; delay(250); }
        else if (tasto == TASTO_3) { canaleAttivo = 2; delay(250); }

        // Volume + e -
        else if (tasto == TASTO_VOL_P) {
          volCanale[canaleAttivo] = constrain(volCanale[canaleAttivo] + 2, -60, 12);
          commandoPC("VOL", canaleAttivo, volCanale[canaleAttivo]);
          delay(120);
        }

        else if (tasto == TASTO_VOL_M) {
          volCanale[canaleAttivo] = constrain(volCanale[canaleAttivo] - 2, -60, 12);
          commandoPC("VOL", canaleAttivo, volCanale[canaleAttivo]);
          delay(120);
        }

        // Mute del canale attivo
        else if (tasto == TASTO_MUTE) {
          muteCanale[canaleAttivo] = !muteCanale[canaleAttivo];
          commandoPC("MUTE", canaleAttivo, muteCanale[canaleAttivo]);
          delay(250);
        }

        // Tasto 0 -> Attiva / Disattiva Solo sul canale selezionato (supporta anche più Solo insieme)
        else if (tasto == TASTO_0) {
          soloCanale[canaleAttivo] = !soloCanale[canaleAttivo];
          commandoPC("SOLO", canaleAttivo, soloCanale[canaleAttivo]);
          delay(250);
        }

        // Tasto centrale >|| -> manderà al pc un commando che equivale al media play and pause
        else if (tasto == TASTO_PLAY) {
          commandoPC("PLAY");
          impostaColore(255, 75, 75);
          delay(250);
        }

        // Tasto sinistro rispetto al centrale << -> manderà al pc un commando che equivale al previous media
        else if (tasto == TASTO_PREV) {
          commandoPC("PREV");
          impostaColore(255, 75, 75);
          delay(250);
        }

        // Tasto destro rispetto al centrale >> -> manderà al pc un commando che equivale al next media
        else if (tasto == TASTO_NEXT) {
          commandoPC("NEXT");
          impostaColore(255, 75, 75);
          delay(250);
        }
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