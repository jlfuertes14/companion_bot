//***********************************************************************************************
//  Companion Bot v3 - Full Featured
//  
//  Features:
//  - Multiple display modes: Face, Clock, Weather, Stats, Pomodoro, Message
//  - Web server dashboard for control
//  - USB Serial command protocol  
//  - CuteBuzzerSounds for cute robot sounds
//  - Servo idle detachment (fixes jitter)
//
//  Hardware: ESP32-S3 N16R8, SH1106 OLED, 2x Servos, Buzzer, Touch sensor
//***********************************************************************************************

#include <ESP32Servo.h>
#include <SPI.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>
#include <WiFi.h>
#include <WebServer.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
// #include <ESP32_AI_Connect.h>  // Not needed for Groq
#include <time.h>
#include <FluxGarage_RoboEyes.h>
#include "CuteSounds.h"
#include "reze_chainsaw_man.h"

// ==================== WIFI CONFIGURATION ====================
// IMPORTANT: Create a file named "secrets.h" with your actual credentials
// Copy secrets.h.example to secrets.h and fill in your values
#ifndef SECRETS_H
const char* ssid = "your_wifi_ssid";
const char* password = "your_wifi_password";
const char* weatherApiKey = "your_openweather_api_key";
const char* groqApiKey = "your_groq_api_key";
const char* city = "YourCity,CountryCode";  // Example: "Manila,PH"
#else
#include "secrets.h"
#endif
const long gmtOffset_sec = 8 * 3600;
const int daylightOffset_sec = 0;

// ==================== PIN DEFINITIONS ====================
#define SERVO_NOD_PIN     4
#define SERVO_SHAKE_PIN   5
#define BUZZER_PIN        6
#define TOUCH_PIN         2

// ==================== DISPLAY CONFIGURATION ====================
#define i2c_Address 0x3c
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1

// ==================== SERVO CONFIGURATION ====================
#define SERVO_CENTER      65
#define NOD_UP            20
#define NOD_DOWN          55
#define NOD_CENTER        22
#define SHAKE_LEFT        45
#define SHAKE_RIGHT       105
#define SERVO_IDLE_TIMEOUT 2000

// ==================== TOUCH CONFIGURATION ====================
#define TOUCH_THRESHOLD   54000
#define TOUCH_DEBOUNCE    300
#define LONG_PRESS_TIME   1500

// ==================== TIMING ====================
#define IDLE_BEHAVIOR_MIN   5000
#define IDLE_BEHAVIOR_MAX   15000
#define DISPLAY_UPDATE_MS   50
#define WEATHER_UPDATE_MS   600000

// ==================== OBJECTS ====================
Adafruit_SH1106G display = Adafruit_SH1106G(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
RoboEyes<Adafruit_SH1106G> roboEyes(display);
Servo servoNod;
Servo servoShake;
WebServer server(80);
// ESP32_AI_Connect* aiClient = nullptr;  // Not used anymore

// ==================== DISPLAY MODES ====================
enum DisplayMode { 
  MODE_FACE, MODE_CLOCK, MODE_WEATHER, MODE_REZE, MODE_STATS, 
  MODE_POMODORO, MODE_MESSAGE, MODE_COUNTDOWN, MODE_BITCOIN,
  MODE_QUOTE, MODE_NOTIFICATION, MODE_SYSMONITOR, MODE_QRCODE, MODE_REACTIONS, MODE_AI_CHAT
};
DisplayMode currentDisplayMode = MODE_FACE;
const char* modeNames[] = {"Face", "Clock", "Weather", "Reze", "Stats", "Pomodoro", "Message", 
                           "Countdown", "Bitcoin", "Quote", "Notify", "SysMon", "QR", "React", "AI Chat"};
const int NUM_MODES = 15;

// ==================== ANIMATION STATE ====================
enum AnimationType {
  ANIM_NONE, ANIM_NOD_YES, ANIM_SHAKE_NO, ANIM_TILT_HEAD,
  ANIM_WIGGLE, ANIM_BOUNCE, ANIM_LOOK_AROUND, ANIM_SLEEPY_BOB,
  ANIM_EXCITED_JUMP, ANIM_CURIOUS_LOOK, ANIM_MULTI_TOUCH
};
AnimationType currentAnimation = ANIM_NONE;
int animStep = 0;
unsigned long animStepStart = 0;
bool tiltDirection = false;
int curiousDirection = 0;

// ==================== MOOD ====================
enum BotMood { MOOD_HAPPY, MOOD_CURIOUS, MOOD_SLEEPY, MOOD_SURPRISED, MOOD_PLAYFUL };
BotMood currentMood = MOOD_HAPPY;

// ==================== POMODORO ====================
bool pomodoroActive = false;
bool pomodoroWork = true;  // true = work, false = break
unsigned long pomodoroStart = 0;
int pomodoroWorkMins = 25;
int pomodoroBreakMins = 5;

// ==================== MESSAGE MODE ====================
String customMessage = "Hello!";
int messageScrollX = SCREEN_WIDTH;

// ==================== COUNTDOWN MODE ====================
unsigned long countdownTarget = 0;
String countdownLabel = "Event";
bool countdownActive = false;

// ==================== BITCOIN/CRYPTO MODE ====================
float bitcoinPrice = 0;
float bitcoinChange = 0;
unsigned long lastBtcUpdate = 0;
#define BTC_UPDATE_MS 60000

// ==================== QUOTE MODE ====================
String currentQuote = "Loading...";
String quoteAuthor = "";
unsigned long lastQuoteUpdate = 0;
#define QUOTE_UPDATE_MS 300000

// ==================== NOTIFICATION MODE ====================
String notificationTitle = "No notifications";
String notificationBody = "";
unsigned long notificationTime = 0;

// ==================== SYSTEM MONITOR MODE ====================
int cpuUsage = 0;
int ramUsage = 0;
int ramTotal = 0;
String pcName = "PC";

// ==================== REACTIONS/GIF MODE ====================
int currentReaction = 0;
const int NUM_REACTIONS = 6;  // Happy, Sad, Love, Angry, Sleep, Confused

// ==================== REZE GIF MODE ====================
uint8_t rezeFrameIndex = 0;
unsigned long lastRezeFrameTime = 0;

// ==================== AI CHAT MODE ====================
String aiPrompt = "";
String aiResponse = "Ask me anything!";
bool aiIsThinking = false;
int aiScrollX = SCREEN_WIDTH;  // Horizontal scroll position
const int AI_LINE_HEIGHT = 10;

// ==================== QR CODE MODE ====================
String qrCodeUrl = "https://github.com";  // Default URL

// ==================== STATE VARIABLES ====================
unsigned long lastTouchTime = 0;
unsigned long nextIdleBehaviorTime = 0;
unsigned long lastDisplayUpdate = 0;
unsigned long lastServoMove = 0;
unsigned long lastWeatherUpdate = 0;
unsigned long touchStartTime = 0;
unsigned long startTime = 0;
int touchCount = 0;
int totalTouchCount = 0;

int currentNodAngle = NOD_CENTER;
int currentShakeAngle = SERVO_CENTER;

bool servosAttached = true;
bool isTouching = false;
bool longPressHandled = false;
bool wifiConnected = false;

// ==================== WEATHER DATA ====================
String weatherDescription = "Loading...";
float temperature = 0;
String weatherIcon = "01d";

// ==================== FUNCTION DECLARATIONS ====================
void initializeHardware();
void initializeDisplay();
void initializeServos();
void initializeWiFi();
void initializeWebServer();
void handleTouch();
void handleSerialCommands();
void updateAnimation();
void updateDisplay();
void updateWeather();
void checkServoIdle();
void startAnimation(AnimationType anim);
void playCuteSound(CuteSound sound);
void showEmotion(BotMood mood);
void performIdleBehavior();
void cycleDisplayMode();
void drawClockScreen();
void drawWeatherScreen();
void drawStatsScreen();
void drawPomodoroScreen();
void drawMessageScreen();
void drawWeatherIcon(int x, int y, String icon);
void drawRezeScreen();
void drawAIChatScreen();
void chatWithGemini(String prompt);
void drawCountdownScreen();
void drawBitcoinScreen();
void drawQuoteScreen();
void drawNotificationScreen();
void drawSysMonitorScreen();
void drawQRCodeScreen();
void drawReactionsScreen();
void updateBitcoin();
void updateQuote();
void reactToTouch();

// Web handlers
void handleRoot();
void handleApi();
void handleNotFound();

// ==================== SETUP ====================
void setup() {
  Serial.begin(115200);
  Serial.println("Companion Bot v3 Starting...");
  
  startTime = millis();
  randomSeed(analogRead(0));
  
  initializeHardware();
  initializeDisplay();
  initializeServos();
  initializeWiFi();
  initializeWebServer();
  
  nextIdleBehaviorTime = millis() + random(IDLE_BEHAVIOR_MIN, IDLE_BEHAVIOR_MAX);
  
  playCuteSound(CUTE_CONNECTION);
  startAnimation(ANIM_EXCITED_JUMP);
  
  Serial.println("Companion Bot v3 Ready!");
  Serial.println("Commands: MODE, ANIM, MOOD, MSG, POMO, STATUS");
  Serial.flush();
}

// ==================== MAIN LOOP ====================
void loop() {
  server.handleClient();
  handleSerialCommands();
  
  if (millis() - lastDisplayUpdate >= DISPLAY_UPDATE_MS) {
    updateDisplay();
    lastDisplayUpdate = millis();
  }
  
  updateAnimation();
  handleTouch();
  checkServoIdle();
  
  if (wifiConnected && millis() - lastWeatherUpdate >= WEATHER_UPDATE_MS) {
    updateWeather();
  }
  
  if (currentDisplayMode == MODE_FACE && currentAnimation == ANIM_NONE && 
      millis() > nextIdleBehaviorTime) {
    performIdleBehavior();
    nextIdleBehaviorTime = millis() + random(IDLE_BEHAVIOR_MIN, IDLE_BEHAVIOR_MAX);
  }
  
  yield();
}

// ==================== INITIALIZATION ====================
void initializeHardware() {
  cuteSounds.init(BUZZER_PIN);
  Serial.println("Hardware initialized");
}

void initializeDisplay() {
  Wire.setClock(100000);
  delay(250);
  display.begin(i2c_Address, true);
  
  roboEyes.begin(SCREEN_WIDTH, SCREEN_HEIGHT, 100);
  roboEyes.setWidth(36, 36);
  roboEyes.setHeight(36, 36);
  roboEyes.setBorderradius(8, 8);
  roboEyes.setSpacebetween(10);
  roboEyes.setAutoblinker(ON, 3, 2);
  roboEyes.setIdleMode(ON, 2, 2);
  roboEyes.setCuriosity(ON);
  roboEyes.setHFlicker(OFF, 0);
  roboEyes.setVFlicker(OFF, 0);
  roboEyes.setMood(DEFAULT);
  roboEyes.setPosition(DEFAULT);
  
  Serial.println("Display initialized");
}

void initializeServos() {
  ESP32PWM::allocateTimer(0);
  ESP32PWM::allocateTimer(1);
  ESP32PWM::allocateTimer(2);
  ESP32PWM::allocateTimer(3);
  
  servoNod.setPeriodHertz(50);
  servoShake.setPeriodHertz(50);
  servoNod.attach(SERVO_NOD_PIN, 500, 2400);
  servoShake.attach(SERVO_SHAKE_PIN, 500, 2400);
  servoNod.write(NOD_CENTER);
  servoShake.write(SERVO_CENTER);
  lastServoMove = millis();
  
  Serial.println("Servos initialized");
}

void initializeWiFi() {
  Serial.print("Connecting to WiFi");
  Serial.flush();
  WiFi.begin(ssid, password);
  
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 20) {
    delay(500);
    Serial.print(".");
    attempts++;
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    wifiConnected = true;
    Serial.println("\nWiFi connected!");
    Serial.print("Dashboard: http://");
    Serial.println(WiFi.localIP());
    
    configTime(gmtOffset_sec, daylightOffset_sec, "pool.ntp.org");
    updateWeather();
    
    // Groq API is ready to use via HTTPClient (no initialization needed)
    Serial.println("Groq API Ready!");
  } else {
    Serial.println("\nWiFi failed - continuing offline");
  }
}

