#include "config.h"
#include "logger.h"
#include <Preferences.h>

ConfigManager configMgr;

static void escapeJsonStr(String &out, const char *s) {
  for (; *s; s++) {
    if (*s == '"' || *s == '\\') out += '\\';
    out += *s;
  }
}

void ConfigManager::setDefaults() {
  cfg.mode              = MODE_EDGE;
  cfg.minDistCm         = 5;
  cfg.maxDistCm         = 80;
  cfg.hysteresisCm      = 15;
  cfg.confirmCount      = 3;
  cfg.clearHoldSec      = 2;
  cfg.cooldownSec       = 5;
  cfg.maxRepeats        = 0;
  cfg.timerIntervalSec  = 60;
  cfg.measureIntervalMs = 120;
  cfg.volume            = 60;
  strncpy(cfg.activeFile, "/anons.mp3", sizeof(cfg.activeFile) - 1);
  cfg.activeFile[sizeof(cfg.activeFile) - 1] = '\0';
  strncpy(cfg.apSsid, "AnonsC6-Panel", sizeof(cfg.apSsid) - 1);
  cfg.apSsid[sizeof(cfg.apSsid) - 1] = '\0';
  strncpy(cfg.apPass, "anons1234", sizeof(cfg.apPass) - 1);
  cfg.apPass[sizeof(cfg.apPass) - 1] = '\0';
  cfg.adminPass[0] = '\0';
}

void ConfigManager::clampAndValidate() {
  if (cfg.mode > MODE_DISABLED) cfg.mode = MODE_EDGE;
  if (cfg.minDistCm < 2) cfg.minDistCm = 2;
  if (cfg.minDistCm > 350) cfg.minDistCm = 350;
  if (cfg.maxDistCm < 10) cfg.maxDistCm = 10;
  if (cfg.maxDistCm > 400) cfg.maxDistCm = 400;
  if (cfg.minDistCm >= cfg.maxDistCm) {
    cfg.minDistCm = (cfg.maxDistCm > 5) ? (cfg.maxDistCm - 5) : 2;
  }
  if (cfg.hysteresisCm > 100) cfg.hysteresisCm = 100;
  if (cfg.confirmCount < 1) cfg.confirmCount = 1;
  if (cfg.confirmCount > 20) cfg.confirmCount = 20;
  if (cfg.clearHoldSec > 60) cfg.clearHoldSec = 60;
  if (cfg.cooldownSec < 1) cfg.cooldownSec = 1;
  if (cfg.cooldownSec > 3600) cfg.cooldownSec = 3600;
  if (cfg.maxRepeats > 100) cfg.maxRepeats = 100;
  if (cfg.timerIntervalSec < 5) cfg.timerIntervalSec = 5;
  if (cfg.timerIntervalSec > 86400) cfg.timerIntervalSec = 86400;
  if (cfg.measureIntervalMs < 50) cfg.measureIntervalMs = 50;
  if (cfg.measureIntervalMs > 1000) cfg.measureIntervalMs = 1000;
  if (cfg.volume > 100) cfg.volume = 100;

  if (cfg.activeFile[0] == '\0') {
    strncpy(cfg.activeFile, "/anons.mp3", sizeof(cfg.activeFile) - 1);
  } else if (cfg.activeFile[0] != '/') {
    char tmp[64];
    snprintf(tmp, sizeof(tmp), "/%s", cfg.activeFile);
    strncpy(cfg.activeFile, tmp, sizeof(cfg.activeFile) - 1);
    cfg.activeFile[sizeof(cfg.activeFile) - 1] = '\0';
  }

  if (strlen(cfg.apSsid) < 1) {
    strncpy(cfg.apSsid, "AnonsC6-Panel", sizeof(cfg.apSsid) - 1);
  }
  if (strlen(cfg.apPass) < 8) {
    strncpy(cfg.apPass, "anons1234", sizeof(cfg.apPass) - 1);
  }
}

