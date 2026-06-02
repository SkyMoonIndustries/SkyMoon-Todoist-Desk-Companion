#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <SPI.h>
#include <TFT_eSPI.h> 
#include <LittleFS.h> 
#include "time.h" 

// --- KULLANICI AYARLARI ---
const char* ssid = "";          
const char* password = "";    
const String todoistToken = ""; 
const String weatherKey = ""; 

// --- SİSTEM DONANIMI ---
TFT_eSPI tft = TFT_eSPI(); 
TFT_eSprite canvas = TFT_eSprite(&tft); 

const int BTN_UP = 32;
const int BTN_DOWN = 33;
const int BTN_PROJ = 26; // İleri (Sonraki Sayfa)
const int BTN_DONE = 27; // Onay / Tamamla
const int BTN_MODE = 25; // Mod / Pomodoro Değiştir
const int BTN_HOME = 14; // ANASAYFA BUTONU

// --- SİSTEM DEĞİŞKENLERİ ---
struct Project { String id; String name; };
Project projectList[10];
int projectCount = 0;
String configProjectId = ""; 

// Sayfa İndeksleri: 0=ANASAYFA, 1=TÜM GÖREVLER, 2..N=PROJELER, N+1=HAVA, N+2=POMO, N+3=AYARLAR
int currentViewIndex = 0; 
int launcherSelected = 0; 

struct Task { String id; String content; };
Task taskList[20];
int taskCount = 0, startIndex = 0, selectedIndex = 0;

bool autoMode = true, forceRedraw = true;
String currentCity = "Isparta", weatherTemp = "--", weatherDesc = "Bekleniyor";
int utcOffsetSeconds = 10800, weatherHumidity = 0;

// Pomodoro
bool pomoActive = false, pomoIsWork = true;
int pomoSetMinutes = 25, pomoTimeLeft = 25 * 60;
unsigned long lastPomoTick = 0, totalWorkSeconds = 0, totalRestSeconds = 0;

uint16_t themeBgColor, themeTextColor, themeHighlightColor, themeHighlightTextColor, themeBarColor;
unsigned long lastScroll = 0, lastTaskFetch = 0, lastProjFetch = 0, lastWeatherFetch = 0;

// --- SAYFA KONTROLLERİ (Dinamik) ---
bool isLauncher() { return currentViewIndex == 0; }
bool isAllTasks() { return currentViewIndex == 1; }
bool isWeatherPage() { return currentViewIndex == (projectCount + 2); }
bool isPomodoroPage() { return currentViewIndex == (projectCount + 3); }
bool isConfigPage() { return currentViewIndex == (projectCount + 4); } 

void setup() {
  Serial.begin(115200);
  
  pinMode(BTN_UP, INPUT_PULLUP); pinMode(BTN_DOWN, INPUT_PULLUP);
  pinMode(BTN_PROJ, INPUT_PULLUP); pinMode(BTN_DONE, INPUT_PULLUP); 
  pinMode(BTN_MODE, INPUT_PULLUP); pinMode(BTN_HOME, INPUT_PULLUP); 

  tft.init(); tft.setRotation(1);
  LittleFS.begin(true);
  canvas.setColorDepth(8); canvas.createSprite(320, 210);
  
  applyTheme(1);
  
  tft.fillScreen(themeBgColor); tft.loadFont("/myfont", LittleFS);
  tft.setTextColor(themeHighlightColor); tft.setCursor(10, 100);
  tft.print("Wi-Fi Baglaniliyor..."); tft.unloadFont();

  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) delay(500);

  configTime(utcOffsetSeconds, 0, "pool.ntp.org");
  
  // Önce projeleri çek ki sayfa sayısı belli olsun
  fetchProjects(); 
  fetchConfig(); 
  fetchWeather();
}