void initializeWebServer() {
  server.on("/", handleRoot);
  server.on("/api", handleApi);
  server.onNotFound(handleNotFound);
  server.begin();
  Serial.println("Web server started");
}

// ==================== WEB SERVER HANDLERS ====================
void handleRoot() {
  String html = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta name='viewport' content='width=device-width, initial-scale=1'>
  <title>Companion Bot Control</title>
  <link href="https://fonts.googleapis.com/css2?family=Inter:wght@400;600&display=swap" rel="stylesheet">
  <style>
    :root {
      --bg-color: #0a0a1a;
      --card-bg: rgba(255, 255, 255, 0.05);
      --glass-border: rgba(255, 255, 255, 0.1);
      --accent-primary: #00f5d4;
      --accent-secondary: #f72585;
      --text-main: #ffffff;
      --text-muted: #b0b0c0;
    }
    * { box-sizing: border-box; margin: 0; padding: 0; transition: all 0.3s ease; }
    body {
      font-family: 'Inter', sans-serif;
      background: linear-gradient(135deg, #0a0a1a 0%, #1a1a3e 100%);
      color: var(--text-main);
      padding: 20px;
      min-height: 100vh;
    }
    .container { max-width: 1200px; margin: 0 auto; }
    header {
      text-align: center;
      margin-bottom: 30px;
      padding: 20px;
      background: var(--card-bg);
      backdrop-filter: blur(10px);
      border-radius: 20px;
      border: 1px solid var(--glass-border);
      display: flex;
      justify-content: space-between;
      align-items: center;
    }
    h1 { color: var(--accent-primary); font-size: 24px; text-transform: uppercase; letter-spacing: 2px; }
    .status-badge {
      background: rgba(0, 245, 212, 0.2);
      color: var(--accent-primary);
      padding: 5px 15px;
      border-radius: 20px;
      font-size: 14px;
      font-weight: 600;
    }
    .grid {
      display: grid;
      grid-template-columns: repeat(auto-fit, minmax(300px, 1fr));
      gap: 20px;
    }
    .card {
      background: var(--card-bg);
      backdrop-filter: blur(10px);
      border: 1px solid var(--glass-border);
      border-radius: 20px;
      padding: 20px;
    }
    .card h2 {
      color: var(--accent-secondary);
      margin-bottom: 20px;
      font-size: 18px;
      border-bottom: 1px solid var(--glass-border);
      padding-bottom: 10px;
    }
    .button-grid {
      display: grid;
      grid-template-columns: repeat(3, 1fr);
      gap: 10px;
    }
    button {
      background: rgba(255, 255, 255, 0.05);
      border: 1px solid var(--glass-border);
      color: var(--text-main);
      padding: 12px;
      border-radius: 12px;
      cursor: pointer;
      font-weight: 600;
    }
    button:hover {
      background: var(--accent-primary);
      color: #000;
      transform: translateY(-2px);
      box-shadow: 0 5px 15px rgba(0, 245, 212, 0.3);
    }
    button.active {
      background: var(--accent-secondary);
      border-color: var(--accent-secondary);
    }
    input {
      width: 100%;
      padding: 12px;
      margin-bottom: 10px;
      background: rgba(0, 0, 0, 0.3);
      border: 1px solid var(--glass-border);
      border-radius: 10px;
      color: var(--text-main);
      outline: none;
    }
    input:focus { border-color: var(--accent-primary); }
    
    /* AI Chat Specific */
    .chat-box {
      height: 200px;
      overflow-y: auto;
      background: rgba(0, 0, 0, 0.2);
      border-radius: 10px;
      padding: 10px;
      margin-bottom: 10px;
      font-size: 14px;
    }
    .chat-bubble {
      margin-bottom: 10px;
      padding: 10px;
      border-radius: 10px;
      max-width: 80%;
    }
    .chat-user { background: rgba(247, 37, 133, 0.2); margin-left: auto; text-align: right; }
    .chat-bot { background: rgba(0, 245, 212, 0.2); margin-right: auto; }
    
    @media (max-width: 600px) {
      .button-grid { grid-template-columns: repeat(2, 1fr); }
      header { flex-direction: column; gap: 10px; }
    }
  </style>
</head>
<body>
  <div class="container">
    <header>
      <h1>Companion Bot</h1>
      <div class="status-badge" id="bot-status">Connecting...</div>
    </header>
    
    <div class="grid">
      <!-- Display Modes -->
      <div class="card">
        <h2>Display Modes</h2>
        <div class="button-grid">
          <button onclick="setMode('face')">Face</button>
          <button onclick="setMode('clock')">Clock</button>
          <button onclick="setMode('weather')">Weather</button>
          <button onclick="setMode('reze')">Reze</button>
          <button onclick="setMode('ai_chat')">AI Chat</button>
          <button onclick="setMode('stats')">Stats</button>
          <button onclick="setMode('pomodoro')">Pomodoro</button>
          <button onclick="setMode('bitcoin')">Bitcoin</button>
          <button onclick="setMode('quote')">Quote</button>
        </div>
      </div>

      <!-- AI Chat -->
      <div class="card">
        <h2>Groq AI Chat</h2>
        <div class="chat-box" id="chat-history">
          <div class="chat-bubble chat-bot">Hello! I'm your AI companion powered by Groq.</div>
        </div>
        <div style="display: flex; gap: 10px;">
          <input type="text" id="ai-input" placeholder="Ask something..." onkeypress="if(event.keyCode==13) sendAI()">
          <button onclick="sendAI()" style="width: auto;">Send</button>
        </div>
      </div>

      <!-- Emotions & Animations -->
      <div class="card">
        <h2>Emotions & Actions</h2>
        <div class="button-grid">
          <button onclick="api('mood=happy')">Happy</button>
          <button onclick="api('mood=curious')">Curious</button>
          <button onclick="api('mood=sleepy')">Sleepy</button>
          <button onclick="api('anim=nod')">Nod</button>
          <button onclick="api('anim=shake')">Shake</button>
          <button onclick="api('anim=jump')">Jump</button>
        </div>
      </div>

      <!-- Controls -->
      <div class="card">
        <h2>Quick Controls</h2>
        <input type="text" id="msg-input" placeholder="Display Message">
        <button onclick="api('msg='+document.getElementById('msg-input').value)" style="width: 100%; margin-bottom: 10px;">Send Message</button>
        
        <div style="display: flex; gap: 10px;">
          <button onclick="api('pomo=start')" style="flex: 1;">Start Pomo</button>
          <button onclick="api('pomo=stop')" style="flex: 1; background: rgba(255,0,0,0.2);">Stop</button>
        </div>
      </div>
    </div>
  </div>

  <script>
    function api(query) {
      fetch('/api?' + query)
        .then(response => response.json())
        .then(data => updateStatus(data));
    }

    function setMode(mode) {
      // Use reze specific logic if needed, but api handler handles it
      api('mode=' + mode);
    }

    function sendAI() {
      const input = document.getElementById('ai-input');
      const val = input.value;
      if (!val) return;
      
      // Add user message to chat UI
      const chat = document.getElementById('chat-history');
      chat.innerHTML += `<div class="chat-bubble chat-user">${val}</div>`;
      chat.scrollTop = chat.scrollHeight;
      input.value = '';
      
      // Send to bot
      // We use 'chat' param which triggers MODE_AI_CHAT
      fetch('/api?chat=' + encodeURIComponent(val))
        .then(r => r.json())
        .then(data => {
          // Bot response isn't returned immediately in JSON usually if async
          // But for this simple implementation, we might simulate or just wait for display
          // The bot display updates, web UI doesn't get the streaming text back yet
          // We can just show "Sent to bot"
          chat.innerHTML += `<div class="chat-bubble chat-bot">Thinking... (Check OLED)</div>`;
          chat.scrollTop = chat.scrollHeight;
          updateStatus(data);
        });
    }

    function updateStatus(data) {
      document.getElementById('bot-status').innerText = `Mode: ${data.mode} | Temp: ${data.temp}°C`;
    }

    // Poll status
    setInterval(() => api('status=1'), 5000);
  </script>
</body>
</html>
)rawliteral";
  
  server.send(200, "text/html", html);
}

