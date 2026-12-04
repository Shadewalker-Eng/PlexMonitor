#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiManager.h>
#include <Preferences.h>
#include <TFT_eSPI.h>
#include <XPT2046_Touchscreen.h>
#include <ArduinoJson.h>

// This empty slot is populated only in the final local image. Never commit device credentials.
struct EmbeddedSettings { char marker[32]; char ssid[33]; char password[65]; char host[81]; char key[65]; };
const volatile EmbeddedSettings embeddedSettings = {"PLEXMONITOR_CYD_CONFIG_V1", "", "", "", ""};
String embeddedString(const volatile char* value,size_t capacity) {
  String result; for(size_t i=0;i<capacity && value[i];i++) result+=char(value[i]); return result;
}
bool hasEmbeddedSettings() { return embeddedSettings.ssid[0]!=0; }

TFT_eSPI tft;
TFT_eSprite canvas(&tft);
SPIClass touchSPI(VSPI);
XPT2046_Touchscreen touch(33, 36);
Preferences prefs;
String host, key, notice;
DynamicJsonDocument data(16384);
uint32_t lastPoll=0, lastGood=0, lastRotate=0, lastTouch=0, armed=0, bootHeld=0;
size_t selected=0;
bool fetched=false, touchDown=false;
long long lastStamp=0;
int calX0=200,calX1=3700,calY0=240,calY1=3800;
const uint16_t BG=0x1082, CARD=0x2104, GOLD=0xED80, MUTED=0x9CF3, BLUE=0x3DFF, GREEN=0x56CC, RED=0xF28A;
constexpr uint8_t DISPLAY_ROTATION=3;
constexpr uint8_t LED_RED=4, LED_GREEN=16, LED_BLUE=17;

void setStatusLed(bool online) {
  // The rear RGB LED is active-low. Keep blue off for both status colors.
  digitalWrite(LED_RED,online ? HIGH : LOW);
  digitalWrite(LED_GREEN,online ? LOW : HIGH);
  digitalWrite(LED_BLUE,HIGH);
}
bool displayFresh() { return fetched && WiFi.status()==WL_CONNECTED && millis()-lastGood<=15000 && notice.isEmpty(); }

