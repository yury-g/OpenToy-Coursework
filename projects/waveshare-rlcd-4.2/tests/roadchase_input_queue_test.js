// SPDX-License-Identifier: MIT
// Tests the actual embedded preview JavaScript with deferred HTTP responses.
async function runQueueTests(source) {
  const code = source.slice(source.indexOf('function postJson('),
    source.indexOf("document.getElementById('stickOnline').onchange"));
  if (!code.includes('function sendInput(')) throw new Error('Preview input functions not found');
  function fixture() {
    const sent = [], replies = [];
    const api = new Function('fetch', 'document', `
      const clientId = 'test'; let inputSeq = 0, inputInFlight = false;
      let pendingInputBody = null, pendingInputBodies = [];
      let rawX=512, rawY=512, clickDown=false, padMask=0, padRawX=512, padRawY=512;
      ${code}
      return {sendInput, pad(v){padMask=v}, axis(v){rawY=v}};
    `)((url, options) => {
      sent.push(JSON.parse(options.body));
      return new Promise(resolve => replies.push(resolve));
    }, {getElementById: () => ({checked: true})});
    return {api, sent, replies};
  }
  async function reply(f) {
    const resolve = f.replies.shift();
    if (!resolve) throw new Error('Expected outstanding request');
    resolve({ok: true});
    for (let i=0; i<5; i++) await Promise.resolve();
  }
  const a = fixture();
  a.api.sendInput(); a.api.pad(64); a.api.sendInput(); a.api.pad(0); a.api.sendInput();
  await reply(a);
  if (a.sent[1]?.padDownMask !== 64) throw new Error('Deferred response erased the X press');
  await reply(a); await reply(a);
  if (JSON.stringify(a.sent.map(x => x.padDownMask)) !== '[0,64,0]') throw new Error('Button transition order lost');
  const b = fixture(); b.api.sendInput();
  for (let x=0; x<20; x++) {b.api.axis(x); b.api.sendInput();}
  await reply(b); await reply(b);
  if (b.sent.length !== 2 || b.sent[1].rawY !== 19) throw new Error('Axes did not coalesce to latest position');
  const c = fixture(); c.api.sendInput(); c.api.pad(64); c.api.sendInput();
  c.api.pad(0); c.api.sendInput(true);
  await reply(c); await reply(c);
  if (c.sent.length !== 2 || c.sent.some(x => x.padDownMask !== 0)) throw new Error('Urgent release replayed a queued press');
  if (c.sent[1].seq <= c.sent[0].seq) throw new Error('Neutral release needs a newer sequence');
  const handlers = {}, releases = [];
  const events = source.slice(source.indexOf("window.addEventListener('blur'"),
    source.indexOf("window.addEventListener('keydown'"));
  new Function('window', 'document', 'releaseAllVirtualInputs', events)(
    {addEventListener: (name, handler) => {handlers[name]=handler}},
    {hidden: true, addEventListener: (name, handler) => {handlers[name]=handler}},
    urgent => releases.push(urgent));
  handlers.blur(); handlers.visibilitychange(); handlers.pagehide();
  if (releases.length !== 3 || releases.some(x => x !== true)) throw new Error('Focus-loss release waits behind queued presses');
  return 'PASS exact preview JavaScript: delayed button edges, coalesced axes, urgent neutral release';
}
if (typeof require !== 'undefined' && require.main === module) {
  const fs = require('fs'), path = require('path');
  runQueueTests(fs.readFileSync(path.join(__dirname, '../tools/roadchase_preview_server.py'), 'utf8'))
    .then(console.log).catch(error => {console.error(error); process.exitCode=1;});
}