void loop() {
  unsigned long now = millis();

  // --- POMODORO MOTORU ---
  if (pomoActive && (now - lastPomoTick >= 1000)) {
    lastPomoTick = now; pomoTimeLeft--;
    if (pomoIsWork) totalWorkSeconds++; else totalRestSeconds++;
    if (pomoTimeLeft <= 0) { pomoActive = false; pomoTimeLeft = pomoSetMinutes * 60; }
    if (isPomodoroPage()) forceRedraw = true;
  }
  if (isPomodoroPage() && !pomoActive) { if (now % 1000 < 500) forceRedraw = true; } 

  // --- 0. BUTON: HOME (ANASAYFA) ---
  if (digitalRead(BTN_HOME) == LOW) {
    currentViewIndex = 0; 
    launcherSelected = 0; 
    autoMode = true;
    forceRedraw = true;
    delay(300);
  }

  // --- 1. BUTON: DONE (TAMAMLA / GİR) ---
  if (digitalRead(BTN_DONE) == LOW) {
    if (isLauncher()) {
      if (launcherSelected == 0) currentViewIndex = 1; 
      else if (launcherSelected == 1) currentViewIndex = (projectCount > 0) ? 2 : 1; 
      else if (launcherSelected == 2) currentViewIndex = projectCount + 2; 
      else if (launcherSelected == 3) currentViewIndex = projectCount + 3; 
      else if (launcherSelected == 4) currentViewIndex = projectCount + 4; 
      startIndex = 0; selectedIndex = 0;
      if (!isWeatherPage() && !isPomodoroPage()) fetchTasks();
    } 
    else if (isPomodoroPage()) { pomoActive = !pomoActive; }
    else if (isWeatherPage()) { fetchWeather(); }
    else if (isConfigPage()) { 
      tft.fillScreen(themeBgColor); tft.loadFont("/myfont", LittleFS);
      tft.setCursor(20, 100); tft.setTextColor(TFT_YELLOW); tft.print("Ayarlar Uygulaniyor..."); tft.unloadFont();
      fetchConfig(); fetchTasks(); delay(500); 
    } 
    else if (taskCount > 0) {
      completeTask(taskList[selectedIndex].id);
      tft.fillScreen(themeBgColor); tft.loadFont("/myfont", LittleFS);
      tft.setCursor(20, 100); tft.setTextColor(tft.color565(0, 200, 0)); tft.print("Gorev Tamamlandi!"); tft.unloadFont();
      delay(800); fetchTasks();
    }
    forceRedraw = true; delay(300);
  }

  // --- 2. BUTON: İLERİ / SONRAKİ SAYFA ---
  if (digitalRead(BTN_PROJ) == LOW) {
    currentViewIndex++;
    if (currentViewIndex > projectCount + 4) currentViewIndex = 0; 
    startIndex = 0; selectedIndex = 0; forceRedraw = true;
    if (!isLauncher() && !isWeatherPage() && !isPomodoroPage()) fetchTasks();
    delay(300);
  }

  // --- 3 & 4. YÖN TUŞLARI ---
  if (digitalRead(BTN_UP) == LOW) {
    if (isLauncher()) { launcherSelected = (launcherSelected > 0) ? launcherSelected - 1 : 4; }
    else if (isPomodoroPage() && !pomoActive) { pomoSetMinutes++; pomoTimeLeft = pomoSetMinutes * 60; }
    else if (!isWeatherPage() && !isPomodoroPage() && taskCount > 0) { autoMode = false; selectedIndex--; if (selectedIndex < 0) selectedIndex = max(0, taskCount-1); adjustWindow(); }
    forceRedraw = true; delay(200);
  }

  if (digitalRead(BTN_DOWN) == LOW) {
    if (isLauncher()) { launcherSelected = (launcherSelected < 4) ? launcherSelected + 1 : 0; }
    else if (isPomodoroPage() && !pomoActive) { if (pomoSetMinutes > 1) pomoSetMinutes--; pomoTimeLeft = pomoSetMinutes * 60; }
    else if (!isWeatherPage() && !isPomodoroPage() && taskCount > 0) { autoMode = false; selectedIndex++; if (selectedIndex >= taskCount) selectedIndex = 0; adjustWindow(); }
    forceRedraw = true; delay(200);
  }

  // --- 5. BUTON: MOD DEĞİŞTİRME ---
  if (digitalRead(BTN_MODE) == LOW) {
    if (isPomodoroPage() && !pomoActive) { pomoIsWork = !pomoIsWork; pomoSetMinutes = pomoIsWork ? 25 : 5; pomoTimeLeft = pomoSetMinutes * 60; }
    else if (!isLauncher() && !isWeatherPage() && !isPomodoroPage()) { autoMode = !autoMode; }
    forceRedraw = true; delay(300);
  }

  if (autoMode && !isLauncher() && !isWeatherPage() && !isPomodoroPage() && (now - lastScroll > 3000)) { 
    if (taskCount > 0) { selectedIndex++; if (selectedIndex >= taskCount) selectedIndex = 0; adjustWindow(); forceRedraw = true; lastScroll = now; }
  }

  if (now - lastTaskFetch > 60000) { if (!isLauncher() && !isWeatherPage() && !isPomodoroPage()) fetchTasks(); lastTaskFetch = now; }
  if (now - lastProjFetch > 300000) { fetchProjects(); fetchConfig(); lastProjFetch = now; }
  if (now - lastWeatherFetch > 600000) { fetchWeather(); lastWeatherFetch = now; }

  if (forceRedraw) { drawUI(); forceRedraw = false; }
}

