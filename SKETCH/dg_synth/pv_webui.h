// pv_webui.h - La pagina web di controllo (tutto lo stato del sintetizzatore in una pagina). GENERATO da tools/webui/gen_webui.py.
// Non si modifica a mano: si cambia tools/webui/webui_template.html e si rigenera.
#pragma once

namespace pvweb {
static const char PAGE_APP[] = R"PVAPP(<!DOCTYPE html>
<html lang="it"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>DG-SYNTH</title>
<style>
:root{--bg:#0c0c0f;--card:#141418;--line:#34343c;--fg:#e8e6df;--mut:#8d8d86;--acc:#f0a030;--ok:#5fc27a;--bad:#ff7b72;--knob:#23232a;--led:#ff3a28;color-scheme:dark}
@media(prefers-color-scheme:light){:root{--bg:#f4f3ee;--card:#fff;--line:#d3d1c8;--fg:#1b1b1a;--mut:#6a6a64;--acc:#b86a00;--ok:#1f7a3a;--bad:#b3261e;--knob:#e6e4dc;--led:#e5301f;color-scheme:light}}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}body{margin:0;background:var(--bg);color:var(--fg);font:14px/1.4 system-ui,-apple-system,"Segoe UI",sans-serif}
header{position:sticky;top:0;z-index:5;background:var(--bg);border-bottom:1px solid var(--line);padding:8px 12px;display:flex;flex-wrap:wrap;gap:10px 18px;align-items:center}
.brand{font-weight:800;letter-spacing:.06em;color:var(--acc);font-size:18px}
.chips{display:flex;flex-wrap:wrap;gap:6px}.chip{border:1px solid var(--line);border-radius:999px;padding:1px 9px;font-size:12px;color:var(--mut);white-space:nowrap}.chip b{color:var(--fg);font-weight:600}.chip.bad b{color:var(--bad)}.chip.ok b{color:var(--ok)}
.chips button.rst{padding:1px 9px;font-size:12px;border-radius:999px;border-color:var(--bad);color:var(--bad)}
.fmbtn{display:inline-block;background:#28a846;border:1px solid #28a846;border-radius:8px;color:#fff;font-weight:700;padding:5px 14px;text-decoration:none;white-space:nowrap}.fmbtn:hover{background:#1f8a39;border-color:#1f8a39}
.pbar{display:flex;gap:6px;align-items:stretch;margin-left:auto}
button,select,input{font:inherit;color:var(--fg);background:var(--card);border:1px solid var(--line);border-radius:8px;padding:5px 10px}
button{cursor:pointer;font-weight:600}button:hover{border-color:var(--acc)}button.amber{color:var(--acc);border-color:var(--acc)}
#pname{min-width:200px;display:flex;align-items:center;padding:5px 12px;border:1px solid var(--line);border-radius:8px;color:var(--acc);font-weight:700;font-family:ui-monospace,Menlo,Consolas,monospace;font-size:15px}
main{padding:12px;max-width:1500px;margin:0 auto}.row{display:flex;flex-wrap:wrap;gap:10px;margin-bottom:10px}
.sec{border:1px solid var(--line);border-radius:10px;background:var(--card);padding:16px 10px 8px;position:relative;display:flex;gap:2px}
.sec>.t{position:absolute;top:-8px;left:10px;background:var(--bg);padding:0 6px;font-size:11px;letter-spacing:.08em;color:var(--mut);font-weight:600}
.ctl{width:68px;text-align:center;user-select:none;touch-action:none}.ctl .l{font-size:11px;color:var(--fg);margin-top:2px}.ctl .v{font-size:12px;color:var(--mut);min-height:17px;font-variant-numeric:tabular-nums}
.ctl.act .v{color:var(--acc)}svg.k{width:56px;height:56px;cursor:ns-resize;display:block;margin:0 auto}
svg.k .body{fill:var(--knob);stroke:var(--line)}svg.k .trk{fill:none;stroke:var(--line);stroke-width:2.5;stroke-linecap:round}svg.k .arc{fill:none;stroke:var(--acc);stroke-width:2.5;stroke-linecap:round}svg.k .ptr{stroke:var(--fg);stroke-width:2.6;stroke-linecap:round}
.seg{display:flex;flex-direction:column;gap:3px;align-items:stretch;padding:2px 3px}.seg button{padding:3px 4px;font-size:12px;border-radius:6px}.seg button.on{background:var(--acc);border-color:var(--acc);color:#111}
.sw{width:42px;height:24px;border-radius:999px;border:1px solid var(--line);background:var(--knob);margin:14px auto 12px;position:relative;cursor:pointer}.sw i{position:absolute;top:2px;left:2px;width:18px;height:18px;border-radius:50%;background:var(--mut);transition:.12s}.sw.on{border-color:var(--acc)}.sw.on i{left:20px;background:var(--acc)}
.seqbtn{width:84px;text-align:center;padding-top:2px}.big{width:47px;height:74px;border:0;border-radius:0;background:none;cursor:pointer;display:block;margin:0 auto 4px;padding:0}.big svg{display:block;pointer-events:none}.big:focus-visible{outline:2px solid var(--acc);outline-offset:3px}
.steps{display:grid;grid-template-columns:repeat(16,minmax(44px,1fr));gap:4px;width:100%;margin-bottom:8px}.stp{text-align:center}.stp .n{font-size:11px;color:var(--mut)}.stp .led{width:16px;height:16px;border-radius:50%;margin:2px auto 3px;background:#3a0b08;border:1px solid #701410}.stp.on .led{background:var(--led);box-shadow:0 0 8px var(--led)}.stp.off .led{width:8px;height:8px;margin:6px auto 7px;background:#202024;border-color:#46464b}
.stp select{width:100%;padding:3px 0;margin-bottom:3px;font-size:12px;text-align:center}.stp .nm{font:700 15px ui-monospace,Menlo,Consolas,monospace;margin-top:2px}.stp.on .nm{color:var(--acc)}.stp.off .nm,.stp.rest .nm{color:var(--mut)}
.seqwrap{width:100%}.ctrls{display:flex;flex-wrap:wrap;gap:6px 14px;align-items:flex-start}
dialog{border:1px solid var(--line);border-radius:12px;background:var(--card);color:var(--fg);padding:16px 18px;min-width:290px}dialog::backdrop{background:#0008}dialog h3{margin:0 0 10px;font-size:15px}dialog .r{display:flex;gap:8px;margin:8px 0;align-items:center}dialog label{width:56px;color:var(--mut);font-size:12px}
#toast{position:fixed;bottom:14px;left:50%;transform:translateX(-50%);background:var(--card);border:1px solid var(--acc);border-radius:10px;padding:8px 14px;display:none;z-index:9}
footer{color:var(--mut);font-size:12px;text-align:center;padding:14px}
.model{border:1px solid var(--acc);color:var(--acc);border-radius:6px;padding:1px 8px;font-size:12px;font-weight:700;letter-spacing:.08em}
/* PROPHET-5 (SETTINGS -> SYNTH MODEL): pannello nero, scritte bianche, manopole nere con la scala, tasti quadrati con il LED rosso, fianchi di legno */
body.p5{--bg:#0b0b0c;--card:#0b0b0c;--line:#3a3a3e;--fg:#ececea;--mut:#8a8a8a;--acc:#ff3a28;--knob:#101010;color-scheme:dark}
body.p5 .brand{color:#ececea}body.p5 #pname{color:#ff3a28}
body.p5 main{max-width:1560px;padding:14px 40px;background:linear-gradient(90deg,#6a381c 0,#8e522c 9px,#6a381c 16px,#7c4424 24px,transparent 26px,transparent calc(100% - 26px),#7c4424 calc(100% - 24px),#6a381c calc(100% - 16px),#8e522c calc(100% - 9px),#6a381c 100%)}
.p5row{display:flex;flex-wrap:nowrap;gap:8px;margin-bottom:12px}@media(max-width:1180px){.p5row{flex-wrap:wrap}}
.p5 .ctl{width:58px}
.p5 .sec.ps{border:1.5px solid #ececea;border-radius:12px;background:transparent;padding:18px 8px 8px;justify-content:space-around;align-items:flex-end;min-width:0}
.p5 .sec.ps>.t{left:50%;transform:translateX(-50%);color:#ececea;background:var(--bg);white-space:nowrap;letter-spacing:.12em}
.p5 .ctl .l,.p5b .l,.p5b .ab{font-size:10px;letter-spacing:.06em;color:#ececea;line-height:1.15;white-space:pre-line}
.p5 svg.k .body{fill:#101010;stroke:#5a5a5c;stroke-width:1.5}.p5 svg.k .ptr{stroke:#ececea}.p5 svg.k .arc{stroke:#ececea;opacity:.35}.p5 svg.k .tick{stroke:#ececea;stroke-width:1.2}
.p5b{width:52px;text-align:center;user-select:none}.p5b .ab{min-height:24px;display:flex;align-items:flex-end;justify-content:center}.p5b .gl{height:24px;display:flex;align-items:flex-end;justify-content:center}
.p5b button.sq{width:30px;height:32px;border-radius:3px;background:#262628;border:1.5px solid #b8b8b8;position:relative;padding:0;margin:3px auto 4px;display:block}
.p5b button.sq:hover{border-color:#fff}.p5b button.sq i{position:absolute;top:5px;width:8px;height:8px;margin-left:-4px;border-radius:50%;background:#4a100c;left:50%}
.p5b button.sq i.a{left:30%}.p5b button.sq i.b{left:70%}.p5b button.sq i.on{background:#ff2a1a;box-shadow:0 0 8px #ff2a1a}
.p5b .v{font-size:11px;color:var(--mut);min-height:15px}
.grp{display:flex;flex-direction:column;align-items:stretch}.grp>.gt{font-size:10px;letter-spacing:.12em;color:#8a8a8a;display:flex;align-items:center;gap:6px;margin:0 4px 2px}.grp>.gt:before,.grp>.gt:after{content:"";flex:1;border-top:1px solid #8a8a8a}.grp>.gi{display:flex;justify-content:space-around}
.prog{display:flex;gap:10px;align-items:center;justify-content:center;flex-wrap:wrap;padding:4px}.prog .disp{font:700 26px ui-monospace,Menlo,Consolas,monospace;color:#ff2a1a;background:#1a0302;border:1px solid #3a0a06;border-radius:4px;padding:2px 10px;text-shadow:0 0 8px #ff2a1a;min-width:64px;text-align:center}
.prog .pn{font:600 12px ui-monospace,Menlo,Consolas,monospace;color:#ececea;max-width:150px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
</style></head><body>
<header><div class="brand" id="brand">DG-SYNTH</div><span id="model" class="model" title="modello di synth scelto sulla scheda (SETTINGS -> SYNTH MODEL)"></span><div class="chips"><span id="chips" class="chips"></span><button id="breset" class="rst" title="cancella la rete WiFi salvata">RESET WIFI</button></div><a id="bfiles" class="fmbtn" href="/files" title="file MIDI ed esportati sulla microSD">MIDI / FILE</a>
<div class="pbar"><button id="bprev" title="preset precedente">&lt;</button><div id="pname">--</div><button id="bnext" title="preset successivo">&gt;</button><button id="bload" title="vai allo slot">GO</button><button id="bsave" class="amber">SAVE</button></div></header>
<main><div id="rows"></div></main>
<dialog id="dsave"><h3>Salva il suono</h3><div class="r"><label>Slot</label><input id="sslot" type="number" min="1" max="99" style="width:80px"></div><div class="r"><label>Nome</label><input id="sname" maxlength="16" style="width:190px"></div><div class="r" style="justify-content:flex-end"><button id="scancel">Annulla</button><button id="sok" class="amber">Salva</button></div></dialog>
<dialog id="dgo"><h3>Vai allo slot</h3><div class="r"><label>Slot</label><input id="gslot" type="number" min="1" max="99" style="width:80px"></div><div class="r" style="justify-content:flex-end"><button id="gcancel">Annulla</button><button id="gok" class="amber">Carica</button></div></dialog>
<div id="toast"></div><footer id="foot">DG-SYNTH · stato in tempo reale</footer>
<script>
const P = [{"n":"osc1 range","mn":0,"mx":3,"c":"S","st":4,"d":0.666667,"dt":0},{"n":"osc1 wave","mn":0,"mx":2,"c":"S","st":3,"d":0.5,"dt":0},{"n":"osc2 range","mn":0,"mx":3,"c":"S","st":4,"d":0.666667,"dt":0},{"n":"osc2 wave","mn":0,"mx":2,"c":"S","st":3,"d":0.5,"dt":0},{"n":"osc2 tune","mn":-12.0,"mx":12.0,"c":"L","st":0,"d":0.5,"dt":1},{"n":"master tune","mn":-100.0,"mx":100.0,"c":"L","st":0,"d":0.5,"dt":1},{"n":"pulse width","mn":0,"mx":1,"c":"L","st":0,"d":0.5,"dt":0},{"n":"pwm depth","mn":0,"mx":1,"c":"Q","st":0,"d":0.0,"dt":0},{"n":"sub osc","mn":0,"mx":3,"c":"S","st":4,"d":0.0,"dt":0},{"n":"glide","mn":0.002,"mx":2.0,"c":"E","st":0,"d":0.0,"dt":0},{"n":"lfo > pitch","mn":0,"mx":12.0,"c":"Q","st":0,"d":0.0,"dt":0},{"n":"cross-mod","mn":0,"mx":1,"c":"Q","st":0,"d":0.0,"dt":0},{"n":"lfo wave","mn":0,"mx":3,"c":"S","st":4,"d":0.0,"dt":0},{"n":"lfo rate","mn":0.05,"mx":30.0,"c":"E","st":0,"d":0.72,"dt":0},{"n":"cutoff","mn":20.0,"mx":18000.0,"c":"E","st":0,"d":0.677,"dt":0},{"n":"resonance","mn":0,"mx":1,"c":"L","st":0,"d":0.2,"dt":0},{"n":"filter mode","mn":0,"mx":2,"c":"S","st":3,"d":0.5,"dt":0},{"n":"filter env","mn":-5.0,"mx":5.0,"c":"L","st":0,"d":0.5,"dt":1},{"n":"filter lfo","mn":0,"mx":3.0,"c":"L","st":0,"d":0.0,"dt":0},{"n":"attack","mn":0.001,"mx":5.0,"c":"E","st":0,"d":0.189,"dt":0},{"n":"decay","mn":0.001,"mx":5.0,"c":"E","st":0,"d":0.67,"dt":0},{"n":"sustain","mn":0,"mx":1,"c":"L","st":0,"d":0.7,"dt":0},{"n":"release","mn":0.001,"mx":8.0,"c":"E","st":0,"d":0.59,"dt":0},{"n":"env mode (unused)","mn":0,"mx":1,"c":"S","st":2,"d":0.0,"dt":0},{"n":"amp mode (unused)","mn":0,"mx":1,"c":"S","st":2,"d":0.0,"dt":0},{"n":"gate on (unused)","mn":0,"mx":1,"c":"S","st":2,"d":0.0,"dt":0},{"n":"mix osc1","mn":0,"mx":1,"c":"Q","st":0,"d":0.9,"dt":0},{"n":"mix osc2","mn":0,"mx":1,"c":"Q","st":0,"d":0.0,"dt":0},{"n":"mix sub","mn":0,"mx":1,"c":"Q","st":0,"d":0.0,"dt":0},{"n":"mix noise","mn":0,"mx":1,"c":"Q","st":0,"d":0.0,"dt":0},{"n":"out level","mn":0,"mx":1,"c":"Q","st":0,"d":0.84,"dt":0},{"n":"speaker level","mn":0,"mx":1,"c":"Q","st":0,"d":0.55,"dt":0},{"n":"voices","mn":0,"mx":2,"c":"S","st":3,"d":0.0,"dt":0},{"n":"reverb on","mn":0,"mx":1,"c":"S","st":2,"d":0.0,"dt":0},{"n":"reverb size","mn":0,"mx":1,"c":"L","st":0,"d":0.6,"dt":0},{"n":"reverb damp","mn":0,"mx":1,"c":"L","st":0,"d":0.5,"dt":0},{"n":"reverb mix","mn":0,"mx":1,"c":"L","st":0,"d":0.3,"dt":0},{"n":"echo on","mn":0,"mx":1,"c":"S","st":2,"d":0.0,"dt":0},{"n":"echo time","mn":0.03,"mx":0.8,"c":"E","st":0,"d":0.7,"dt":0},{"n":"echo feedback","mn":0,"mx":0.92,"c":"L","st":0,"d":0.45,"dt":0},{"n":"echo tone","mn":800.0,"mx":12000.0,"c":"E","st":0,"d":0.65,"dt":0},{"n":"echo mix","mn":0,"mx":1,"c":"L","st":0,"d":0.3,"dt":0},{"n":"echo ping-pong","mn":0,"mx":1,"c":"S","st":2,"d":0.0,"dt":0},{"n":"flanger on","mn":0,"mx":1,"c":"S","st":2,"d":0.0,"dt":0},{"n":"flanger rate","mn":0.05,"mx":5.0,"c":"E","st":0,"d":0.45,"dt":0},{"n":"flanger depth","mn":0,"mx":1,"c":"L","st":0,"d":0.6,"dt":0},{"n":"flanger feedback","mn":-0.9,"mx":0.9,"c":"L","st":0,"d":0.78,"dt":0},{"n":"flanger mix","mn":0,"mx":1,"c":"L","st":0,"d":0.5,"dt":0},{"n":"chorus on","mn":0,"mx":1,"c":"S","st":2,"d":0.0,"dt":0},{"n":"chorus rate","mn":0.1,"mx":4.0,"c":"E","st":0,"d":0.4,"dt":0},{"n":"chorus depth","mn":0,"mx":1,"c":"L","st":0,"d":0.5,"dt":0},{"n":"chorus mix","mn":0,"mx":1,"c":"L","st":0,"d":0.5,"dt":0},{"n":"amp attack","mn":0.001,"mx":5.0,"c":"E","st":0,"d":0.189,"dt":0},{"n":"amp decay","mn":0.001,"mx":5.0,"c":"E","st":0,"d":0.67,"dt":0},{"n":"amp sustain","mn":0,"mx":1,"c":"L","st":0,"d":0.7,"dt":0},{"n":"amp release","mn":0.001,"mx":8.0,"c":"E","st":0,"d":0.59,"dt":0},{"n":"amp env","mn":0,"mx":1,"c":"L","st":0,"d":1.0,"dt":0},{"n":"amp lfo","mn":0,"mx":1,"c":"Q","st":0,"d":0.0,"dt":0},{"n":"kbd tracking","mn":0,"mx":1,"c":"L","st":0,"d":0.0,"dt":0},{"n":"seq tempo","mn":30.0,"mx":300.0,"c":"E","st":0,"d":0.669,"dt":0},{"n":"seq length","mn":0,"mx":1,"c":"S","st":16,"d":1.0,"dt":0},{"n":"seq transpose","mn":0,"mx":1,"c":"S","st":2,"d":1.0,"dt":0},{"n":"seq oct 1","mn":0,"mx":1,"c":"S","st":6,"d":0.4,"dt":0},{"n":"seq oct 2","mn":0,"mx":1,"c":"S","st":6,"d":0.6,"dt":0},{"n":"seq oct 3","mn":0,"mx":1,"c":"S","st":6,"d":0.4,"dt":0},{"n":"seq oct 4","mn":0,"mx":1,"c":"S","st":6,"d":0.4,"dt":0},{"n":"seq oct 5","mn":0,"mx":1,"c":"S","st":6,"d":0.6,"dt":0},{"n":"seq oct 6","mn":0,"mx":1,"c":"S","st":6,"d":0.4,"dt":0},{"n":"seq oct 7","mn":0,"mx":1,"c":"S","st":6,"d":0.4,"dt":0},{"n":"seq oct 8","mn":0,"mx":1,"c":"S","st":6,"d":0.4,"dt":0},{"n":"seq oct 9","mn":0,"mx":1,"c":"S","st":6,"d":0.6,"dt":0},{"n":"seq oct 10","mn":0,"mx":1,"c":"S","st":6,"d":0.4,"dt":0},{"n":"seq oct 11","mn":0,"mx":1,"c":"S","st":6,"d":0.4,"dt":0},{"n":"seq oct 12","mn":0,"mx":1,"c":"S","st":6,"d":0.4,"dt":0},{"n":"seq oct 13","mn":0,"mx":1,"c":"S","st":6,"d":0.4,"dt":0},{"n":"seq oct 14","mn":0,"mx":1,"c":"S","st":6,"d":0.4,"dt":0},{"n":"seq oct 15","mn":0,"mx":1,"c":"S","st":6,"d":0.4,"dt":0},{"n":"seq oct 16","mn":0,"mx":1,"c":"S","st":6,"d":0.6,"dt":0},{"n":"seq note 1","mn":0,"mx":1,"c":"S","st":12,"d":0.0,"dt":0},{"n":"seq note 2","mn":0,"mx":1,"c":"S","st":12,"d":0.0,"dt":0},{"n":"seq note 3","mn":0,"mx":1,"c":"S","st":12,"d":0.0,"dt":0},{"n":"seq note 4","mn":0,"mx":1,"c":"S","st":12,"d":0.0,"dt":0},{"n":"seq note 5","mn":0,"mx":1,"c":"S","st":12,"d":0.0,"dt":0},{"n":"seq note 6","mn":0,"mx":1,"c":"S","st":12,"d":0.0,"dt":0},{"n":"seq note 7","mn":0,"mx":1,"c":"S","st":12,"d":0.9091,"dt":0},{"n":"seq note 8","mn":0,"mx":1,"c":"S","st":12,"d":0.0,"dt":0},{"n":"seq note 9","mn":0,"mx":1,"c":"S","st":12,"d":0.0,"dt":0},{"n":"seq note 10","mn":0,"mx":1,"c":"S","st":12,"d":0.9091,"dt":0},{"n":"seq note 11","mn":0,"mx":1,"c":"S","st":12,"d":0.6364,"dt":0},{"n":"seq note 12","mn":0,"mx":1,"c":"S","st":12,"d":0.9091,"dt":0},{"n":"seq note 13","mn":0,"mx":1,"c":"S","st":12,"d":0.0,"dt":0},{"n":"seq note 14","mn":0,"mx":1,"c":"S","st":12,"d":0.6364,"dt":0},{"n":"seq note 15","mn":0,"mx":1,"c":"S","st":12,"d":0.9091,"dt":0},{"n":"seq note 16","mn":0,"mx":1,"c":"S","st":12,"d":0.0,"dt":0},{"n":"osc sync","mn":0,"mx":1,"c":"S","st":2,"d":0.0,"dt":0},{"n":"poly-mod fenv","mn":0,"mx":48.0,"c":"Q","st":0,"d":0.0,"dt":0},{"n":"osc a saw","mn":0,"mx":1,"c":"S","st":2,"d":1.0,"dt":0},{"n":"osc a square","mn":0,"mx":1,"c":"S","st":2,"d":0.0,"dt":0},{"n":"osc b saw","mn":0,"mx":1,"c":"S","st":2,"d":1.0,"dt":0},{"n":"osc b triangle","mn":0,"mx":1,"c":"S","st":2,"d":0.0,"dt":0},{"n":"osc b square","mn":0,"mx":1,"c":"S","st":2,"d":0.0,"dt":0},{"n":"osc b pw","mn":0,"mx":1,"c":"L","st":0,"d":0.5,"dt":0},{"n":"osc b lo freq","mn":0,"mx":1,"c":"S","st":2,"d":0.0,"dt":0},{"n":"osc b keyboard","mn":0,"mx":1,"c":"S","st":2,"d":1.0,"dt":0},{"n":"poly-mod freq a","mn":0,"mx":1,"c":"S","st":2,"d":1.0,"dt":0},{"n":"poly-mod pw a","mn":0,"mx":1,"c":"S","st":2,"d":0.0,"dt":0},{"n":"poly-mod filter","mn":0,"mx":1,"c":"S","st":2,"d":0.0,"dt":0},{"n":"lfo saw","mn":0,"mx":1,"c":"S","st":2,"d":0.0,"dt":0},{"n":"lfo triangle","mn":0,"mx":1,"c":"S","st":2,"d":1.0,"dt":0},{"n":"lfo square","mn":0,"mx":1,"c":"S","st":2,"d":0.0,"dt":0},{"n":"lfo amount","mn":0,"mx":1,"c":"L","st":0,"d":0.0,"dt":0},{"n":"wheel source mix","mn":0,"mx":1,"c":"L","st":0,"d":0.0,"dt":0},{"n":"wheel freq a","mn":0,"mx":1,"c":"S","st":2,"d":0.0,"dt":0},{"n":"wheel freq b","mn":0,"mx":1,"c":"S","st":2,"d":0.0,"dt":0},{"n":"wheel pw a","mn":0,"mx":1,"c":"S","st":2,"d":0.0,"dt":0},{"n":"wheel pw b","mn":0,"mx":1,"c":"S","st":2,"d":0.0,"dt":0},{"n":"wheel filter","mn":0,"mx":1,"c":"S","st":2,"d":0.0,"dt":0},{"n":"release","mn":0,"mx":1,"c":"S","st":2,"d":1.0,"dt":0},{"n":"vintage","mn":0,"mx":1,"c":"L","st":0,"d":0.5,"dt":0}];
const NAMES = ["OSC1_RANGE","OSC1_WAVE","OSC2_RANGE","OSC2_WAVE","OSC2_TUNE","MASTER_TUNE","PW","PWM_DEPTH","SUB","GLIDE","LFO_PITCH","CROSSMOD","LFO_WAVE","LFO_RATE","CUTOFF","RES","FILT_MODE","FILT_ENV","FILT_LFO","ATTACK","DECAY","SUSTAIN","RELEASE","ENV_MODE","AMP_MODE","GATE_ON","MIX_OSC1","MIX_OSC2","MIX_SUB","MIX_NOISE","VOLUME","SPK_VOLUME","POLY","REV_ON","REV_SIZE","REV_DAMP","REV_MIX","ECHO_ON","ECHO_TIME","ECHO_FB","ECHO_TONE","ECHO_MIX","ECHO_PING","FLG_ON","FLG_RATE","FLG_DEPTH","FLG_FB","FLG_MIX","CHO_ON","CHO_RATE","CHO_DEPTH","CHO_MIX","AENV_ATTACK","AENV_DECAY","AENV_SUSTAIN","AENV_RELEASE","AMP_ENV","AMP_LFO","KBD_TRK","SEQ_TEMPO","SEQ_LEN","SEQ_TRANSPOSE","SEQ_OCT0","SEQ_OCT1","SEQ_OCT2","SEQ_OCT3","SEQ_OCT4","SEQ_OCT5","SEQ_OCT6","SEQ_OCT7","SEQ_OCT8","SEQ_OCT9","SEQ_OCT10","SEQ_OCT11","SEQ_OCT12","SEQ_OCT13","SEQ_OCT14","SEQ_OCT15","SEQ_NOTE0","SEQ_NOTE1","SEQ_NOTE2","SEQ_NOTE3","SEQ_NOTE4","SEQ_NOTE5","SEQ_NOTE6","SEQ_NOTE7","SEQ_NOTE8","SEQ_NOTE9","SEQ_NOTE10","SEQ_NOTE11","SEQ_NOTE12","SEQ_NOTE13","SEQ_NOTE14","SEQ_NOTE15","SYNC","PM_FENV","A_SAW","A_SQR","B_SAW","B_TRI","B_SQR","PW_B","B_LOFREQ","B_KBD","PM_FREQA","PM_PWA","PM_FILT","LFO_SAW","LFO_TRI","LFO_SQR","LFO_AMT","WM_MIX","WM_FREQA","WM_FREQB","WM_PWA","WM_PWB","WM_FILT","REL_ON","VINTAGE"]; const ID = {}; NAMES.forEach(function (n, i) { ID[n] = i; });
const LAYOUT = {"rows":[[{"t":"OSC 1","items":[["OSC1_RANGE","RANGE"],["OSC1_WAVE","WAVE"]]},{"t":"OSC 2","items":[["OSC2_RANGE","RANGE"],["OSC2_WAVE","WAVE"],["OSC2_TUNE","TUNE"]]},{"t":"SUB / PWM","items":[["SUB","SUB"],["PW","WIDTH"],["PWM_DEPTH","PWM"]]},{"t":"PITCH","items":[["GLIDE","GLIDE"],["MASTER_TUNE","TUNE"],["LFO_PITCH","MOD"],["CROSSMOD","XMOD"],["POLY","VOICES"]]}],[{"t":"SEQUENCER","items":[]},{"t":"LFO","items":[["LFO_WAVE","WAVE"],["LFO_RATE","RATE"]]},{"t":"FILTER","items":[["CUTOFF","CUTOFF"],["RES","RESO"]]},{"t":"FILTER MOD","items":[["FILT_ENV","ENV"],["FILT_LFO","LFO"],["KBD_TRK","KBD TRK"]]},{"t":"FILTER ENVELOPE","items":[["ATTACK","ATK"],["DECAY","DEC"],["SUSTAIN","SUS"],["RELEASE","REL"]]}],[{"t":"MIXER","items":[["MIX_OSC1","OSC1"],["MIX_OSC2","OSC2"],["MIX_SUB","SUB"],["MIX_NOISE","NOISE"]]},{"t":"VOLUME","items":[["VOLUME","OUT"],["SPK_VOLUME","SPK"]]},{"t":"AMP MOD","items":[["AMP_ENV","ENV"],["AMP_LFO","LFO"]]},{"t":"AMP ENVELOPE","items":[["AENV_ATTACK","ATK"],["AENV_DECAY","DEC"],["AENV_SUSTAIN","SUS"],["AENV_RELEASE","REL"]]}]],"fx":[{"t":"REVERB","items":[["REV_ON","POWER"],["REV_SIZE","SIZE"],["REV_DAMP","DAMP"],["REV_MIX","MIX"]]},{"t":"ECHO","items":[["ECHO_ON","POWER"],["ECHO_TIME","TIME"],["ECHO_FB","FEEDBACK"],["ECHO_TONE","TONE"],["ECHO_MIX","DRY/ECHO"],["ECHO_PING","MODE"]]},{"t":"FLANGER","items":[["FLG_ON","POWER"],["FLG_RATE","RATE"],["FLG_DEPTH","DEPTH"],["FLG_FB","FEEDBACK"],["FLG_MIX","MIX"]]},{"t":"CHORUS","items":[["CHO_ON","POWER"],["CHO_RATE","RATE"],["CHO_DEPTH","DEPTH"],["CHO_MIX","MIX"]]}],"p5":[[{"t":"POLY-MOD","w":168,"items":[{"n":"PM_FENV","l":"FILT|ENV","k":"k","g":0,"m":0,"a":0},{"n":"CROSSMOD","l":"OSC B","k":"k","g":0,"m":0,"a":0},{"n":"PM_FREQA","l":"FREQ A","k":"b","g":0,"m":0,"a":1},{"n":"PM_PWA","l":"PW A","k":"b","g":0,"m":0,"a":1},{"n":"PM_FILT","l":"FILTER","k":"b","g":0,"m":0,"a":1}],"grp":[0,1,"SOURCE AMOUNT"]},{"t":"OSCILLATOR A","w":152,"items":[{"n":"OSC1_RANGE","l":"FREQUENCY","k":"k","g":0,"m":0,"a":0},{"n":"A_SAW","l":"SAW","k":"b","g":"saw","m":0,"a":0},{"n":"A_SQR","l":"SQUARE","k":"b","g":"sqr","m":0,"a":0},{"n":"PW","l":"PULSE|WIDTH","k":"k","g":0,"m":0,"a":0},{"n":"SYNC","l":"SYNC","k":"b","g":0,"m":0,"a":0}],"grp":[1,2,"SHAPE"]},{"t":"MIXER","w":112,"items":[{"n":"MIX_OSC1","l":"OSC A","k":"k","g":0,"m":0,"a":0},{"n":"MIX_OSC2","l":"OSC B","k":"k","g":0,"m":0,"a":0},{"n":"MIX_NOISE","l":"NOISE","k":"k","g":0,"m":0,"a":0}]},{"t":"FILTER","w":180,"items":[{"n":"CUTOFF","l":"CUTOFF","k":"k","g":0,"m":0,"a":0},{"n":"RES","l":"RESONANCE","k":"k","g":0,"m":0,"a":0},{"n":"FILT_ENV","l":"ENVELOPE|AMOUNT","k":"k","g":0,"m":0,"a":0},{"n":"KBD_TRK","l":"KEYBOARD","k":"b","g":0,"m":"kbd","a":0}]},{"t":"MASTER TUNE","w":86,"items":[{"n":"MASTER_TUNE","l":"MASTER|TUNE","k":"k","g":0,"m":0,"a":0}]},{"t":"SEQUENCER","w":72,"items":[],"seq":1}],[{"t":"LFO","w":168,"items":[{"n":"LFO_AMT","l":"INITIAL|AMOUNT","k":"k","g":0,"m":0,"a":0},{"n":"LFO_RATE","l":"FREQUENCY","k":"k","g":0,"m":0,"a":0},{"n":"LFO_SAW","l":"SAW","k":"b","g":"saw","m":0,"a":0},{"n":"LFO_TRI","l":"TRIANGLE","k":"b","g":"tri","m":0,"a":0},{"n":"LFO_SQR","l":"SQUARE","k":"b","g":"sqr","m":0,"a":0}],"grp":[2,4,"SHAPE"]},{"t":"OSCILLATOR B","w":268,"items":[{"n":"OSC2_RANGE","l":"FREQUENCY","k":"k","g":0,"m":0,"a":0},{"n":"OSC2_TUNE","l":"FINE","k":"k","g":0,"m":0,"a":0},{"n":"B_SAW","l":"SAW","k":"b","g":"saw","m":0,"a":0},{"n":"B_TRI","l":"TRIANGLE","k":"b","g":"tri","m":0,"a":0},{"n":"B_SQR","l":"SQUARE","k":"b","g":"sqr","m":0,"a":0},{"n":"PW_B","l":"PULSE|WIDTH","k":"k","g":0,"m":0,"a":0},{"n":"B_LOFREQ","l":"LO|FREQ","k":"b","g":0,"m":0,"a":0},{"n":"B_KBD","l":"KEY|BOARD","k":"b","g":0,"m":0,"a":0}],"grp":[2,4,"SHAPE"]},{"t":"FILTER","w":180,"items":[{"n":"ATTACK","l":"ATTACK","k":"k","g":0,"m":0,"a":0},{"n":"DECAY","l":"DECAY","k":"k","g":0,"m":0,"a":0},{"n":"SUSTAIN","l":"SUSTAIN","k":"k","g":0,"m":0,"a":0},{"n":"RELEASE","l":"RELEASE","k":"k","g":0,"m":0,"a":0}]},{"t":"AMPLIFIER","w":152,"items":[{"n":"AENV_ATTACK","l":"ATTACK","k":"k","g":0,"m":0,"a":0},{"n":"AENV_DECAY","l":"DECAY","k":"k","g":0,"m":0,"a":0},{"n":"AENV_SUSTAIN","l":"SUSTAIN","k":"k","g":0,"m":0,"a":0},{"n":"AENV_RELEASE","l":"RELEASE","k":"k","g":0,"m":0,"a":0}]}],[{"t":"WHEEL-MOD","w":168,"items":[{"n":"WM_MIX","l":"SOURCE|MIX","k":"k","g":0,"m":0,"a":0},{"n":"WM_FREQA","l":"FREQ|A","k":"b","g":0,"m":0,"a":1},{"n":"WM_FREQB","l":"FREQ|B","k":"b","g":0,"m":0,"a":1},{"n":"WM_PWA","l":"PW|A","k":"b","g":0,"m":0,"a":1},{"n":"WM_PWB","l":"PW|B","k":"b","g":0,"m":0,"a":1},{"n":"WM_FILT","l":"FILTER","k":"b","g":0,"m":0,"a":1}],"grp":[1,5,"DESTINATION"]},{"t":"GLIDE","w":72,"items":[{"n":"GLIDE","l":"GLIDE|RATE","k":"k","g":0,"m":0,"a":0},{"n":"POLY","l":"UNISON","k":"b","g":0,"m":"unison","a":0}]},{"t":"PROGRAMMER","w":424,"items":[],"prog":1},{"t":"VOLUME","w":106,"items":[{"n":"REL_ON","l":"RELEASE","k":"b","g":0,"m":0,"a":0},{"n":"VOLUME","l":"OUT","k":"k","g":0,"m":0,"a":0},{"n":"SPK_VOLUME","l":"SPK","k":"k","g":0,"m":0,"a":0}]}]],"models":["DG-SYNTH","PROPHET-5"]};
// BEGIN-APPCORE
const NOTE = ["C","C#","D","D#","E","F","F#","G","G#","A","A#","B"];
const OPTS = { RANGE:["32'","16'","8'","4'"], WAVE:["TRI","SAW","PWM"], SUB:["OFF","-1","-2","-2P"], LFOW:["TRI","S/H","UP","DWN"], POLY:["MONO","UNISON","POLY"],
  ONOFF:["OFF","ON"], PING:["NORMAL","PING-PONG"], OCT:["OFF","2","3","4","5","6"], NOTE:NOTE, LEN:["1","2","3","4","5","6","7","8","9","10","11","12","13","14","15","16"] };
function optsFor(name){
  if (/^OSC[12]_RANGE$/.test(name)) return OPTS.RANGE; if (/^OSC[12]_WAVE$/.test(name)) return OPTS.WAVE; if (name==="SUB") return OPTS.SUB; if (name==="LFO_WAVE") return OPTS.LFOW;
  if (name==="POLY") return OPTS.POLY; if (/_ON$/.test(name)||name==="SEQ_TRANSPOSE") return OPTS.ONOFF; if (name==="ECHO_PING") return OPTS.PING; if (name==="SEQ_LEN") return OPTS.LEN;
  if (/^SEQ_OCT\d+$/.test(name)) return OPTS.OCT; if (/^SEQ_NOTE\d+$/.test(name)) return OPTS.NOTE;
  const d = P[ID[name]]; if (d && d.c === "S" && d.st === 2) return OPTS.ONOFF;   // i tasti del PROPHET-5 (come optionsFor sulla scheda)
  return null;
}
const f32 = Math.fround;
function clamp01(n){ return n < 0 ? 0 : (n > 1 ? 1 : n); }
// stessa mappatura del firmware (pv_params.h: mapParam), in float a 32 bit
function mapParam(id, n){
  const d = P[id], mn = f32(d.mn), mx = f32(d.mx); n = clamp01(n);
  if (d.c === "S") return Math.floor(f32(f32(n * (d.st - 1)) + 0.5));
  if (d.c === "E") return f32(mn * f32(Math.pow(f32(mx / mn), n)));
  if (d.c === "Q") return f32(mn + f32(f32(mx - mn) * f32(n * n)));
  if (d.dt) { const w = f32(0.03), c = f32(n - 0.5); if (Math.abs(c) < w) n = 0.5; else n = f32(0.5 + f32(f32(c > 0 ? c - w : c + w) * 0.5) / f32(0.5 - w)); }
  return f32(mn + f32(f32(mx - mn) * n));
}
// printf("%.Nf") come in C: arrotonda i casi esatti a meta' verso il pari
function pf(x, dg){ const m = Math.pow(10, dg), y = x * m; let s; if (Math.abs(y - Math.trunc(y)) === 0.5 && Math.abs(y) < 1e15) { const t = Math.trunc(y), e = (t % 2 === 0) ? t : t + Math.sign(y); s = (e / m).toFixed(dg); } else s = x.toFixed(dg); return s; }
function pfs(x, dg){ return (x >= 0 ? "+" : "") + pf(x, dg); }
// testo del valore, come lo scrive il firmware (physText e nomi delle posizioni)
function valueText(id, n){
  const d = P[id], name = NAMES[id], o = optsFor(name), v = mapParam(id, n);
  if (o) return o[Math.min(o.length - 1, v)];
  const sec = (x) => x < 1 ? pf(f32(x * 1000), 0) + " ms" : pf(x, 2) + " s";
  switch (name) {
    case "CUTOFF": return v >= 1000 ? pf(f32(v / 1000), 2) + " kHz" : pf(v, 0) + " Hz";
    case "LFO_RATE": return pf(v, 2) + " Hz"; case "SEQ_TEMPO": return pf(v, 0) + " BPM";
    case "ATTACK": case "DECAY": case "RELEASE": case "AENV_ATTACK": case "AENV_DECAY": case "AENV_RELEASE": return sec(v);
    case "GLIDE": return n < f32(0.01) ? "OFF" : sec(v);
    case "OSC2_TUNE": return pfs(v, 2) + " st"; case "MASTER_TUNE": return pfs(v, 0) + " ct"; case "LFO_PITCH": return pf(v, 1) + " st"; case "CROSSMOD": return pf(f32(v * 12), 1) + " st";
    case "FILT_ENV": return pfs(v, 1) + " oct"; case "FILT_LFO": return pf(v, 1) + " oct"; case "PW": return pf(f32(f32(f32(0.05) + f32(f32(0.9) * v)) * 100), 0) + " %";
    case "RES": case "SUSTAIN": case "AENV_SUSTAIN": case "PWM_DEPTH": case "AMP_ENV": case "AMP_LFO": case "KBD_TRK": case "MIX_OSC1": case "MIX_OSC2": case "MIX_SUB": case "MIX_NOISE": case "VOLUME": case "SPK_VOLUME":
    case "REV_SIZE": case "REV_DAMP": case "REV_MIX": case "FLG_DEPTH": case "FLG_MIX": case "CHO_DEPTH": case "CHO_MIX": case "ECHO_FB": return pf(f32(v * 100), 0) + " %";
    case "ECHO_MIX": return v < f32(0.005) ? "DRY ONLY" : (v > f32(0.995) ? "ECHO ONLY" : pf(f32(v * 100), 0) + "% ECHO");
    case "ECHO_TIME": return pf(f32(v * 1000), 0) + " ms"; case "ECHO_TONE": return v >= 1000 ? pf(f32(v / 1000), 1) + " kHz" : pf(v, 0) + " Hz";
    case "FLG_RATE": case "CHO_RATE": return pf(v, 2) + " Hz"; case "FLG_FB": return pfs(f32(v * 100), 0) + " %";
    case "PW_B": return pf(f32(f32(f32(0.05) + f32(f32(0.9) * v)) * 100), 0) + " %"; case "PM_FENV": return pf(v, 1) + " st";
    case "LFO_AMT": case "VINTAGE": return pf(f32(v * 100), 0) + " %";
    case "WM_MIX": return v < f32(0.02) ? "LFO" : (v > f32(0.98) ? "NOISE" : pf(f32(v * 100), 0) + "% NOISE");
  }
  return pf(f32(n * 6), 1);
}
function noteName(octPos, noteIdx){ return octPos === 0 ? "OFF" : NOTE[noteIdx] + (Math.floor((36 + 12 * (octPos - 1) + noteIdx) / 12) - 1); }
// END-APPCORE
const $ = (s, r) => (r || document).querySelector(s);
const S = { v: new Array(P.length).fill(0), run: 0, step: -1, slot: 1, name: "", dirty: 0, ok: false };
const holdUntil = {}; let token = "", sending = false; const dirtyQ = {};
try { token = sessionStorage.getItem("dgs_token") || ""; } catch (e) {}
let authPrompted = false;
async function authFetch(path, options = {}) {
  const request = () => fetch(path, { ...options, headers: { ...(options.headers || {}), "X-DG-Token": token } });
  let r = await request();
  if (r.status === 401 && !authPrompted) {
    authPrompted = true;
    const k = prompt("Questo dispositivo chiede una chiave di accesso:");
    if (k) { token = k; try { sessionStorage.setItem("dgs_token", k); } catch (e) {} r = await request(); }
  }
  if (r.status === 503 && !authPrompted) { authPrompted = true; toast("Accesso web disabilitato: configura PV_WEB_TOKEN nel firmware"); }
  return r;
}
function el(tag, cls, txt){ const e = document.createElement(tag); if (cls) e.className = cls; if (txt !== undefined) e.textContent = txt; return e; }
function toast(t){ const e = $("#toast"); e.textContent = t; e.style.display = "block"; clearTimeout(toast.t); toast.t = setTimeout(() => e.style.display = "none", 2600); }
async function api(path, params){
  const q = new URLSearchParams(params || {});
  const r = await authFetch(path + "?" + q.toString(), { method: "POST", headers: { "X-DG": "1" } });
  if (!r.ok) throw new Error(String(r.status));
  return r;
}
// ---- invio dei valori: uno alla volta, solo l'ultimo di ciascun parametro ----
function setValue(id, n){ n = clamp01(n); S.v[id] = n; holdUntil[id] = Date.now() + 450; dirtyQ[id] = n; paint(id); pump(); }
async function pump(){
  if (sending) return; sending = true;
  try { for (;;) { const ids = Object.keys(dirtyQ); if (!ids.length) break; const id = ids[0], n = dirtyQ[id]; delete dirtyQ[id]; await api("/set", { p: id, v: n.toFixed(4) }); } } catch (e) { if (String(e.message) !== "401") toast("Comando non riuscito"); }
  sending = false;
}
// ---- controlli ----
const widgets = {};
function arcPath(a0, a1, r){ const p = (a) => [32 + r * Math.sin(a * Math.PI / 180), 32 - r * Math.cos(a * Math.PI / 180)]; const s = p(a0), e = p(a1); return "M" + s[0].toFixed(2) + " " + s[1].toFixed(2) + " A" + r + " " + r + " 0 " + ((a1 - a0) > 180 ? 1 : 0) + " 1 " + e[0].toFixed(2) + " " + e[1].toFixed(2); }
function tickMarks(n){ let s = ""; for (let i = 0; i < n; i++) { const a = (-135 + 270 * i / (n - 1)) * Math.PI / 180, c = Math.sin(a), q = -Math.cos(a); s += '<line class="tick" x1="' + (32 + 25 * c).toFixed(2) + '" y1="' + (32 + 25 * q).toFixed(2) + '" x2="' + (32 + 29 * c).toFixed(2) + '" y2="' + (32 + 29 * q).toFixed(2) + '"/>'; } return s; }
function mkKnob(id, label){
  const d = P[id], root = el("div", "ctl"), p5 = document.body.classList.contains("p5"), stepped = d.c === "S";
  const q = (n) => stepped ? Math.round(clamp01(n) * (d.st - 1)) / (d.st - 1) : n;              // a scatti: solo le posizioni esatte
  root.innerHTML = '<svg class="k" viewBox="0 0 64 64">' + (p5 ? tickMarks(stepped ? d.st : 11) : '<path class="trk" d="' + arcPath(-135, 135, 27) + '"/>') + '<path class="arc"/><circle class="body" cx="32" cy="32" r="21"/><line class="ptr" x1="32" y1="32" x2="32" y2="13"/></svg>';
  root.appendChild(el("div", "l", label.replace(/\|/g, "\n"))); const v = el("div", "v"); root.appendChild(v);
  const svg = $("svg", root); let drag = null;
  svg.addEventListener("pointerdown", (e) => { svg.setPointerCapture(e.pointerId); drag = { y: e.clientY, n: S.v[id] }; root.classList.add("act"); e.preventDefault(); });
  svg.addEventListener("pointermove", (e) => { if (!drag) return; const k = e.shiftKey ? 700 : 180; const n = q(drag.n + (drag.y - e.clientY) / k); if (n !== S.v[id]) setValue(id, n); });
  const end = () => { drag = null; root.classList.remove("act"); }; svg.addEventListener("pointerup", end); svg.addEventListener("pointercancel", end);
  svg.addEventListener("wheel", (e) => { e.preventDefault(); const dir = e.deltaY < 0 ? 1 : -1; setValue(id, stepped ? q(S.v[id] + dir / (d.st - 1)) : S.v[id] + dir * (e.shiftKey ? 0.002 : 0.01)); }, { passive: false });
  svg.addEventListener("dblclick", () => setValue(id, d.d));
  widgets[id] = { paint(n){ const ang = -135 + 270 * n; $(".ptr", svg).setAttribute("transform", "rotate(" + ang.toFixed(1) + " 32 32)");
    const a0 = d.dt ? 0 : -135, a1 = ang; $(".arc", svg).setAttribute("d", Math.abs(a1 - a0) < 0.5 ? "" : arcPath(Math.min(a0, a1), Math.max(a0, a1), 27)); v.textContent = valueText(id, n); } };
  return root;
}
function mkSwitch(id, label){
  const root = el("div", "ctl"), sw = el("div", "sw"); sw.appendChild(el("i")); root.appendChild(sw); root.appendChild(el("div", "l", label)); const v = el("div", "v"); root.appendChild(v);
  sw.addEventListener("click", () => setValue(id, S.v[id] > 0.5 ? 0 : 1));
  widgets[id] = { paint(n){ sw.classList.toggle("on", n > 0.5); v.textContent = valueText(id, n); } };
  return root;
}
function mkSeg(id, label){
  const o = optsFor(NAMES[id]), st = P[id].st, root = el("div", "ctl"), seg = el("div", "seg"), bs = [];
  o.forEach((t, i) => { const b = el("button", "", t); b.addEventListener("click", () => setValue(id, i / (st - 1))); seg.appendChild(b); bs.push(b); });
  root.appendChild(seg); root.appendChild(el("div", "l", label));
  widgets[id] = { paint(n){ const k = mapParam(id, n); bs.forEach((b, i) => b.classList.toggle("on", i === k)); } };
  return root;
}
function mkSelect(id, label){
  const o = optsFor(NAMES[id]), st = P[id].st, root = el("div", "ctl"), s = el("select");
  o.forEach((t, i) => { const op = el("option", "", t); op.value = i; s.appendChild(op); }); s.addEventListener("change", () => setValue(id, Number(s.value) / (st - 1)));
  root.appendChild(el("div", "v", "")); root.appendChild(s); root.appendChild(el("div", "l", label));
  widgets[id] = { paint(n){ if (document.activeElement !== s) s.value = mapParam(id, n); } };
  return root;
}
// Il tasto quadrato del PROPHET-5 con il LED rosso: acceso / spento; UNISON (voci: UNISON <-> POLY) e KEYBOARD (spento, 1/2, FULL: due LED) come sulla scheda
const GLYPH = { saw: "2,12 16,2 16,12", tri: "2,12 9,2 16,12", sqr: "2,12 2,2 9,2 9,12 16,12" };
function mkP5Btn(it){
  const id = ID[it.n], root = el("div", "p5b"), b = el("button", "sq"), two = it.m === "kbd", lab = it.l.replace(/\|/g, "\n");
  const la = el("i", two ? "a" : ""), lb = el("i", "b"); b.appendChild(la); if (two) b.appendChild(lb); b.title = it.l.replace(/\|/g, " ");
  if (it.g) { const g = el("div", "gl"); g.innerHTML = '<svg width="18" height="14" viewBox="0 0 18 14"><polyline fill="none" stroke="#ececea" stroke-width="1.6" points="' + GLYPH[it.g] + '"/></svg>'; root.appendChild(g); }
  else if (it.a) root.appendChild(el("div", "ab", lab));
  else if (two) root.appendChild(el("div", "ab", "1/2   FULL"));
  else root.appendChild(el("div", "ab", ""));
  root.appendChild(b); if (!it.a) root.appendChild(el("div", "l", lab)); const v = el("div", "v"); root.appendChild(v);
  const pos3 = (n) => n < 0.25 ? 0 : (n < 0.75 ? 1 : 2);
  b.addEventListener("click", () => {
    const n = S.v[id];
    if (it.m === "unison") setValue(id, Math.round(n * 2) === 1 ? 1 : 0.5);                    // UNISON <-> POLY
    else if (two) setValue(id, ((pos3(n) + 1) % 3) * 0.5);                                     // KEYBOARD: spento -> 1/2 -> FULL
    else setValue(id, n > 0.5 ? 0 : 1);
  });
  widgets[id] = { paint(n){
    if (it.m === "unison") { const on = Math.round(n * 2) === 1; la.classList.toggle("on", on); v.textContent = ["MONO", "UNISON", "POLY"][Math.round(n * 2)]; }
    else if (two) { const p = pos3(n); la.classList.toggle("on", p === 1); lb.classList.toggle("on", p === 2); v.textContent = ["OFF", "1/2", "FULL"][p]; }
    else { la.classList.toggle("on", n > 0.5); v.textContent = n > 0.5 ? "ON" : "OFF"; }
  } };
  return root;
}
function mkControl(name, label){
  const id = ID[name], d = P[id]; if (d.c !== "S") return mkKnob(id, label);
  if (d.st === 2) return mkSwitch(id, label); if (d.st <= 6) return mkSeg(id, label); return mkSelect(id, label);
}
function paint(id){ const w = widgets[id]; if (w) w.paint(S.v[id]); }
function paintAll(){ for (const id in widgets) paint(id); }
// ---- costruzione della pagina ----
function section(sec, extraCls){ const s = el("div", "sec" + (extraCls ? " " + extraCls : "")); s.appendChild(el("div", "t", sec.t)); sec.items.forEach(([n, l]) => s.appendChild(mkControl(n, l))); return s; }
const stepEls = [];
// Il tasto verde di START/STOP: stesse misure e stessi colori di pv_greenkey.h (47x74, come nella pagina sequencer della scheda). Mentre il sequencer gira e' "premuto": il corpo rientra di 2 px
function seqKeySvg(down, ledOn){
  const W = 47, Z = 11, H = down ? 61 : 63, B = Z + H, c = 5, e = 3, r = 7.52, cx = 23.5;
  const gy = Z + Math.floor(H * 42 / 100), ly = Z + Math.floor(H * 22 / 100) + 0.5, sy = Math.floor((gy + 2 + B) / 2), s = r * 0.31;
  const poly = (col, pts) => '<polygon fill="' + col + '" points="' + pts.map((p) => p.join(",")).join(" ") + '"/>', rect = (col, x, y, w, h) => '<rect fill="' + col + '" x="' + x + '" y="' + y + '" width="' + w + '" height="' + h + '"/>', circ = (col, x, y, q) => '<circle fill="' + col + '" cx="' + x + '" cy="' + y + '" r="' + q + '"/>';
  return '<svg width="47" height="74" viewBox="0 0 47 74" aria-hidden="true">'
    + poly("#28a846", [[c, Z], [W - c, Z], [W, Z + c], [W, B - c], [W - c, B], [c, B], [0, B - c], [0, Z + c]])                                  // il corpo, con i quattro angoli tagliati
    + rect("#7ee294", c, Z, W - 2 * c, e) + rect("#106226", c, B - e, W - 2 * c, e)                                                              // lo smusso: luce in alto e a sinistra, ombra a destra e in basso
    + poly("#52c86c", [[c, Z], [0, Z + c], [0, B - c], [c, B], [c, B - e], [e, B - c], [e, Z + c], [c, Z + e]])
    + poly("#1a8034", [[W - c, Z], [W, Z + c], [W, B - c], [W - c, B], [W - c, B - e], [W - e, B - c], [W - e, Z + c], [W - c, Z + e]])
    + rect("#126e2a", e, gy, W - 2 * e, 1) + rect("#5ccc74", e, gy + 1, W - 2 * e, 1)                                                            // la riga che divide il corpo
    + rect("#141416", 0, 0, W, Z)                                                                                                                // lo zoccolo nero
    + circ("#0c461c", cx, ly, r + 1.6) + circ(ledOn ? "#ff3412" : "#5a1208", cx, ly, r) + circ(ledOn ? "#ffb090" : "#9a3a28", cx - s, ly - s, r * (ledOn ? 0.32 : 0.2))   // il LED a cupola
    + (down ? rect("#fff", 19, sy - 4, 8, 8) : poly("#fff", [[19, sy - 5], [29, sy + 0.5], [19, sy + 6]])) + '</svg>';                            // quadrato di STOP in corso, triangolo di PLAY a riposo
}
function seqTransport(){
  const s = el("div", "sec"); s.appendChild(el("div", "t", "SEQUENCER")); const w = el("div", "seqbtn"), b = el("button", "big"); b.id = "bseq"; b.setAttribute("aria-label", "START / STOP"); b.innerHTML = seqKeySvg(false, false); b.kState = 0; w.appendChild(b); w.appendChild(el("div", "l", "START / STOP")); s.appendChild(w);
  b.addEventListener("click", async () => { try { await api("/seq", { run: S.run ? 0 : 1 }); } catch (e) {} });
  return s;
}
// Pannello del PROPHET-5: le sezioni di buildP5() (pv_ui.h), larghe come sullo schermo
function p5Section(sec){
  if (sec.seq) { const s = seqTransport(); s.classList.add("ps"); s.style.flex = sec.w + " 1 auto"; return s; }
  const s = el("div", "sec ps"); s.style.flex = sec.w + " 1 auto"; s.appendChild(el("div", "t", sec.t));
  if (sec.prog) {                                                    // PROGRAMMER: il numero del suono e i tasti per cambiarlo e salvarlo
    const w = el("div", "prog"), disp = el("div", "disp", "--"), pn = el("div", "pn", ""); disp.id = "p5disp"; pn.id = "p5name";
    const key = (lab, fn) => { const k = el("div", "p5b"); k.appendChild(el("div", "ab", "")); const b = el("button", "sq"); b.appendChild(el("i")); b.addEventListener("click", fn); k.appendChild(b); k.appendChild(el("div", "l", lab)); return k; };
    w.appendChild(key("PROGRAM\n-", () => $("#bprev").click())); w.appendChild(key("PROGRAM\n+", () => $("#bnext").click()));
    const dc = el("div"); dc.appendChild(disp); dc.appendChild(pn); w.appendChild(dc);
    w.appendChild(key("GO TO", () => $("#bload").click())); w.appendChild(key("RECORD", () => $("#bsave").click()));
    s.appendChild(w); return s;
  }
  const mk = (it) => it.k === "b" ? mkP5Btn(it) : mkKnob(ID[it.n], it.l);   // manopole anche per le posizioni a scatti (FREQUENCY), come sulla scheda
  const g = sec.grp; let i = 0;
  while (i < sec.items.length) {
    if (g && i === g[0]) { const gr = el("div", "grp"), gi = el("div", "gi"); gr.appendChild(el("div", "gt", g[2])); for (; i <= g[1]; i++) gi.appendChild(mk(sec.items[i])); gr.appendChild(gi); s.appendChild(gr); }
    else s.appendChild(mk(sec.items[i++]));
  }
  return s;
}
let builtModel = -1;
function build(model){
  const rows = $("#rows"); rows.innerHTML = ""; for (const k in widgets) delete widgets[k]; stepEls.length = 0; builtModel = model;
  const p5 = model === 1; document.body.classList.toggle("p5", p5);
  const mn = (LAYOUT.models || [])[model] || ""; $("#model").textContent = mn; $("#model").style.display = mn ? "" : "none";
  if (p5) LAYOUT.p5.forEach((row) => { const r = el("div", "p5row"); row.forEach((sec) => r.appendChild(p5Section(sec))); rows.appendChild(r); });
  else LAYOUT.rows.forEach((row, ri) => { const r = el("div", "row"); row.forEach((sec) => { if (sec.t === "SEQUENCER") r.appendChild(seqTransport()); else r.appendChild(section(sec)); }); rows.appendChild(r); });
  const fx = el("div", "row"); LAYOUT.fx.forEach((sec) => fx.appendChild(section(sec))); rows.appendChild(fx);
  // editor del sequencer
  const sq = el("div", "sec seqwrap"); sq.appendChild(el("div", "t", "SEQUENCER · 16 STEP")); const wrap = el("div", "seqwrap"), grid = el("div", "steps");
  for (let i = 0; i < 16; i++) {
    const c = el("div", "stp"), oid = ID["SEQ_OCT" + i], nid = ID["SEQ_NOTE" + i];
    const so = el("select"), sn = el("select"); OPTS.OCT.forEach((t, k) => { const op = el("option", "", t); op.value = k; so.appendChild(op); }); OPTS.NOTE.forEach((t, k) => { const op = el("option", "", t); op.value = k; sn.appendChild(op); });
    so.addEventListener("change", () => setValue(oid, Number(so.value) / 5)); sn.addEventListener("change", () => setValue(nid, Number(sn.value) / 11));
    const led = el("div", "led"), nm = el("div", "nm", "-"); c.appendChild(el("div", "n", String(i + 1))); c.appendChild(led); c.appendChild(so); c.appendChild(sn); c.appendChild(nm);
    widgets[oid] = { paint(n){ if (document.activeElement !== so) so.value = mapParam(oid, n); stepText(i); } }; widgets[nid] = { paint(n){ if (document.activeElement !== sn) sn.value = mapParam(nid, n); stepText(i); } };
    stepEls.push({ c, nm }); grid.appendChild(c);
  }
  wrap.appendChild(grid); const ctr = el("div", "ctrls"); ["SEQ_TEMPO", "SEQ_LEN", "SEQ_TRANSPOSE"].forEach((n, k) => ctr.appendChild(mkControl(n, ["SPEED", "STEPS", "BY KEY"][k]))); wrap.appendChild(ctr); sq.appendChild(wrap); rows.appendChild(el("div", "row")).appendChild(sq);
}
function stepText(i){
  const o = mapParam(ID["SEQ_OCT" + i], S.v[ID["SEQ_OCT" + i]]), n = mapParam(ID["SEQ_NOTE" + i], S.v[ID["SEQ_NOTE" + i]]), len = mapParam(ID.SEQ_LEN, S.v[ID.SEQ_LEN]) + 1;
  const e = stepEls[i]; e.nm.textContent = noteName(o, n); e.c.classList.toggle("off", i >= len); e.c.classList.toggle("rest", o === 0); e.c.classList.toggle("on", S.run && S.step === i);
}
function paintSeq(){ for (let i = 0; i < 16; i++) stepText(i); const b = $("#bseq"); if (b) { const led = !!S.run && ((S.step >> 1) & 1) === 0, k = (S.run ? 2 : 0) + (led ? 1 : 0); if (b.kState !== k) { b.kState = k; b.innerHTML = seqKeySvg(!!S.run, led); } } }   // il LED come sulla scheda: due passi acceso e due spento
function chip(cls, k, v){ return '<span class="chip ' + cls + '">' + k + ' <b>' + v + '</b></span>'; }
function paintHeader(d){
  $("#pname").textContent = (S.slot < 10 ? "0" : "") + S.slot + " " + (S.name || "<EMPTY>") + (S.dirty ? "*" : "");
  const pd = $("#p5disp"); if (pd) { pd.textContent = (S.slot < 10 ? "0" : "") + S.slot; $("#p5name").textContent = (S.name || "<EMPTY>") + (S.dirty ? "*" : ""); }
  $("#chips").innerHTML = chip("", "IP", d.ip) + chip(d.rssi > -75 ? "ok" : "bad", "WiFi", d.rssi + " dBm") + chip("", "CPU", d.cpu + " %") + chip(d.xr > 0 ? "bad" : "ok", "buchi", d.xr) + chip("", "voci", d.vo) + chip(d.usb ? "ok" : "", "USB", d.usb ? "MIDI" : "no");
}
async function poll(){
  let next = S.run ? 60 : 160;
  try {
    const r = await authFetch("/state", { cache: "no-store" }); if (!r.ok) throw new Error(String(r.status)); const d = await r.json(); const now = Date.now();
    for (let i = 0; i < P.length && i < d.v.length; i++) if (!(holdUntil[i] > now) && !(i in dirtyQ)) S.v[i] = d.v[i];
    S.run = d.run; S.step = d.step; S.slot = d.slot; S.name = d.name; S.dirty = d.dirty; S.ok = true;
    const model = typeof d.model === "number" ? d.model : 0; if (model !== builtModel) build(model);   // il pannello del modello scelto sulla scheda (anche se lo si cambia mentre la pagina e' aperta)
    const devNm = typeof d.id === "number" ? "DG-SYNTH." + String(d.id).padStart(2, "0") : "DG-SYNTH"; document.title = devNm; $("#brand").textContent = devNm;
    paintAll(); paintSeq(); paintHeader(d); $("#foot").textContent = devNm + " \u00b7 " + d.host + ".local \u00b7 firmware " + d.fw + " \u00b7 acceso da " + Math.floor(d.up / 60) + " min";
  } catch (e) { S.ok = false; $("#foot").textContent = "nessuna risposta dalla scheda..."; next = 1000; }
  setTimeout(poll, next);
}
function init(){
  $("#breset").onclick = async () => {
    if (!confirm("RESET WIFI\n\nCancello la rete WiFi salvata. La scheda resta senza rete e questa pagina smettera' di rispondere. Per collegarla di nuovo tocca il testo di rete accanto al titolo DG-SYNTH sul display della scheda.\n\nContinuare?")) return;
    try { await api("/forget", {}); toast("Rete cancellata"); alert("Rete WiFi cancellata.\n\nPer collegare di nuovo la scheda tocca il testo di rete accanto al titolo DG-SYNTH sul suo display: si apre l'elenco delle reti."); } catch (e) { if (String(e.message) !== "401") toast("Reset non riuscito"); }
  };
  $("#bprev").onclick = async () => { try { await api("/step", { d: -1 }); } catch (e) {} };
  $("#bnext").onclick = async () => { try { await api("/step", { d: 1 }); } catch (e) {} };
  $("#bload").onclick = () => { $("#gslot").value = S.slot; $("#dgo").showModal(); };
  $("#gcancel").onclick = () => $("#dgo").close();
  $("#gok").onclick = async () => { $("#dgo").close(); const s = parseInt($("#gslot").value, 10); if (s >= 1 && s <= 99) { try { await api("/load", { slot: s }); } catch (e) {} } };
  $("#bsave").onclick = () => { $("#sslot").value = S.slot; $("#sname").value = S.name; $("#dsave").showModal(); };
  $("#scancel").onclick = () => $("#dsave").close();
  $("#sok").onclick = async () => { const s = parseInt($("#sslot").value, 10), n = $("#sname").value.replace(/[^\x20-\x7e]/g, "").trim().slice(0, 16);
    if (!(s >= 1 && s <= 99) || !n) { toast("Slot da 1 a 99 e un nome"); return; }
    if (s !== S.slot && !confirm("Sovrascrivere lo slot " + s + "?")) return;
    $("#dsave").close(); try { const r = await api("/save", { slot: s, name: n }); toast(r.ok ? "Salvato nello slot " + s : "Salvataggio non riuscito (finestra aperta sulla scheda?)"); } catch (e) {} };
  poll();
}
init();
</script></body></html>
)PVAPP";
}  // namespace pvweb
