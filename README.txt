PIXEL54 STUDIO — 6 COLUMNS × 9 ROWS (54 LEDs)

This folder contains a matching Node.js web app and ESP8266 firmware using
PX54 media frames and TXT2 local scrolling text.

AUTOMATIC CONNECTION
1. Connect the ESP8266 and the computer running Node.js to the SAME Wi-Fi/LAN.
2. Open esp8266/Pixel54_ESP8266/Pixel54_ESP8266.ino in Arduino IDE.
3. Set WIFI_SSID and WIFI_PASSWORD to your Wi-Fi name/password.
4. Install ESP8266 board support and Adafruit NeoPixel library; select your board.
5. Set LED_PIN (default D4) and upload the sketch.
6. Open Serial Monitor at 115200 baud and confirm it prints an ESP IP address.
7. In this folder run: npm install
8. Run: npm start
9. Open http://localhost:3000 (or the LAN URL printed in the terminal).
10. The ESP sends a discovery heartbeat to Node automatically. The page should
    show “ESP8266 Connected” without entering an IP address.
11. The web view now auto-detects Portrait / Landscape from the browser window.
    Upload this matching ESP firmware too: scrolling text uses the selected 6x9
    or 9x6 geometry and the orientation-aware LED map.

NETWORK NOTES
- ESP8266 and Node server must be on the same local network/subnet.
- Allow Node.js through Windows Firewall on Private networks.
- UDP 4210 (commands) and UDP 4211 (ESP discovery) must be allowed on the LAN.
- Do not use a guest Wi-Fi network with client/AP isolation enabled.
- If automatic discovery is blocked by router isolation, type the ESP IP in the
  IP field and press Manual IP.
- The website can be opened from a phone on the same Wi-Fi using the LAN URL.

LED / POWER
- 54 WS2812B LEDs, 6×9 layout, default serpentine mapping.
- Use a suitable regulated 5V supply and common GND with ESP8266.
- Never power the LED matrix from the ESP8266 3.3V pin.
- Upload this firmware together with this web version; older 25-LED firmware
  is not compatible.

The ESP firmware stores the last still frame and scrolling-text configuration in
EEPROM. Video playback itself requires the browser to keep sending frames; when
the browser closes, the last received frame remains displayed.


TEXT WIDTH UPDATE (v3)
- Running text uses compact 4x5 characters instead of 5x5 characters.
- The two middle font columns are merged; a one-column gap is retained.
- This reduces text width while preserving the 5-row character height in both 6x9 and 9x6 layouts.
- Upload the included ESP8266 firmware and restart the Node server after updating.
