#include <ESP8266WiFi.h>
#include "WiFiClient.h"
#include "ESP8266WebServer.h"
#include "ESP8266HTTPClient.h"
#include "ESP8266mDNS.h"
#include <Wire.h>
#include <Adafruit_BMP085.h>
#include <Adafruit_Sensor.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>

// ADC_MODE (ADC_VCC);
Adafruit_BMP085 bmp; // I2C
WiFiClient client;
WiFiServer server(80);
WiFiClientSecure secureClient;

#define BOTtoken "----"
#define CHAT_ID "----"

WiFiClientSecure client_secure;
UniversalTelegramBot bot(BOTtoken, client_secure);

unsigned long lastTimeBotRan;
int botRequestDelay = 1000;

#define host "eu.narodmon.com"
#define httpPort 8283
#define dweet "dweet.cc"
#define dweetPort 80
#define aprs "----"
#define aprsPort 14580
String apiKey = "----";               
String answer = "0";
const char* thingspeak = "api.thingspeak.com";


const char* KNOWN_SSID[] = {"----"};
const char* KNOWN_PASSWORD[] = {"----"};

const int   KNOWN_SSID_COUNT = sizeof(KNOWN_SSID) / sizeof(KNOWN_SSID[0]); // number of known networks

float vcc, T, H, P, Phg, Pbar, LUX, Tgnd, Moisure;
int x, y, z;
int rssi;
int lasttime = millis();

float voltage = analogRead(A0) * (3.3 / 1023.0);

void connectWiFi()
{
  boolean wifiFound = false;
  int i, n;

  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  delay(100);
  Serial.println("WiFi scanning...");
  int nbVisibleNetworks = WiFi.scanNetworks();
  Serial.println(F("Scan done!"));
  if (nbVisibleNetworks == 0) {
    Serial.println("WiFi NET not found!");
  }
  Serial.print(nbVisibleNetworks);
  Serial.println(" network(s) found");
  for (i = 0; i < nbVisibleNetworks; ++i) {
    Serial.println(WiFi.SSID(i));
    for (n = 0; n < KNOWN_SSID_COUNT; n++) {
      if (strcmp(KNOWN_SSID[n], WiFi.SSID(i).c_str())) {
      } else {
        wifiFound = true;
        break;
      }
    }
    if (wifiFound) break;
  }
  if (!wifiFound) {
    Serial.println("Known NET not found!");
  }
  Serial.print("Connecting to ");
  Serial.println(KNOWN_SSID[n]);
  WiFi.begin(KNOWN_SSID[n], KNOWN_PASSWORD[n]);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("");
  Serial.println("WiFi connected, your IP address is ");
  Serial.println(WiFi.localIP());
  Serial.print("MAC address: ");
  Serial.println(WiFi.macAddress());
  WiFi.hostname("ESP" + WiFi.macAddress());
  Serial.print("Host Name ");
  Serial.println("ESP" + WiFi.macAddress());
}

void measure() {
  T = bmp.readTemperature();
  P = bmp.readPressure();
  Phg = P * 0.00750062;
  Pbar = P / 10;

  vcc = ((float)ESP.getVcc()) / 1000.0;

  float voltage = analogRead(A0) * (3.3 / 1023.0);
  LUX = (analogRead(A0) - 5) * 10;

  if (LUX < 0) {
    LUX = 0;
  }

  rssi = WiFi.RSSI();

  Serial.print("T= "); Serial.print(T, 2);
  Serial.print(" C; RH= "); Serial.print(H , 2);
  Serial.print(" %; P= "); Serial.print(P, 2);
  Serial.print(" Pa, Phg= "); Serial.print(Phg, 2);
  Serial.print(" mmHg, LUX= "); Serial.print(LUX, 2);
  Serial.print(" Lux, VCC= "); Serial.print(vcc, 3);
  Serial.print(" V, RSSI= "); Serial.print(rssi);
  Serial.println(" dBm");
}


void aprsSend() {
  if (!client.connect(aprs, aprsPort)) {
    Serial.println("connection APRS failed");
    return;
  }
  Serial.println("Sending data on aprs.fi ...");
  client.print("-----");//ut4uwr 17841
  delay(250);
  client.print("-----");
  client.print(".../...g...");
  if (T >= 0)
  {
    client.print("t0"); client.print(T , 1);
  }
  else
  {
    client.print("t"); client.print(T , 1);
  }
  client.print("r...p...P...h"); client.print(H, 0);
  if (P / 10 >= 10000)
  {
    client.print("b"); client.print(Pbar, 2);
  }
  else
  {
    client.print("b0"); client.print(Pbar, 2);
  }
  client.println(" BME-280 ");
  client.println("-----");
  client.stop();
  Serial.println("aprs ok!");
}

