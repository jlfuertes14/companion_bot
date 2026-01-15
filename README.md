# Companion Bot v3

A full-featured, interactive ESP32-S3 companion bot with an OLED face, servo movements, cute sounds, and AI chat capabilities.

## Features

- **Interactive Face**: An SH1106 OLED display powered by the `RoboEyes` library for expressive eye animations (blinking, looking around, emotions).
- **Physical Expressions**: Two servos control the head for nodding, shaking, and tilting movements using `ESP32Servo`.
- **Sound Effects**: A buzzer plays cute 8-bit sounds (happy, sad, surprised, etc.) using a custom `CuteSounds` library.
- **Multiple Display Modes**:
    - **Face**: Standard interactive eye animations.
    - **Clock & Weather**: Displays current time and weather (fetched via API).
    - **Stats**: Shows usage statistics (touches, uptime).
    - **Pomodoro**: A built-in productivity timer.
    - **Bitcoin**: Live BTC price tracker.
    - **AI Chat**: Chat with a Large Language Model (Groq) directly from the dashboard.
    - **Reze / Animations**: Plays custom animations on the OLED.
    - **Notifications**: Receives and displays notifications from a PC.
    - **System Monitor**: Displays CPU/RAM usage pushed from a host PC.
- **Touch Interaction**: Capacitive touch sensor for petting and waking the bot.
- **Web Dashboard**: A modern, responsive web interface hosted on the ESP32 to control modes, send messages, and chat with AI.

## Hardware Requirements

- **Microcontroller**: ESP32-S3 (tested on N16R8 variant)
- **Display**: 1.3" SH1106 I2C OLED Display
- **Actuators**: 2x Micro Servos (SG90 or similar) for Pan/Tilt
- **Audio**: Piezo Buzzer
- **Input**: Capacitive Touch Sensor (or wire connected to touch pin)
- **Power**: 5V Power Supply

### Pin Configuration

| Component | ESP32 Pin |
| :--- | :--- |
| **Servo Nod** | GPIO 4 |
| **Servo Shake** | GPIO 5 |
| **Buzzer** | GPIO 6 |
| **Touch** | GPIO 2 |
| **I2C SDA** | Default (GPIO 8 on some S3 boards) |
| **I2C SCL** | Default (GPIO 9 on some S3 boards) |

*Note: I2C pins may vary by board definition.*

## Software Dependencies

This project uses the following libraries:
- `ESP32Servo`
- `Adafruit GFX Library`
- `Adafruit SH110X`
- `ArduinoJson`
- `FluxGarage RoboEyes`
- `CuteBuzzerSounds` (Adapted as `CuteSounds` in this repo)

## Setup & Installation

1.  **Clone the Repository**:
    ```bash
    git clone https://github.com/yourusername/companion-bot-v3.git
    ```
2.  **Open in Arduino IDE**: Open the `companion_bot.ino` file.
3.  **Install Libraries**: Use the Library Manager to install the dependencies listed above.
4.  **Configure Credentials**:
    Edit the top of `companion_bot.ino` to add your WiFi and API keys:
    ```cpp
    const char* ssid = "YOUR_WIFI_SSID";
    const char* password = "YOUR_WIFI_PASSWORD";
    const char* weatherApiKey = "YOUR_OPENWEATHERMAP_KEY";
    const char* groqApiKey = "YOUR_GROQ_API_KEY";
    ```
5.  **Upload**: Select your ESP32-S3 board and upload the sketch.

## Usage

### Web Dashboard
Once connected to WiFi, the bot will print its IP address to the Serial Monitor (e.g., `http://192.168.1.100`). Visit this address in your browser to access the control panel.

- **Modes**: Switch between Face, Clock, Weather, AI Chat, etc.
- **AI Chat**: Type messages to chat with the integrated Groq AI.
- **Controls**: Trigger animations (Nod, Shake, Jump) and sounds manually.
- **Message**: Send text to scroll across the bot's screen.

### Serial Commands
You can also control the bot via USB Serial (115200 baud):
- `MODE:FACE`, `MODE:CLOCK`, etc. - Switch modes.
- `CPU:50,RAM:60` - Update system stats.
- `NOTIFY:Title|Body` - Display a notification.

## License
[MIT](LICENSE)
