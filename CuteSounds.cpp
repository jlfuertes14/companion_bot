// CuteSounds.cpp - Cute buzzer sounds implementation
// Based on CuteBuzzerSounds library by Everton Ramires

#include "CuteSounds.h"

void CuteSounds::init(int pin) {
  buzzerPin = pin;
  #if defined(ESP32)
  // Just set pin mode, we'll attach/detach for each sound
  pinMode(pin, OUTPUT);
  digitalWrite(pin, LOW);
  #else
  pinMode(pin, OUTPUT);
  #endif
}

void CuteSounds::playTone(float freq, long duration, int silence) {
  if (silence == 0) silence = 1;
  
  #if defined(ESP32)
  // Attach, play, then detach to stop completely
  ledcAttach(buzzerPin, freq, 8);
  ledcWrite(buzzerPin, 128);  // 50% duty cycle
  delay(duration);
  ledcDetach(buzzerPin);      // This stops the tone completely
  digitalWrite(buzzerPin, LOW);
  #else
  tone(buzzerPin, freq, duration);
  delay(duration);
  noTone(buzzerPin);
  #endif
  
  delay(silence);
}

void CuteSounds::bendTones(float initFreq, float finalFreq, float prop, long duration, int silence) {
  if (silence == 0) silence = 1;
  
  if (initFreq < finalFreq) {
    for (float i = initFreq; i < finalFreq; i = i * prop) {
      playTone(i, duration, silence);
    }
  } else {
    for (float i = initFreq; i > finalFreq; i = i / prop) {
      playTone(i, duration, silence);
    }
  }
}

void CuteSounds::play(CuteSound sound) {
  switch (sound) {
    case CUTE_CONNECTION:
      playTone(NOTE_E5, 50, 30);
      playTone(NOTE_E6, 55, 25);
      playTone(NOTE_A6, 60, 10);
      break;
      
    case CUTE_DISCONNECTION:
      playTone(NOTE_E5, 50, 30);
      playTone(NOTE_A6, 55, 25);
      playTone(NOTE_E6, 50, 60);
      break;
      
    case CUTE_BUTTON:
      bendTones(NOTE_E6, NOTE_G6, 1.03, 20, 2);
      delay(30);
      bendTones(NOTE_E6, NOTE_D7, 1.04, 10, 2);
      break;
      
    case CUTE_MODE_CHANGE:
      bendTones(NOTE_E6, NOTE_A6, 1.02, 30, 10);
      break;
      
    case CUTE_SURPRISE:
      bendTones(800, 2150, 1.02, 10, 1);
      bendTones(2149, 800, 1.03, 7, 1);
      break;
      
    case CUTE_OHOOH:
      bendTones(880, 2000, 1.04, 8, 3);
      delay(200);
      for (int i = 880; i < 2000; i = i * 1.04) {
        playTone(NOTE_B5, 5, 10);
      }
      break;
      
    case CUTE_CUDDLY:
      bendTones(700, 900, 1.03, 16, 4);
      bendTones(899, 650, 1.01, 18, 7);
      break;
      
    case CUTE_SLEEPING:
      bendTones(100, 500, 1.04, 10, 10);
      delay(500);
      bendTones(400, 100, 1.04, 10, 1);
      break;
      
    case CUTE_HAPPY:
      bendTones(1500, 2500, 1.05, 20, 8);
      bendTones(2499, 1500, 1.05, 25, 8);
      break;
      
    case CUTE_SUPER_HAPPY:
      bendTones(2000, 6000, 1.05, 8, 3);
      delay(50);
      bendTones(5999, 2000, 1.05, 13, 2);
      break;
      
    case CUTE_HAPPY_SHORT:
      bendTones(1500, 2000, 1.05, 15, 8);
      delay(100);
      bendTones(1900, 2500, 1.05, 10, 8);
      break;
      
    case CUTE_SAD:
      bendTones(880, 669, 1.02, 20, 200);
      break;
      
    case CUTE_CONFUSED:
      bendTones(1000, 1700, 1.03, 8, 2);
      bendTones(1699, 500, 1.04, 8, 3);
      bendTones(1000, 1700, 1.05, 9, 10);
      break;
      
    case CUTE_FART:
      bendTones(1600, 3000, 1.02, 2, 15);
      break;
  }
}

CuteSounds cuteSounds;