void handleApi() {
  String response = "{";
  
  // Mode control
  if (server.hasArg("mode")) {
    String mode = server.arg("mode");
    if (mode == "face") currentDisplayMode = MODE_FACE;
    else if (mode == "clock") currentDisplayMode = MODE_CLOCK;
    else if (mode == "weather") currentDisplayMode = MODE_WEATHER;
    else if (mode == "stats") currentDisplayMode = MODE_STATS;
    else if (mode == "pomodoro") currentDisplayMode = MODE_POMODORO;
    else if (mode == "message") currentDisplayMode = MODE_MESSAGE;
    else if (mode == "countdown") currentDisplayMode = MODE_COUNTDOWN;
    else if (mode == "bitcoin") currentDisplayMode = MODE_BITCOIN;
    else if (mode == "quote") currentDisplayMode = MODE_QUOTE;
    else if (mode == "notify") currentDisplayMode = MODE_NOTIFICATION;
    else if (mode == "sysmon") currentDisplayMode = MODE_SYSMONITOR;
    else if (mode == "reze") { currentDisplayMode = MODE_REZE; rezeFrameIndex = 0; }
    else if (mode == "ai_chat") { currentDisplayMode = MODE_AI_CHAT; }
    else if (mode == "reactions") currentDisplayMode = MODE_REACTIONS;
    playCuteSound(CUTE_MODE_CHANGE);
  }
  
  // Countdown control
  if (server.hasArg("countdown")) {
    int mins = server.arg("countdown").toInt();
    countdownTarget = millis() + (mins * 60000);
    countdownActive = true;
    if (server.hasArg("label")) countdownLabel = server.arg("label");
    currentDisplayMode = MODE_COUNTDOWN;
  }
  
  // Notification from PC
  if (server.hasArg("notify_title")) {
    notificationTitle = server.arg("notify_title");
    notificationBody = server.hasArg("notify_body") ? server.arg("notify_body") : "";
    notificationTime = millis();
    currentDisplayMode = MODE_NOTIFICATION;
    playCuteSound(CUTE_BUTTON);
  }
  
  // System monitor from PC
  if (server.hasArg("cpu")) {
    cpuUsage = server.arg("cpu").toInt();
    if (server.hasArg("ram")) ramUsage = server.arg("ram").toInt();
    if (server.hasArg("pcname")) pcName = server.arg("pcname");
  }
  
  // Reaction change
  if (server.hasArg("react")) {
    currentReaction = server.arg("react").toInt() % NUM_REACTIONS;
    currentDisplayMode = MODE_REACTIONS;
  }
  
  // QR code URL
  if (server.hasArg("qr")) {
    qrCodeUrl = server.arg("qr");
    currentDisplayMode = MODE_QRCODE;
  }
  
  // Mood control
  if (server.hasArg("mood")) {
    String mood = server.arg("mood");
    if (mood == "happy") showEmotion(MOOD_HAPPY);
    else if (mood == "curious") showEmotion(MOOD_CURIOUS);
    else if (mood == "surprised") showEmotion(MOOD_SURPRISED);
    else if (mood == "sleepy") showEmotion(MOOD_SLEEPY);
    else if (mood == "playful") showEmotion(MOOD_PLAYFUL);
  }
  
  // Animation control
  if (server.hasArg("anim")) {
    String anim = server.arg("anim");
    if (anim == "nod") startAnimation(ANIM_NOD_YES);
    else if (anim == "shake") startAnimation(ANIM_SHAKE_NO);
    else if (anim == "wiggle") startAnimation(ANIM_WIGGLE);
    else if (anim == "bounce") startAnimation(ANIM_BOUNCE);
    else if (anim == "look") startAnimation(ANIM_LOOK_AROUND);
    else if (anim == "jump") startAnimation(ANIM_EXCITED_JUMP);
  }
  
  // Sound control
  if (server.hasArg("sound")) {
    String snd = server.arg("sound");
    if (snd == "happy") playCuteSound(CUTE_HAPPY);
    else if (snd == "sad") playCuteSound(CUTE_SAD);
    else if (snd == "surprise") playCuteSound(CUTE_SURPRISE);
    else if (snd == "cuddly") playCuteSound(CUTE_CUDDLY);
    else if (snd == "sleeping") playCuteSound(CUTE_SLEEPING);
    else if (snd == "confused") playCuteSound(CUTE_CONFUSED);
  }
  
  // Message control
  if (server.hasArg("msg")) {
    customMessage = server.arg("msg");
    messageScrollX = SCREEN_WIDTH;
    currentDisplayMode = MODE_MESSAGE;
  }
  
  // Pomodoro control
  if (server.hasArg("pomo")) {
    String pomo = server.arg("pomo");
    if (pomo == "start") {
      pomodoroActive = true;
      pomodoroStart = millis();
      pomodoroWork = true;
      currentDisplayMode = MODE_POMODORO;
      playCuteSound(CUTE_HAPPY_SHORT);
    } else if (pomo == "stop") {
      pomodoroActive = false;
      playCuteSound(CUTE_SAD);
    } else if (pomo == "reset") {
      pomodoroStart = millis();
      pomodoroWork = true;
    }
  }

  // AI Chat
  if (server.hasArg("chat")) {
    String prompt = server.arg("chat");
    currentDisplayMode = MODE_AI_CHAT;
    aiPrompt = prompt;
    aiIsThinking = true;
    aiResponse = "Thinking...";
    playCuteSound(CUTE_OHOOH);
    // Process in main loop or trigger here? 
    // Triggering here might block web server, but for simplicity we'll call it.
    // Better to set a flag, but this works for simple requests.
    chatWithGemini(prompt);
  }
  
  // Build response
  response += "\"mode\":\"" + String(modeNames[currentDisplayMode]) + "\",";
  response += "\"mood\":\"" + String(currentMood) + "\",";
  response += "\"temp\":" + String(temperature, 1) + ",";
  response += "\"uptime\":" + String((millis() - startTime) / 1000) + ",";
  response += "\"touches\":" + String(totalTouchCount);
  response += "}";
  
  server.send(200, "application/json", response);
}

void handleNotFound() {
  server.send(404, "text/plain", "Not found");
}