void thingspeakSend()
{
  if (!client.connect(thingspeak, 80)) {
    Serial.println("Connection to thingspeak failed");
    return;
  }

  String postStr = "";
  postStr += "&field1=" + String(T, 2);
  postStr += "&field2=" + String(Phg, 2);
  postStr += "&field3=" + String(LUX, 2);
  postStr += "&field4=" + String(Tgnd, 2);  
  postStr += "&field5=" + String(vcc, 3); 
  postStr += "\r\n\r\n";

  client.print("POST /update HTTP/1.1\n");
  client.print("Host: api.thingspeak.com\n");
  client.print("Connection: close\n");
  client.print("X-THINGSPEAKAPIKEY: " + apiKey + "\n");
  client.print("Content-Type: application/x-www-form-urlencoded\n");
  client.print("Content-Length: ");
  client.print(postStr.length());
  client.print("\n\n");
  client.print(postStr);
  
  delay(10);
  
  long timeout = millis();
  while (client.available() == 0) {
    if (millis() - timeout > 5000) {
      Serial.println("ThingSpeak Timeout!");
      client.stop();
      return;
    }
  }

  while (client.available()) {
    String line = client.readStringUntil('\r');
    Serial.print(line); 
  }
  
  client.stop();
  Serial.println("\nthingspeak ok!");
}

void narodmonSend()
{
  if (!client.connect(host, httpPort)) {
    Serial.println("Connection to narodmon failed");
    return;
  }
  Serial.println("Sending data on narodmon ...");
  client.print("#");
  client.print(WiFi.macAddress());
  client.print("#");
  client.print("ESP8266+BME280+BH1750+HMC5883");
  client.println();
  client.print("#temp#");
  client.println(T);
  client.print("#humd#");
  client.println(H);
  client.print("#pres#");
  client.println(Phg);
  client.print("#rssi#");
  client.println(rssi);
  client.print("#vcc#");
  client.println(vcc);
  client.println("##");
  delay(10);
  Serial.print("Requesting: ");
  while (client.available()) {
    String line = client.readStringUntil('\r');
    Serial.println(line);
  }
  client.stop();
  Serial.println("narodmon ok!");
}

void dweetSend()
{
  secureClient.setInsecure();

  Serial.println("Connecting to dweet.cc via HTTPS...");

  if (!secureClient.connect("dweet.cc", 443)) {
    Serial.println("HTTPS connection to dweet.cc FAILED");
    return;
  }

  String url = "/dweet/for/vdnk_d?Temperature=" + String(T, 2)
             + "&Pressure_mmHg=" + String(Phg, 2)
             + "&LUX=" + String(LUX, 2)
             + "&Soil_Temp=" + String(Tgnd, 3)
             + "&VCC=" + String(vcc, 3)
             + "&RSSI=" + String(rssi)
             + "&Uptime=" + String(millis() / 1000);

  secureClient.print(String("GET ") + url + " HTTP/1.1\r\n" +
                     "Host: dweet.cc\r\n" +
                     "User-Agent: ESP8266\r\n" +
                     "Connection: close\r\n\r\n");

  Serial.println("Sent HTTPS request with all sensors data.");

  unsigned long timeout = millis();
  while (secureClient.available() == 0) {
    if (millis() - timeout > 5000) {
      Serial.println(">>> HTTPS Client Timeout!");
      secureClient.stop();
      return;
    }
  }

  while (secureClient.available()) {
    String line = secureClient.readStringUntil('\n');
    // Serial.println(line); 
  }

  secureClient.stop();
  Serial.println("dweet OK (All data sent)");
}

