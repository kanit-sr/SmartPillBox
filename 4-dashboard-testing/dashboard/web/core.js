/* Data helpers shared by the browser and Node's built-in test runner. */
(function (root) {
  'use strict';
  const own = (o, k) => Object.prototype.hasOwnProperty.call(o, k);
  const object = v => v !== null && typeof v === 'object' && !Array.isArray(v);
  const fieldPattern = /^(hr|spo2|batt|node_online|node_last_seen)(_[1-9]\d*)?$/;
  const boxFields = new Set(['nodes', 'temp', 'hum', 'lid_open', 'person', 'box_state', 'alarm_node', 'next_pill', 'last_pill_taken', 'queue', 'schedule', 'last_event']);
  const currentNodePattern = /^node([1-9]\d*)_(hr|spo2|online|state|conf|acc_[xyz]|gyro_[xyz])$/;
  const boxAliases = { box_nodes: 'nodes', box_temp: 'temp', box_hum: 'hum', box_lid_open: 'lid_open', box_person: 'person', box_schedule: 'schedule' };
  const validNode = id => Number.isInteger(id) && id > 0 && id < 255;
  function shadowData(payload) {
    const data = object(payload) && own(payload, 'data') ? payload.data : payload;
    if (!object(data)) throw new Error('รูปแบบ Shadow ไม่ถูกต้อง');
    const current = own(data, 'box_nodes') || Object.keys(data).some(k => currentNodePattern.test(k));
    const result = Object.fromEntries(Object.entries(data).filter(([k]) =>
      current ? k === 'box_state' : fieldPattern.test(k) || boxFields.has(k)));
    for (const [key, value] of Object.entries(data)) {
      if (own(boxAliases, key)) result[boxAliases[key]] = value;
      const match = key.match(currentNodePattern);
      if (match && validNode(Number(match[1]))) {
        const field = match[2] === 'online' ? 'node_online' : match[2];
        result[`${field}_${match[1]}`] = value;
      }
    }
    for (const key of ['box_alarm_nodes', 'box_locked']) {
      if (own(data, key)) result[key] = data[key];
    }
    return result;
  }
  function mergeShadow(previous, payload) { return { ...previous, ...shadowData(payload) }; }
  function nodeIds(data) {
    const ids = new Set(Array.isArray(data.nodes) ? data.nodes.filter(validNode) : []);
    for (const key of Object.keys(data)) {
      if (fieldPattern.test(key) && /_\d+$/.test(key) && validNode(Number(key.split('_').at(-1)))) ids.add(Number(key.split('_').at(-1)));
    }
    if (!ids.size && ['hr', 'spo2', 'batt', 'node_online'].some(k => own(data, k))) ids.add(1);
    return [...ids].sort((a, b) => a - b);
  }
  function nodeValue(data, field, node) {
    if (own(data, `${field}_${node}`)) return data[`${field}_${node}`];
    // Legacy single-node values must never leak into another registered node.
    if (node === 1 && !Object.keys(data).some(k => fieldPattern.test(k) && /_\d+$/.test(k))) return data[field];
    return undefined;
  }
  function numeric(value, min = -Infinity, max = Infinity) {
    return typeof value === 'number' && Number.isFinite(value) && value >= min && value <= max ? value : null;
  }
  function metric(data, field, node) {
    const value = nodeValue(data, field, node);
    return numeric(value, field === 'batt' ? 0 : 1, field === 'hr' ? 255 : 100);
  }
  function nodeState(data, node, gateway, now = Date.now()) {
    if (gateway !== true) return 'unknown';
    if (data[`state_${node}`] === 4) return 'power_off';
    const online = nodeValue(data, 'node_online', node);
    if (online === false) return 'offline';
    const seen = numeric(nodeValue(data, 'node_last_seen', node), 1);
    if (seen !== null && (now - seen * 1000 >= 180000 || seen * 1000 - now > 300000)) return 'stale';
    return online === true ? (seen === null ? 'unverified' : 'online') : 'unknown';
  }
  function schedule(value) {
    if (!Array.isArray(value) && typeof value !== 'string') throw new Error('ตารางยาต้องเป็นรายการเวลา');
    const times = Array.isArray(value) ? value : value.trim() ? value.split(',').map(t => t.trim()) : [];
    if (times.length > 8 || times.some(t => typeof t !== 'string' || !/^([01]\d|2[0-3]):[0-5]\d$/.test(t))) throw new Error('ใส่เวลา 00:00–23:59 สูงสุด 8 มื้อ');
    if (new Set(times).size !== times.length) throw new Error('มีเวลาซ้ำ กรุณาใช้แต่ละเวลาเพียงครั้งเดียว');
    return [...times].sort();
  }
  function alarmNodes(data) {
    if (Array.isArray(data.box_alarm_nodes)) return data.box_alarm_nodes.filter(validNode);
    return validNode(data.alarm_node) ? [data.alarm_node] : [];
  }
  function alarmCleared(data, gateway) {
    return gateway === true && Array.isArray(data.box_alarm_nodes) &&
      data.box_alarm_nodes.length === 0 && typeof data.box_state === 'string' &&
      !['fall_alarm', 'sos'].includes(data.box_state);
  }
  function canonical(value) {
    if (Array.isArray(value)) return '[' + value.map(canonical).join(',') + ']';
    if (object(value)) return '{' + Object.keys(value).sort().map(k => JSON.stringify(k) + ':' + canonical(value[k])).join(',') + '}';
    return JSON.stringify(value);
  }
  class EventLog {
    constructor() { this.events = []; this.seen = new Map(); this.conflicts = 0; }
    add(event, receivedAt = Date.now()) {
      if (!object(event) || typeof event.ev !== 'string' || !event.ev.length) return false;
      const signature = canonical(event);
      // Database IDs remain unique when firmware event IDs restart after a reboot.
      const key = Number.isInteger(event.record_id) ? `record:${event.record_id}` :
        Number.isInteger(event.id) ? `id:${event.id}` : `raw:${signature}`;
      if (this.seen.has(key)) {
        if (this.seen.get(key) !== signature) this.conflicts++;
        return false;
      }
      this.seen.set(key, signature);
      this.events.unshift({ ...event, received_at: receivedAt });
      if (this.events.length > 500) { this.events.pop(); this.seen.delete(this.seen.keys().next().value); }
      return true;
    }
  }
  const api = { shadowData, mergeShadow, nodeIds, nodeValue, numeric, metric, nodeState, schedule, alarmNodes, alarmCleared, EventLog };
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
  else root.SPB = api;
})(typeof globalThis !== 'undefined' ? globalThis : this);