void adjustWindow() {
  if (selectedIndex < startIndex) startIndex = selectedIndex;
  else if (selectedIndex >= startIndex + 5) startIndex = selectedIndex - 5 + 1;
}

// --- EKRAN ÇİZİM MOTORU ---
void drawUI() {
  tft.fillRect(0, 0, 320, 30, themeBarColor);
  tft.loadFont("/myfont", LittleFS);
  tft.setTextColor(themeTextColor);
  
  tft.setCursor(5, 8);
  if (isLauncher()) tft.print("ANASAYFA");
  else if (isAllTasks()) tft.print("TUM GOREVLER");
  else if (isWeatherPage()) tft.print("HAVA DURUMU");
  else if (isPomodoroPage()) tft.print("POMODORO");
  else if (isConfigPage()) tft.print("AYARLAR");
  else tft.print(projectList[currentViewIndex-2].name);

  struct tm timeinfo;
  if (getLocalTime(&timeinfo)) {
    char timeStr[10]; strftime(timeStr, 10, "%H:%M", &timeinfo);
    tft.setCursor(265, 8); tft.print(timeStr);
  }
  tft.unloadFont();
  canvas.fillSprite(themeBgColor);

  if (isLauncher()) {
    canvas.loadFont("/myfont", LittleFS);
    String apps[] = {"[ ] Tum Gorevler", "[/] Projeler", "[*] Hava Durumu", "[+] Pomodoro", "[#] Ayarlar"};
    for (int i = 0; i < 5; i++) {
      uint16_t boxColor = (launcherSelected == i) ? themeHighlightColor : themeBarColor;
      uint16_t textColor = (launcherSelected == i) ? themeHighlightTextColor : themeTextColor;
      int yPos = 10 + (i * 38);
      canvas.fillRoundRect(20, yPos, 280, 32, 6, boxColor);
      canvas.setTextColor(textColor);
      canvas.setCursor(40, yPos + 8);
      canvas.print(apps[i]);
    }
    canvas.unloadFont();
  }
  else if (isWeatherPage()) {
    canvas.loadFont("/myfont", LittleFS); 
    canvas.setTextColor(themeHighlightColor); canvas.setCursor(20, 40);
    if (getLocalTime(&timeinfo)) { char bigTime[10]; strftime(bigTime, 10, "%H:%M", &timeinfo); canvas.print("SAAT: " + String(bigTime)); } 
    canvas.setTextColor(themeTextColor); canvas.setCursor(20, 80); canvas.print("KONUM: " + currentCity);
    canvas.setCursor(20, 120); canvas.print("SICAKLIK: " + weatherTemp);
    canvas.setCursor(20, 160); canvas.print("NEM: %" + String(weatherHumidity) + " | " + weatherDesc);
    canvas.unloadFont(); drawWeatherIcon(240, 110, weatherDesc);
  }
  else if (isPomodoroPage()) {
    canvas.loadFont("/myfont", LittleFS);
    canvas.setTextColor(themeHighlightColor);
    String mod = pomoIsWork ? "ODAK" : "MOLA";
    canvas.setCursor((320 - canvas.textWidth(mod)) / 2, 15); canvas.print(mod);
    canvas.unloadFont();

    canvas.loadFont("/bigfont", LittleFS);
    canvas.setTextColor(themeTextColor);
    char timeBuf[10]; sprintf(timeBuf, "%02d:%02d", pomoTimeLeft / 60, pomoTimeLeft % 60);
    String tStr = String(timeBuf);
    if (pomoActive || (millis() / 500 % 2 == 0)) { canvas.setCursor((320 - canvas.textWidth(tStr)) / 2, 55); canvas.print(tStr); }
    canvas.unloadFont();
    
    int barW = 260;
    canvas.drawRoundRect((320 - barW) / 2, 120, barW, 12, 6, themeTextColor);
    uint16_t bCol = pomoIsWork ? tft.color565(255, 80, 0) : tft.color565(0, 200, 200);
    canvas.fillRoundRect((320 - barW) / 2, 120, map(pomoTimeLeft, 0, pomoSetMinutes * 60, 0, barW), 12, 6, bCol);
    
    canvas.loadFont("/myfont", LittleFS);
    canvas.setTextColor(themeTextColor);
    String stat1 = String(totalWorkSeconds / 60) + " dk odaklanildi";
    String stat2 = String(totalRestSeconds / 60) + " dk mola verildi";
    canvas.setCursor((320 - canvas.textWidth(stat1)) / 2, 150); canvas.print(stat1);
    canvas.setCursor((320 - canvas.textWidth(stat2)) / 2, 175); canvas.print(stat2);
    canvas.unloadFont();
  }
  else {
    canvas.loadFont("/myfont", LittleFS);
    if (taskCount == 0) {
      canvas.setTextColor(themeTextColor); canvas.setCursor(20, 80); canvas.print("Gorev yok.");
    } else {
      for (int i = 0; i < 5; i++) {
        int idx = startIndex + i;
        if (idx < taskCount) {
          if (idx == selectedIndex) {
            canvas.fillRoundRect(5, (i * 40) + 5, 310, 35, 8, themeHighlightColor);
            canvas.setTextColor(themeHighlightTextColor);
          } else {
            canvas.drawFastHLine(10, (i * 40) + 39, 300, themeBarColor);
            canvas.setTextColor(themeTextColor);
          }
          canvas.setCursor(15, (i * 40) + 13);
          String displayText = taskList[idx].content;
          if (displayText.length() > 22) displayText = displayText.substring(0, 20) + "..."; 
          canvas.print(displayText);
        }
      }
    }
    canvas.unloadFont();
  }
  canvas.pushSprite(0, 30);
}