bool ConfigManager::load() {
  setDefaults();
  Preferences prefs;
  if (!prefs.begin("anonsc6", true)) {
    sysLog.log('W', "NVS acilamadi, varsayilan ayarlar kullaniliyor.");
    return false;
  }

  cfg.mode              = prefs.getUChar("mode", cfg.mode);
  cfg.minDistCm         = prefs.getUShort("minD", cfg.minDistCm);
  cfg.maxDistCm         = prefs.getUShort("maxD", cfg.maxDistCm);
  cfg.hysteresisCm      = prefs.getUShort("hyst", cfg.hysteresisCm);
  cfg.confirmCount      = prefs.getUChar("conf", cfg.confirmCount);
  cfg.clearHoldSec      = prefs.getUShort("clrS", cfg.clearHoldSec);
  cfg.cooldownSec       = prefs.getUShort("cool", cfg.cooldownSec);
  cfg.maxRepeats        = prefs.getUChar("maxR", cfg.maxRepeats);
  cfg.timerIntervalSec  = prefs.getULong("tmrS", cfg.timerIntervalSec);
  cfg.measureIntervalMs = prefs.getUShort("mInt", cfg.measureIntervalMs);
  cfg.volume            = prefs.getUChar("vol", cfg.volume);

  String f = prefs.getString("file", cfg.activeFile);
  strncpy(cfg.activeFile, f.c_str(), sizeof(cfg.activeFile) - 1);
  cfg.activeFile[sizeof(cfg.activeFile) - 1] = '\0';

  String s = prefs.getString("ssid", cfg.apSsid);
  strncpy(cfg.apSsid, s.c_str(), sizeof(cfg.apSsid) - 1);
  cfg.apSsid[sizeof(cfg.apSsid) - 1] = '\0';

  String p = prefs.getString("pass", cfg.apPass);
  strncpy(cfg.apPass, p.c_str(), sizeof(cfg.apPass) - 1);
  cfg.apPass[sizeof(cfg.apPass) - 1] = '\0';

  String a = prefs.getString("adm", cfg.adminPass);
  strncpy(cfg.adminPass, a.c_str(), sizeof(cfg.adminPass) - 1);
  cfg.adminPass[sizeof(cfg.adminPass) - 1] = '\0';

  totalTriggers = prefs.getULong("trigs", 0);
  prefs.end();

  clampAndValidate();
  sysLog.log('I', "Ayarlar NVS'den yuklendi (Mod:%u, Mesafe:%u-%ucm, Ses:%u%%)",
             cfg.mode, cfg.minDistCm, cfg.maxDistCm, cfg.volume);
  return true;
}

bool ConfigManager::save() {
  clampAndValidate();
  Preferences prefs;
  if (!prefs.begin("anonsc6", false)) {
    sysLog.log('E', "NVS yazma hatasi!");
    return false;
  }

  prefs.putUChar("mode", cfg.mode);
  prefs.putUShort("minD", cfg.minDistCm);
  prefs.putUShort("maxD", cfg.maxDistCm);
  prefs.putUShort("hyst", cfg.hysteresisCm);
  prefs.putUChar("conf", cfg.confirmCount);
  prefs.putUShort("clrS", cfg.clearHoldSec);
  prefs.putUShort("cool", cfg.cooldownSec);
  prefs.putUChar("maxR", cfg.maxRepeats);
  prefs.putULong("tmrS", cfg.timerIntervalSec);
  prefs.putUShort("mInt", cfg.measureIntervalMs);
  prefs.putUChar("vol", cfg.volume);
  prefs.putString("file", cfg.activeFile);
  prefs.putString("ssid", cfg.apSsid);
  prefs.putString("pass", cfg.apPass);
  prefs.putString("adm", cfg.adminPass);
  prefs.end();

  sysLog.log('I', "Ayarlar NVS'ye kaydedildi.");
  return true;
}

void ConfigManager::factoryReset() {
  Preferences prefs;
  if (prefs.begin("anonsc6", false)) {
    prefs.clear();
    prefs.end();
  }
  setDefaults();
  totalTriggers = 0;
  save();
  sysLog.log('W', "Fabrika ayarlarina donuldu!");
}

void ConfigManager::incrementTriggers() {
  totalTriggers++;
  Preferences prefs;
  if (prefs.begin("anonsc6", false)) {
    prefs.putULong("trigs", totalTriggers);
    prefs.end();
  }
}

void ConfigManager::resetTriggers() {
  totalTriggers = 0;
  Preferences prefs;
  if (prefs.begin("anonsc6", false)) {
    prefs.putULong("trigs", 0);
    prefs.end();
  }
  sysLog.log('I', "Tetikleme sayaci sifirlandi.");
}

String ConfigManager::toJson() const {
  String out;
  out.reserve(420);
  out += '{';
  out += "\"mode\":"; out += cfg.mode;
  out += ",\"minDistCm\":"; out += cfg.minDistCm;
  out += ",\"maxDistCm\":"; out += cfg.maxDistCm;
  out += ",\"hysteresisCm\":"; out += cfg.hysteresisCm;
  out += ",\"confirmCount\":"; out += cfg.confirmCount;
  out += ",\"clearHoldSec\":"; out += cfg.clearHoldSec;
  out += ",\"cooldownSec\":"; out += cfg.cooldownSec;
  out += ",\"maxRepeats\":"; out += cfg.maxRepeats;
  out += ",\"timerIntervalSec\":"; out += cfg.timerIntervalSec;
  out += ",\"measureIntervalMs\":"; out += cfg.measureIntervalMs;
  out += ",\"volume\":"; out += cfg.volume;
  out += ",\"activeFile\":\""; escapeJsonStr(out, cfg.activeFile); out += '"';
  out += ",\"apSsid\":\""; escapeJsonStr(out, cfg.apSsid); out += '"';
  out += ",\"apPass\":\""; escapeJsonStr(out, cfg.apPass); out += '"';
  out += ",\"hasAdminPass\":"; out += (cfg.adminPass[0] != '\0' ? "true" : "false");
  out += '}';
  return out;
}
