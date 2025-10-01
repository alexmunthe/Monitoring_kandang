#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecure.h>
#include <DHT.h>
#include <LiquidCrystal_I2C.h>
#include <Wire.h>

// === KONFIGURASI PIN ===
#define DHTPIN D4
#define DHTTYPE DHT22
#define RELAY_KIPAS D7
#define RELAY_LAMPU D5

#define RELAY_ON LOW       // Relay aktif saat LOW
#define RELAY_OFF HIGH     // Relay mati saat HIGH

// === OBJEK ===
DHT dht(DHTPIN, DHTTYPE);
LiquidCrystal_I2C lcd(0x27, 16, 2);
ESP8266WebServer server(80);

// === WIFI & TELEGRAM ===
const char* ssid = "Ojol racing";
const char* password = "12345678";
String botToken = "8101889793:AAF8qlc3wDqKvuNhxhgX1Y2HwiX4XWoVYYU";
String chatID = "6737508012";

// === VARIABEL UTAMA ===
float suhu = 0, kelembaban = 0;
bool autoMode = true;
unsigned long lastRead = 0;
unsigned long lastPrint = 0;

// === FUNGSI PEMBACAAN SENSOR ===
float ambilRataSuhu() {
  float total = 0; int valid = 0;
  for (int i = 0; i < 5; i++) {
    float t = dht.readTemperature();
    if (!isnan(t)) { total += t; valid++; }
    delay(200);
  }
  return valid > 0 ? total / valid : NAN;
}

float ambilRataKelembaban() {
  float total = 0; int valid = 0;
  for (int i = 0; i < 5; i++) {
    float h = dht.readHumidity();
    if (!isnan(h)) { total += h; valid++; }
    delay(200);
  }
  return valid > 0 ? total / valid : NAN;
}

// === FUNGSI NOTIFIKASI TELEGRAM ===
void kirimNotifikasi(String pesan) {
  if (WiFi.status() == WL_CONNECTED) {
    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient http;
    String url = "https://api.telegram.org/bot" + botToken + "/sendMessage?chat_id=" + chatID + "&text=" + urlencode(pesan);
    http.begin(client, url);
    http.GET();
    http.end();
  }
}

String urlencode(String str) {
  String encoded = "";
  char c, code0, code1;
  for (int i = 0; i < str.length(); i++) {
    c = str.charAt(i);
    if (isalnum(c)) encoded += c;
    else {
      code1 = (c & 0xf) + '0'; if ((c & 0xf) > 9) code1 = (c & 0xf) - 10 + 'A';
      code0 = ((c >> 4) & 0xf) + '0'; if (((c >> 4) & 0xf) > 9) code0 = ((c >> 4) & 0xf) - 10 + 'A';
      encoded += '%'; encoded += code0; encoded += code1;
    }
  }
  return encoded;
}

// === SETUP ===
void setup() {
  Serial.begin(115200);
  Wire.begin(D2, D1);
  dht.begin();
  lcd.begin(); lcd.backlight();

  pinMode(RELAY_KIPAS, OUTPUT);
  pinMode(RELAY_LAMPU, OUTPUT);
  digitalWrite(RELAY_KIPAS, RELAY_OFF);
  digitalWrite(RELAY_LAMPU, RELAY_OFF);

  lcd.setCursor(0, 0);
  lcd.print("Menghubung WiFi");

  WiFi.begin(ssid, password);
  int tries = 0;
  while (WiFi.status() != WL_CONNECTED && tries < 20) {
    delay(500);
    lcd.print(".");
    tries++;
  }

  lcd.clear();
  if (WiFi.status() == WL_CONNECTED) {
    lcd.setCursor(0, 0);
    lcd.print("WiFi Terhubung!");
    lcd.setCursor(0, 1);
    lcd.print(WiFi.localIP());
    delay(3000);
    kirimNotifikasi("📡 ESP8266 online. Monitoring dimulai.");
  } else {
    lcd.print("WiFi gagal!");
    delay(5000);
  }

  // === ROUTES WEB ===
  server.on("/", handleRoot);
  server.on("/kipas/on", []() {
    autoMode = false;
    digitalWrite(RELAY_KIPAS, RELAY_ON);
    server.sendHeader("Location", "/"); server.send(303);
  });

  server.on("/kipas/off", []() {
    autoMode = false;
    digitalWrite(RELAY_KIPAS, RELAY_OFF);
    server.sendHeader("Location", "/"); server.send(303);
  });

  server.on("/lampu/on", []() {
    digitalWrite(RELAY_LAMPU, RELAY_ON);
    server.sendHeader("Location", "/"); server.send(303);
  });

  server.on("/lampu/off", []() {
    digitalWrite(RELAY_LAMPU, RELAY_OFF);
    server.sendHeader("Location", "/"); server.send(303);
  });

  server.on("/auto", []() {
    autoMode = true;
    server.sendHeader("Location", "/"); server.send(303);
  });

  server.begin();
}

