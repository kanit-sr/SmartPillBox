"""Persist received NETPIE MQTT events; never infer events from Shadow changes."""
import hashlib
import json
import re
import sqlite3
import threading
import time
from contextlib import contextmanager
from datetime import datetime, timezone
from pathlib import Path

TOPIC = "@msg/spb/event"
EVENT_NAMES = frozenset(("fall_confirmed", "fall_cancelled", "sos", "pill_taken",
                         "pill_missed", "low_battery", "node_offline", "node_power_off",
                         "storage_warn", "fall_acknowledged", "fall_unanswered", "emergency_unlock"))
HISTORY_NOTE = ("เหตุการณ์ที่ตัวบันทึกได้รับเท่านั้น; ช่วงที่ปิดโปรแกรมหรือขาดการเชื่อมต่อ "
                "อาจไม่มีข้อมูล และไม่ดึงเหตุการณ์ก่อนเริ่มบันทึกย้อนหลังจาก NETPIE")


def iso_time(milliseconds):
    return datetime.fromtimestamp(milliseconds / 1000, timezone.utc).isoformat(timespec="milliseconds")


def read_settings(path):
    values = {}
    try:
        lines = Path(path).read_text(encoding="utf-8-sig").splitlines()
    except FileNotFoundError:
        return values
    for line in lines:
        match = re.fullmatch(
            r'''\s*(?:\#define\s+|export\s+)?(NETPIE_[A-Z_]+)(?:\s*=\s*|\s+)'''
            r'''(["']?)([A-Za-z0-9_.-]{1,256})\2\s*(?:(?:\#|//).*)?''', line)
        if match:
            values[match[1]] = match[3]
    return values


def parse_event(raw):
    if not isinstance(raw, (str, bytes)) or len(raw) > 8192:
        raise ValueError("invalid event size")
    event = json.loads(raw, parse_constant=lambda value: (_ for _ in ()).throw(ValueError(value)))
    if not isinstance(event, dict) or not isinstance(event.get("ev"), str) or event["ev"] not in EVENT_NAMES:
        raise ValueError("invalid event name")
    for key, maximum in (("id", 4294967295), ("ts", 253402300799), ("node", 254)):
        value = event.get(key)
        if type(value) is not int or not 0 <= value <= maximum:
            raise ValueError("invalid event " + key)
    if not isinstance(event.get("d"), dict):
        raise ValueError("invalid event data")
    return event


