"""Offline recorder checks: real SQLite, fake MQTT client; no cloud publishes."""
import json
from pathlib import Path
import sqlite3
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import Mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from event_log import EventStore, MQTTRecorder, TOPIC, parse_event, read_settings

EVENT = {"ev": "sos", "ts": 1796600000, "id": 1, "node": 1, "d": {"hr": 92}}


class StoreTests(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.addCleanup(self.folder.cleanup)
        self.path = Path(self.folder.name) / "events.sqlite3"
        self.store = EventStore(self.path)

    def test_restart_preserves_receipt_time_and_reboot_ids(self):
        self.assertTrue(self.store.add("box", json.dumps(EVENT), received_at=1000))
        # Canonically identical redelivery is ignored, even with a different key order.
        self.assertFalse(self.store.add("box", json.dumps(EVENT, sort_keys=True), received_at=2000))
        self.store.add("box", json.dumps({**EVENT, "ts": EVENT["ts"] + 10}), received_at=3000)
        data = EventStore(self.path).read("box")
        self.assertEqual(data["total"], 2)
        self.assertEqual([e["received_at"] for e in data["events"]], [3000, 1000])
        self.assertEqual([e["id"] for e in data["events"]], [1, 1])
        self.assertNotEqual(data["events"][0]["record_id"], data["events"][1]["record_id"])

    def test_export_includes_all_history_and_device_isolation(self):
        for i in range(505):
            self.store.add("box", json.dumps({**EVENT, "id": i}))
        self.store.add("other", json.dumps(EVENT))
        self.store.mark("box", "offline")
        self.assertEqual(len(self.store.read("box")["events"]), 500)
        result = self.store.export("box")
        self.assertEqual(len(result["events"]), 505)
        self.assertEqual(result["events"][0]["id"], 0)
        self.assertEqual(result["recorder_history"][0]["state"], "offline")
        self.assertEqual(self.store.read("other")["total"], 1)
        self.assertEqual(self.store.read("missing")["total"], 0)

    def test_current_fixture_and_invalid_messages(self):
        fixture = json.loads((Path(__file__).resolve().parents[2] / "mock-data.json").read_text(encoding="utf-8"))
        for event in fixture["events"]:
            self.assertEqual(parse_event(json.dumps(event)), event)
        bad = ["null", "[]", "{", "x" * 8193, '{"ev":NaN}']
        for key, value in [("id", True), ("id", -1), ("id", 2**32), ("node", 255),
                           ("ts", "100"), ("ev", "unknown"), ("ev", []), ("d", [])]:
            bad.append(json.dumps({**EVENT, key: value}))
        for raw in bad:
            with self.subTest(raw=raw[:40]), self.assertRaises(ValueError):
                self.store.add("box", raw)
        self.assertEqual(self.store.read("box")["total"], 0)

    def test_settings_support_both_dotenv_and_firmware_defines(self):
        path = Path(self.folder.name) / ".env"
        path.write_text('#define NETPIE_CLIENT_ID "box"\nNETPIE_LOGGER_CLIENT_ID=logger\n'
                        "NETPIE_LOGGER_TOKEN='token' # comment\nNETPIE_LOGGER_SECRET=secret\n", encoding="utf-8-sig")
        self.assertEqual(read_settings(path)["NETPIE_LOGGER_CLIENT_ID"], "logger")
        self.assertEqual(read_settings(path)["NETPIE_CLIENT_ID"], "box")

    def recorder(self, **overrides):
        settings = {"NETPIE_LOGGER_CLIENT_ID": "logger", "NETPIE_LOGGER_TOKEN": "token",
                    "NETPIE_LOGGER_SECRET": "secret", **overrides}
        client = Mock()
        client.subscribe.return_value = (0, 1)
        factory = Mock(return_value=client)
        return MQTTRecorder(self.store, "box", settings, factory), client, factory

    def test_recorder_tls_subscribe_persistence_disconnect_and_stop(self):
        recorder, client, factory = self.recorder()
        recorder.start()
        factory.assert_called_once_with("logger")
        client.tls_set.assert_called_once_with()
        client.connect_async.assert_called_once_with("mqtt.netpie.io", 8883, 30)
        client.on_connect(client, None, {}, 0, None)
        client.subscribe.assert_called_once_with(TOPIC, qos=1)
        self.assertEqual(recorder.status("box")["state"], "subscribing")
        client.on_subscribe(client, None, 1, [1], None)
        self.assertEqual(recorder.status("box")["state"], "recording")
        client.on_message(client, None, SimpleNamespace(topic=TOPIC, payload=json.dumps(EVENT).encode(), retain=False))
        self.assertEqual(self.store.read("box")["total"], 1)
        client.on_message(client, None, SimpleNamespace(topic=TOPIC, payload=b"bad", retain=False))
        self.assertEqual(recorder.status("box")["rejected"], 1)
        client.on_disconnect(client, None, {}, 1, None)
        self.assertEqual(recorder.status("box")["state"], "offline")
        self.assertEqual(recorder.status("other")["state"], "not_configured")
        recorder.stop()
        client.on_disconnect(client, None, {}, 0, None)
        self.assertEqual(recorder.status("box")["state"], "stopped")
        client.publish.assert_not_called()
        self.assertNotIn("secret", json.dumps(recorder.status("box")))

    def test_invalid_configuration_never_connects(self):
        for overrides in ({"NETPIE_LOGGER_CLIENT_ID": "box"}, {"NETPIE_LOGGER_TOKEN": ""},
                          {"NETPIE_LOGGER_SECRET": ""}, {"NETPIE_LOGGER_PORT": "1883"}):
            recorder, _, factory = self.recorder(**overrides)
            recorder.start()
            factory.assert_not_called()
            self.assertIn(recorder.state, ("not_configured", "error"))

    def test_subscribe_denial_and_database_failure_do_not_report_recording(self):
        recorder, client, _ = self.recorder()
        recorder.start()
        client.on_subscribe(client, None, 1, [128], None)
        self.assertEqual(recorder.state, "error")
        self.store.add = Mock(side_effect=sqlite3.OperationalError("disk full"))
        client.on_message(client, None, SimpleNamespace(topic=TOPIC, payload=json.dumps(EVENT), retain=False))
        self.assertEqual(recorder.state, "error")
        self.assertIsNone(recorder.last_received_at)
        recorder.stop()


if __name__ == "__main__":
    unittest.main()
