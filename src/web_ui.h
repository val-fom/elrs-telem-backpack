#pragma once
#include <Arduino.h>

// Status page: polls /api/state once a second. No external resources, so it
// works with the phone connected to the ESP's access point (no internet).
static const char INDEX_HTML[] PROGMEM = R"HTML(<!doctype html>
<html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>ELRS telemetry</title>
<style>
body{font:15px/1.4 system-ui,sans-serif;margin:0;background:#111;color:#eee}
header{padding:10px 14px;background:#222;display:flex;gap:10px;align-items:center;flex-wrap:wrap}
h1{font-size:17px;margin:0;flex:1}
.dot{width:12px;height:12px;border-radius:50%;background:#a33;display:inline-block}
.ok{background:#3a3}.warn{background:#c90}
main{display:grid;grid-template-columns:repeat(auto-fit,minmax(260px,1fr));gap:10px;padding:10px}
section{background:#1c1c1c;border-radius:8px;padding:10px 12px}
h2{font-size:13px;text-transform:uppercase;color:#9ab;margin:0 0 6px}
table{width:100%;border-collapse:collapse}td{padding:2px 0}td:last-child{text-align:right;font-variant-numeric:tabular-nums}
a.btn,button{display:inline-block;background:#2d5;color:#000;border:0;border-radius:6px;padding:8px 10px;margin:3px 3px 0 0;text-decoration:none;font-size:14px}
a.alt,button.alt{background:#345;color:#eee}
small{color:#889}
</style></head><body>
<header><span id="dot" class="dot"></span><h1>ELRS backpack telemetry</h1><small id="age"></small></header>
<main>
<section><h2>GPS</h2><table id="gps"></table></section>
<section><h2>Battery</h2><table id="bat"></table></section>
<section><h2>Attitude / mode</h2><table id="att"></table></section>
<section><h2>Link</h2><table id="link"></table></section>
<section><h2>Frames seen</h2><table id="types"></table><small id="errs"></small></section>
<section><h2>Map &amp; logs</h2>
<a class="btn" href="/gurumaps.ms">Add to Guru Maps (.ms)</a>
<a class="btn alt" href="/live.geojson">live.geojson</a>
<a class="btn alt" href="/logs">Logs</a>
<button class="alt" onclick="fetch('/track/clear',{method:'POST'})">Clear track</button>
<a class="btn alt" href="/config">Config</a>
<p><small id="sys"></small></p></section>
</main>
<script>
const f=(v,d=1)=>v==null?'–':Number(v).toFixed(d);
const rows=(id,r)=>document.getElementById(id).innerHTML=r.map(([k,v])=>`<tr><td>${k}</td><td>${v}</td></tr>`).join('');
const age=ms=>ms==null?'never':(ms<1000?ms+' ms':(ms/1000).toFixed(1)+' s');
async function tick(){
 try{
  const s=await (await fetch('/api/state')).json();
  const a=s.last_packet_age_ms;
  document.getElementById('dot').className='dot '+(a!=null&&a<2000?'ok':(a!=null&&a<10000?'warn':''));
  document.getElementById('age').textContent=(s.demo?'DEMO · ':'')+'last packet '+age(a)+' · '+f(s.packets_per_s,1)+' pkt/s';
  const g=s.gps;
  rows('gps',[['Lat, Lon',g.seen?`${f(g.lat,7)}, ${f(g.lon,7)}`:'–'],['Sats',g.sats??'–'],['Speed',f(g.speed_kmh)+' km/h'],['Heading',f(g.heading,0)+'°'],['GPS alt',(g.alt_m??'–')+' m'],['Track points',s.track_points],['Age',age(g.age_ms)]]);
  const b=s.battery;
  rows('bat',[['Voltage',f(b.v,2)+' V'],['Current',f(b.a)+' A'],['Used',b.mah+' mAh'],['Remaining',b.pct+' %'],['Age',age(b.age_ms)]]);
  const t=s.attitude;
  rows('att',[['Pitch',f(t.pitch)+'°'],['Roll',f(t.roll)+'°'],['Yaw',f(t.yaw,0)+'°'],['Baro alt',f(s.baro_alt_m)+' m'],['Vario',f(s.vario_ms)+' m/s'],['Mode',s.mode||'–']]);
  const l=s.link;
  rows('link',[['Up RSSI 1/2',l.up_rssi1+' / '+l.up_rssi2+' dBm'],['Up LQ',l.up_lq+' %'],['Up SNR',l.up_snr+' dB'],['Down RSSI',l.down_rssi+' dBm'],['Down LQ',l.down_lq+' %'],['RF mode / power',l.rf_mode+' / '+l.tx_power],['Age',age(l.age_ms)]]);
  rows('types',Object.entries(s.frame_types).map(([k,v])=>[k,v]).concat(Object.entries(s.msp_functions).map(([k,v])=>['MSP '+k,v])));
  document.getElementById('errs').textContent=`MSP errors ${s.msp_errors} · CRSF errors ${s.crsf_errors} · queue drops ${s.queue_drops}`;
  document.getElementById('sys').textContent=`UID ${s.uid} · log ${s.log_file||'off'} (${s.log_rows} rows) · FS ${s.fs_used_kb}/${s.fs_total_kb} KB · up ${Math.round(s.uptime_s)} s`;
 }catch(e){document.getElementById('age').textContent='no connection';}
}
setInterval(tick,1000);tick();
</script></body></html>)HTML";