class EventStore:
    def __init__(self, path):
        self.path = Path(path)
        self.path.parent.mkdir(parents=True, exist_ok=True)
        with self.connect() as db:
            db.execute("PRAGMA journal_mode=WAL")
            db.executescript("""
                CREATE TABLE IF NOT EXISTS events (
                    record_id INTEGER PRIMARY KEY AUTOINCREMENT,
                    device TEXT NOT NULL, fingerprint TEXT NOT NULL,
                    received_at INTEGER NOT NULL, payload TEXT NOT NULL,
                    retained INTEGER NOT NULL, UNIQUE(device, fingerprint)
                );
                CREATE INDEX IF NOT EXISTS events_device ON events(device, record_id);
                CREATE TABLE IF NOT EXISTS recorder_history (
                    record_id INTEGER PRIMARY KEY AUTOINCREMENT,
                    device TEXT NOT NULL, at INTEGER NOT NULL, state TEXT NOT NULL
                );
            """)

    @contextmanager
    def connect(self):
        db = sqlite3.connect(self.path, timeout=10)
        try:
            with db:
                yield db
        finally:
            db.close()

    def add(self, device, raw, *, received_at=None, retained=False):
        event = parse_event(raw)
        canonical = json.dumps(event, ensure_ascii=False, sort_keys=True, separators=(",", ":"), allow_nan=False)
        digest = hashlib.sha256(canonical.encode("utf-8")).hexdigest()
        received_at = int(time.time() * 1000) if received_at is None else received_at
        with self.connect() as db:
            cursor = db.execute(
                "INSERT OR IGNORE INTO events(device,fingerprint,received_at,payload,retained) VALUES(?,?,?,?,?)",
                (device, digest, received_at, canonical, int(retained)))
            return cursor.rowcount == 1

    @staticmethod
    def record(row):
        record_id, received_at, payload, retained = row
        return {**json.loads(payload), "record_id": record_id, "received_at": received_at,
                "received_at_iso": iso_time(received_at), "retained": bool(retained)}

    def read(self, device, limit=500):
        with self.connect() as db:
            total = db.execute("SELECT COUNT(*) FROM events WHERE device=?", (device,)).fetchone()[0]
            query = "SELECT record_id,received_at,payload,retained FROM events WHERE device=? ORDER BY record_id DESC"
            rows = db.execute(query + " LIMIT ?", (device, limit)).fetchall()
        return {"events": [self.record(row) for row in rows], "total": total}

    def mark(self, device, state):
        with self.connect() as db:
            db.execute("INSERT INTO recorder_history(device,at,state) VALUES(?,?,?)",
                       (device, int(time.time() * 1000), state))

    def export(self, device):
        # A single SQLite read transaction gives the export a consistent boundary.
        with self.connect() as db:
            db.execute("BEGIN")
            rows = db.execute("SELECT record_id,received_at,payload,retained FROM events WHERE device=? ORDER BY record_id",
                              (device,)).fetchall()
            states = db.execute("SELECT at,state FROM recorder_history WHERE device=? ORDER BY record_id",
                                (device,)).fetchall()
        return {"source": "live", "transport": "mqtt", "topic": TOPIC, "device": device,
                "exported_at": iso_time(int(time.time() * 1000)), "note": HISTORY_NOTE,
                "events": [self.record(row) for row in rows],
                "recorder_history": [{"at": iso_time(at), "state": state} for at, state in states]}