void webpage()
{
  WiFiClient client = server.available();
  if (client) {
    Serial.println("New client");
    boolean blank_line = true;
    while (client.connected()) {
      if (client.available()) {
        char c = client.read();
        if (c == '\n' && blank_line) {
          float vcc = ((float)ESP.getVcc()) / 1000.0;
          long rssi = WiFi.RSSI();
          long int uptime = (millis()) / 1000;
          measure();
          client.println("HTTP/1.1 200 OK");
          client.println("Content-Type: text/html; charset=utf-8\r\n");
          client.println("");
          client.println("<!DOCTYPE HTML>");
          client.println("<html lang='uk'>");
          client.println("<head>");
          client.println("<meta charset='UTF-8'>");
          client.println("<meta name='viewport' content='width=device-width, initial-scale=1.0'>");
          client.println("<title>ESP8266 METEO</title>");

          client.println("<style>");
          client.println("body { font-family: Arial, sans-serif; background:#f4f4f4; margin:0; padding:20px; }");
          client.println(".card { background:#fff; padding:20px; max-width:500px; margin:auto; border-radius:12px; box-shadow:0 4px 12px rgba(0,0,0,0.1); }");
          client.println("h1 { text-align:center; color:#f25a0e; }");
          client.println("table { width:100%; border-collapse:collapse; margin-top:20px; }");
          client.println("td { padding:8px; border-bottom:1px solid #ddd; font-size:1.1em; }");
          client.println("td.label { font-weight:bold; width:50%; }");
          client.println("</style>");

          client.println("</head>");
          client.println("<body>");

          client.println("<div class='card'>");
          client.println("<h1>ESP8266 METEO</h1>");

          client.println("<table>");
          client.println("<tr><td class='label'>Температура</td><td>" + String(T,2) + " °C</td></tr>");
          client.println("<tr><td class='label'>Тиск</td><td>" + String(Phg,2) + " mmHg</td></tr>");
          client.println("<tr><td class='label'>Освітленість</td><td>" + String(LUX,2) + " Lux</td></tr>");

          client.println("<tr><td class='label'>Темп. ґрунту</td><td>" + String(Tgnd,3) + " °C</td></tr>");

          client.println("<tr><td class='label'>Напруга живлення</td><td>" + String(vcc,3) + " V</td></tr>");
          client.println("<tr><td class='label'>WiFi RSSI</td><td>" + String(WiFi.RSSI()) + " dBm</td></tr>");

          client.println("</table>");
          client.println("</div>");

          client.println("</body>");
          client.println("</html>");

          break;
        }
        if (c == '\n') {
          blank_line = true;
        }
        else if (c != '\r') {
          blank_line = false;
        }
      }
    }
  }
}

void handleNewMessages(int numNewMessages) {
  for (int i = 0; i < numNewMessages; i++) {
    String chat_id = String(bot.messages[i].chat_id);
    if (chat_id != CHAT_ID) {
      bot.sendMessage(chat_id, "Доступ обмежено!", "");
      continue;
    }

    String text = bot.messages[i].text;

    if (text == "/start") {
      String welcome = "Привіт! Я **---- Sky Bot** 🌤\n";
      welcome += "Тисни /data щоб отримати показники.";
      bot.sendMessage(chat_id, welcome, "Markdown");
    }

    if (text == "/data") {
      measure();
      String msg = "📊 **Метеозвіт ----:**\n";
      msg += "🌡 Темп: " + String(T, 2) + " °C\n";
      msg += "📉 Тиск: " + String(Phg, 2) + " mmHg\n";
      msg += "💡 Світло: " + String(LUX, 1) + " Lux\n";
      msg += "🔋 Напруга: " + String(vcc, 3) + " V\n";
      msg += "📶 Сигнал: " + String(WiFi.RSSI()) + " dBm";
      bot.sendMessage(chat_id, msg, "Markdown");
    }
  }
}

void setup() {
  pinMode(15, OUTPUT);
  digitalWrite(15,1);
  Serial.begin(115200);
  connectWiFi();
  Wire.begin();
  Wire.setClock(100000);

if (!bmp.begin()) {
  Serial.println("BMP180 Error!");
  while(1);
}
  client_secure.setInsecure();
  server.begin();
  lasttime = millis();
}


void loop()
{
  if (millis() > lastTimeBotRan + botRequestDelay)  {
    int numNewMessages = bot.getUpdates(bot.last_message_received + 1);
    while(numNewMessages) {
      handleNewMessages(numNewMessages);
      numNewMessages = bot.getUpdates(bot.last_message_received + 1);
    }
    lastTimeBotRan = millis();
  }
  
  if (millis() > lasttime + 30000)
  {
    measure();
    //narodmonSend();
    thingspeakSend();
    dweetSend();
    //aprsSend();
    Serial.println("Rest 5 minutes");
    Serial.flush();
    lasttime = millis();
  }
  webpage();
}
  