// ==================== SERIAL COMMAND HANDLER ====================
void handleSerialCommands() {
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    cmd.toUpperCase();
    
    if (cmd.startsWith("MODE:")) {
      String mode = cmd.substring(5);
      if (mode == "FACE") currentDisplayMode = MODE_FACE;
      else if (mode == "CLOCK") currentDisplayMode = MODE_CLOCK;
      else if (mode == "WEATHER") currentDisplayMode = MODE_WEATHER;
      else if (mode == "STATS") currentDisplayMode = MODE_STATS;
      else if (mode == "POMODORO") currentDisplayMode = MODE_POMODORO;
      else if (mode == "MESSAGE") currentDisplayMode = MODE_MESSAGE;
      else if (mode == "COUNTDOWN") currentDisplayMode = MODE_COUNTDOWN;
      else if (mode == "BITCOIN") currentDisplayMode = MODE_BITCOIN;
      else if (mode == "QUOTE") currentDisplayMode = MODE_QUOTE;
      else if (mode == "NOTIFY") currentDisplayMode = MODE_NOTIFICATION;
      else if (mode == "SYSMON") currentDisplayMode = MODE_SYSMONITOR;
      else if (mode == "REZE") { currentDisplayMode = MODE_REZE; rezeFrameIndex = 0; }
      else if (mode == "REACTIONS") currentDisplayMode = MODE_REACTIONS;
      Serial.println("OK:MODE=" + String(modeNames[currentDisplayMode]));
      playCuteSound(CUTE_MODE_CHANGE);
    }
    else if (cmd.startsWith("CPU:")) {
      // Format: CPU:50,RAM:60,NAME:MyPC
      int cpuIdx = cmd.indexOf("CPU:");
      int ramIdx = cmd.indexOf(",RAM:");
      int nameIdx = cmd.indexOf(",NAME:");
      if (cpuIdx >= 0) cpuUsage = cmd.substring(cpuIdx + 4, ramIdx > 0 ? ramIdx : cmd.length()).toInt();
      if (ramIdx > 0) ramUsage = cmd.substring(ramIdx + 5, nameIdx > 0 ? nameIdx : cmd.length()).toInt();
      if (nameIdx > 0) pcName = cmd.substring(nameIdx + 6);
      Serial.println("OK:SYSMON");
    }
    else if (cmd.startsWith("NOTIFY:")) {
      // Format: NOTIFY:Title|Body
      String data = cmd.substring(7);
      int sep = data.indexOf('|');
      notificationTitle = sep > 0 ? data.substring(0, sep) : data;
      notificationBody = sep > 0 ? data.substring(sep + 1) : "";
      notificationTime = millis();
      currentDisplayMode = MODE_NOTIFICATION;
      playCuteSound(CUTE_BUTTON);
      Serial.println("OK:NOTIFY");
    }
    else if (cmd.startsWith("REACT:")) {
      currentReaction = cmd.substring(6).toInt() % NUM_REACTIONS;
      currentDisplayMode = MODE_REACTIONS;
      Serial.println("OK:REACT");
    }
    else if (cmd.startsWith("ANIM:")) {
      String anim = cmd.substring(5);
      if (anim == "NOD") startAnimation(ANIM_NOD_YES);
      else if (anim == "SHAKE") startAnimation(ANIM_SHAKE_NO);
      else if (anim == "WIGGLE") startAnimation(ANIM_WIGGLE);
      else if (anim == "BOUNCE") startAnimation(ANIM_BOUNCE);
      else if (anim == "LOOK") startAnimation(ANIM_LOOK_AROUND);
      else if (anim == "JUMP") startAnimation(ANIM_EXCITED_JUMP);
      Serial.println("OK:ANIM");
    }
    else if (cmd.startsWith("MOOD:")) {
      String mood = cmd.substring(5);
      if (mood == "HAPPY") showEmotion(MOOD_HAPPY);
      else if (mood == "CURIOUS") showEmotion(MOOD_CURIOUS);
      else if (mood == "SURPRISED") showEmotion(MOOD_SURPRISED);
      else if (mood == "SLEEPY") showEmotion(MOOD_SLEEPY);
      else if (mood == "PLAYFUL") showEmotion(MOOD_PLAYFUL);
      Serial.println("OK:MOOD");
    }
    else if (cmd.startsWith("MSG:")) {
      customMessage = cmd.substring(4);
      messageScrollX = SCREEN_WIDTH;
      currentDisplayMode = MODE_MESSAGE;
      Serial.println("OK:MSG");
    }
    else if (cmd == "STATUS") {
      Serial.println("MODE:" + String(modeNames[currentDisplayMode]));
      Serial.println("TEMP:" + String(temperature, 1));
      Serial.println("UPTIME:" + String((millis() - startTime) / 1000));
      Serial.println("TOUCHES:" + String(totalTouchCount));
      Serial.println("WIFI:" + String(wifiConnected ? "OK" : "FAIL"));
    }
    else {
      Serial.println("ERR:UNKNOWN");
    }
  }
}

// ==================== CUTE SOUNDS ====================
void playCuteSound(CuteSound sound) {
  cuteSounds.play(sound);
}

// ==================== DISPLAY UPDATE ====================
void updateDisplay() {
  switch (currentDisplayMode) {
    case MODE_FACE: roboEyes.update(); break;
    case MODE_CLOCK: drawClockScreen(); break;
    case MODE_WEATHER: drawWeatherScreen(); break;
    case MODE_REZE: drawRezeScreen(); break;
    case MODE_STATS: drawStatsScreen(); break;
    case MODE_POMODORO: drawPomodoroScreen(); break;
    case MODE_MESSAGE: drawMessageScreen(); break;
    case MODE_COUNTDOWN: drawCountdownScreen(); break;
    case MODE_BITCOIN: drawBitcoinScreen(); break;
    case MODE_QUOTE: drawQuoteScreen(); break;
    case MODE_NOTIFICATION: drawNotificationScreen(); break;
    case MODE_SYSMONITOR: drawSysMonitorScreen(); break;
    case MODE_QRCODE: drawQRCodeScreen(); break;
    case MODE_REACTIONS: drawReactionsScreen(); break;
    case MODE_AI_CHAT: drawAIChatScreen(); break;
  }
}

// ==================== CLOCK SCREEN ====================
void drawClockScreen() {
  display.clearDisplay();
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    display.setTextSize(1);
    display.setTextColor(SH110X_WHITE);
    display.setCursor(20, 28);
    display.print("No time sync");
  } else {
    display.setTextSize(3);
    display.setTextColor(SH110X_WHITE);
    char timeStr[6];
    strftime(timeStr, sizeof(timeStr), "%H:%M", &timeinfo);
    int16_t x = (SCREEN_WIDTH - strlen(timeStr) * 18) / 2;
    display.setCursor(x, 15);
    display.print(timeStr);
    
    display.setTextSize(1);
    char dateStr[20];
    strftime(dateStr, sizeof(dateStr), "%a, %b %d %Y", &timeinfo);
    x = (SCREEN_WIDTH - strlen(dateStr) * 6) / 2;
    display.setCursor(x, 48);
    display.print(dateStr);
  }
  display.display();
}

// ==================== WEATHER SCREEN ====================
void drawWeatherScreen() {
  display.clearDisplay();
  if (!wifiConnected) {
    display.setTextSize(1);
    display.setTextColor(SH110X_WHITE);
    display.setCursor(15, 28);
    display.print("WiFi not connected");
  } else {
    drawWeatherIcon(5, 5, weatherIcon);
    
    display.setTextSize(3);
    display.setTextColor(SH110X_WHITE);
    display.setCursor(58, 5);
    display.print((int)temperature);
    display.setTextSize(1);
    display.print("o");
    display.setTextSize(2);
    display.print("C");
    
    String desc = weatherDescription;
    if (desc.length() > 0) desc[0] = toupper(desc[0]);
    if (desc.length() > 14) desc = desc.substring(0, 14);
    
    display.setTextSize(1);
    int descWidth = desc.length() * 6;
    display.setCursor((SCREEN_WIDTH - descWidth) / 2, 42);
    display.print(desc);
    
    display.setCursor(48, 54);
    display.print("Pasig");
  }
  display.display();
}

void drawWeatherIcon(int x, int y, String icon) {
  if (icon.startsWith("01")) {
    display.fillCircle(x + 20, y + 20, 12, SH110X_WHITE);
  } else if (icon.startsWith("02") || icon.startsWith("03") || icon.startsWith("04")) {
    display.fillCircle(x + 15, y + 25, 10, SH110X_WHITE);
    display.fillCircle(x + 28, y + 22, 12, SH110X_WHITE);
    display.fillCircle(x + 38, y + 27, 8, SH110X_WHITE);
  } else if (icon.startsWith("09") || icon.startsWith("10")) {
    display.fillCircle(x + 20, y + 15, 10, SH110X_WHITE);
    display.fillCircle(x + 32, y + 18, 8, SH110X_WHITE);
    for (int i = 0; i < 4; i++) {
      display.drawLine(x + 12 + i*10, y + 30, x + 10 + i*10, y + 38, SH110X_WHITE);
    }
  } else if (icon.startsWith("11")) {
    display.fillCircle(x + 20, y + 12, 10, SH110X_WHITE);
    display.fillTriangle(x + 22, y + 25, x + 18, y + 35, x + 28, y + 30, SH110X_WHITE);
  } else if (icon.startsWith("13")) {
    display.drawCircle(x + 15, y + 15, 3, SH110X_WHITE);
    display.drawCircle(x + 30, y + 20, 3, SH110X_WHITE);
    display.drawCircle(x + 22, y + 32, 3, SH110X_WHITE);
  } else {
    display.setTextSize(3);
    display.setCursor(x + 10, y + 5);
    display.print("?");
  }
}

