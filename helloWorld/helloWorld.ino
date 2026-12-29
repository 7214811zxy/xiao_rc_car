const int LED_PIN = LED_BUILTIN;

void setup() {
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, HIGH);

  Serial.begin(115200);
  delay(1500);

  Serial.println("Hello from XIAO ESP32S3 Sense!");
}

void loop() {
  static unsigned long count = 0;
  static bool ledOn = false;

  ledOn = !ledOn;
  digitalWrite(LED_PIN, ledOn ? LOW : HIGH);

  Serial.print("Hello World #");
  Serial.println(count++);

  delay(1000);
}
