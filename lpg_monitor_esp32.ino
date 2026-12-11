#define BLYNK_TEMPLATE_ID   "TMPL6hURtuNZK"
#define BLYNK_TEMPLATE_NAME "LPG Monitor"
#define BLYNK_AUTH_TOKEN    "HEHEHEHE_PRIVATE"
char ssid[] = "1010";
char pass[] = "12345678";

#define BLYNK_PRINT Serial
#include <WiFi.h>
#include <BlynkSimpleEsp32_SSL.h>

int last[6] = {-1, -1, -1, -1, -1, -1};
bool ordered = false;
String lastStatus = "";


BLYNK_WRITE(V6) {
  if (param.asInt() == 1 && !ordered) {
    ordered = true;
    Blynk.logEvent("order_placed", "Refill ordered");
  }
  if (param.asInt() == 0) ordered = false;
}

void setStatus(String s) {
  if (s != lastStatus) { Blynk.virtualWrite(V7, s); lastStatus = s; }
}

void handle(int v[]) {
  int pct = v[0], grams = v[1], leak = v[2], fire = v[3], tipped = v[4], alarm = v[5];


  if (leak && last[2] == 0)   Blynk.logEvent("danger", "Gas leak!");
  if (fire && last[3] == 0)   Blynk.logEvent("danger", "Fire!");
  if (tipped && last[4] == 0) Blynk.logEvent("danger", "Cylinder tipped over!");
  if (pct < 20 && last[0] >= 20) Blynk.logEvent("gas_low", "Gas below 20%");


  if (pct >= 20 && last[0] < 20 && ordered) { ordered = false; Blynk.virtualWrite(V6, 0); }


  if (pct != last[0])               Blynk.virtualWrite(V0, pct);
  if (abs(grams - last[1]) >= 10)   { Blynk.virtualWrite(V1, grams / 1000.0); last[1] = grams; }
  if (leak != last[2])              Blynk.virtualWrite(V2, leak);
  if (fire != last[3])              Blynk.virtualWrite(V3, fire);
  if (tipped != last[4])            Blynk.virtualWrite(V4, tipped);
  if (alarm != last[5])             Blynk.virtualWrite(V5, alarm);

  if (fire)            setStatus("FIRE! Alarm on");
  else if (leak)       setStatus("GAS LEAK! Alarm on");
  else if (tipped)     setStatus("TIPPED OVER! Alarm on");
  else if (alarm)      setStatus("Alarm latched - press RESET on device");
  else if (ordered)    setStatus("Gas ordered");
  else if (grams < 10) setStatus("No bottle on the scale");
  else if (pct < 20)   setStatus("Gas low - order soon");
  else                 setStatus("All OK");

  last[0] = pct; last[2] = leak; last[3] = fire; last[4] = tipped; last[5] = alarm;
}

void setup() {
  Serial.begin(115200);
  Serial2.begin(9600, SERIAL_8N1, 16, 17);
  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, pass, "sgp1.blynk.cloud", 443);
}

void loop() {
  Blynk.run();
  if (Serial2.available()) {
    String line = Serial2.readStringUntil('\n');
    int v[6];
    // only use the line if it has all 6 numbers (ignores broken data)
    if (sscanf(line.c_str(), "%d,%d,%d,%d,%d,%d", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]) == 6) {
      handle(v);
    }
  }
}
