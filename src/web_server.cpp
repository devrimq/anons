#include "web_server.h"
#include "web_ui.h"
#include "config.h"
#include "audio.h"
#include "sensor.h"
#include "logger.h"

#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <LittleFS.h>

IndustrialWebServer webPanel;

static WebServer server(80);
static DNSServer dnsServer;
static File uploadFileHandle;
static bool uploadError = false;
static String uploadErrorMsg;

static bool checkAuth() {
  if (configMgr.cfg.adminPass[0] == '\0') return true;
  if (!server.authenticate("admin", configMgr.cfg.adminPass)) {
    server.requestAuthentication();
    return false;
  }
  return true;
}

static String sanitizeFilename(const String &raw) {
  String name = raw;
  int slash = name.lastIndexOf('/');
  if (slash >= 0) name = name.substring(slash + 1);
  int bslash = name.lastIndexOf('\\');
  if (bslash >= 0) name = name.substring(bslash + 1);

  String clean = "/";
  for (size_t i = 0; i < name.length() && clean.length() < 58; i++) {
    char c = name[i];
    if (isalnum((unsigned char)c) || c == '.' || c == '_' || c == '-') {
      clean += c;
    } else if (c == ' ') {
      clean += '_';
    }
  }
  return clean;
}

static void handleRoot() {
  if (!checkAuth()) return;
  server.send_P(200, "text/html; charset=utf-8", WEB_UI_HTML);
}

static void handleStatus() {
  if (!checkAuth()) return;
  String json;
  json.reserve(2048);
  json += '{';
  json += "\"state\":\""; json += sensorCtrl.stateName(); json += '"';
  json += ",\"distCm\":"; json += String(sensorCtrl.filteredDistanceCm(), 1);
  json += ",\"rawCm\":"; json += String(sensorCtrl.rawDistanceCm(), 1);
  json += ",\"minDist\":"; json += configMgr.cfg.minDistCm;
  json += ",\"maxDist\":"; json += configMgr.cfg.maxDistCm;
  json += ",\"playing\":"; json += (audioPlayer.isPlaying() ? "true" : "false");
  json += ",\"playingFile\":\""; json += audioPlayer.currentFile(); json += '"';
  json += ",\"activeFile\":\""; json += configMgr.cfg.activeFile; json += '"';
  json += ",\"totalTriggers\":"; json += configMgr.totalTriggers;
  json += ",\"cooldownRem\":"; json += sensorCtrl.cooldownRemainingSec();
  json += ",\"uptimeSec\":"; json += (millis() / 1000);
  json += ",\"freeHeap\":"; json += ESP.getFreeHeap();
  json += ",\"minHeap\":"; json += ESP.getMinFreeHeap();
  json += ",\"fsUsed\":"; json += LittleFS.usedBytes();
  json += ",\"fsTotal\":"; json += LittleFS.totalBytes();
  json += ",\"logs\":";
  sysLog.appendJsonArray(json);
  json += '}';
  server.send(200, "application/json", json);
}

static void handleGetConfig() {
  if (!checkAuth()) return;
  server.send(200, "application/json", configMgr.toJson());
}