// ==================== STATS SCREEN ====================
void drawStatsScreen() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SH110X_WHITE);
  
  display.setCursor(35, 0);
  display.print("Bot Stats");
  display.drawLine(0, 10, 128, 10, SH110X_WHITE);
  
  unsigned long uptime = (millis() - startTime) / 1000;
  int hours = uptime / 3600;
  int mins = (uptime % 3600) / 60;
  display.setCursor(0, 16);
  display.print("Uptime: ");
  if (hours > 0) { display.print(hours); display.print("h "); }
  display.print(mins); display.print("m");
  
  display.setCursor(0, 28);
  display.print("Touches: ");
  display.print(totalTouchCount);
  
  display.setCursor(0, 40);
  display.print("Mode: ");
  display.print(modeNames[currentDisplayMode]);
  
  display.setCursor(0, 52);
  display.print("WiFi: ");
  display.print(wifiConnected ? WiFi.localIP().toString() : "Offline");
  
  display.display();
}

// ==================== POMODORO SCREEN ====================
void drawPomodoroScreen() {
  display.clearDisplay();
  display.setTextColor(SH110X_WHITE);
  
  // Title
  display.setTextSize(1);
  display.setCursor(35, 0);
  display.print(pomodoroWork ? "WORK TIME" : "BREAK TIME");
  
  if (pomodoroActive) {
    int totalSecs = pomodoroWork ? pomodoroWorkMins * 60 : pomodoroBreakMins * 60;
    int elapsed = (millis() - pomodoroStart) / 1000;
    int remaining = totalSecs - elapsed;
    
    if (remaining <= 0) {
      // Switch modes
      pomodoroWork = !pomodoroWork;
      pomodoroStart = millis();
      playCuteSound(pomodoroWork ? CUTE_HAPPY : CUTE_CUDDLY);
      remaining = pomodoroWork ? pomodoroWorkMins * 60 : pomodoroBreakMins * 60;
    }
    
    int mins = remaining / 60;
    int secs = remaining % 60;
    
    // Large timer
    display.setTextSize(4);
    char timeStr[6];
    sprintf(timeStr, "%02d:%02d", mins, secs);
    display.setCursor(10, 20);
    display.print(timeStr);
    
    // Progress bar
    int progress = ((totalSecs - remaining) * SCREEN_WIDTH) / totalSecs;
    display.drawRect(0, 58, SCREEN_WIDTH, 6, SH110X_WHITE);
    display.fillRect(0, 58, progress, 6, SH110X_WHITE);
  } else {
    display.setTextSize(2);
    display.setCursor(20, 25);
    display.print("PAUSED");
    display.setTextSize(1);
    display.setCursor(15, 50);
    display.print("Use web to start");
  }
  
  display.display();
}

// ==================== MESSAGE SCREEN ====================
void drawMessageScreen() {
  display.clearDisplay();
  display.setTextSize(2);
  display.setTextColor(SH110X_WHITE);
  display.setCursor(messageScrollX, 24);
  display.print(customMessage);
  messageScrollX -= 3;
  int textWidth = customMessage.length() * 12;
  if (messageScrollX < -textWidth) messageScrollX = SCREEN_WIDTH;
  display.display();
}

// ==================== COUNTDOWN SCREEN ====================
void drawCountdownScreen() {
  display.clearDisplay();
  display.setTextColor(SH110X_WHITE);
  display.setTextSize(1);
  display.setCursor(30, 0);
  display.print(countdownLabel);
  
  if (countdownActive && countdownTarget > millis()) {
    unsigned long remaining = (countdownTarget - millis()) / 1000;
    int days = remaining / 86400;
    int hours = (remaining % 86400) / 3600;
    int mins = (remaining % 3600) / 60;
    int secs = remaining % 60;
    
    if (days > 0) {
      display.setTextSize(2);
      display.setCursor(20, 20);
      display.print(days); display.print("d ");
      display.print(hours); display.print("h");
      display.setCursor(20, 42);
      display.print(mins); display.print("m ");
      display.print(secs); display.print("s");
    } else {
      display.setTextSize(3);
      char timeStr[9];
      sprintf(timeStr, "%02d:%02d:%02d", hours, mins, secs);
      display.setCursor(5, 25);
      display.print(timeStr);
    }
  } else {
    display.setTextSize(2);
    display.setCursor(15, 25);
    display.print("No timer");
  }
  display.display();
}

// ==================== BITCOIN SCREEN ====================
void drawBitcoinScreen() {
  display.clearDisplay();
  display.setTextColor(SH110X_WHITE);
  
  // Update if needed
  if (wifiConnected && millis() - lastBtcUpdate > BTC_UPDATE_MS) updateBitcoin();
  
  // Title
  display.setTextSize(1);
  display.setCursor(40, 0);
  display.print("BITCOIN");
  
  if (bitcoinPrice > 0) {
    // Price - centered
    display.setTextSize(2);
    String priceStr = "$" + String((int)bitcoinPrice);
    int priceWidth = priceStr.length() * 12;
    display.setCursor((SCREEN_WIDTH - priceWidth) / 2, 20);
    display.print(priceStr);
    
    // Change %
    display.setTextSize(1);
    String changeStr = (bitcoinChange >= 0 ? "+" : "") + String(bitcoinChange, 1) + "% 24h";
    int changeWidth = changeStr.length() * 6;
    display.setCursor((SCREEN_WIDTH - changeWidth) / 2, 45);
    display.print(changeStr);
  } else {
    display.setTextSize(1);
    display.setCursor(30, 30);
    display.print("Loading...");
  }
  display.display();
}

void updateBitcoin() {
  if (!wifiConnected) return;
  Serial.println("Fetching Bitcoin price...");
  HTTPClient http;
  http.begin("http://api.coingecko.com/api/v3/simple/price?ids=bitcoin&vs_currencies=usd&include_24hr_change=true");
  int code = http.GET();
  Serial.print("BTC HTTP: ");
  Serial.println(code);
  if (code == 200) {
    String payload = http.getString();
    Serial.println(payload);
    JsonDocument doc;
    deserializeJson(doc, payload);
    bitcoinPrice = doc["bitcoin"]["usd"];
    bitcoinChange = doc["bitcoin"]["usd_24h_change"];
    Serial.print("BTC Price: $");
    Serial.println(bitcoinPrice);
  }
  http.end();
  lastBtcUpdate = millis();
}

// ==================== QUOTE SCREEN ====================
void drawQuoteScreen() {
  display.clearDisplay();
  display.setTextColor(SH110X_WHITE);
  display.setTextSize(1);
  
  // Fetch if needed
  if (wifiConnected && currentQuote == "Loading..." && millis() - lastQuoteUpdate > 3000) {
    updateQuote();
  }
  
  // Draw quote with word wrap
  int y = 2;
  int x = 0;
  for (int i = 0; i < currentQuote.length() && y < 50; i++) {
    char c = currentQuote[i];
    display.setCursor(x, y);
    display.print(c);
    x += 6;
    if (x > 122 || c == '\n') {
      x = 0;
      y += 10;
    }
  }
  
  // Author at bottom
  display.setCursor(0, 55);
  display.print("- ");
  display.print(quoteAuthor.substring(0, 18));
  display.display();
}

void updateQuote() {
  if (!wifiConnected) return;
  Serial.println("Fetching quote...");
  HTTPClient http;
  // Using zenquotes.io free API
  http.begin("https://zenquotes.io/api/random");
  int code = http.GET();
  Serial.print("Quote HTTP: ");
  Serial.println(code);
  if (code == 200) {
    String payload = http.getString();
    Serial.println(payload);
    JsonDocument doc;
    deserializeJson(doc, payload);
    currentQuote = doc[0]["q"].as<String>();
    quoteAuthor = doc[0]["a"].as<String>();
    // Truncate if too long
    if (currentQuote.length() > 100) {
      currentQuote = currentQuote.substring(0, 97) + "...";
    }
    Serial.print("Quote: ");
    Serial.println(currentQuote);
  } else {
    currentQuote = "Stay positive!";
    quoteAuthor = "Unknown";
  }
  http.end();
  lastQuoteUpdate = millis();
}

