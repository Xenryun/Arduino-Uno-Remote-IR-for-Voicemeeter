# Arduino Uno RemoteIR for Voicemeeter

Ever wanted to control your pc audio and media with an IR Remote? Then this is the perfect place for you.

- (NOTE: 'MixerAudioInfrarossi.ino' and 'RemoteHandler.pyw' comments and variables are written in italian)

HARDWARE USED:
1. Arduino Uno R3 (Elegoo)
2. IR Receiver & Remote (From Elegoo Super Starter Kit: KY-022 / VS1838B)
3. Jumper Wires
4. LED RGB (Optional)
5. 3 Resistors at 220 Ohm (NEEDED WITH THE LED RGB)
6. BreadBoard (Optional)

WIRING:
- IR Receiver has to be wired on a 5V port and GND pin, and the signal must be connected to the 11 pin (DIGITAL SIDE).
- The LED must be connected on a GND pin and the red wire to the 10 pin, green wire to the 5 pin and blue wire to the 6 pin (DIGITAL SIDE), ALL THE WIRES (except the GND) MUST BE CONNECTED TO A RESISTOR BEFORE ARRIVING TO THE ARDUINO!

SETUP:
- You have to connect the arduino to your PC and upload the code 'MixerAudioInfrarossi' to your arduino using ARDUINO IDE and check if the port is the same as the one in 'RemoteHandler.pyw'.
- After doing that you have to press Win + R and write shell:startup, go to the 'RemoteHandler.pyw' and create a new shortcut, drag the shortcut to the startup window and restart your PC or open the .pyw and you're ready to go
- Be sure to install the correct libraries for ARDUINO IDE, IRRemote and pyserial in python
