import time
import serial
import voicemeeterlib
import ctypes
import os
import sys
import serial.tools.list_ports

def trova_porta_arduino():
    for porta in serial.tools.list_ports.comports():
        # Cerca Arduino originale o chip USB-Seriale dei cloni (CH340 / CP210 / FTDI)
        descrizione = porta.description.upper()
        if any(k in descrizione for k in ["ARDUINO", "CH340", "USB SERIAL", "USB-SERIAL", "CP210", "FTDI"]):
            return porta.device
    return None

def premi_tasto_media(codice_tasto):
    ctypes.windll.user32.keybd_event(codice_tasto, 0, 0, 0) # Preme il tasto
    ctypes.windll.user32.keybd_event(codice_tasto, 0, 2, 0) # Rilascia il tasto


while True:
    try:
        porta = trova_porta_arduino()
        if not porta:
            time.sleep(2)
            continue

        # 1. Apre il collegamento con VoiceMeeter Standard ('basic')
        with voicemeeterlib.api('basic') as vm:
            # 2. Apre la porta seriale di Arduino (verifica che sia COM11)
            with serial.Serial(porta, 115200, timeout=0.05) as ser:
                time.sleep(2) # Attende il riavvio di Arduino all'apertura seriale

                stato_prec = [None, None, None];

                while True:
                    if vm.pdirty:
                        for i in range(3):
                            vol  = int(round(vm.strip[i].gain))
                            mute = 1 if vm.strip[i].mute else 0
                            solo = 1 if vm.strip[i].solo else 0

                            stato_attuale = (vol, mute, solo)
                            if stato_attuale != stato_prec[i]:
                                stato_prec[i] = stato_attuale
                                ser.write(f"VOL:{i}:{vol}\n".encode())
                                ser.write(f"MUTE:{i}:{mute}\n".encode())
                                ser.write(f"SOLO:{i}:{solo}\n".encode())

                        time.sleep(0.05) # Pausa di 50ms per non sovraccaricare la CPU
                    
                    if ser.in_waiting > 0:
                        riga = ser.readline().decode('utf-8', errors='ignore').strip()
                        if not riga:
                            continue

                        pezzi = riga.split(":") # Es. "VOL:0:-6" diventa ["VOL", "0", "-6"]

                        if pezzi[0] == "VOL_UP":
                            canale = int(pezzi[1])
                            vm.strip[canale].gain = min(12, vm.strip[canale].gain + 2)

                        elif pezzi[0] == "VOL_DOWN":
                            canale = int(pezzi[1])
                            vm.strip[canale].gain = max(-60, vm.strip[canale].gain - 2)

                        elif pezzi[0] == "MUTE_TOGGLE":
                            canale = int(pezzi[1])
                            vm.strip[canale].mute = not vm.strip[canale].mute

                        elif pezzi[0] == "SOLO_TOGGLE":
                            canale = int(pezzi[1])
                            vm.strip[canale].solo = not vm.strip[canale].solo

                        elif pezzi[0] == "PLAY":
                            premi_tasto_media(0xB3)

                        elif pezzi[0] == "NEXT":
                            premi_tasto_media(0xB0)

                        elif pezzi[0] == "PREV":
                            premi_tasto_media(0xB1)

                        elif pezzi[0] == "RESET":
                            canale = int(pezzi[1])
                            vm.strip[canale].gain = 0.0
                            vm.strip[canale].mute = False
                            vm.strip[canale].solo = False

                        elif pezzi[0] == "HARD_RESET":
                            for i in range(3):
                                vm.strip[i].gain = 0.0
                                vm.strip[i].mute = False
                                vm.strip[i].solo = False

                            ser.close() # Chiude pulito la porta COM prima di riavviarsi
                            os.execv(sys.executable, [sys.executable] + sys.argv[1:])
                    
                    time.sleep(0.05)
                    
    except Exception:
        time.sleep(2)
