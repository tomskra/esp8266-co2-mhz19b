/*
  MHZ19_WebServer.ino
  Reads MH-Z19B CO2 sensor via UART and serves value on ESP8266 webserver (AP mode)

  Wiring (example):
    MH-Z19B TX -> NodeMCU D5 (GPIO14)  (connect to RX pin of SoftwareSerial)
    MH-Z19B RX -> NodeMCU D6 (GPIO12)  (connect to TX pin of SoftwareSerial)
    MH-Z19B VCC -> 5V (or 3.3V if using 3.3V version)
    MH-Z19B GND -> GND

  Notes: uses SoftwareSerial for communication with the sensor.
*/

#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <SoftwareSerial.h>
#include <time.h>

// SoftwareSerial pins (RX, TX) - change if needed
// RX is the pin that receives data from the sensor (sensor TX -> our RX)
SoftwareSerial mhzSerial(D5, D6); // RX, TX

// WiFi credentials (edit these)
const char* wifiSSID[2] = {"YOUR_SSID_2.4G", "YOUR_SSID_5G"};
const char* wifiPass[2] = {"YOUR_PASSWORD_2.4G", "YOUR_PASSWORD_5G"};

ESP8266WebServer server(80);
int lastCO2 = -1;
unsigned long lastRead = 0;
const unsigned long readInterval = 60000; // ms (read every 60s)
bool timeSynced = false;

// History buffer: store last 60 readings
const int historySize = 60;
int history[historySize];
int historyIdx = 0;
bool historyFull = false;

void addToHistory(int co2) {
  history[historyIdx] = co2;
  historyIdx = (historyIdx + 1) % historySize;
  if (historyIdx == 0) historyFull = true;
}

bool connectToWiFi() {
  for (int net = 0; net < 2; ++net) {
    Serial.print("Attempting WiFi: ");
    Serial.println(wifiSSID[net]);
    WiFi.mode(WIFI_STA);
    WiFi.begin(wifiSSID[net], wifiPass[net]);
    unsigned long t0 = millis();
    while (millis() - t0 < 10000) {
      if (WiFi.status() == WL_CONNECTED) {
        Serial.print("Connected! IP: ");
        Serial.println(WiFi.localIP());
        return true;
      }
      delay(500);
      Serial.print(".");
    }
    Serial.println();
  }
  return false;
}

void syncTime()
{
  configTime(0, 0, "pool.ntp.org", "time.nist.gov");
  Serial.print("Syncing time");
  unsigned long t0 = millis();
  while (millis() - t0 < 10000) {
    time_t now = time(nullptr);
    if (now > 1600000000) {
      Serial.print(" done. ");
      Serial.println(ctime(&now));
      timeSynced = true;
      return;
    }
    delay(500);
    Serial.print('.');
  }
  Serial.println();
  Serial.println("Time sync failed");
}

int readCO2()
{
  uint8_t cmd[9] = {0xFF, 0x01, 0x86, 0, 0, 0, 0, 0, 0x79};
  while (mhzSerial.available()) mhzSerial.read();
  mhzSerial.write(cmd, 9);
  delay(10);
  unsigned long t0 = millis();
  while (mhzSerial.available() < 9) {
    if (millis() - t0 > 200) return -1; // timeout
    delay(5);
  }
  uint8_t resp[9];
  for (int i = 0; i < 9; ++i) resp[i] = mhzSerial.read();
  if (resp[0] != 0xFF || resp[1] != 0x86) return -1;
  int high = resp[2];
  int low = resp[3];
  int ppm = (high << 8) + low;
  return ppm;
}

