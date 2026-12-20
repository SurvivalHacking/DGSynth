// node security_web_check.cjs: test dei JavaScript effettivamente inclusi nel firmware.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const sketch = path.resolve(__dirname, '..');
const template = fs.readFileSync(path.join(__dirname, 'webui/webui_template.html'), 'utf8');
const fileweb = fs.readFileSync(path.join(sketch, 'pv_fileweb.h'), 'utf8');
const netlogic = fs.readFileSync(path.join(sketch, 'pv_netlogic.h'), 'utf8');
for (const source of [template, fileweb, netlogic, fs.readFileSync(path.join(sketch, 'pv_webui.h'), 'utf8')]) {
  for (const match of source.matchAll(/<script>([\s\S]*?)<\/script>/g)) new vm.Script(match[1]);
}
const line = (source, prefix) => {
  const found = source.split(/\r?\n/).find(s => s.startsWith(prefix));
  assert.ok(found, prefix);
  return found;
};
async function checkApp() {
  const calls = [];
  let challenge = false, prompts = 0;
  const stored = [];
  const context = vm.createContext({
    URLSearchParams,
    fetch: async (url, options) => {
      calls.push({url, options});
      const status = challenge ? (challenge = false, 401) : 200;
      return {status, ok: status === 200};
    },
    prompt: () => { ++prompts; return 'new-example-key'; },
    sessionStorage: {setItem: (...a) => stored.push(a)},
  });
  const auth = template.match(/async function authFetch\([\s\S]*?\n}/)[0];
  const api = template.match(/async function api\([\s\S]*?\n}/)[0];
  vm.runInContext(`let token='example-key',authPrompted=false; function toast(){}; ${auth}\n${api}`, context);
  await vm.runInContext("api('/set', {p:1,v:0.5})", context);
  assert.equal(calls[0].options.method, 'POST');
  assert.equal(calls[0].options.headers['X-DG'], '1');
  assert.equal(calls[0].options.headers['X-DG-Token'], 'example-key');
  assert.equal(new URL(calls[0].url, 'http://device').searchParams.has('k'), false);
  challenge = true;
  await vm.runInContext("authFetch('/state')", context);
  assert.equal(prompts, 1);
  assert.equal(calls.at(-1).options.headers['X-DG-Token'], 'new-example-key');
  assert.equal(stored[0][0], 'dgs_token');
}
async function checkFiles() {
  const calls = [];
  const context = vm.createContext({
    fetch: async (url, options) => { calls.push({url, options}); return {status:200,ok:true,json:async()=>({ok:1})}; },
  });
  vm.runInContext(`let K='example-key',authPrompted=false; function toast(){};
    ${line(fileweb, 'const q=')}
    ${line(fileweb, 'async function authFetch(')}
    ${line(fileweb, 'async function post(')}`, context);
  await vm.runInContext("post('/fs/mkdir',{path:'/midi/new'})", context);
  assert.equal(calls[0].options.headers['X-DG'], '1');
  assert.equal(calls[0].options.headers['X-DG-Token'], 'example-key');
  assert.equal(new URL(calls[0].url, 'http://device').searchParams.has('k'), false);
  assert.match(vm.runInContext("q('/fs/get',{path:'/midi/a.mid'})", context), /[?&]k=example-key/);
}
(async () => { await checkApp(); await checkFiles(); console.log('JavaScript web: sintassi, autenticazione e richieste POST OK'); })().catch(e=>{ console.error(e); process.exitCode=1; });