static void handlePostConfig() {
  if (!checkAuth()) return;
  SystemConfig &c = configMgr.cfg;

  if (server.hasArg("mode"))              c.mode = (uint8_t)server.arg("mode").toInt();
  if (server.hasArg("minDistCm"))         c.minDistCm = (uint16_t)server.arg("minDistCm").toInt();
  if (server.hasArg("maxDistCm"))         c.maxDistCm = (uint16_t)server.arg("maxDistCm").toInt();
  if (server.hasArg("hysteresisCm"))      c.hysteresisCm = (uint16_t)server.arg("hysteresisCm").toInt();
  if (server.hasArg("confirmCount"))      c.confirmCount = (uint8_t)server.arg("confirmCount").toInt();
  if (server.hasArg("clearHoldSec"))      c.clearHoldSec = (uint16_t)server.arg("clearHoldSec").toInt();
  if (server.hasArg("cooldownSec"))       c.cooldownSec = (uint16_t)server.arg("cooldownSec").toInt();
  if (server.hasArg("maxRepeats"))        c.maxRepeats = (uint8_t)server.arg("maxRepeats").toInt();
  if (server.hasArg("timerIntervalSec"))  c.timerIntervalSec = (uint32_t)server.arg("timerIntervalSec").toInt();
  if (server.hasArg("measureIntervalMs")) c.measureIntervalMs = (uint16_t)server.arg("measureIntervalMs").toInt();
  if (server.hasArg("volume"))            c.volume = (uint8_t)server.arg("volume").toInt();

  if (server.hasArg("activeFile")) {
    String f = server.arg("activeFile");
    strncpy(c.activeFile, f.c_str(), sizeof(c.activeFile) - 1);
    c.activeFile[sizeof(c.activeFile) - 1] = '\0';
  }
  if (server.hasArg("apSsid")) {
    String s = server.arg("apSsid");
    if (s.length() >= 1) {
      strncpy(c.apSsid, s.c_str(), sizeof(c.apSsid) - 1);
      c.apSsid[sizeof(c.apSsid) - 1] = '\0';
    }
  }
  if (server.hasArg("apPass")) {
    String p = server.arg("apPass");
    if (p.length() < 8) {
      server.send(400, "text/plain", "AP sifresi en az 8 karakter olmali");
      return;
    }
    strncpy(c.apPass, p.c_str(), sizeof(c.apPass) - 1);
    c.apPass[sizeof(c.apPass) - 1] = '\0';
  }
  if (server.hasArg("adminPass")) {
    String a = server.arg("adminPass");
    strncpy(c.adminPass, a.c_str(), sizeof(c.adminPass) - 1);
    c.adminPass[sizeof(c.adminPass) - 1] = '\0';
  }

  configMgr.save();
  sensorCtrl.resetState();
  server.send(200, "application/json", configMgr.toJson());
}

static void handleListFiles() {
  if (!checkAuth()) return;
  String json = "[";
  File root = LittleFS.open("/");
  if (root && root.isDirectory()) {
    File f = root.openNextFile();
    bool first = true;
    while (f) {
      if (!f.isDirectory()) {
        String name = f.name();
        if (!name.startsWith("/")) name = "/" + name;
        if (!first) json += ',';
        first = false;
        json += "{\"name\":\""; json += name;
        json += "\",\"size\":"; json += (unsigned int)f.size();
        json += ",\"active\":"; json += (name == configMgr.cfg.activeFile ? "true" : "false");
        json += '}';
      }
      f = root.openNextFile();
    }
  }
  json += ']';
  server.send(200, "application/json", json);
}

static void handleUploadData() {
  HTTPUpload &up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    uploadError = false;
    uploadErrorMsg = "";
    String fname = sanitizeFilename(up.filename);
    if (!fname.endsWith(".mp3") && !fname.endsWith(".MP3")) {
      uploadError = true;
      uploadErrorMsg = "Sadece .mp3 dosyasi kabul edilir";
      return;
    }
    // LittleFS yazma guvenligi icin aktif calmayi durdur
    audioPlayer.stopAndWait(1500);
    uploadFileHandle = LittleFS.open(fname, "w");
    if (!uploadFileHandle) {
      uploadError = true;
      uploadErrorMsg = "Dosya acilamadi";
      sysLog.log('E', "Upload dosya acilamadi: %s", fname.c_str());
    } else {
      sysLog.log('I', "MP3 yukleniyor: %s", fname.c_str());
    }
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (!uploadError && uploadFileHandle) {
      size_t written = uploadFileHandle.write(up.buf, up.currentSize);
      if (written != up.currentSize) {
        uploadError = true;
        uploadErrorMsg = "LittleFS depolama alani yetersiz";
        uploadFileHandle.close();
        LittleFS.remove(sanitizeFilename(up.filename));
        sysLog.log('E', "Upload basarisiz: LittleFS dolu!");
      }
    }
  } else if (up.status == UPLOAD_FILE_END) {
    if (uploadFileHandle) {
      uploadFileHandle.close();
      if (!uploadError) {
        sysLog.log('I', "MP3 yuklendi: %s (%u B)",
                   sanitizeFilename(up.filename).c_str(), (unsigned int)up.totalSize);
      }
    }
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    if (uploadFileHandle) uploadFileHandle.close();
    uploadError = true;
    uploadErrorMsg = "Yukleme iptal edildi";
  }
}