// ==================== NOTIFICATION SCREEN ====================
void drawNotificationScreen() {
  display.clearDisplay();
  display.setTextColor(SH110X_WHITE);
  
  display.setTextSize(1);
  display.setCursor(35, 0);
  display.print("NOTIFY");
  display.drawLine(0, 10, 128, 10, SH110X_WHITE);
  
  display.setTextSize(1);
  display.setCursor(0, 16);
  display.print(notificationTitle.substring(0, 21));
  
  display.setCursor(0, 30);
  display.print(notificationBody.substring(0, 21));
  display.setCursor(0, 42);
  display.print(notificationBody.substring(21, 42));
  
  if (notificationTime > 0) {
    display.setCursor(0, 54);
    unsigned long ago = (millis() - notificationTime) / 1000;
    if (ago < 60) { display.print(ago); display.print("s ago"); }
    else { display.print(ago / 60); display.print("m ago"); }
  }
  display.display();
}

// ==================== SYSTEM MONITOR SCREEN ====================
void drawSysMonitorScreen() {
  display.clearDisplay();
  display.setTextColor(SH110X_WHITE);
  
  display.setTextSize(1);
  display.setCursor(5, 0);
  display.print(pcName);
  display.print(" Monitor");
  display.drawLine(0, 10, 128, 10, SH110X_WHITE);
  
  // CPU bar
  display.setCursor(0, 16);
  display.print("CPU:");
  display.drawRect(30, 16, 90, 8, SH110X_WHITE);
  display.fillRect(30, 16, (cpuUsage * 90) / 100, 8, SH110X_WHITE);
  display.setCursor(105, 16);
  display.print(cpuUsage);
  
  // RAM bar
  display.setCursor(0, 32);
  display.print("RAM:");
  display.drawRect(30, 32, 90, 8, SH110X_WHITE);
  display.fillRect(30, 32, (ramUsage * 90) / 100, 8, SH110X_WHITE);
  display.setCursor(105, 32);
  display.print(ramUsage);
  
  display.setCursor(0, 50);
  display.print("Send: CPU:xx RAM:xx");
  display.display();
}

// ==================== QR CODE SCREEN ====================
void drawQRCodeScreen() {
  display.clearDisplay();
  display.setTextColor(SH110X_WHITE);
  
  // Draw QR-style frame
  // Outer border
  display.drawRect(0, 0, 128, 64, SH110X_WHITE);
  display.drawRect(2, 2, 124, 60, SH110X_WHITE);
  
  // Corner finder patterns (QR code style)
  // Top-left
  display.fillRect(6, 6, 14, 14, SH110X_WHITE);
  display.fillRect(9, 9, 8, 8, SH110X_BLACK);
  display.fillRect(11, 11, 4, 4, SH110X_WHITE);
  
  // Top-right
  display.fillRect(108, 6, 14, 14, SH110X_WHITE);
  display.fillRect(111, 9, 8, 8, SH110X_BLACK);
  display.fillRect(113, 11, 4, 4, SH110X_WHITE);
  
  // Bottom-left
  display.fillRect(6, 44, 14, 14, SH110X_WHITE);
  display.fillRect(9, 47, 8, 8, SH110X_BLACK);
  display.fillRect(11, 49, 4, 4, SH110X_WHITE);
  
  // Show URL in center
  display.setTextSize(1);
  String shortUrl = qrCodeUrl;
  if (shortUrl.startsWith("https://")) shortUrl = shortUrl.substring(8);
  if (shortUrl.startsWith("http://")) shortUrl = shortUrl.substring(7);
  
  // Split and display URL on multiple lines if needed
  int y = 26;
  if (shortUrl.length() <= 16) {
    display.setCursor((128 - shortUrl.length() * 6) / 2, y);
    display.print(shortUrl);
  } else {
    // First line
    display.setCursor(24, y - 5);
    display.print(shortUrl.substring(0, 14));
    // Second line
    display.setCursor(24, y + 7);
    display.print(shortUrl.substring(14, min(28, (int)shortUrl.length())));
  }
  
  display.display();
}

// ==================== REACTIONS/GIF SCREEN ====================
void drawReactionsScreen() {
  display.clearDisplay();
  display.setTextColor(SH110X_WHITE);
  
  // Draw animated reaction based on currentReaction
  int cx = 64, cy = 32;
  static int frame = 0;
  frame = (frame + 1) % 10;
  
  switch (currentReaction) {
    case 0: // Happy - bouncing smile
      display.fillCircle(cx, cy + (frame % 3), 25, SH110X_WHITE);
      display.fillCircle(cx - 8, cy - 5, 4, SH110X_BLACK);
      display.fillCircle(cx + 8, cy - 5, 4, SH110X_BLACK);
      display.drawLine(cx - 10, cy + 8, cx + 10, cy + 8, SH110X_BLACK);
      break;
    case 1: // Sad
      display.fillCircle(cx, cy, 25, SH110X_WHITE);
      display.fillCircle(cx - 8, cy - 5, 4, SH110X_BLACK);
      display.fillCircle(cx + 8, cy - 5, 4, SH110X_BLACK);
      display.drawLine(cx - 8, cy + 12, cx + 8, cy + 8, SH110X_BLACK);
      break;
    case 2: // Love - heart
      display.fillCircle(cx - 10, cy - 5, 15, SH110X_WHITE);
      display.fillCircle(cx + 10, cy - 5, 15, SH110X_WHITE);
      display.fillTriangle(cx - 25, cy, cx, cy + 25, cx + 25, cy, SH110X_WHITE);
      break;
    case 3: // Angry
      display.fillCircle(cx, cy, 25, SH110X_WHITE);
      display.fillCircle(cx - 8, cy - 3, 4, SH110X_BLACK);
      display.fillCircle(cx + 8, cy - 3, 4, SH110X_BLACK);
      display.drawLine(cx - 15, cy - 12, cx - 5, cy - 8, SH110X_BLACK);
      display.drawLine(cx + 15, cy - 12, cx + 5, cy - 8, SH110X_BLACK);
      break;
    case 4: // Sleep - ZZZ
      display.fillCircle(cx - 20, cy, 20, SH110X_WHITE);
      display.drawLine(cx - 28, cy - 5, cx - 12, cy - 5, SH110X_BLACK);
      display.setTextSize(2);
      display.setCursor(cx + 5, cy - 20 + frame);
      display.print("Z");
      display.setCursor(cx + 20, cy - 10);
      display.print("z");
      break;
    case 5: // Confused - spinning
      display.fillCircle(cx, cy, 25, SH110X_WHITE);
      display.fillCircle(cx - 8 + frame % 3, cy - 5, 4, SH110X_BLACK);
      display.fillCircle(cx + 8 - frame % 3, cy - 5, 4, SH110X_BLACK);
      display.drawLine(cx - 8, cy + 10, cx + 8, cy + 8, SH110X_BLACK);
      break;
  }
  
  display.setTextSize(1);
  display.setCursor(0, 56);
  const char* reactNames[] = {"Happy", "Sad", "Love", "Angry", "Sleep", "Confused"};
  display.print("< ");
  display.print(reactNames[currentReaction]);
  display.print(" >");
  display.display();
}

// ==================== REZE GIF SCREEN ====================
void drawRezeScreen() {
  // Check if it's time for next frame
  if (millis() - lastRezeFrameTime >= reze_chainsaw_man_delays[rezeFrameIndex]) {
    lastRezeFrameTime = millis();
    
    display.clearDisplay();
    
    // Draw current frame from PROGMEM
    for (uint16_t y = 0; y < REZE_CHAINSAW_MAN_HEIGHT; y++) {
      for (uint16_t x = 0; x < REZE_CHAINSAW_MAN_WIDTH; x++) {
        uint16_t byteIndex = y * ((REZE_CHAINSAW_MAN_WIDTH + 7) / 8) + (x / 8);
        uint8_t bitIndex = 7 - (x % 8);
        uint8_t frameByte = pgm_read_byte(&reze_chainsaw_man_frames[rezeFrameIndex][byteIndex]);
        if (frameByte & (1 << bitIndex)) {
          display.drawPixel(x, y, SH110X_WHITE);
        }
      }
    }
    
    display.display();
    
    // Advance to next frame (loop)
    rezeFrameIndex++;
    if (rezeFrameIndex >= REZE_CHAINSAW_MAN_FRAME_COUNT) {
      rezeFrameIndex = 0;
    }
  }
}

// ==================== WEATHER UPDATE ====================
void updateWeather() {
  if (!wifiConnected) return;
  
  HTTPClient http;
  String url = "http://api.openweathermap.org/data/2.5/weather?q=" + 
               String(city) + "&appid=" + String(weatherApiKey) + "&units=metric";
  
  http.begin(url);
  int httpCode = http.GET();
  
  if (httpCode == 200) {
    String payload = http.getString();
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, payload);
    
    if (!error) {
      temperature = doc["main"]["temp"];
      weatherDescription = doc["weather"][0]["description"].as<String>();
      weatherIcon = doc["weather"][0]["icon"].as<String>();
    }
  }
  
  http.end();
  lastWeatherUpdate = millis();
}

// ==================== SERVO IDLE CHECK ====================
void checkServoIdle() {
  if (servosAttached && currentAnimation == ANIM_NONE && 
      millis() - lastServoMove > SERVO_IDLE_TIMEOUT) {
    servoNod.detach();
    servoShake.detach();
    servosAttached = false;
  }
}

