# XIAO ESP32S3 Wi-Fi LED Web Control

This sketch connects the XIAO ESP32S3 Sense to your Wi-Fi network and starts a
small web server on the board. A browser on the same Wi-Fi network can control
the built-in LED and view status values that are also printed to Serial Monitor.

The camera is not used.

## Before Uploading

1. Open `wifiLedWeb.ino`.
2. Copy `Secrets.example.h` to `Secrets.h` in this sketch folder. Replace the
   placeholders in the local copy with your Wi-Fi name and password. Git ignores
   `Secrets.h`.

   ```cpp
   const char* WIFI_SSID = "YOUR_WIFI_NAME";
   const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";
   ```

3. In Arduino IDE, select `Tools > Board > esp32 > XIAO_ESP32S3`.
4. Select the board's serial port.
5. Upload the sketch.
6. Open Serial Monitor at `115200` baud.

## Using The Web Page

After the board connects, Serial Monitor prints an address like:

```text
Open this URL: http://192.168.1.42
```

Open that URL from a phone or computer connected to the same Wi-Fi network.

The page has three LED controls:

- `ON`: turn the LED on
- `OFF`: turn the LED off
- `BLINK`: blink the LED every half second

The page refreshes status every 2 seconds:

- IP address
- Wi-Fi RSSI signal strength
- Uptime
- Free heap memory
- LED mode
- LED state
- HTTP request count

The XIAO ESP32S3 user LED is active-low, so `LOW` turns it on and `HIGH` turns
it off.

## File Layout

- `wifiLedWeb.ino`: Wi-Fi connection, HTTP routes, LED state, and serial status
  reporting.
- `WebPage.h`: the browser page stored in flash with `PROGMEM`.

Keeping the page in `WebPage.h` lets Arduino IDE upload everything in one normal
sketch upload. A larger project could move the page to a standalone
`data/index.html` file and upload it with LittleFS, but that adds a separate
filesystem upload step.

If the browser cannot open the URL, confirm the phone or computer is on the same
Wi-Fi network as the board.