static void handleUploadDone() {
  if (!checkAuth()) return;
  if (uploadError) {
    server.send(400, "text/plain", uploadErrorMsg);
  } else {
    server.send(200, "text/plain", "OK");
  }
}

static void handleDeleteFile() {
  if (!checkAuth()) return;
  if (!server.hasArg("file")) {
    server.send(400, "text/plain", "Dosya belirtilmedi");
    return;
  }
  String fname = server.arg("file");
  if (!fname.startsWith("/")) fname = "/" + fname;

  audioPlayer.stopAndWait(1500);
  if (LittleFS.remove(fname)) {
    sysLog.log('W', "Dosya silindi: %s", fname.c_str());
    server.send(200, "text/plain", "OK");
  } else {
    server.send(404, "text/plain", "Silinemedi");
  }
}

static void handlePlay() {
  if (!checkAuth()) return;
  String fname = server.hasArg("file") ? server.arg("file") : String(configMgr.cfg.activeFile);
  if (!fname.startsWith("/")) fname = "/" + fname;
  if (audioPlayer.requestPlay(fname.c_str(), true)) {
    server.send(200, "text/plain", "OK");
  } else {
    server.send(409, "text/plain", "Calici mesgul");
  }
}

static void handleStop() {
  if (!checkAuth()) return;
  audioPlayer.stop();
  server.send(200, "text/plain", "OK");
}

static void handleResetCounter() {
  if (!checkAuth()) return;
  configMgr.resetTriggers();
  server.send(200, "text/plain", "OK");
}

static void handleFactoryReset() {
  if (!checkAuth()) return;
  configMgr.factoryReset();
  server.send(200, "text/plain", "OK");
  delay(400);
  ESP.restart();
}

static void handleReboot() {
  if (!checkAuth()) return;
  sysLog.log('W', "Kullanici yeniden baslatma istedi.");
  server.send(200, "text/plain", "OK");
  delay(400);
  ESP.restart();
}

void IndustrialWebServer::begin() {
  WiFi.mode(WIFI_AP);
  IPAddress apIP(192, 168, 4, 1);
  WiFi.softAPConfig(apIP, apIP, IPAddress(255, 255, 255, 0));
  WiFi.softAP(configMgr.cfg.apSsid, configMgr.cfg.apPass);

  dnsServer.start(53, "*", apIP);

  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/config", HTTP_GET, handleGetConfig);
  server.on("/api/config", HTTP_POST, handlePostConfig);
  server.on("/api/files", HTTP_GET, handleListFiles);
  server.on("/api/upload", HTTP_POST, handleUploadDone, handleUploadData);
  server.on("/api/delete", HTTP_POST, handleDeleteFile);
  server.on("/api/play", HTTP_POST, handlePlay);
  server.on("/api/stop", HTTP_POST, handleStop);
  server.on("/api/reset-counter", HTTP_POST, handleResetCounter);
  server.on("/api/factory-reset", HTTP_POST, handleFactoryReset);
  server.on("/api/reboot", HTTP_POST, handleReboot);

  // Captive portal yonlendirmesi
  server.onNotFound([]() {
    server.sendHeader("Location", "http://192.168.4.1/", true);
    server.send(302, "text/plain", "");
  });

  server.begin();
  sysLog.log('I', "Wi-Fi AP acildi -> SSID:%s IP:192.168.4.1", configMgr.cfg.apSsid);
}

void IndustrialWebServer::handle() {
  dnsServer.processNextRequest();
  server.handleClient();
}
