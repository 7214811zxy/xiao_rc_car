# XIAO ESP32S3 Sense Hello World

This sketch is the first hardware check for the Seeed Studio XIAO ESP32S3 Sense.
It only uses USB serial and the built-in LED. The camera is intentionally unused.

## Arduino IDE Setup

1. Open Arduino IDE.
2. Add the ESP32 board package URL in `File > Preferences > Additional boards manager URLs`:

   ```text
   https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
   ```

3. Open `Tools > Board > Boards Manager`, search for `esp32`, and install the Espressif ESP32 package. Use version `2.0.8` or newer.
4. Select `Tools > Board > esp32 > XIAO_ESP32S3`.
5. Connect the board over USB-C.
6. Select the board's serial port.
7. Open `helloWorld.ino`.
8. Upload the sketch.
9. Open Serial Monitor at `115200` baud.

Expected serial output:

```text
Hello from XIAO ESP32S3 Sense!
Hello World #0
Hello World #1
Hello World #2
```

The board LED should also toggle once per second.

Note: the XIAO ESP32S3 user LED is active-low, so `LOW` turns it on and `HIGH`
turns it off.

Reference: https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/