String ascii(String s) { String out; for(size_t i=0;i<s.length();i++) { uint8_t c=s[i]; if(c>=32 && c<127) out+=char(c); else if(c>=0xC0) out+='?'; } return out; }
void text(String s,int x,int y,int width,uint16_t color=TFT_WHITE,int font=2) {
  s=ascii(s); canvas.setTextFont(font); canvas.setTextColor(color,CARD);
  bool trim=false; while(s.length() && canvas.textWidth(s)>width) { s.remove(s.length()-1); trim=true; }
  if(trim) { while(s.length() && canvas.textWidth(s+"...")>width) s.remove(s.length()-1); s+="..."; }
  canvas.drawString(s,x,y,font);
}
void setupScreen(String title,String detail) {
  tft.fillScreen(BG); tft.setTextColor(GOLD,BG); tft.drawString("PlexMonitor",12,12,4);
  tft.setTextColor(TFT_WHITE,BG); tft.drawString(title,12,62,2);
  tft.drawString(detail,12,94,2); tft.drawString(hasEmbeddedSettings() ? "Hold BOOT 3s to reconnect" : "Hold BOOT 3s for Wi-Fi setup",12,210,2);
}
TS_Point calibrationPoint(int x,int y) {
  setupScreen("Touch calibration", "Tap and hold the gold target");
  tft.drawCircle(x,y,8,GOLD); tft.drawLine(x-12,y,x+12,y,GOLD); tft.drawLine(x,y-12,x,y+12,GOLD);
  while(touch.touched()) delay(20);
  while(!touch.touched()) delay(20);
  delay(120); TS_Point point=touch.getPoint();
  while(touch.touched()) delay(20);
  return point;
}
void calibrate() {
  auto a=calibrationPoint(20,20); auto b=calibrationPoint(299,219);
  if(abs(b.x-a.x)<500 || abs(b.y-a.y)<500) { calibrate(); return; }
  calX0=a.x-(b.x-a.x)*20/279; calX1=b.x+(b.x-a.x)*20/279;
  calY0=a.y-(b.y-a.y)*20/199; calY1=b.y+(b.y-a.y)*20/199;
  prefs.putInt("x0",calX0); prefs.putInt("x1",calX1); prefs.putInt("y0",calY0); prefs.putInt("y1",calY1); prefs.putBool("cal",true);
  prefs.putUChar("calRotation",DISPLAY_ROTATION);
}
void configure(bool force) {
  if(hasEmbeddedSettings()) {
    host=embeddedString(embeddedSettings.host,sizeof(embeddedSettings.host));
    key=embeddedString(embeddedSettings.key,sizeof(embeddedSettings.key));
    String ssid=embeddedString(embeddedSettings.ssid,sizeof(embeddedSettings.ssid));
    String password=embeddedString(embeddedSettings.password,sizeof(embeddedSettings.password));
    WiFi.mode(WIFI_STA); WiFi.setAutoReconnect(true); WiFi.begin(ssid.c_str(),password.c_str());
    uint32_t started=millis();
    while(WiFi.status()!=WL_CONNECTED && millis()-started<20000) delay(100);
    return;
  }
  WiFiManager wm; wm.setDebugOutput(false); wm.setConnectTimeout(20); wm.setConfigPortalTimeout(180);
  WiFiManagerParameter h("host","PC IPv4 and port (e.g. 192.168.1.10:8787)",host.c_str(),80);
  WiFiManagerParameter k("key","Bridge pairing key",key.c_str(),64);
  wm.addParameter(&h); wm.addParameter(&k);
  wm.setAPCallback([](WiFiManager*) { setupScreen("Join Wi-Fi: PlexMonitor-CYD", "Password: plexmonitor"); tft.drawString("Open 192.168.4.1 to configure",12,126,2); });
  wm.setSaveConfigCallback([&]() { prefs.putString("host",h.getValue()); prefs.putString("key",k.getValue()); });
  if(force) wm.startConfigPortal("PlexMonitor-CYD","plexmonitor");
  else wm.autoConnect("PlexMonitor-CYD","plexmonitor");
  host=prefs.getString("host",""); host.trim(); key=prefs.getString("key",""); key.trim();
  WiFi.setAutoReconnect(true);
}
String endpoint(const char* path) { return "http://"+host+path; }
void poll() {
  if(WiFi.status()!=WL_CONNECTED) { notice="Wi-Fi disconnected"; return; }
  if(host.isEmpty() || key.isEmpty()) { notice="Hold BOOT 3s to pair"; return; }
  WiFiClient client; HTTPClient http; http.setConnectTimeout(1500); http.setTimeout(2000);
  http.begin(client,endpoint("/api/status")); http.addHeader("X-Monitor-Key",key);
  int code=http.GET();
  if(code==200) {
    // Parse into a temporary document: a broken response must not replace the last good frame.
    DynamicJsonDocument next(16384);
    auto error=deserializeJson(next,http.getString());
    if(!error && next["updatedAt"].is<long long>() && next["sessions"].is<JsonArray>()) {
      long long stamp=next["updatedAt"].as<long long>();
      data.set(next); fetched=true; if(stamp!=lastStamp) { lastGood=millis(); lastStamp=stamp; } notice="";
    } else notice="Invalid bridge response";
  } else notice=code==401 ? "Pairing key rejected" : "Bridge unreachable";
  http.end();
}
String clockText(long ms) { long s=max(0L,ms)/1000; char b[24]; snprintf(b,sizeof(b),"%ld:%02ld",s/60,s%60); return b; }
void draw() {
  canvas.fillSprite(BG);
  canvas.fillTriangle(12,10,20,19,12,28,GOLD); canvas.fillTriangle(17,10,25,19,17,28,GOLD);
  canvas.setTextColor(TFT_WHITE,BG); canvas.drawString("PlexMonitor",33,8,4);
  canvas.setTextColor(MUTED,BG); canvas.drawString("CYD",275,15,2);
  canvas.fillRoundRect(8,40,304,49,6,CARD);
  bool stale=!displayFresh();
  bool online=data["online"] | false;
  canvas.fillCircle(20,55,4,stale ? MUTED : online ? GREEN : RED);
  text(stale ? "DISPLAY OFFLINE" : online ? "SERVER ONLINE" : "SERVER OFFLINE",31,46,265,stale ? MUTED : online ? GREEN : RED);
  text(data["server"] | "Waiting for bridge",18,67,283);
  canvas.fillRoundRect(8,95,304,93,6,CARD);
  JsonArray sessions=data["sessions"].as<JsonArray>();
  if(sessions.size()) {
    selected%=sessions.size(); JsonObject s=sessions[selected];
    text("NOW PLAYING  "+String(selected+1)+"/"+String(data["sessionCount"] | 0),18,100,283,GOLD);
    text(s["title"] | "Untitled",18,121,283);
    text(String(s["user"] | "")+"  /  "+String(s["state"] | ""),18,142,283,MUTED);
    long pos=s["position"] | 0L, duration=s["duration"] | 0L;
    float fraction=duration>0 ? constrain(float(pos)/duration,0.0f,1.0f) : 0;
    canvas.fillRoundRect(18,170,180,4,2,BG); if(fraction>0) canvas.fillRect(18,170,int(180*fraction),4,GOLD);
    text(clockText(pos),213,163,88,MUTED);
  } else {
    text("NOW PLAYING",18,101,283,GOLD);
    text(!fetched ? "Connect the Windows bridge" : data["authRequired"].as<bool>() ? "Check Plex token on PC" : online ? "Nothing playing. All quiet." : "Waiting for Plex",18,128,283);
    text(data["message"] | "",18,154,283,MUTED);
  }
  // Footer: a compact bandwidth summary, trend, and touch action.
  canvas.fillRoundRect(8,194,202,38,6,CARD);
  String bw=data["localMbps"].isNull() ? "Bandwidth unavailable" : "LAN "+String(data["localMbps"].as<float>(),1)+" / WAN "+String(data["remoteMbps"].as<float>(),1)+" Mbps";
  text(bw,14,197,190,MUTED,1);
  JsonArray history=data["history"].as<JsonArray>(); float peak=1;
  for(JsonVariant v:history) peak=max(peak,v.as<float>());
  int n=history.size(); for(int i=1;i<n;i++) canvas.drawLine(15+(i-1)*180/max(1,n-1),228-int(history[i-1].as<float>()/peak*16),15+i*180/max(1,n-1),228-int(history[i].as<float>()/peak*16),GOLD);
  canvas.fillRoundRect(216,194,96,38,6,CARD);
  text(stale ? "Retry" : !online ? (armed && millis()-armed<5000 ? "Confirm?" : "Start Plex") : "Next >",223,204,82,GOLD);
  if(notice.length()) { canvas.fillRect(8,178,304,13,BG); canvas.setTextColor(RED,BG); canvas.drawString(ascii(notice).substring(0,49),10,179,1); }
  canvas.pushSprite(0,0);
}
void startPlex() {
  WiFiClient client; HTTPClient http; http.setConnectTimeout(1500); http.setTimeout(2000);
  http.begin(client,endpoint("/api/start")); http.addHeader("X-Monitor-Key",key);
  int code=http.POST("");
  DynamicJsonDocument result(512); deserializeJson(result,http.getString());
  notice=code==200 ? String(result["message"] | "Start requested") : "Start request failed";
  http.end(); armed=0;
}
void setup() {
  Serial.begin(115200); pinMode(0,INPUT_PULLUP);
  for(int pin:{LED_RED,LED_GREEN,LED_BLUE}) { pinMode(pin,OUTPUT); digitalWrite(pin,HIGH); }
  setStatusLed(false);
  tft.init(); tft.setRotation(DISPLAY_ROTATION); pinMode(21,OUTPUT); digitalWrite(21,HIGH);
  canvas.setColorDepth(8); if(!canvas.createSprite(320,240)) { setupScreen("Display allocation failed","Restart device"); while(true) delay(1000); }
  touchSPI.begin(25,39,32,33); touch.begin(touchSPI); touch.setRotation(DISPLAY_ROTATION);
  prefs.begin("plexmonitor",false); host=prefs.getString("host",""); key=prefs.getString("key","");
  if(!prefs.getBool("cal",false) || prefs.getUChar("calRotation",1)!=DISPLAY_ROTATION || digitalRead(0)==LOW) calibrate();
  else { calX0=prefs.getInt("x0",200); calX1=prefs.getInt("x1",3700); calY0=prefs.getInt("y0",240); calY1=prefs.getInt("y1",3800); }
  setupScreen("Connecting to Wi-Fi...", hasEmbeddedSettings() ? "Using embedded network settings" : "First boot opens setup portal"); configure(host.isEmpty() || key.isEmpty());
  poll(); lastPoll=millis(); lastRotate=millis(); draw();
  setStatusLed(displayFresh() && (data["online"] | false));
}
void loop() {
  uint32_t now=millis();
  static uint32_t lastWifiRetry=0;
  if(hasEmbeddedSettings() && WiFi.status()!=WL_CONNECTED && now-lastWifiRetry>=15000) { lastWifiRetry=now; WiFi.reconnect(); }
  if(digitalRead(0)==LOW) { if(!bootHeld) bootHeld=now; if(now-bootHeld>3000) { configure(true); bootHeld=0; poll(); draw(); } } else bootHeld=0;
  if(now-lastPoll>=5000) { lastPoll=now; poll(); draw(); }
  if(now-lastRotate>=8000) { selected++; lastRotate=now; draw(); }
  bool down=touch.touched();
  if(down && !touchDown && now-lastTouch>350) {
    TS_Point p=touch.getPoint();
    int x=constrain(map(p.x,calX0,calX1,0,319),0L,319L), y=constrain(map(p.y,calY0,calY1,0,239),0L,239L);
    if(p.z>200) {
      lastTouch=now;
      if(y>=194 && x>=216) {
        if(!fetched || now-lastGood>15000 || notice.length()) { poll(); }
        else if(!(data["online"] | false)) { if(armed && now-armed<5000) startPlex(); else armed=now; }
        else { selected++; lastRotate=now; }
      } else if(y>=95 && y<188) { selected++; lastRotate=now; }
      draw();
    }
  }
  touchDown=down; if(armed && now-armed>=5000) { armed=0; draw(); }
  setStatusLed(displayFresh() && (data["online"] | false));
  delay(20);
}
