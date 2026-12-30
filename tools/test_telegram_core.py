"""Offline wire-format checks for the native and plugin schemas."""

import importlib.util
import re
import struct
import unittest
from pathlib import Path


SOURCE = Path(__file__).resolve().parents[1] / "TriangleGram" / "SourceFiles"
PYTHON = SOURCE / "trianglegram" / "plugins" / "python"


class TelegramSchemaTest(unittest.TestCase):
    def test_schemas_match(self):
        native = (SOURCE / "mtproto/scheme/api.tl").read_text(encoding="utf-8")
        plugin = (PYTHON / "tl/api.tl").read_text(encoding="utf-8")
        self.assertEqual(native, plugin)
        self.assertRegex(native, r"// LAYER 239\s*\Z")
        for name, constructor in (
            ("message", "f901a47e"),
            ("messageActionBotInvite", "e509b17b"),
            ("messages.getForumTopics", "c68c219a"),
        ):
            self.assertIn(f"\n{name}#{constructor} ", native)


@unittest.skipUnless((PYTHON / "tl_runtime.py").is_file(), "Plugin runtime unavailable")
class PluginProtocolTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        spec = importlib.util.spec_from_file_location("tl_runtime", PYTHON / "tl_runtime.py")
        cls.tl = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(cls.tl)
        cls.tl.ensure_loaded()

    def test_registered_constructor_ids(self):
        native = (SOURCE / "mtproto/scheme/api.tl").read_text(encoding="utf-8")
        for name, value in re.findall(r"^([\w.]+)#([a-f0-9]+) ", native, re.M):
            cls = self.tl.lookup(self.tl.class_name(name))
            if cls is not None and getattr(cls, "_tl", None) is not None:
                self.assertEqual(cls._tl.id, int(value, 16), name)

    def test_message_with_timestamps(self):
        tl = self.tl
        timestamp = tl.lookup("TL_transcriptionTimestamp")
        msg = tl.lookup("TL_message")(
            id=5,
            peer_id=tl.lookup("TL_peerUser")(user_id=42),
            date=100,
            message="test",
            transcription_timestamps=[timestamp(offset=2, time_ms=180)],
        )
        encoded = tl.serialize(msg)
        self.assertEqual(struct.unpack_from("<I", encoded)[0], 0xF901A47E)
        self.assertTrue(struct.unpack_from("<I", encoded, 8)[0] & (1 << 15))
        decoded = tl.deserialize(encoded)
        self.assertEqual(decoded.transcription_timestamps[0].time_ms, 180)
        self.assertEqual(tl.serialize(decoded), encoded)

    def test_forum_filter_flags(self):
        tl = self.tl
        request = tl.lookup("TL_messages_getForumTopics")(
            peer=tl.lookup("TL_inputPeerSelf")(), limit=20, closed=False,
            icon_emoji_id=42, offset_date=0, offset_id=0, offset_topic=0,
        )
        encoded = tl.serialize(request)
        self.assertEqual(struct.unpack_from("<II", encoded), (0xC68C219A, 6))
        self.assertIs(tl.deserialize(encoded).closed, False)
        self.assertEqual(tl.result_type(request), "messages.ForumTopics")

    def test_bot_invite(self):
        tl = self.tl
        data = struct.pack("<Iq", 0xE509B17B, 42)
        action = tl.deserialize(data)
        self.assertIsInstance(action, tl.lookup("TL_messageActionBotInvite"))
        self.assertEqual(action.inviter_id, 42)
        self.assertEqual(tl.serialize(action), data)


if __name__ == "__main__":
    unittest.main()
