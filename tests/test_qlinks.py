import json
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
COLUMNS = ((13, 9, 5, 1), (14, 10, 6, 2), (15, 11, 7, 3), (16, 12, 8, 4))
PROGRAM_BANKS = {
    "at20_mpc": [[17, 18, 13, 14], [27, 28, 29, 30], [9, 10, 5, 2], [22, 62, 66, 0]],
    "at20_fx": [[17, 18, 13, 14], [31, 32, 33, 35], [58, 59, 60, 62], [63, 64, 65, 66]],
}


def read_qlinks(plugin):
    path = ROOT / "plugins" / plugin / "skins" / "Q-Links.json"
    return json.loads(path.read_text(encoding="utf-8"))


def banks(links):
    return [[links[f"Q-Link {slot}"] for slot in column] for column in COLUMNS]


class QLinkTests(unittest.TestCase):
    def test_program_banks(self):
        for plugin, expected in PROGRAM_BANKS.items():
            with self.subTest(plugin=plugin):
                self.assertEqual(banks(read_qlinks(plugin)["Program Mode Q-Links"]), expected)

    def test_screen_banks(self):
        screen = read_qlinks("at20_mpc")["Screen Mode Q-Links"]["map"]
        self.assertEqual(read_qlinks("at20_fx")["Screen Mode Q-Links"]["map"], screen)
        self.assertEqual([(entry["Tab"], entry["SubTab"]) for entry in screen],
                         [(1, 1), (1, 2), (2, 1), (2, 2), (3, 1), (3, 2)])
        volume = {(1, 2): ["Q-Link 4"], (2, 1): ["Q-Link 2"], (3, 2): ["Q-Link 4"]}
        for entry in screen:
            page = (entry["Tab"], entry["SubTab"])
            with self.subTest(page=page):
                links = entry["Q-Links"]
                self.assertEqual(entry["Bank Direction"], "Column")
                self.assertEqual([slot for slot, param in links.items() if param == 0],
                                 volume.get(page, []))
                # Musical parameters and the two patch selectors are safe to bind.
                self.assertTrue(all(-1 <= param <= 83 or param in (169, 170)
                                    for param in links.values()))

        ext2 = banks(screen[-1]["Q-Links"])
        self.assertEqual(ext2[1:3], [[49, 50, 51, 52], [53, 54, 55, 57]])


if __name__ == "__main__":
    unittest.main()