void reattachServos() {
  if (!servosAttached) {
    servoNod.attach(SERVO_NOD_PIN, 500, 2400);
    servoShake.attach(SERVO_SHAKE_PIN, 500, 2400);
    servosAttached = true;
  }
  lastServoMove = millis();
}

// ==================== TOUCH HANDLING ====================
void handleTouch() {
  int touchValue = touchRead(TOUCH_PIN);
  bool touched = touchValue > TOUCH_THRESHOLD;
  
  if (touched && !isTouching) {
    isTouching = true;
    touchStartTime = millis();
    longPressHandled = false;
  }
  
  if (touched && isTouching) {
    if (!longPressHandled && millis() - touchStartTime >= LONG_PRESS_TIME) {
      cycleDisplayMode();
      longPressHandled = true;
    }
  }
  
  if (!touched && isTouching) {
    isTouching = false;
    if (!longPressHandled && millis() - touchStartTime < LONG_PRESS_TIME) {
      if (millis() - lastTouchTime > TOUCH_DEBOUNCE) {
        touchCount++;
        totalTouchCount++;
        lastTouchTime = millis();
        
        if (currentDisplayMode == MODE_FACE) {
          if (touchCount >= 5) {
            showEmotion(MOOD_PLAYFUL);
            playCuteSound(CUTE_SUPER_HAPPY);
            startAnimation(ANIM_MULTI_TOUCH);
            touchCount = 0;
          } else {
            reactToTouch();
          }
        }
      }
    }
  }
  
  if (millis() - lastTouchTime > 2000) touchCount = 0;
}

void cycleDisplayMode() {
  currentDisplayMode = (DisplayMode)((currentDisplayMode + 1) % NUM_MODES);
  playCuteSound(CUTE_MODE_CHANGE);
  display.clearDisplay();
  display.display();
}

void reactToTouch() {
  int reaction = random(6);
  switch (reaction) {
    case 0: showEmotion(MOOD_HAPPY); playCuteSound(CUTE_HAPPY); startAnimation(ANIM_NOD_YES); break;
    case 1: showEmotion(MOOD_CURIOUS); playCuteSound(CUTE_OHOOH); startAnimation(ANIM_CURIOUS_LOOK); break;
    case 2: showEmotion(MOOD_PLAYFUL); playCuteSound(CUTE_HAPPY_SHORT); startAnimation(ANIM_WIGGLE); break;
    case 3: showEmotion(MOOD_SURPRISED); playCuteSound(CUTE_SURPRISE); startAnimation(ANIM_BOUNCE); break;
    case 4: showEmotion(MOOD_HAPPY); playCuteSound(CUTE_CUDDLY); tiltDirection = random(2); startAnimation(ANIM_TILT_HEAD); break;
    case 5: showEmotion(MOOD_CURIOUS); playCuteSound(CUTE_BUTTON); startAnimation(ANIM_LOOK_AROUND); break;
  }
}

// ==================== IDLE BEHAVIORS ====================
void performIdleBehavior() {
  if (currentDisplayMode != MODE_FACE) return;
  
  int action = random(10);
  switch (action) {
    case 0: case 1: showEmotion(MOOD_CURIOUS); startAnimation(ANIM_LOOK_AROUND); break;
    case 2: tiltDirection = random(2); startAnimation(ANIM_TILT_HEAD); break;
    case 3: showEmotion(MOOD_SLEEPY); playCuteSound(CUTE_SLEEPING); startAnimation(ANIM_SLEEPY_BOB); break;
    case 4: startAnimation(ANIM_NOD_YES); break;
    case 5: showEmotion(MOOD_PLAYFUL); startAnimation(ANIM_WIGGLE); break;
    case 6: roboEyes.setMood(DEFAULT); break;
    case 7: showEmotion(MOOD_CURIOUS); startAnimation(ANIM_SHAKE_NO); break;
    case 8: showEmotion(MOOD_HAPPY); playCuteSound(CUTE_CUDDLY); break;
    case 9: showEmotion(MOOD_HAPPY); break;
  }
}

// ==================== EMOTION DISPLAY ====================
void showEmotion(BotMood mood) {
  currentMood = mood;
  roboEyes.setWidth(36, 36);
  roboEyes.setHeight(36, 36);
  
  switch (mood) {
    case MOOD_HAPPY: roboEyes.setMood(HAPPY); break;
    case MOOD_CURIOUS: roboEyes.setMood(DEFAULT); break;
    case MOOD_SLEEPY: roboEyes.setMood(TIRED); break;
    case MOOD_SURPRISED: roboEyes.setMood(DEFAULT); roboEyes.setWidth(42, 42); roboEyes.setHeight(42, 42); break;
    case MOOD_PLAYFUL: roboEyes.setMood(HAPPY); break;
  }
}

// ==================== START ANIMATION ====================
void startAnimation(AnimationType anim) {
  reattachServos();
  currentAnimation = anim;
  animStep = 0;
  animStepStart = millis();
  
  switch (anim) {
    case ANIM_NOD_YES: roboEyes.setPosition(N); servoNod.write(NOD_UP); break;
    case ANIM_SHAKE_NO: servoShake.write(SHAKE_LEFT); roboEyes.setPosition(W); break;
    case ANIM_TILT_HEAD:
      if (tiltDirection) { servoShake.write(SHAKE_LEFT + 10); roboEyes.setPosition(W); }
      else { servoShake.write(SHAKE_RIGHT - 10); roboEyes.setPosition(E); }
      break;
    case ANIM_WIGGLE: servoShake.write(SERVO_CENTER - 15); servoNod.write(NOD_CENTER - 10); break;
    case ANIM_BOUNCE: servoNod.write(NOD_UP - 10); break;
    case ANIM_LOOK_AROUND: servoShake.write(SHAKE_LEFT); roboEyes.setPosition(W); break;
    case ANIM_SLEEPY_BOB: roboEyes.setMood(TIRED); servoNod.write(NOD_DOWN); break;
    case ANIM_EXCITED_JUMP: servoNod.write(NOD_UP - 15); break;
    case ANIM_CURIOUS_LOOK:
      curiousDirection = random(4);
      switch (curiousDirection) {
        case 0: servoShake.write(SHAKE_LEFT); servoNod.write(NOD_UP); roboEyes.setPosition(NW); break;
        case 1: servoShake.write(SHAKE_RIGHT); servoNod.write(NOD_UP); roboEyes.setPosition(NE); break;
        case 2: servoShake.write(SHAKE_LEFT); servoNod.write(NOD_DOWN); roboEyes.setPosition(SW); break;
        case 3: servoShake.write(SHAKE_RIGHT); servoNod.write(NOD_DOWN); roboEyes.setPosition(SE); break;
      }
      break;
    case ANIM_MULTI_TOUCH: servoNod.write(NOD_UP - 15); break;
    default: break;
  }
  lastServoMove = millis();
}

