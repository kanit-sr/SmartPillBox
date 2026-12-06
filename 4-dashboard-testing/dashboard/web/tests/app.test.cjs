const { test } = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const C = require('../core.js');

const mockFixture = JSON.parse(fs.readFileSync(path.join(__dirname, '../../mock-data.json'), 'utf8'));

function browser(hash = '#demo', pathname = '/', fixture = mockFixture) {
  const html = fs.readFileSync(path.join(__dirname, '../index.html'), 'utf8');
  assert.doesNotMatch(html.match(/<input id="schedule-input"[^>]*>/)[0], /\brequired\b/);
  const elements = new Map([...html.matchAll(/id="([^"]+)"/g)].map(([, id]) => [id, {
    value: '', textContent: '', hidden: false, disabled: false, style: {}, children: [], handlers: {},
    addEventListener(event, callback) { this.handlers[event] = callback; },
    replaceChildren(...children) { this.children = children; },
    append(...children) { this.children.push(...children); },
    appendChild(child) { this.children.push(child); },
    showModal() { this.open = true; }, close() { this.open = false; },
  }]));
  function element(id) {
    assert.ok(elements.has(id), `Missing HTML element ${id}`);
    return elements.get(id);
  }
  element('poll-seconds').value = '15';
  element('event-filter').value = 'all';
  let snapshot = { shadow: { data: {} }, gateway_online: true };
  let commandError = false;
  const requests = [];
  const context = {
    window: { SPB: C }, Intl, Date, Map, Set, JSON, Math, Number, String, Object, Array,
    location: { protocol: 'http:', hash, pathname }, AbortSignal: { timeout() {} },
    Option: function (label, value) { return { label, value }; },
    confirm: () => true, setTimeout: () => 1, clearTimeout() {},
    document: {
      getElementById: element, querySelectorAll: () => [],
      createElement: () => ({ append() {}, click() {}, className: '', textContent: '' }),
    },
    fetch: async (url, options = {}) => {
      const body = options.body ? JSON.parse(options.body) : undefined;
      requests.push({ url, body });
      if (url === '/mock-data.json') return { ok: true, json: async () => structuredClone(fixture) };
      if (url.endsWith('/schedule')) snapshot.shadow.data.box_schedule = body.schedule;
      if (url.endsWith('/command') && commandError) return { ok: false, json: async () => ({ error: 'rejected' }) };
      if (url.endsWith('/command')) {
        snapshot.shadow.data.box_alarm_nodes = [];
        snapshot.shadow.data.box_state = 'idle';
      }
      return { ok: true, json: async () => structuredClone(snapshot) };
    },
  };
  vm.runInNewContext(fs.readFileSync(path.join(__dirname, '../app.js'), 'utf8'), context);
  return {
    element, requests,
    async submit(id) { await element(id).handlers.submit({ preventDefault() {} }); },
    async click(id) { await element(id).handlers.click(); },
    load(data, online = true) { snapshot = { shadow: { data: structuredClone(data) }, gateway_online: online }; },
    rejectCommand() { commandError = true; },
  };
}

test('normal entry connects using the server credentials before showing live data', async () => {
  const b = browser('');
  await new Promise(resolve => setImmediate(resolve));
  assert.deepEqual(b.requests, [{ url: '/api/connect', body: { configured: true } }]);
  assert.match(b.element('source-badge').textContent, /NETPIE/);
});

test('mock page uses only its local fixture, including when editing or acknowledging an alarm', async () => {
  const fixture = structuredClone(mockFixture);
  fixture.shadow_update.data.box_state = 'fall_alarm';
  fixture.shadow_update.data.box_alarm_nodes = [1];
  const b = browser('#events', '/mock', fixture);
  await new Promise(resolve => setImmediate(resolve));
  assert.match(b.element('source-badge').textContent, /DEMO/);
  assert.equal(b.element('page-switch').href, '/');
  assert.equal(b.element('connect-top').hidden, true);
  assert.equal(b.element('node-select').children.length, 3);
  assert.equal(b.element('event-count').textContent, '12 รายการ');
  assert.equal(b.element('clear-alarm').disabled, false);
  await b.click('clear-alarm');
  assert.equal(b.element('clear-alarm').disabled, true);
  b.element('schedule-input').value = '09:15';
  await b.submit('schedule-form');
  assert.equal(b.element('schedule-list').children[0].textContent, '09:15');
  assert.deepEqual(b.requests.map(r => r.url), ['/mock-data.json']);
});

test('explicit demo renders offline and can connect to the current multi-node fixture', async () => {
  const b = browser();
  assert.equal(b.requests.length, 0);
  assert.equal(b.element('hr').textContent, '78');
  assert.equal(b.element('batt').textContent, '—');
  const fixture = JSON.parse(fs.readFileSync(path.join(__dirname, '../../mock-data.json'), 'utf8'));
  b.load(fixture.shadow_update.data);
  await b.submit('connect-form');
  assert.equal(b.element('node-select').children.length, 3);
  assert.equal(b.element('temp').textContent, '29.5');
  assert.equal(b.element('locked').textContent, 'ล็อก');
  assert.equal(b.element('acc').textContent, '0.01 / -0.02 / 0.98');
  assert.equal(b.element('confidence').textContent, '91');
  b.element('node-select').handlers.change({ target: { value: '2' } });
  assert.equal(b.element('hr').textContent, '—');
  assert.equal(b.element('acc').textContent, '— / — / —');
});

test('schedule form clears current table and rejects nine slots before request', async () => {
  const b = browser();
  b.load({ box_nodes: [1], node1_online: true, box_schedule: ['08:00'] });
  await b.submit('connect-form');
  b.element('schedule-input').value = '';
  await b.submit('schedule-form');
  assert.deepEqual(b.requests.find(r => r.url === '/api/schedule').body, { schedule: [] });
  assert.equal(b.element('schedule-count').textContent, '0 มื้อ');
  const count = b.requests.length;
  b.element('schedule-input').value = Array.from({ length: 9 }, (_, i) => `0${i}:00`).join(',');
  await b.submit('schedule-form');
  assert.equal(b.requests.length, count);
  assert.ok(b.element('schedule-error').textContent);
});

test('clear alarm reads back box state without requiring last_event', async () => {
  const b = browser();
  b.load({ box_nodes: [1, 2], box_alarm_nodes: [1, 2], box_state: 'fall_alarm' });
  await b.submit('connect-form');
  assert.equal(b.element('clear-alarm').disabled, false);
  await b.click('clear-alarm');
  assert.equal(b.element('clear-alarm').disabled, true);
  assert.ok(b.element('notice').textContent.includes('เคลียร์ alarm แล้ว'));
  assert.equal(b.requests.at(-1).url, '/api/snapshot');
});

test('failed command preserves active alarm and allows deliberate retry', async () => {
  const b = browser();
  b.load({ box_nodes: [1], box_alarm_nodes: [1], box_state: 'fall_alarm' });
  await b.submit('connect-form');
  b.rejectCommand();
  await b.click('clear-alarm');
  assert.equal(b.element('clear-alarm').disabled, false);
  assert.ok(b.element('notice').textContent.includes('rejected'));
});
