#pragma once
#include <Arduino.h>

static const char WEB_UI_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="tr">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>AnonsC6 Endüstriyel Panel</title>
<style>
:root{--bg:#0f1419;--card:#182028;--bd:#283440;--txt:#e6edf3;--mut:#8b9bb0;--acc:#2f81f7;--ok:#2ea043;--warn:#d29922;--err:#f85149}
*{box-sizing:border-box;margin:0;padding:0;font-family:-apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,sans-serif}
body{background:var(--bg);color:var(--txt);padding:12px;max-width:920px;margin:0 auto;font-size:14px}
header{display:flex;justify-content:space-between;align-items:center;padding:12px 16px;background:var(--card);border:1px solid var(--bd);border-radius:10px;margin-bottom:12px}
header h1{font-size:17px;font-weight:700;letter-spacing:.3px}
.badge{padding:4px 10px;border-radius:20px;font-size:12px;font-weight:600;background:#263240;color:#9cc2ff}
.badge.ok{background:rgba(46,160,67,.2);color:#56d364}
.badge.warn{background:rgba(210,153,34,.2);color:#e3b341}
.badge.err{background:rgba(248,81,73,.2);color:#ff7b72}
.tabs{display:flex;gap:6px;margin-bottom:12px;flex-wrap:wrap}
.tab{flex:1;min-width:110px;padding:10px;background:var(--card);border:1px solid var(--bd);border-radius:8px;color:var(--mut);cursor:pointer;font-weight:600;text-align:center}
.tab.active{background:var(--acc);border-color:var(--acc);color:#fff}
.panel{display:none}.panel.active{display:block}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(200px,1fr));gap:10px;margin-bottom:12px}
.card{background:var(--card);border:1px solid var(--bd);border-radius:10px;padding:14px;margin-bottom:12px}
.card h2{font-size:14px;color:var(--mut);margin-bottom:10px;text-transform:uppercase;letter-spacing:.5px}
.big{font-size:32px;font-weight:700;margin:4px 0}
.sub{font-size:12px;color:var(--mut)}
.bar{height:8px;background:#0b0f14;border-radius:4px;overflow:hidden;margin-top:8px}
.bar>div{height:100%;background:var(--acc);transition:width .25s}
.row{display:grid;grid-template-columns:1fr 1fr;gap:10px;margin-bottom:10px}
@media(max-width:600px){.row{grid-template-columns:1fr}}
label{display:block;font-size:12px;color:var(--mut);margin-bottom:4px}
input,select{width:100%;padding:9px 10px;background:#0d1117;border:1px solid var(--bd);border-radius:6px;color:var(--txt);font-size:14px}
input[type=range]{padding:0}
.btn{padding:9px 14px;border:none;border-radius:6px;font-weight:600;cursor:pointer;font-size:13px;color:#fff;background:var(--acc)}
.btn.ok{background:var(--ok)}.btn.warn{background:var(--warn);color:#111}.btn.err{background:var(--err)}.btn.sec{background:#2c3846}
.btn:disabled{opacity:.5;cursor:not-allowed}
.actions{display:flex;gap:8px;flex-wrap:wrap;margin-top:10px}
table{width:100%;border-collapse:collapse}
th,td{padding:8px;border-bottom:1px solid var(--bd);text-align:left;font-size:13px}
th{color:var(--mut);font-weight:600}
.logbox{background:#0b0f14;border:1px solid var(--bd);border-radius:6px;padding:10px;max-height:260px;overflow-y:auto;font-family:monospace;font-size:12px;line-height:1.5}
.logI{color:#9cc2ff}.logW{color:#e3b341}.logE{color:#ff7b72}
#toast{position:fixed;bottom:16px;right:16px;background:#212c38;border:1px solid var(--acc);padding:10px 16px;border-radius:8px;display:none;z-index:99;font-weight:600}
</style>
</head>
<body>
<header>
  <div>
    <h1>AnonsC6 Kontrol Paneli</h1>
    <div class="sub" id="hdrSub">ESP32-C6 Endüstriyel Anons Sistemi</div>
  </div>
  <span class="badge" id="stateBadge">BAĞLANIYOR</span>
</header>

<div class="tabs">
  <div class="tab active" onclick="openTab('dash',this)">Canlı Durum</div>
  <div class="tab" onclick="openTab('cfg',this)">Sensör & Ayarlar</div>
  <div class="tab" onclick="openTab('files',this)">Ses Dosyaları</div>
  <div class="tab" onclick="openTab('sys',this)">Sistem & Günlük</div>
</div>

<!-- DASHBOARD -->
<div id="dash" class="panel active">
  <div class="grid">
    <div class="card">
      <h2>Anlık Mesafe (Medyan)</h2>
      <div class="big" id="distVal">-- cm</div>
      <div class="sub" id="rawDist">Ham: -- cm | Bölge: --</div>
      <div class="bar"><div id="distBar" style="width:0%"></div></div>
    </div>
    <div class="card">
      <h2>Ses & Aktif Anons</h2>
      <div class="big" style="font-size:20px" id="activeFileLbl">-</div>
      <div class="sub" id="playStatus">Durum: Beklemede</div>
      <div class="actions">
        <button class="btn ok" onclick="testPlay()">Test Çal</button>
        <button class="btn err" onclick="stopPlay()">Durdur</button>
      </div>
    </div>
  </div>

  <div class="grid">
    <div class="card">
      <h2>Toplam Tetikleme</h2>
      <div class="big" id="trigVal">0</div>
      <div class="actions"><button class="btn sec" onclick="resetCounter()">Sayacı Sıfırla</button></div>
    </div>
    <div class="card">
      <h2>Çalışma Süresi</h2>
      <div class="big" style="font-size:24px" id="uptimeVal">0s</div>
      <div class="sub" id="coolLbl">Kalan bekleme: 0 sn</div>
    </div>
    <div class="card">
      <h2>RAM (Heap)</h2>
      <div class="big" style="font-size:22px" id="heapVal">-- KB</div>
      <div class="sub" id="minHeapVal">Min: -- KB</div>
    </div>
    <div class="card">
      <h2>LittleFS Depolama</h2>
      <div class="big" style="font-size:22px" id="fsVal">-- / -- KB</div>
      <div class="bar"><div id="fsBar" style="width:0%"></div></div>
    </div>
  </div>
</div>

<!-- CONFIG -->
<div id="cfg" class="panel">
  <div class="card">
    <h2>Çalışma Modu & Sensör Ayarları</h2>
    <div class="row">
      <div>
        <label>Çalışma Modu</label>
        <select id="mode">
          <option value="0">Tek Sefer (Doluluk / Ayrılana Kadar Bekle)</option>
          <option value="1">Tekrarlı Uyarı (Bekleme Süreli)</option>
          <option value="2">Zamanlayıcı (Sensörsüz Periyodik)</option>
          <option value="3">Pasif / Bakım Modu (Sustur)</option>
        </select>
      </div>
      <div>
        <label>Ses Seviyesi: <b id="volLbl">60%</b></label>
        <input type="range" id="volume" min="0" max="100" value="60" oninput="document.getElementById('volLbl').textContent=this.value+'%'">
      </div>
    </div>
    <div class="row">
      <div><label>Minimum Algılama Mesafesi (cm)</label><input type="number" id="minDistCm" min="2" max="350"></div>
      <div><label>Maksimum Algılama Mesafesi (cm)</label><input type="number" id="maxDistCm" min="10" max="400"></div>
    </div>
    <div class="row">
      <div><label>Histerezis / Çıkış Payı (cm)</label><input type="number" id="hysteresisCm" min="0" max="100"></div>
      <div><label>Ardışık Doğrulama Sayısı (1-20)</label><input type="number" id="confirmCount" min="1" max="20"></div>
    </div>
    <div class="row">
      <div><label>Alan Boşalma Süresi (sn)</label><input type="number" id="clearHoldSec" min="0" max="60"></div>
      <div><label>Tekrarlar Arası Bekleme / Cooldown (sn)</label><input type="number" id="cooldownSec" min="1" max="3600"></div>
    </div>
    <div class="row">
      <div><label>Maksimum Tekrar (Tekrarlı Mod, 0=Sınırsız)</label><input type="number" id="maxRepeats" min="0" max="100"></div>
      <div><label>Zamanlayıcı Periyodu (sn)</label><input type="number" id="timerIntervalSec" min="5" max="86400"></div>
    </div>
    <div class="row">
      <div><label>Sensör Ölçüm Aralığı (ms, 50-1000)</label><input type="number" id="measureIntervalMs" min="50" max="1000"></div>
      <div><label>Aktif MP3 Dosyası</label><input type="text" id="activeFile" readonly></div>
    </div>
    <div class="actions">
      <button class="btn ok" onclick="saveConfig()">Ayarları Kaydet (NVS)</button>
      <button class="btn sec" onclick="loadConfig()">Yenile</button>
    </div>
  </div>
</div>

<!-- FILES -->
<div id="files" class="panel">
  <div class="card">
    <h2>Yeni MP3 Yükle</h2>
    <div class="row">
      <div><input type="file" id="mp3Input" accept=".mp3,audio/mpeg"></div>
      <div><button class="btn ok" id="upBtn" onclick="uploadFile()">LittleFS'e Yükle</button></div>
    </div>
    <div class="bar"><div id="upBar" style="width:0%"></div></div>
    <div class="sub" id="upInfo" style="margin-top:6px">Yalnızca .mp3 dosyaları desteklenir.</div>
  </div>
  <div class="card">
    <h2>Kayıtlı Ses Dosyaları</h2>
    <table>
      <thead><tr><th>Dosya</th><th>Boyut</th><th>İşlemler</th></tr></thead>
      <tbody id="fileList"><tr><td colspan="3">Yükleniyor...</td></tr></tbody>
    </table>
  </div>
</div>

<!-- SYSTEM -->
<div id="sys" class="panel">
  <div class="card">
    <h2>Wi-Fi Erişim Noktası (AP) & Güvenlik</h2>
    <div class="row">
      <div><label>Wi-Fi AP Adı (SSID)</label><input type="text" id="apSsid" maxlength="31"></div>
      <div><label>Wi-Fi AP Şifresi (en az 8 karakter)</label><input type="text" id="apPass" minlength="8" maxlength="31"></div>
    </div>
    <div class="row">
      <div><label>Web Panel Yönetici Şifresi (boş=şifresiz, kullanıcı: admin)</label><input type="password" id="adminPass" maxlength="23" placeholder="Değiştirmek için yazın"></div>
      <div style="display:flex;align-items:flex-end"><button class="btn ok" onclick="saveNetConfig()">Ağ & Güvenlik Kaydet</button></div>
    </div>
    <div class="sub">Not: Wi-Fi AP değişiklikleri cihaz yeniden başlatıldığında aktif olur.</div>
  </div>
  <div class="card">
    <h2>Bakım İşlemleri</h2>
    <div class="actions">
      <button class="btn warn" onclick="rebootDev()">Cihazı Yeniden Başlat</button>
      <button class="btn err" onclick="factoryReset()">Fabrika Ayarlarına Dön</button>
    </div>
  </div>
  <div class="card">
    <h2>Sistem Olay Günlüğü (Son 30 Kayıt)</h2>
    <div class="logbox" id="logBox">Yükleniyor...</div>
  </div>
</div>

<div id="toast"></div>

<script>
let currentCfg = {};
function toast(m, isErr){
  const t=document.getElementById('toast');
  t.textContent=m; t.style.borderColor=isErr?'var(--err)':'var(--ok)';
  t.style.display='block'; setTimeout(()=>t.style.display='none',3000);
}
function openTab(id, el){
  document.querySelectorAll('.panel').forEach(p=>p.classList.remove('active'));
  document.querySelectorAll('.tab').forEach(t=>t.classList.remove('active'));
  document.getElementById(id).classList.add('active'); el.classList.add('active');
  if(id==='files') loadFiles();
  if(id==='cfg'||id==='sys') loadConfig();
}
function fmtUptime(s){
  const d=Math.floor(s/86400), h=Math.floor((s%86400)/3600), m=Math.floor((s%3600)/60), sc=s%60;
  return (d?d+'g ':'')+(h?h+'s ':'')+(m?m+'d ':'')+sc+'sn';
}
async function pollStatus(){
  try{
    const r=await fetch('/api/status'); if(!r.ok) return;
    const d=await r.json();
    const b=document.getElementById('stateBadge');
    b.textContent=d.state;
    b.className='badge '+(d.playing?'ok':(d.state.includes('PASIF')?'err':'warn'));
    document.getElementById('distVal').textContent=(d.distCm<0?'Menzil Dışı':d.distCm.toFixed(1)+' cm');
    document.getElementById('rawDist').textContent='Ham: '+(d.rawCm<0?'--':d.rawCm.toFixed(1)+' cm')+' | Bölge: '+d.minDist+'-'+d.maxDist+' cm';
    const pct=(d.distCm<0)?0:Math.min(100,Math.max(0,(d.distCm/Math.max(100,d.maxDist*1.5))*100));
    document.getElementById('distBar').style.width=pct+'%';
    document.getElementById('activeFileLbl').textContent=d.activeFile;
    document.getElementById('playStatus').textContent=d.playing?('Çalınıyor: '+d.playingFile):'Durum: Beklemede';
    document.getElementById('trigVal').textContent=d.totalTriggers;
    document.getElementById('uptimeVal').textContent=fmtUptime(d.uptimeSec);
    document.getElementById('coolLbl').textContent='Kalan bekleme: '+d.cooldownRem+' sn';
    document.getElementById('heapVal').textContent=(d.freeHeap/1024).toFixed(1)+' KB';
    document.getElementById('minHeapVal').textContent='Min: '+(d.minHeap/1024).toFixed(1)+' KB';
    document.getElementById('fsVal').textContent=(d.fsUsed/1024).toFixed(0)+' / '+(d.fsTotal/1024).toFixed(0)+' KB';
    document.getElementById('fsBar').style.width=(d.fsTotal?((d.fsUsed/d.fsTotal)*100):0).toFixed(1)+'%';
    const lb=document.getElementById('logBox');
    lb.innerHTML=d.logs.slice().reverse().map(x=>`<div class="log${x.l}">[${fmtUptime(x.t)}][${x.l}] ${x.m}</div>`).join('');
  }catch(e){}
}
async function loadConfig(){
  const r=await fetch('/api/config'); if(!r.ok) return;
  const c=await r.json(); currentCfg=c;
  ['mode','minDistCm','maxDistCm','hysteresisCm','confirmCount','clearHoldSec','cooldownSec','maxRepeats','timerIntervalSec','measureIntervalMs','volume','activeFile','apSsid','apPass'].forEach(k=>{
    const el=document.getElementById(k); if(el) el.value=c[k];
  });
  document.getElementById('volLbl').textContent=c.volume+'%';
}
async function saveConfig(){
  const fd=new URLSearchParams();
  ['mode','minDistCm','maxDistCm','hysteresisCm','confirmCount','clearHoldSec','cooldownSec','maxRepeats','timerIntervalSec','measureIntervalMs','volume','activeFile'].forEach(k=>{
    fd.append(k, document.getElementById(k).value);
  });
  const r=await fetch('/api/config',{method:'POST',body:fd});
  toast(r.ok?'Ayarlar kaydedildi!':'Kaydetme hatası!',!r.ok);
  if(r.ok) loadConfig();
}
async function saveNetConfig(){
  const fd=new URLSearchParams();
  fd.append('apSsid', document.getElementById('apSsid').value);
  fd.append('apPass', document.getElementById('apPass').value);
  const adm=document.getElementById('adminPass').value;
  if(adm!=='') fd.append('adminPass', adm);
  const r=await fetch('/api/config',{method:'POST',body:fd});
  toast(r.ok?'Ağ ayarları kaydedildi. Yeniden başlatın.':'Hata! Şifre en az 8 karakter olmalı.',!r.ok);
}
async function loadFiles(){
  const r=await fetch('/api/files'); if(!r.ok) return;
  const list=await r.json();
  const tb=document.getElementById('fileList');
  if(!list.length){ tb.innerHTML='<tr><td colspan="3">Kayıtlı MP3 yok.</td></tr>'; return; }
  tb.innerHTML=list.map(f=>`<tr>
    <td>${f.name} ${f.active?'<span class="badge ok">AKTİF</span>':''}</td>
    <td>${(f.size/1024).toFixed(1)} KB</td>
    <td>
      <button class="btn sec" onclick="setActive('${f.name}')">Seç</button>
      <button class="btn ok" onclick="testPlay('${f.name}')">Çal</button>
      <button class="btn err" onclick="delFile('${f.name}')">Sil</button>
    </td>
  </tr>`).join('');
}
async function setActive(name){
  const fd=new URLSearchParams(); fd.append('activeFile', name);
  const r=await fetch('/api/config',{method:'POST',body:fd});
  if(r.ok){ toast('Aktif anons: '+name); loadFiles(); }
}
async function testPlay(name){
  const fd=new URLSearchParams(); if(name) fd.append('file', name);
  const r=await fetch('/api/play',{method:'POST',body:fd});
  toast(r.ok?'Çalma başlatıldı':'Çalma başlatılamadı (meşgul olabilir)',!r.ok);
}
async function stopPlay(){
  await fetch('/api/stop',{method:'POST'}); toast('Durduruldu');
}
async function delFile(name){
  if(!confirm(name+' silinsin mi?')) return;
  const fd=new URLSearchParams(); fd.append('file', name);
  const r=await fetch('/api/delete',{method:'POST',body:fd});
  toast(r.ok?'Silindi':'Silinemedi',!r.ok); loadFiles();
}
function uploadFile(){
  const inp=document.getElementById('mp3Input');
  if(!inp.files.length){ toast('Dosya seçin',true); return; }
  const file=inp.files[0];
  if(!file.name.toLowerCase().endsWith('.mp3')){ toast('Sadece .mp3 yüklenebilir',true); return; }
  const xhr=new XMLHttpRequest();
  const fd=new FormData(); fd.append('file', file, file.name);
  document.getElementById('upBtn').disabled=true;
  xhr.upload.onprogress=e=>{
    if(e.lengthComputable){
      const p=(e.loaded/e.total*100).toFixed(0);
      document.getElementById('upBar').style.width=p+'%';
      document.getElementById('upInfo').textContent='Yükleniyor: %'+p;
    }
  };
  xhr.onload=()=>{
    document.getElementById('upBtn').disabled=false;
    if(xhr.status===200){ toast('MP3 yüklendi!'); document.getElementById('upInfo').textContent='Tamamlandı.'; inp.value=''; loadFiles(); }
    else { toast('Yükleme hatası: '+xhr.responseText,true); document.getElementById('upInfo').textContent=xhr.responseText; }
  };
  xhr.onerror=()=>{ document.getElementById('upBtn').disabled=false; toast('Bağlantı hatası',true); };
  xhr.open('POST','/api/upload',true); xhr.send(fd);
}
async function resetCounter(){ await fetch('/api/reset-counter',{method:'POST'}); toast('Sayaç sıfırlandı'); pollStatus(); }
async function rebootDev(){ if(confirm('Cihaz yeniden başlatılsın mı?')){ await fetch('/api/reboot',{method:'POST'}); toast('Yeniden başlatılıyor...'); } }
async function factoryReset(){ if(confirm('Tüm ayarlar sıfırlanıp yeniden başlatılsın mı?')){ await fetch('/api/factory-reset',{method:'POST'}); toast('Fabrika ayarlarına dönülüyor...'); } }

loadConfig(); pollStatus(); setInterval(pollStatus, 1000);
</script>
</body>
</html>)rawliteral";