void drawWeatherIcon(int x, int y, String desc) {
  if (desc == "Clear") { canvas.fillCircle(x, y, 22, tft.color565(255, 200, 0)); } 
  else if (desc == "Clouds") { canvas.fillCircle(x-15, y+5, 14, TFT_LIGHTGREY); canvas.fillCircle(x+15, y+5, 14, TFT_LIGHTGREY); canvas.fillCircle(x, y-5, 20, TFT_LIGHTGREY); } 
  else if (desc == "Rain" || desc == "Drizzle" || desc == "Thunderstorm") { canvas.drawLine(x-10, y+10, x-15, y+25, tft.color565(0, 150, 255)); } 
  else if (desc == "Snow") { canvas.fillCircle(x, y, 20, TFT_WHITE); } else { canvas.fillRoundRect(x-20, y-10, 40, 20, 5, TFT_LIGHTGREY); }
}

// --- DÜZELTİLMİŞ JSON PARSERLAR ---
void fetchProjects() {
  if (WiFi.status() != WL_CONNECTED) return;
  HTTPClient http; http.begin("https://api.todoist.com/api/v1/projects");
  http.addHeader("Authorization", "Bearer " + todoistToken);
  if (http.GET() == 200) {
    DynamicJsonDocument doc(8192); deserializeJson(doc, http.getString());
    // Todoist bazen array bazen JSON objesi yollar, güvenlik ağı eklendi:
    JsonArray projs = doc.is<JsonArray>() ? doc.as<JsonArray>() : doc["results"].as<JsonArray>(); 
    projectCount = 0;
    for (JsonObject p : projs) {
      String n = p["name"].as<String>(); String id = p["id"].as<String>();
      if (n.equalsIgnoreCase("config")) { configProjectId = id; continue; } 
      if (projectCount < 10) { projectList[projectCount] = {id, n}; projectCount++; }
    }
  } http.end();
}

