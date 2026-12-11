#include <Wire.h>
#include <EEPROM.h>
#include <SoftwareSerial.h>
#include <LiquidCrystal_I2C.h>
#include "HX711.h"


float CAL = -217.0;    // calibration factor
int EMPTY_G = 20;      // empty 500 ml bottle (g)
int FULL_G = 520;      // full bottle (g)
int GAS_UP = 150;      // gas reading jump that counts as a leak


int FLAME = 2, LED = 8, BUZZER = 9, GAS = A0;

HX711 scale;
LiquidCrystal_I2C lcd(0x27, 16, 2);
SoftwareSerial esp(10, 11);

int gasBase;
float ax, ay, az, ax0, ay0, az0;
bool alarmOn = false;
int fireCount = 0, tipCount = 0;
unsigned long lastSend = 0, lastBeep = 0;

int readWord() {
  int high = Wire.read();
  int low = Wire.read();
  return (int16_t)(high << 8 | low);
}

void readTilt() {
  Wire.beginTransmission(0x68);
  Wire.write(0x3B);
  Wire.endTransmission(false);
  if (Wire.requestFrom(0x68, 6) < 6) return;
  ax = readWord() / 16384.0;
  ay = readWord() / 16384.0;
  az = readWord() / 16384.0;
}

void setup() {
  Serial.begin(9600);
  esp.begin(9600);
  pinMode(FLAME, INPUT);
  pinMode(LED, OUTPUT);
  pinMode(BUZZER, OUTPUT);
  lcd.init();
  lcd.backlight();

  scale.begin(4, 5);
  scale.set_scale(CAL);
  if (EEPROM.read(0) == 1) {
    long zero;
    EEPROM.get(1, zero);
    scale.set_offset(zero);
  }

  Wire.begin();
  Wire.beginTransmission(0x68);
  Wire.write(0x6B);
  Wire.write(0);
  Wire.endTransmission();

  for (int s = 30; s > 0; s--) {
    lcd.setCursor(0, 0); lcd.print("Warming up...   ");
    lcd.setCursor(0, 1); lcd.print("Keep still "); lcd.print(s); lcd.print("s  ");
    delay(1000);
  }

  long sum = 0;
  for (int i = 0; i < 20; i++) { sum += analogRead(GAS); delay(50); }
  gasBase = sum / 20;

  readTilt();
  ax0 = ax; ay0 = ay; az0 = az;

  lcd.clear();
}

void loop() {

  if (Serial.read() == 'z') {
    scale.tare();
    long zero = scale.get_offset();
    EEPROM.put(1, zero);
    EEPROM.write(0, 1);
    Serial.println("Scale zeroed");
  }

  
  int grams = scale.get_units(3);
  int pct = constrain((grams - EMPTY_G) * 100L / (FULL_G - EMPTY_G), 0, 100);
  bool noBottle = grams < 10;

  bool leak = analogRead(GAS) > gasBase + GAS_UP;

  if (digitalRead(FLAME) == LOW) fireCount++; else fireCount = 0;
  bool fire = fireCount >= 3;

  readTilt();
  float moved = abs(ax - ax0) + abs(ay - ay0) + abs(az - az0);
  if (moved > 0.8) tipCount++; else tipCount = 0;
  bool tipped = tipCount >= 5;

  // alarm
  bool danger = leak || fire || tipped;
  if (danger) alarmOn = true;
  digitalWrite(BUZZER, danger);
  digitalWrite(LED, alarmOn);

  bool low = !noBottle && pct < 20;
  if (low && !alarmOn && millis() - lastBeep > 10000) {
    digitalWrite(BUZZER, HIGH); delay(200); digitalWrite(BUZZER, LOW);
    lastBeep = millis();
  }

  // LCD
  lcd.setCursor(0, 0);
  lcd.print("Gas "); lcd.print(pct); lcd.print("% ");
  lcd.print(grams); lcd.print("g      ");
  lcd.setCursor(0, 1);
  if (fire)          lcd.print("!! FIRE !!      ");
  else if (leak)     lcd.print("!! GAS LEAK !!  ");
  else if (tipped)   lcd.print("!! TIPPED OVER  ");
  else if (alarmOn)  lcd.print("ALARM-PRESS RST ");
  else if (noBottle) lcd.print("No bottle       ");
  else if (low)      lcd.print("GAS LOW - ORDER ");
  else               lcd.print("OK              ");

  // send to the ESP32 every 2 s:  percent,grams,leak,fire,tipped,alarm
  if (millis() - lastSend > 2000) {
    String line = String(pct) + "," + max(grams, 0) + "," + leak + "," + fire + "," + tipped + "," + alarmOn;
    esp.println(line);
    Serial.println(line);
    lastSend = millis();
  }
}