class MQTTRecorder:
    """One explicitly configured gateway/group, using a distinct subscriber Device."""
    def __init__(self, store, device, settings, client_factory=None):
        self.store, self.device, self.settings = store, device, settings
        self.client_factory = client_factory
        self.client = None
        self.lock = threading.RLock()
        self.state = "not_configured"
        self.message = "ยังไม่ได้ตั้งค่า Device สำหรับบันทึกเหตุการณ์"
        self.last_received_at = None
        self.rejected = 0

    def status(self, device):
        with self.lock:
            if device != self.device:
                return {"state": "not_configured", "message": "ตัวบันทึกไม่ได้ตั้งค่าสำหรับกล่องที่เลือก"}
            return {"state": self.state, "message": self.message, "last_received_at": self.last_received_at,
                    "rejected": self.rejected, "note": HISTORY_NOTE}

    def change(self, state, message):
        with self.lock:
            changed = state != self.state
            self.state, self.message = state, message
            if changed:
                try:
                    self.store.mark(self.device, state)
                except (sqlite3.Error, OSError):
                    self.state, self.message = "error", "บันทึกลงไฟล์ไม่ได้ ตรวจพื้นที่และสิทธิ์ของโฟลเดอร์ data"

    def start(self):
        client_id = self.settings.get("NETPIE_LOGGER_CLIENT_ID", "")
        token = self.settings.get("NETPIE_LOGGER_TOKEN", "")
        if not self.device or not client_id or not token or not self.settings.get("NETPIE_LOGGER_SECRET"):
            return
        if client_id == self.device:
            self.change("error", "Client ID ของ logger ต้องต่างจากกล่อง เพื่อไม่แย่งการเชื่อมต่อ MQTT")
            return
        try:
            port = int(self.settings.get("NETPIE_LOGGER_PORT", "8883"))
            if port not in (8883, 1884):
                raise ValueError()
        except ValueError:
            self.change("error", "NETPIE_LOGGER_PORT ต้องเป็นพอร์ต TLS 8883 หรือ 1884")
            return
        if self.client_factory is None:
            try:
                import paho.mqtt.client as mqtt
            except ImportError:
                self.change("error", "ยังไม่มี paho-mqtt: ติดตั้ง requirements.txt แล้วเริ่มตัวรันใหม่")
                return
            self.client_factory = lambda cid: mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id=cid,
                                                          clean_session=True, protocol=mqtt.MQTTv311)
        try:
            self.client = self.client_factory(client_id)
            self.client.username_pw_set(token, self.settings.get("NETPIE_LOGGER_SECRET", ""))
            self.client.tls_set()  # Default trusted CAs and hostname verification.
            self.client.reconnect_delay_set(min_delay=1, max_delay=30)
            self.client.on_connect = self.on_connect
            self.client.on_connect_fail = self.on_connect_fail
            self.client.on_disconnect = self.on_disconnect
            self.client.on_subscribe = self.on_subscribe
            self.client.on_message = self.on_message
            self.change("connecting", "กำลังเชื่อมต่อตัวบันทึกเหตุการณ์")
            self.client.connect_async("mqtt.netpie.io", port, 30)
            self.client.loop_start()
        except Exception:
            # Do not echo credentials or arbitrary exception text into HTTP/logs.
            self.change("error", "เริ่มตัวบันทึกไม่ได้ ตรวจการตั้งค่าและ paho-mqtt")
            if self.client:
                try:
                    self.client.disconnect()
                    self.client.loop_stop()
                except Exception:
                    pass
            self.client = None

    def on_connect(self, client, userdata, flags, reason_code, properties):
        if reason_code != 0:
            self.change("error", "NETPIE ปฏิเสธ logger ตรวจ Client ID, Token, Secret และสิทธิ์")
            return
        self.change("subscribing", "เชื่อมต่อแล้ว กำลังสมัครรับเหตุการณ์")
        result, _ = client.subscribe(TOPIC, qos=1)
        if result != 0:
            self.change("error", "ส่งคำขอรับเหตุการณ์ไม่สำเร็จ")

    def on_subscribe(self, client, userdata, mid, reasons, properties):
        if not reasons or any(getattr(reason, "is_failure", False) or
                              (isinstance(reason, int) and reason >= 128) for reason in reasons):
            self.change("error", "ไม่มีสิทธิ์รับเหตุการณ์ ตรวจ Group และสิทธิ์ Subscribe Message")
        else:
            self.change("recording", "กำลังบันทึกเหตุการณ์จาก NETPIE ลงเครื่อง")

    def on_connect_fail(self, client, userdata):
        self.change("offline", "ตัวบันทึกเชื่อม NETPIE ไม่ได้ กำลังลองใหม่")

    def on_disconnect(self, client, userdata, disconnect_flags, reason_code, properties):
        if self.state != "stopped":
            self.change("offline", "ตัวบันทึกขาดการเชื่อมต่อ กำลังลองใหม่; ประวัติที่บันทึกแล้วยังอยู่")

    def on_message(self, client, userdata, message):
        if message.topic != TOPIC:
            return
        try:
            self.store.add(self.device, message.payload, retained=message.retain)
            with self.lock:
                self.last_received_at = iso_time(int(time.time() * 1000))
            self.change("recording", "กำลังบันทึกเหตุการณ์จาก NETPIE ลงเครื่อง")
        except (ValueError, UnicodeError, TypeError, RecursionError):
            with self.lock:
                self.rejected += 1
        except (sqlite3.Error, OSError):
            self.change("error", "บันทึกเหตุการณ์ลงไฟล์ไม่ได้ ตรวจพื้นที่และสิทธิ์ของโฟลเดอร์ data")

    def stop(self):
        if self.client:
            self.change("stopped", "หยุดตัวบันทึกแล้ว")
            self.client.disconnect()
            self.client.loop_stop()
            self.client = None