// ==================== UPDATE ANIMATION ====================
void updateAnimation() {
  if (currentAnimation == ANIM_NONE) return;
  unsigned long elapsed = millis() - animStepStart;
  
  switch (currentAnimation) {
    case ANIM_NOD_YES:
      if (elapsed >= 150) {
        animStep++; animStepStart = millis();
        if (animStep >= 6) {
          servoNod.write(NOD_CENTER); roboEyes.setPosition(DEFAULT);
          roboEyes.anim_laugh(); currentAnimation = ANIM_NONE; lastServoMove = millis();
        } else { servoNod.write(animStep % 2 == 0 ? NOD_UP : NOD_DOWN); }
      }
      break;
    case ANIM_SHAKE_NO:
      if (elapsed >= 150) {
        animStep++; animStepStart = millis();
        if (animStep >= 6) {
          servoShake.write(SERVO_CENTER); roboEyes.setPosition(DEFAULT);
          roboEyes.anim_confused(); currentAnimation = ANIM_NONE; lastServoMove = millis();
        } else {
          if (animStep % 2 == 0) { servoShake.write(SHAKE_LEFT); roboEyes.setPosition(W); }
          else { servoShake.write(SHAKE_RIGHT); roboEyes.setPosition(E); }
        }
      }
      break;
    case ANIM_TILT_HEAD:
      if (elapsed >= 1000) {
        servoShake.write(SERVO_CENTER); roboEyes.setPosition(DEFAULT);
        currentAnimation = ANIM_NONE; lastServoMove = millis();
      }
      break;
    case ANIM_WIGGLE:
      if (elapsed >= 100) {
        animStep++; animStepStart = millis();
        if (animStep >= 8) {
          servoShake.write(SERVO_CENTER); servoNod.write(NOD_CENTER);
          currentAnimation = ANIM_NONE; lastServoMove = millis();
        } else {
          if (animStep % 2 == 0) { servoShake.write(SERVO_CENTER - 15); servoNod.write(NOD_CENTER - 10); }
          else { servoShake.write(SERVO_CENTER + 15); servoNod.write(NOD_CENTER + 10); }
        }
      }
      break;
    case ANIM_BOUNCE:
      if (elapsed >= 100) {
        animStep++; animStepStart = millis();
        if (animStep >= 6) {
          servoNod.write(NOD_CENTER); roboEyes.anim_confused();
          currentAnimation = ANIM_NONE; lastServoMove = millis();
        } else { servoNod.write(animStep % 2 == 0 ? NOD_UP - 10 : NOD_DOWN + 10); }
      }
      break;
    case ANIM_LOOK_AROUND:
      if (animStep == 0 && elapsed >= 500) { animStep = 1; animStepStart = millis(); servoShake.write(SHAKE_RIGHT); roboEyes.setPosition(E); }
      else if (animStep == 1 && elapsed >= 500) { animStep = 2; animStepStart = millis(); servoNod.write(NOD_UP); servoShake.write(SERVO_CENTER); roboEyes.setPosition(N); }
      else if (animStep == 2 && elapsed >= 400) { animStep = 3; animStepStart = millis(); servoNod.write(NOD_DOWN); roboEyes.setPosition(S); }
      else if (animStep == 3 && elapsed >= 400) { servoNod.write(NOD_CENTER); servoShake.write(SERVO_CENTER); roboEyes.setPosition(DEFAULT); currentAnimation = ANIM_NONE; lastServoMove = millis(); }
      break;
    case ANIM_SLEEPY_BOB:
      if (animStep == 0 && elapsed >= 800) { animStep = 1; animStepStart = millis(); servoNod.write(NOD_CENTER - 10); }
      else if (animStep == 1 && elapsed >= 400) { animStep = 2; animStepStart = millis(); servoNod.write(NOD_DOWN); }
      else if (animStep == 2 && elapsed >= 800) { animStep = 3; animStepStart = millis(); servoNod.write(NOD_CENTER - 10); }
      else if (animStep == 3 && elapsed >= 400) { servoNod.write(NOD_CENTER); currentAnimation = ANIM_NONE; lastServoMove = millis(); }
      break;
    case ANIM_EXCITED_JUMP:
      if (elapsed >= 80) {
        animStep++; animStepStart = millis();
        if (animStep >= 8) { servoNod.write(NOD_CENTER); roboEyes.anim_laugh(); currentAnimation = ANIM_NONE; lastServoMove = millis(); }
        else { servoNod.write(animStep % 2 == 0 ? NOD_UP - 15 : NOD_DOWN + 15); }
      }
      break;
    case ANIM_CURIOUS_LOOK:
      if (elapsed >= 1500) { servoNod.write(NOD_CENTER); servoShake.write(SERVO_CENTER); roboEyes.setPosition(DEFAULT); currentAnimation = ANIM_NONE; lastServoMove = millis(); }
      break;
    case ANIM_MULTI_TOUCH:
      if (animStep < 8 && elapsed >= 80) {
        animStep++; animStepStart = millis();
        if (animStep < 8) { servoNod.write(animStep % 2 == 0 ? NOD_UP - 15 : NOD_DOWN + 15); }
        else { servoShake.write(SERVO_CENTER - 15); servoNod.write(NOD_CENTER - 10); }
      } else if (animStep >= 8 && animStep < 16 && elapsed >= 100) {
        animStep++; animStepStart = millis();
        if (animStep < 16) {
          if (animStep % 2 == 0) { servoShake.write(SERVO_CENTER - 15); servoNod.write(NOD_CENTER - 10); }
          else { servoShake.write(SERVO_CENTER + 15); servoNod.write(NOD_CENTER + 10); }
        } else { servoShake.write(SERVO_CENTER); servoNod.write(NOD_UP); roboEyes.setPosition(N); }
      } else if (animStep >= 16 && elapsed >= 150) {
        animStep++; animStepStart = millis();
        if (animStep >= 22) { servoNod.write(NOD_CENTER); roboEyes.setPosition(DEFAULT); roboEyes.anim_laugh(); currentAnimation = ANIM_NONE; lastServoMove = millis(); }
        else { servoNod.write(animStep % 2 == 0 ? NOD_UP : NOD_DOWN); }
      }
      break;
    default: currentAnimation = ANIM_NONE; break;
  }
}

// ==================== AI CHAT SCREEN ====================
void drawAIChatScreen() {
  display.clearDisplay();
  display.setTextColor(SH110X_WHITE);
  
  // Header
  display.setTextSize(1);
  display.setCursor(0, 0);
  if (aiIsThinking) {
    display.print("Groq Thinking...");
    // Simple loader
    int dots = (millis() / 500) % 4;
    for(int i=0; i<dots; i++) display.print(".");
  } else {
    display.print("Groq AI");
  }
  display.drawLine(0, 10, 128, 10, SH110X_WHITE);
  
  // Scrolling response text (centered vertically)
  display.setTextSize(2);
  display.setTextWrap(false);  // CRITICAL: Disable text wrapping for single-line scrolling
  int textY = (SCREEN_HEIGHT - 16) / 2 + 8;  // Center between header and bottom (16 = text height for size 2)
  display.setCursor(aiScrollX, textY);
  display.print(aiResponse);
  
  // Auto-scroll
  aiScrollX -= 3;
  int textWidth = aiResponse.length() * 12;  // Approx width for text size 2
  if (aiScrollX < -textWidth) {
    aiScrollX = SCREEN_WIDTH;
  }
  
  display.display();
}

// ==================== GROQ API ====================
void chatWithGemini(String prompt) {  // Keeping function name for compatibility
  Serial.println("\n>>> chatWithGemini (Groq) called");
  Serial.flush();
  
  if (!wifiConnected) {
    aiResponse = "No WiFi!";
    aiIsThinking = false;
    Serial.println("No WiFi - aborting");
    return;
  }
  
  Serial.print("Asking Groq: ");
  Serial.println(prompt);
  Serial.flush();
  
  // Create HTTPS client
  WiFiClientSecure client;
  client.setInsecure();  // Skip certificate validation for simplicity
  
  HTTPClient http;
  http.begin(client, "https://api.groq.com/openai/v1/chat/completions");
  http.addHeader("Content-Type", "application/json");
  http.addHeader("Authorization", String("Bearer ") + groqApiKey);
  http.setTimeout(15000);  // 15 second timeout
  
  // Build JSON payload
  JsonDocument doc;
  doc["model"] = "meta-llama/llama-4-scout-17b-16e-instruct";  // Llama 4 Scout - knowledge cutoff Aug 2024
  doc["max_tokens"] = 500;  // Increased for longer responses
  doc["temperature"] = 0.8;
  
  JsonArray messages = doc["messages"].to<JsonArray>();
  JsonObject userMsg = messages.add<JsonObject>();
  userMsg["role"] = "user";
  userMsg["content"] = prompt;
  
  String payload;
  serializeJson(doc, payload);
  
  Serial.println("Sending to Groq...");
  int httpCode = http.POST(payload);
  
  Serial.print("HTTP Code: ");
  Serial.println(httpCode);
  
  if (httpCode == 200) {
    String response = http.getString();
    Serial.println("Raw response received");
    
    // Parse JSON response
    JsonDocument responseDoc;
    DeserializationError error = deserializeJson(responseDoc, response);
    
    if (!error) {
      const char* content = responseDoc["choices"][0]["message"]["content"];
      
      if (content != nullptr) {
        aiResponse = "";
        // Filter clean text for OLED - single line only
        String fullResponse = String(content);
        for (unsigned int i = 0; i < fullResponse.length() && i < 1000; i++) {  // Increased limit
          char c = fullResponse[i];
          // Skip newlines and carriage returns completely
          if (c == '\n' || c == '\r') {
            aiResponse += ' ';  // Replace with space to keep words separated
            continue;
          }
          // Only allow printable characters
          if (isalnum(c) || c == ' ' || c == '.' || c == ',' || c == '?' || c == '!') {
            aiResponse += c;
          } else {
            aiResponse += ' ';
          }
        }
        // Remove multiple spaces
        while (aiResponse.indexOf("  ") >= 0) {
          aiResponse.replace("  ", " ");
        }
        aiResponse.trim();
        aiScrollX = SCREEN_WIDTH;  // Reset scroll position for new response
        Serial.println("AI Response: " + aiResponse);
        
        playCuteSound(CUTE_HAPPY);
        showEmotion(MOOD_HAPPY);
      } else {
        aiResponse = "Empty response";
        playCuteSound(CUTE_SAD);
      }
    } else {
      Serial.print("JSON parse error: ");
      Serial.println(error.c_str());
      aiResponse = "Parse error";
      playCuteSound(CUTE_SAD);
    }
  } else {
    Serial.println("============== GROQ API ERROR ==============");
    Serial.print("HTTP Code: ");
    Serial.println(httpCode);
    Serial.println(http.getString());
    Serial.println("============================================");
    Serial.flush();
    aiResponse = "API Error: " + String(httpCode);
    playCuteSound(CUTE_SAD);
  }
  
  http.end();
  aiIsThinking = false;
}
