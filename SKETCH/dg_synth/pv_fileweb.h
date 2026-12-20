// pv_fileweb.h - File manager WiFi della microSD: pagina "/files" (scarica, carica, cancella, rinomina, sposta, crea cartelle).
// Gira nel task del WiFi (bassa priorita', core 0). Percorsi sempre dentro la SD: niente "..".
// I comandi che scrivono vogliono l'intestazione X-DG: una pagina di un altro sito aperta nel browser non puo' mandarla senza il permesso della scheda, e la scheda non lo da'.
// Con PV_WEB_TOKEN in wifi_config.h serve anche la chiave, come per gli altri comandi.
#pragma once
#include "pv_sd_esp.h"

namespace pvweb {

static const char PAGE_FILES[] PROGMEM = R"PVFM(<!doctype html><html lang="it"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>DG-SYNTH File</title>
<style>
:root{--bg:#101a14;--card:#18261d;--card2:#203126;--line:#35503f;--fg:#eef5ef;--mut:#93a89a;--acc:#28a846;--acc2:#9be8ad;--bad:#ff5a3c}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--fg);font:15px/1.4 system-ui,-apple-system,"Segoe UI",sans-serif}
header{background:linear-gradient(90deg,#14301e,#1c4a2b);padding:12px 16px;display:flex;flex-wrap:wrap;gap:8px 16px;align-items:center;border-bottom:3px solid var(--acc)}
h1{font-size:19px;margin:0;letter-spacing:.05em}h1 b{color:var(--acc2)}#space{color:var(--mut);font-size:13px;margin-left:auto}header a{color:var(--acc2);text-decoration:none;font-weight:600}
main{max-width:960px;margin:0 auto;padding:12px}
.bar{display:flex;flex-wrap:wrap;gap:8px;align-items:center;margin-bottom:10px}
button,.btn{font:inherit;color:var(--fg);background:var(--card2);border:1px solid var(--line);border-radius:7px;padding:7px 12px;cursor:pointer;text-decoration:none;display:inline-block}
button:hover,.btn:hover{border-color:var(--acc)}.pri{background:var(--acc);border-color:var(--acc);color:#fff;font-weight:600}.del{color:var(--bad)}.del:hover{border-color:var(--bad)}
#crumb{display:flex;flex-wrap:wrap;gap:2px;align-items:center;font-size:15px;margin-bottom:10px}#crumb a{color:var(--acc2);cursor:pointer;padding:2px 5px;border-radius:5px}#crumb a:hover{background:var(--card2)}#crumb span{color:var(--mut)}
#drop{border:2px dashed var(--line);border-radius:10px;padding:12px;text-align:center;color:var(--mut);margin-bottom:10px}#drop.over{border-color:var(--acc2);color:var(--acc2);background:var(--card)}
#jobs div{background:var(--card);border-radius:7px;padding:6px 10px;margin-bottom:5px;font-size:13px}#jobs progress{width:100%;height:8px;accent-color:var(--acc2);display:block;margin-top:3px}
table{width:100%;border-collapse:collapse;background:var(--card);border-radius:10px;overflow:hidden}td,th{padding:8px 10px;border-bottom:1px solid #26382c;text-align:left}th{color:var(--mut);font-size:12px;letter-spacing:.06em;font-weight:600}tr:last-child td{border-bottom:0}tbody tr:hover{background:var(--card2)}
.n{word-break:break-word;width:100%}.n a{color:var(--fg);cursor:pointer}.dir a{color:var(--acc2);font-weight:600}.sz{white-space:nowrap;color:var(--mut);text-align:right}.act{white-space:nowrap;text-align:right}.act button,.act .btn{padding:4px 8px;font-size:13px;margin-left:3px}
.ext{display:inline-block;min-width:34px;text-align:center;font-size:10px;font-weight:700;border-radius:4px;padding:1px 4px;margin-right:7px;background:#35503f;color:var(--fg)}.ext.mid{background:var(--acc)}.ext.wav{background:#c9852b}.ext.dir{background:var(--acc2);color:#101a14}
#toast{position:fixed;left:50%;bottom:16px;transform:translateX(-50%);background:#14301e;border:1px solid var(--acc2);border-radius:9px;padding:9px 16px;display:none;max-width:90%}#toast.err{border-color:var(--bad);color:var(--bad)}
#empty{padding:26px;text-align:center;color:var(--mut)}audio{width:100%;margin-bottom:10px;display:none}
@media(max-width:620px){.sz{display:none}.act button,.act .btn{padding:4px 6px}}
</style></head><body>
<header><h1>DG-SYNTH <b>FILE</b></h1><a href="/">&larr; pannello</a><span id="space"></span></header>
<main>
<div class="bar"><button class="pri" id="bUp">Carica file</button><button id="bDir">Nuova cartella</button><button id="bRe">Aggiorna</button><button onclick="go('/midi')">MIDI</button><button onclick="go('/export')">Esportati</button><button class="del" id="bDel" style="display:none">Cancella selezionati</button><input type="file" id="fi" multiple hidden></div>
<div id="crumb"></div>
<div id="drop">Trascina qui i file da caricare nella cartella aperta</div><div id="jobs"></div><audio id="au" controls></audio>
<table id="tb"><thead><tr><th><input type="checkbox" id="all"></th><th>NOME</th><th style="text-align:right">DIMENSIONE</th><th></th></tr></thead><tbody id="ls"></tbody></table><div id="empty" style="display:none">Cartella vuota</div>
</main><div id="toast"></div>
<script>
const $=s=>document.querySelector(s);let K='',authPrompted=false,cwd='/midi',items=[];
try{K=sessionStorage.getItem('dgs_token')||''}catch(e){}
const q=(u,o)=>u+(u.includes('?')?'&':'?')+Object.entries(Object.assign({},o,u==='/fs/get'&&K?{k:K}:{})).map(([a,b])=>a+'='+encodeURIComponent(b)).join('&');
async function authFetch(u,o={}){const run=()=>fetch(u,{...o,headers:{...(o.headers||{}),'X-DG-Token':K}});let r=await run();if(r.status===401&&!authPrompted){authPrompted=true;const k=prompt('Chiave di accesso del dispositivo:');if(k){K=k;try{sessionStorage.setItem('dgs_token',K)}catch(e){}r=await run()}}if(r.status===503&&!authPrompted){authPrompted=true;toast('Accesso web disabilitato: configura PV_WEB_TOKEN',1)}return r}
function toast(t,e){const d=$('#toast');d.textContent=t;d.className=e?'err':'';d.style.display='block';clearTimeout(d._t);d._t=setTimeout(()=>d.style.display='none',e?5000:2500)}
const join=(d,n)=>(d==='/'?'':d)+'/'+n;
async function post(u,o){const r=await authFetch(q(u,o),{method:'POST',headers:{'X-DG':'1'}});let j={};try{j=await r.json()}catch(e){}if(!r.ok||!j.ok)throw new Error(j.error||('errore '+r.status));return j}
function size(n){if(n<1024)return n+' B';if(n<1048576)return (n/1024).toFixed(1)+' KB';if(n<1073741824)return (n/1048576).toFixed(1)+' MB';return (n/1073741824).toFixed(2)+' GB'}
function el(t,c,x){const e=document.createElement(t);if(c)e.className=c;if(x!=null)e.textContent=x;return e}
function crumb(){const c=$('#crumb');c.textContent='';const a=el('a','','SD');a.onclick=()=>go('/');c.append(a);let p='';cwd.split('/').filter(Boolean).forEach(s=>{p+='/'+s;const t=p;c.append(el('span','','/'));const b=el('a','',s);b.onclick=()=>go(t);c.append(b)})}
function row(f){const tr=el('tr'),p=join(cwd,f.n),e=f.d?'dir':(f.n.split('.').pop()||'').toLowerCase().slice(0,4);
 const c=el('td'),ck=el('input');ck.type='checkbox';ck.dataset.p=p;ck.onchange=sel;c.append(ck);tr.append(c);
 const n=el('td','n'+(f.d?' dir':'')),x=el('span','ext '+(e==='midi'?'mid':e),f.d?'DIR':e.toUpperCase());n.append(x);const a=el('a','',f.n);if(f.d)a.onclick=()=>go(p);else{a.href=q('/fs/get',{path:p,dl:1});a.download=f.n}n.append(a);tr.append(n);
 tr.append(el('td','sz',f.d?'':size(f.s)));
 const t=el('td','act');if(e==='wav'){const b=el('button','','Ascolta');b.onclick=()=>{const u=$('#au');u.src=q('/fs/get',{path:p});u.style.display='block';u.play()};t.append(b)}
 if(!f.d){const d=el('a','btn','Scarica');d.href=q('/fs/get',{path:p,dl:1});d.download=f.n;t.append(d)}
 const r=el('button','','Rinomina');r.onclick=()=>ren(f,p);t.append(r);const g=el('button','del','Cancella');g.onclick=()=>del([p],f.d?'la cartella "'+f.n+'" con tutto il contenuto':'"'+f.n+'"');t.append(g);tr.append(t);return tr}
function sel(){const n=document.querySelectorAll('#ls input:checked').length;$('#bDel').style.display=n?'':'none';$('#bDel').textContent='Cancella selezionati ('+n+')'}
async function load(){crumb();$('#all').checked=false;try{const r=await authFetch(q('/fs/list',{path:cwd}));if(!r.ok)throw new Error('errore '+r.status);const j=await r.json();items=j.items;items.sort((a,b)=>(b.d-a.d)||a.n.localeCompare(b.n,undefined,{numeric:true,sensitivity:'base'}));const l=$('#ls');l.textContent='';items.forEach(f=>l.append(row(f)));$('#tb').style.display=items.length?'':'none';$('#empty').style.display=items.length?'none':'';sel()}catch(e){toast(e.message||'SD non disponibile',1)}}
function go(p){cwd=p;history.replaceState(null,'','#'+encodeURI(p));load()}
async function space(){try{const j=await (await authFetch(q('/fs/info',{}))).json();if(j.total)$('#space').textContent='Libero '+size(j.free)+' di '+size(j.total)}catch(e){}}
async function del(ps,t){if(!confirm('Cancellare '+t+'?\nNon si puo\' annullare.'))return;try{for(const p of ps)await post('/fs/del',{path:p});toast('Cancellato');load();space()}catch(e){toast(e.message,1);load()}}
async function ren(f,p){const v=prompt('Nuovo nome, oppure percorso completo per spostare (es. /midi/brano.mid):',f.n);if(!v||v===f.n)return;const to=v.startsWith('/')?v:join(cwd,v);try{await post('/fs/mv',{from:p,to});toast('Fatto');load()}catch(e){toast(e.message,1)}}
function upOne(f){return new Promise(ok=>{const d=el('div','',f.name),b=el('progress');b.max=100;b.value=0;d.append(b);$('#jobs').append(d);const x=new XMLHttpRequest(),t=Date.now();x.open('POST',q('/fs/up',{dir:cwd}));x.setRequestHeader('X-DG','1');x.setRequestHeader('X-DG-Token',K);
 x.upload.onprogress=e=>{if(e.lengthComputable){b.value=100*e.loaded/e.total;const s=(Date.now()-t)/1000;if(s>.5)d.firstChild.textContent=f.name+' - '+size(e.loaded/s|0)+'/s'}};
 const end=(m)=>{d.remove();if(m)toast(f.name+': '+m,1);ok()};x.onload=()=>{let j={};try{j=JSON.parse(x.responseText)}catch(e){}end(x.status===200&&j.ok?'':(j.error||'errore '+x.status))};x.onerror=()=>end('collegamento interrotto');
 const fd=new FormData();fd.append('file',f,f.name);x.send(fd)})}
async function up(fs){for(const f of fs)await upOne(f);toast('Caricamento finito');load();space()}
$('#bUp').onclick=()=>$('#fi').click();$('#fi').onchange=e=>{up([...e.target.files]);e.target.value=''};$('#bRe').onclick=()=>{load();space()};
$('#bDir').onclick=async()=>{const v=prompt('Nome della nuova cartella:');if(!v)return;try{await post('/fs/mkdir',{path:join(cwd,v)});load()}catch(e){toast(e.message,1)}};
$('#bDel').onclick=()=>{const c=[...document.querySelectorAll('#ls input:checked')].map(i=>i.dataset.p);del(c,c.length+' elementi (le cartelle con tutto il contenuto)')};
$('#all').onchange=e=>{document.querySelectorAll('#ls input').forEach(i=>i.checked=e.target.checked);sel()};
const dz=$('#drop');['dragover','dragenter'].forEach(n=>document.addEventListener(n,e=>{e.preventDefault();dz.classList.add('over')}));['dragleave','drop'].forEach(n=>document.addEventListener(n,e=>{e.preventDefault();dz.classList.remove('over')}));document.addEventListener('drop',e=>{if(e.dataTransfer.files.length)up([...e.dataTransfer.files])});
if(location.hash.length>1)cwd=decodeURI(location.hash.slice(1));load();space();
</script></body></html>)PVFM";

// ---- percorsi ----
static const size_t FM_PATH_MAX = pvwebsafe::MAX_PATH_BYTES;
// "/midi/a.mid" valido? Deve stare dentro la SD: niente "..", niente barre rovesciate o caratteri di controllo
static bool fmPathOk(const String& p, bool allowRoot) {
  return pvwebsafe::pathAllowed(p.c_str(), p.length(), allowRoot);
}
static void fmFull(char* out, size_t sz, const String& p) { snprintf(out, sz, PV_SD_ROOT "%s", strcmp(p.c_str(), "/") ? p.c_str() : ""); }
static bool fmWriteOk() {                                    // comandi che scrivono: chiave (se c'e') e intestazione
  return !needWrite();
}
static bool fmSdOk() { if (pvsd::ready()) return true; sendJson(503, "{\"error\":\"SD non disponibile\"}"); return false; }
static void fmReplyErr(const char* what) { char b[96]; snprintf(b, sizeof b, "{\"error\":\"%s\"}", what); sendJson(500, b); }
static void fmReplyOk() { pvsd::markDirty(); sendJson(200, "{\"ok\":1}"); }

// ---- elenco ----
static void fmJsonName(String& o, const char* s) {
  for (; *s; ++s) {
    const unsigned char c = (unsigned char)*s;
    if (c == '"' || c == '\\') { o += '\\'; o += (char)c; }
    else if (c < 32) o += ' ';
    else o += (char)c;
  }
}
static void handleFsList() {
  if (needAuth() || !fmSdOk()) return;
  const String p = gServer.arg("path");
  if (!fmPathOk(p, true)) { sendJson(400, "{\"error\":\"percorso non valido\"}"); return; }
  char full[FM_PATH_MAX + 16], one[FM_PATH_MAX + 300];
  fmFull(full, sizeof full, p);
  DIR* d = opendir(full);
  if (!d) { sendJson(404, "{\"error\":\"cartella non trovata\"}"); return; }
  responseHeaders();
  gServer.setContentLength(CONTENT_LENGTH_UNKNOWN);
  gServer.send(200, "application/json", "");
  gServer.sendContent("{\"items\":[");
  bool first = true; String line; line.reserve(320);
  struct dirent* e;
  while ((e = readdir(d)) != nullptr) {
    if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..") || !strcasecmp(e->d_name, "System Volume Information")) continue;
    const bool isDir = e->d_type == DT_DIR;
    uint32_t size = 0;
    if (!isDir) { snprintf(one, sizeof one, "%s/%s", full, e->d_name); struct stat st; if (stat(one, &st) == 0) size = (uint32_t)st.st_size; }
    line = first ? "{\"n\":\"" : ",{\"n\":\"";
    fmJsonName(line, e->d_name);
    line += "\",\"d\":"; line += isDir ? "1" : "0"; line += ",\"s\":"; line += String(size); line += "}";
    gServer.sendContent(line);
    first = false;
    gHeartbeat = millis();
  }
  closedir(d);
  gServer.sendContent("]}");
  gServer.sendContent("");
}
// Spazio sulla SD: su una scheda grande la prima lettura scorre tutta la FAT e puo' durare qualche secondo. La pagina la chiede a parte, una volta
static void handleFsInfo() {
  if (needAuth() || !fmSdOk()) return;
  uint64_t total = 0, freeB = 0;
  char b[80];
  if (esp_vfs_fat_info(PV_SD_ROOT, &total, &freeB) != ESP_OK) { total = 0; freeB = 0; }
  snprintf(b, sizeof b, "{\"total\":%llu,\"free\":%llu}", (unsigned long long)total, (unsigned long long)freeB);
  sendJson(200, b);
}

// ---- scaricare ----
static const char* fmType(const char* n) {
  const char* e = strrchr(n, '.');
  if (!e) return "application/octet-stream";
  if (!strcasecmp(e, ".mid") || !strcasecmp(e, ".midi") || !strcasecmp(e, ".kar") || !strcasecmp(e, ".rmi")) return "audio/midi";
  if (!strcasecmp(e, ".wav")) return "audio/wav";
  if (!strcasecmp(e, ".csv")) return "text/csv";
  if (!strcasecmp(e, ".txt")) return "text/plain";
  return "application/octet-stream";
}
static void handleFsGet() {
  if (needAuth() || !fmSdOk()) return;
  const String p = gServer.arg("path");
  if (!fmPathOk(p, false)) { sendJson(400, "{\"error\":\"percorso non valido\"}"); return; }
  char full[FM_PATH_MAX + 16];
  fmFull(full, sizeof full, p);
  struct stat st;
  if (stat(full, &st) != 0 || S_ISDIR(st.st_mode)) { sendJson(404, "{\"error\":\"file non trovato\"}"); return; }
  FILE* f = fopen(full, "rb");
  if (!f) { fmReplyErr("file illeggibile"); return; }
  const size_t CH = 16384;
  uint8_t* buf = (uint8_t*)heap_caps_malloc(CH, MALLOC_CAP_SPIRAM);
  if (!buf) { fclose(f); fmReplyErr("memoria insufficiente"); return; }
  responseHeaders();
  gServer.sendHeader("X-Content-Type-Options", "nosniff");   // il contenuto del file non si esegue mai come pagina
  if (gServer.hasArg("dl")) gServer.sendHeader("Content-Disposition", "attachment");   // il nome lo mette la pagina (attributo download)
  gServer.setContentLength((size_t)st.st_size);
  gServer.send(200, fmType(full), "");
  NetworkClient c = gServer.client();
  size_t left = (size_t)st.st_size;
  while (left > 0 && c.connected()) {
    const size_t r = fread(buf, 1, left < CH ? left : CH, f);
    if (r == 0) break;
    if (c.write(buf, r) != r) break;
    left -= r;
    gHeartbeat = millis();
  }
  heap_caps_free(buf);
  fclose(f);
}

// ---- caricare: si scrive in nome.part e si rinomina solo a file completo, cosi' un caricamento interrotto non rovina il file che c'era ----
static FILE* gUpFile = nullptr;
static char gUpTmp[FM_PATH_MAX + 80], gUpFinal[FM_PATH_MAX + 80];
static char gUpErr[48] = "";
static void upAbort(const char* why) {
  if (gUpFile) { fclose(gUpFile); gUpFile = nullptr; remove(gUpTmp); }
  if (why) { strncpy(gUpErr, why, sizeof gUpErr - 1); gUpErr[sizeof gUpErr - 1] = 0; }
}
static void handleFsUpChunk() {
  HTTPUpload& u = gServer.upload();
  if (u.status == UPLOAD_FILE_START) {
    gUpErr[0] = 0;
    if (gUpFile) upAbort(nullptr);                           // il caricamento di prima era rimasto a meta'
    if (!authed() || !writeOk()) { strcpy(gUpErr, "richiesta non permessa"); return; }
    if (!pvsd::ready()) { strcpy(gUpErr, "SD non disponibile"); return; }
    const String dir = gServer.arg("dir");
    String name = u.filename;
    const int cut = name.lastIndexOf('/') > name.lastIndexOf('\\') ? name.lastIndexOf('/') : name.lastIndexOf('\\');
    if (cut >= 0) name = name.substring(cut + 1);
    const String path = (dir == "/" ? String("") : dir) + "/" + name;
    if (name.length() == 0 || !fmPathOk(dir, true) || !fmPathOk(path, false)) { strcpy(gUpErr, "nome non valido"); return; }
    fmFull(gUpFinal, sizeof gUpFinal, path);
    snprintf(gUpTmp, sizeof gUpTmp, "%s.part", gUpFinal);
    gUpFile = fopen(gUpTmp, "wb");
    if (!gUpFile) strcpy(gUpErr, "non riesco a creare il file");
  } else if (u.status == UPLOAD_FILE_WRITE) {
    gHeartbeat = millis();
    if (gUpFile && fwrite(u.buf, 1, u.currentSize, gUpFile) != u.currentSize) upAbort("SD piena o errore di scrittura");
  } else if (u.status == UPLOAD_FILE_END) {
    if (!gUpFile) return;
    const bool ok = fclose(gUpFile) == 0;
    gUpFile = nullptr;
    if (!ok) { remove(gUpTmp); strcpy(gUpErr, "errore di scrittura"); return; }
    struct stat st;
    if (stat(gUpFinal, &st) == 0) remove(gUpFinal);
    if (rename(gUpTmp, gUpFinal) != 0) { remove(gUpTmp); strcpy(gUpErr, "non riesco a salvare il file"); }
  } else if (u.status == UPLOAD_FILE_ABORTED) {
    upAbort("caricamento interrotto");
  }
}
static void handleFsUpDone() {
  if (!fmWriteOk()) return;
  if (gUpErr[0]) { char b[96]; snprintf(b, sizeof b, "{\"error\":\"%s\"}", gUpErr); sendJson(500, b); return; }
  fmReplyOk();
}

// ---- cancellare: i file, e le cartelle con tutto il contenuto. Il percorso si allunga e si accorcia in un solo buffer, per non consumare stack a ogni livello ----
static bool fmRemoveTree(char* path, size_t cap, int depth) {
  struct stat st;
  if (stat(path, &st) != 0) return false;
  if (!S_ISDIR(st.st_mode)) return remove(path) == 0;
  if (depth > 12) return false;
  DIR* d = opendir(path);
  if (!d) return false;
  const size_t base = strlen(path);
  bool ok = true;
  struct dirent* e;
  while (ok && (e = readdir(d)) != nullptr) {
    if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
    if (base + 1 + strlen(e->d_name) >= cap) { ok = false; break; }
    path[base] = '/'; strcpy(path + base + 1, e->d_name);
    ok = fmRemoveTree(path, cap, depth + 1);
    path[base] = 0;
    gHeartbeat = millis();
  }
  closedir(d);
  return ok && rmdir(path) == 0;
}
static void handleFsDel() {
  if (!fmWriteOk() || !fmSdOk()) return;
  const String p = gServer.arg("path");
  if (!fmPathOk(p, false)) { sendJson(400, "{\"error\":\"percorso non valido\"}"); return; }
  static char path[520];
  fmFull(path, sizeof path, p);
  if (fmRemoveTree(path, sizeof path, 0)) fmReplyOk(); else fmReplyErr("non riesco a cancellare");
}
static void handleFsMkdir() {
  if (!fmWriteOk() || !fmSdOk()) return;
  const String p = gServer.arg("path");
  if (!fmPathOk(p, false)) { sendJson(400, "{\"error\":\"nome non valido\"}"); return; }
  char full[FM_PATH_MAX + 16];
  fmFull(full, sizeof full, p);
  if (mkdir(full, 0775) == 0) fmReplyOk(); else fmReplyErr("non riesco a creare la cartella (esiste gia'?)");
}
static void handleFsMv() {
  if (!fmWriteOk() || !fmSdOk()) return;
  const String a = gServer.arg("from"), b = gServer.arg("to");
  if (!fmPathOk(a, false) || !fmPathOk(b, false)) { sendJson(400, "{\"error\":\"nome non valido\"}"); return; }
  char fa[FM_PATH_MAX + 16], fb[FM_PATH_MAX + 16];
  fmFull(fa, sizeof fa, a); fmFull(fb, sizeof fb, b);
  struct stat st;
  if (stat(fb, &st) == 0) { fmReplyErr("esiste gia' un elemento con quel nome"); return; }
  if (rename(fa, fb) == 0) fmReplyOk(); else fmReplyErr("non riesco a rinominare");
}
static void handleFiles() { if (needHost()) return; responseHeaders(); gServer.send_P(200, "text/html", PAGE_FILES); }

static void fmRoutes() {
  static const char* hdrs[] = {"X-DG", "X-DG-Token", "Origin"};
  gServer.collectHeaders(hdrs, 3);
  gServer.on("/files", HTTP_GET, handleFiles);
  gServer.on("/fs/list", HTTP_GET, handleFsList);
  gServer.on("/fs/info", HTTP_GET, handleFsInfo);
  gServer.on("/fs/get", HTTP_GET, handleFsGet);
  gServer.on("/fs/up", HTTP_POST, handleFsUpDone, handleFsUpChunk);
  gServer.on("/fs/del", HTTP_POST, handleFsDel);
  gServer.on("/fs/mkdir", HTTP_POST, handleFsMkdir);
  gServer.on("/fs/mv", HTTP_POST, handleFsMv);
}

}  // namespace pvweb