void handleRoot()
{
  String html = "<!doctype html><html><head><meta charset='utf-8'><meta name='viewport' content='width=device-width'><title>MH-Z19 CO2</title>";
  html += "<style>body{font-family:Arial,Helvetica,sans-serif;margin:20px;background:#f5f5f5}";
  html += ".card{background:#fff;border-radius:8px;padding:20px;margin-bottom:20px;box-shadow:0 2px 8px rgba(0,0,0,0.1)}";
  html += "h1{text-align:center}#val{font-size:48px;font-weight:bold;text-align:center;padding:20px;border-radius:8px}";
  html += ".chartContainer{position:relative;height:300px;width:100%;margin-top:20px}";
  html += ".green{color:#2ecc71;background:rgba(46,204,113,0.1)}.yellow{color:#f39c12;background:rgba(243,156,18,0.1)}.red{color:#e74c3c;background:rgba(231,76,60,0.1)}";
  html += "</style></head><body><div class='card'><h1>CO2 Monitor</h1><div id=val>";
  if (lastCO2 > 0) html += String(lastCO2) + " ppm";
  else html += "--";
  html += "</div><div class='chartContainer'><canvas id='chart'></canvas></div></div>";
  html += "<script src='https://cdn.jsdelivr.net/npm/chart.js'></script>";
  html += "<script>function getColor(co2){if(co2<1000)return{text:'#2ecc71',fill:'rgba(46,204,113,0.1)',border:'#2ecc71'};if(co2<1500)return{text:'#f39c12',fill:'rgba(243,156,18,0.1)',border:'#f39c12'};return{text:'#e74c3c',fill:'rgba(231,76,60,0.1)',border:'#e74c3c'};}";
  html += "function updateVal(co2){const el=document.getElementById('val');const col=getColor(co2);el.style.color=col.text;el.style.background=col.fill;el.innerText=co2+' ppm';}";
  html += "let chart=null;function updateChart(){fetch('/history').then(r=>r.json()).then(d=>{";
  html += "if(!chart){const ctx=document.getElementById('chart').getContext('2d');";
  html += "chart=new Chart(ctx,{type:'line',data:{labels:d.times,datasets:[{label:'CO2 (ppm)',data:d.values,borderColor:'#2ecc71',backgroundColor:'rgba(46,204,113,0.1)',tension:0.4,fill:true,segment:{borderColor:ctx=>getColor(d.values[ctx.p0DataIndex]).border,backgroundColor:ctx=>getColor(d.values[ctx.p0DataIndex]).fill}}]},";
  html += "options:{responsive:true,maintainAspectRatio:false,plugins:{legend:{display:true}},scales:{y:{beginAtZero:false,min:300,max:2000}}}});";
  html += "}else{chart.data.labels=d.times;chart.data.datasets[0].data=d.values;const vals=d.values;chart.data.datasets[0].segment={borderColor:ctx=>getColor(vals[ctx.p0DataIndex]).border,backgroundColor:ctx=>getColor(vals[ctx.p0DataIndex]).fill};chart.update('none');}";
  html += "}).catch(console.error);}";
  html += "updateChart();setInterval(updateChart,60000);";
  html += "fetch('/json').then(r=>r.json()).then(j=>{updateVal(j.co2)});setInterval(()=>{fetch('/json').then(r=>r.json()).then(j=>{updateVal(j.co2)})},60000);";
  html += "</script></body></html>";
  server.send(200, "text/html", html);
}

void handleJSON()
{
  String json = "{\"co2\":" + String(lastCO2) + "}";
  server.send(200, "application/json", json);
}

void handleHistory()
{
  String json = "{\"values\":[";
  int cnt = historyFull ? historySize : historyIdx;
  for (int i = 0; i < cnt; ++i) {
    int idx = (historyFull ? (historyIdx + i) % historySize : i);
    if (i > 0) json += ",";
    json += String(history[idx]);
  }
  json += "],\"times\":[";
  for (int i = 0; i < cnt; ++i) {
    if (i > 0) json += ",";
    if (timeSynced) {
      time_t now = time(nullptr);
      long offset = (long)(cnt - 1 - i) * (long)(readInterval / 1000);
      time_t tlabel = now - offset;
      struct tm *tm = localtime(&tlabel);
      char buf[6];
      sprintf(buf, "%02d:%02d", tm->tm_hour, tm->tm_min);
      json += "\"";
      json += String(buf);
      json += "\"";
    } else {
      int minutesAgo = (cnt - 1 - i) * (int)(readInterval / 60000);
      json += "\"-";
      json += String(minutesAgo);
      json += "m\"";
    }
  }
  json += "]}";
  server.send(200, "application/json", json);
}

void setup()
{
  Serial.begin(115200);
  delay(100);
  mhzSerial.begin(9600);
  delay(100);
  Serial.println();
  Serial.println("=== MH-Z19B CO2 Monitor ===");

  bool wifiOK = connectToWiFi();
  if (!wifiOK) {
    Serial.println("WiFi failed, starting AP mode...");
    WiFi.softAP("MHZ19-ESP", "co2sensor");
    Serial.print("AP IP: ");
    Serial.println(WiFi.softAPIP());
  } else {
    // attempt NTP sync when connected
    syncTime();
  }

  server.on("/", handleRoot);
  server.on("/json", handleJSON);
  server.on("/history", handleHistory);
  server.begin();
  Serial.println("HTTP server started");

  // Take first reading immediately
  lastRead = millis() - readInterval;
}

void loop()
{
  server.handleClient();

  if (millis() - lastRead > readInterval) {
    int v = readCO2();
    if (v > 0) {
      lastCO2 = v;
      addToHistory(v);
      Serial.print("CO2: "); Serial.print(v); Serial.println(" ppm");
    } else {
      Serial.println("Read failed");
    }
    lastRead = millis();
  }
}
