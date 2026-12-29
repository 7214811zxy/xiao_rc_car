# XIAO Camera SoftAP

Copy `Secrets.example.h` to `Secrets.h` in this folder and set a private `AP_PASSWORD` before uploading. Git ignores the local copy.

Connect your phone to `XIAO-Camera` using that password, then open http://192.168.4.1 and press Start Stream. Keep the connection when the phone reports no Internet. Two Wi-Fi clients are allowed for phone use and diagnostics. The AP uses channel 6.

Build for XIAO_ESP32S3 with OPI PSRAM enabled. The camera creates its own access point.

Video uses an independent esp_http_server task on core 0, port 81. Web controls and LED updates run in the Arduino loop on port 80. Atomic counters and flags synchronize the tasks. Stop acknowledges immediately; a blocked video send may take its socket timeout to exit.

640x480 JPEG, two frame buffers, CAMERA_GRAB_LATEST, capped at 25 FPS. The target is approximately 20-25 FPS, not a guaranteed sensor/network rate. Missed frame deadlines are not accumulated. Status shows successfully sent frames per second, capture/write timing, and failures. Compare sustained FPS over 30 seconds with a moving scene. Slow clients are disconnected on send timeout and can reconnect with Start Stream.

This configuration requires OPI PSRAM; initialization stops if PSRAM is missing. The image is rotated 180 degrees relative to the original output using sensor flip/mirror settings. The camera continues capturing while streaming is off.

Serial: 115200 baud. Build: arduino-cli compile --fqbn esp32:esp32:XIAO_ESP32S3:PSRAM=opi wifiCameraWeb

## 720p measurement (2026-12-09)

Computer connected directly to SoftAP, one active MJPEG receiver, JPEG quality 30, 30-second curl capture: 347 complete JPEG frames, approximately 11.57 FPS. Decoding verified 1280x720. Average JPEG size: 28,881 bytes. Device intervals sampled at 11.0 and 12.5 FPS, maximum write time 119 ms, no capture failures. One write failure occurred after the test client intentionally closed at the time limit. This does not meet the 24+ FPS target at 720p; scene and client can affect results. Rotation is configured relative to the previous image; physical orientation should be confirmed on the phone.

## VGA measurement (2026-12-09)

640x480, JPEG quality 30, 25 FPS pacing cap: 30-second computer SoftAP capture received 660 complete JPEG frames (22.0 FPS). JPEG decoding verified 640x480, average JPEG size 11,542 bytes. Sampled device intervals: 23.5 and 21.5 FPS. Maximum write time: 137 ms; capture failures: zero. A write failure was recorded after the timed receiver disconnected. This meets the approximate 20 FPS target in this test, but does not guarantee phone rendering rate or eliminate occasional latency.
