# MH-Z19B on NodeMCU (ESP8266) — Webserver CO2 display

Quick guide to read MH-Z19B and show CO2 on a webpage served by an ESP8266 NodeMCU.

Wiring
- MH-Z19B TX -> NodeMCU D5 (GPIO14)
- MH-Z19B RX -> NodeMCU D6 (GPIO12)
- MH-Z19B VCC -> 5V (or 3.3V if using 3.3V module)
- MH-Z19B GND -> GND

Notes on pins: the sketch uses `SoftwareSerial` on `D5` (RX) and `D6` (TX). Adjust pins in the sketch if you prefer different pins.

Upload instructions
1. Install Arduino IDE (or PlatformIO).
2. In Arduino IDE, install the "ESP8266" board support via Boards Manager.
3. Select board: `NodeMCU 1.0 (ESP-12E Module)` and the correct COM port.
4. Open `MHZ19_WebServer.ino` and upload.

Run
- After boot the ESP starts an Access Point named `MHZ19-ESP` (password `co2sensor`).
- Connect a phone/PC to that WiFi and open http://192.168.4.1/ (or check Serial monitor for printed AP IP).
- The page shows the measured CO2 in ppm and updates every ~3s.

Libraries / Requirements
- ESP8266 Arduino core (Boards Manager)
- `SoftwareSerial` is used (included with ESP8266 core)

Troubleshooting
- If readings show `--` or fail: check wiring and ensure the sensor uses UART TTL levels compatible with the NodeMCU.
- If using the USB Serial Monitor at the same time as the sensor on UART0, avoid pin conflicts — this sketch uses `SoftwareSerial` to keep USB serial free.
- If your MH-Z19 module requires 5V for VCC but TX/RX are 5V, use a level shifter or check module documentation.

Want enhancements?
- Add WiFi STA mode (connect to your router) instead of AP.
- Add calibration or history graphing.
Feel free to tell me which enhancements you want next.