void fetchTasks() {
  if (WiFi.status() != WL_CONNECTED) return;
  HTTPClient http;
  String url = "https://api.todoist.com/api/v1/tasks";
  
  if (currentViewIndex >= 2 && currentViewIndex <= projectCount + 1) { url += "?project_id=" + projectList[currentViewIndex - 2].id; }
  else if (isConfigPage() && configProjectId != "") { url += "?project_id=" + configProjectId; }
  
  http.begin(url); http.addHeader("Authorization", "Bearer " + todoistToken);
  if (http.GET() == 200) {
    DynamicJsonDocument doc(8192); deserializeJson(doc, http.getString());
    JsonArray tasks = doc.is<JsonArray>() ? doc.as<JsonArray>() : doc["results"].as<JsonArray>();
    taskCount = 0;
    for (JsonObject t : tasks) {
      String pId = t["project_id"].as<String>();
      if (isAllTasks() && pId == configProjectId) continue; // Config'i gizle
      if (taskCount < 20) { taskList[taskCount].id = t["id"].as<String>(); taskList[taskCount].content = t["content"].as<String>(); taskCount++; }
    }
    if (selectedIndex >= taskCount) selectedIndex = max(0, taskCount - 1);
  } http.end();
}

void completeTask(String id) {
  if (WiFi.status() == WL_CONNECTED) { HTTPClient http; http.begin("https://api.todoist.com/api/v1/tasks/" + id + "/close"); http.addHeader("Authorization", "Bearer " + todoistToken); http.POST(""); http.end(); }
}

void fetchConfig() {
  if (WiFi.status() != WL_CONNECTED || configProjectId == "") return;
  HTTPClient http; http.begin("https://api.todoist.com/api/v1/tasks?project_id=" + configProjectId); http.addHeader("Authorization", "Bearer " + todoistToken);
  if (http.GET() == 200) {
    DynamicJsonDocument doc(8192); deserializeJson(doc, http.getString());
    JsonArray tasks = doc.is<JsonArray>() ? doc.as<JsonArray>() : doc["results"].as<JsonArray>();
    for (JsonObject t : tasks) {
      String cRaw = t["content"].as<String>(); String c = cRaw; c.toLowerCase(); c.replace(" ", ""); 
      if (c.startsWith("renk:")) applyTheme(c.substring(5).toInt());
      if (c.startsWith("saat:")) { utcOffsetSeconds = c.substring(5).toInt() * 3600; configTime(utcOffsetSeconds, 0, "pool.ntp.org"); }
      if (cRaw.substring(0, 6).equalsIgnoreCase("konum:")) { currentCity = cRaw.substring(6); currentCity.trim(); fetchWeather(); }
    }
  } http.end();
}

void applyTheme(int id) {
  if (id == 1) { themeBgColor = TFT_BLACK; themeTextColor = TFT_WHITE; themeHighlightColor = tft.color565(255, 140, 0); themeHighlightTextColor = TFT_BLACK; themeBarColor = tft.color565(30, 30, 35); } 
  else if (id == 2) { themeBgColor = tft.color565(240, 240, 245); themeTextColor = TFT_BLACK; themeHighlightColor = tft.color565(0, 120, 215); themeHighlightTextColor = TFT_WHITE; themeBarColor = tft.color565(200, 200, 210); } 
  else if (id == 3) { themeBgColor = TFT_BLACK; themeTextColor = tft.color565(0, 180, 0); themeHighlightColor = tft.color565(0, 255, 0); themeHighlightTextColor = TFT_BLACK; themeBarColor = tft.color565(10, 30, 10); } 
  else if (id == 4) { themeBgColor = tft.color565(43, 33, 58); themeTextColor = tft.color565(0, 255, 255); themeHighlightColor = tft.color565(255, 20, 147); themeHighlightTextColor = TFT_WHITE; themeBarColor = tft.color565(20, 15, 30); }
  forceRedraw = true;
}

void fetchWeather() {
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http; String safeCity = currentCity; safeCity.replace(" ", "%20");
    String url = "http://api.openweathermap.org/data/2.5/weather?q=" + safeCity + "&units=metric&appid=" + weatherKey;
    http.begin(url);
    if (http.GET() == 200) {
      DynamicJsonDocument doc(1024); deserializeJson(doc, http.getString());
      weatherTemp = String((int)doc["main"]["temp"]) + " C"; 
      weatherHumidity = doc["main"]["humidity"].as<int>();
      weatherDesc = doc["weather"][0]["main"].as<String>();
    } http.end();
  }
}