// === HALAMAN WEB ===
void handleRoot() {
  bool kipasNyala = digitalRead(RELAY_KIPAS) == RELAY_ON;
  bool lampuNyala = digitalRead(RELAY_LAMPU) == RELAY_ON;

  String html = R"rawliteral(
  <!DOCTYPE html><html><head><meta name='viewport' content='width=device-width, initial-scale=1'>
  <style>body{text-align:center;font-family:sans-serif;} .btn{padding:10px 20px;margin:5px;background:#4CAF50;color:white;border:none;border-radius:5px;}</style>
  <title>Monitoring DHT</title></head><body><h2>Monitoring Suhu & Kelembaban</h2>
  <p><b>Suhu:</b> )rawliteral" + String(suhu,1) + R"rawliteral( °C</p>
  <p><b>Kelembaban:</b> )rawliteral" + String(kelembaban,1) + R"rawliteral( %</p>
  <p><b>Kipas:</b> )rawliteral" + (kipasNyala ? "NYALA" : "MATI") + R"rawliteral(</p>
  <p><b>Lampu:</b> )rawliteral" + (lampuNyala ? "NYALA" : "MATI") + R"rawliteral(</p>
  <p><b>Mode:</b> )rawliteral" + (autoMode ? "OTOMATIS" : "MANUAL") + R"rawliteral(</p>
  <a class='btn' href='/kipas/on'>Kipas ON</a>
  <a class='btn' href='/kipas/off'>Kipas OFF</a>
  <a class='btn' href='/lampu/on'>Lampu ON</a>
  <a class='btn' href='/lampu/off'>Lampu OFF</a>
  <a class='btn' href='/auto'>Mode Otomatis</a>
  </body></html>)rawliteral";

  server.send(200, "text/html", html);
}

// === LOOP UTAMA ===
void loop() {
  server.handleClient();

  if (millis() - lastRead > 5000) {
    suhu = ambilRataSuhu();
    kelembaban = ambilRataKelembaban();
    lastRead = millis();
  }

  if (autoMode) {
    if (suhu <= 32.0) {
      digitalWrite(RELAY_KIPAS, RELAY_OFF);
      digitalWrite(RELAY_LAMPU, RELAY_ON);
    } else if (suhu >= 35.0) {
      digitalWrite(RELAY_KIPAS, RELAY_ON);
      digitalWrite(RELAY_LAMPU, RELAY_OFF);
    } else {
      digitalWrite(RELAY_KIPAS, RELAY_OFF);
      digitalWrite(RELAY_LAMPU, RELAY_OFF);
    }
  }

  // === LCD DISPLAY ===
  lcd.setCursor(0, 0);
  lcd.print("S:");
  lcd.print(suhu, 1);
  lcd.print(" H:");
  lcd.print(kelembaban, 1);
  lcd.print("%  ");

  lcd.setCursor(0, 1);
  lcd.print("K:");
  lcd.print(digitalRead(RELAY_KIPAS) == RELAY_ON ? "ON " : "OFF");
  lcd.print(" L:");
  lcd.print(digitalRead(RELAY_LAMPU) == RELAY_ON ? "ON " : "OFF");

  // === SERIAL LOG ===
  if (millis() - lastPrint > 5000) {
    Serial.println("Suhu: " + String(suhu) + " C");
    Serial.println("Kelembaban: " + String(kelembaban) + " %");
    lastPrint = millis();
  }

  // === NOTIFIKASI TELEGRAM ===
  static bool notifDingin = false, notifPanas = false;
  if (autoMode) {
    if (suhu <= 32.0 && !notifDingin) {
      kirimNotifikasi("❄️ Suhu rendah: " + String(suhu, 1) + "°C");
      notifDingin = true; notifPanas = false;
    } else if (suhu >= 35.0 && !notifPanas) {
      kirimNotifikasi("🔥 Suhu tinggi: " + String(suhu, 1) + "°C");
      notifPanas = true; notifDingin = false;
    } else if (suhu > 32.0 && suhu < 35.0 && (notifPanas || notifDingin)) {
      kirimNotifikasi("✅ Suhu normal kembali: " + String(suhu, 1) + "°C");
      notifDingin = false; notifPanas = false;
    }
  }

  delay(100);
}
