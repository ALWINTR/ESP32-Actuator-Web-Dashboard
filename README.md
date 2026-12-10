# ESP32 Multi-Actuator Wi-Fi Web Control Dashboard

[![Platform: ESP32](https://img.shields.io/badge/Platform-ESP32-E7352C?style=flat-square&logo=espressif&logoColor=white)](https://github.com/ALWINTR/ESP32-Actuator-Web-Dashboard)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue?style=flat-square)](LICENSE)

Browser-based multi-actuator control console hosted on an **ESP32 SoftAP WebServer** (`ESP32-Dashboard`), coordinating dual **L298N** DC drive channels (`LEDC PWM`), non-blocking servo oscillation (`20°–160°` every `20 ms`), and relay pump switching (`GPIO 23`).

## Pinout

| Actuator | ESP32 GPIO |
| :--- | :--- |
| Left Motor (`PWM`, `IN1`, `IN2`) | `GPIO 25`, `26`, `27` |
| Right Motor (`PWM`, `IN3`, `IN4`) | `GPIO 18`, `32`, `33` |
| Servo Sweep Signal | `GPIO 21` |
| Water Pump Relay | `GPIO 23` |
