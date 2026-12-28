"""Keep the embedded MCP reference, archive, SDK and training example in sync."""
from argparse import Namespace
from pathlib import Path
import csv
import json
import sys
import tempfile
import unittest

ARENA = Path(__file__).resolve().parents[2] / "arena"
REFERENCE = ARENA / "benchmarks"
sys.path.insert(0, str(ARENA))
sys.path.insert(0, str(ARENA / "sdk"))
from league import schedule
from learn import learn, samples
from report import render_report
from tideforge import data


def read_json(file):
    return json.loads(file.read_text("utf-8"))


class Reference(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.options = read_json(REFERENCE / "config.json")
        cls.games = [json.loads(line) for line in (REFERENCE / "scores.jsonl").read_text("utf-8").splitlines()]

    def test_schedule_and_replays(self):
        config = self.options
        self.assertEqual(config["engine"], data("constants")["reference_version"])
        self.assertEqual(config["schedule"], [list(t) for t in schedule(Namespace(**config["options"]))])
        self.assertEqual(len(config["schedule"]), len(self.games))
        self.assertEqual(len(self.games), 112)
        self.assertEqual({r["replay"] for r in self.games}, {p.name for p in REFERENCE.glob("*.tfr")})
        for number, (args, row) in enumerate(zip(config["schedule"], self.games), 1):
            opponent, layout, faction, other, swap, rival, bot = args
            with self.subTest(number=number):
                self.assertEqual([row[k] for k in ("number","opponent","map","faction","enemy_faction","side","bot")],
                                 [number,opponent,layout,faction,other,int(swap),bot])
                if rival:
                    self.assertEqual(row["rival"], rival)
                replay = (REFERENCE / row["replay"]).read_text("utf-8").splitlines()
                header, end = json.loads(replay[0]), json.loads(replay[-1])["end"]
                self.assertEqual(header["version"], config["engine"])
                self.assertEqual(header["labels"][swap], bot)
                self.assertEqual(header["labels"][not swap], row["rival"])
                self.assertEqual(header["config"], dict(map=layout, opponent=opponent,
                    faction=other if swap else faction, enemy_faction=faction if swap else other,
                    limit_seconds=config["options"]["seconds"]))
                expected = ("draw" if end["winner"] not in (0,1) else
                            "win" if end["winner"] == int(swap) else "loss")
                self.assertEqual(row["result"], expected)
                self.assertEqual(row["reward"], {"win":1, "draw":0, "loss":-1}[expected])
                for field in ("checksum", "tick", "decisions", "showmanship"):
                    self.assertEqual(row[field], end[field])
                reward = 0 if end["winner"] not in (0,1) else 1 if end["winner"] == swap else -1
                self.assertEqual(row["reward"], reward)
                self.assertEqual(row["result"], ("loss", "draw", "win")[reward+1])

    def test_report(self):
        self.assertEqual(data("benchmarks"), read_json(REFERENCE / "summary.json"))
        with (REFERENCE / "scores.csv").open(encoding="utf-8-sig", newline="") as f:
            rows = list(csv.DictReader(f))
        self.assertEqual(len(rows), len(self.games))
        for row, game in zip(rows, self.games):
            self.assertEqual(row["checksum"], game["checksum"])
            self.assertEqual(row["result"], game["result"])
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            opts = self.options["options"]
            render_report(folder, self.games, opts["seconds"], opts["ticks"], version=self.options["engine"])
            for name in ("summary.json", "report.html"):
                self.assertTrue((folder / name).read_text("utf-8") == (REFERENCE / name).read_text("utf-8"), name)

    def test_student(self):
        folder = ARENA / "training"
        stored = read_json(folder / "student.json")
        rows = list(samples(sorted(folder.glob("duel-*.steps.jsonl.gz"))))
        self.assertTrue(rows)
        self.assertTrue(learn(rows, stored["epochs"], version=stored["version"]) == stored)
        self.assertGreater(len(list(samples([folder / "holdout.steps.jsonl.gz"]))), 0)


if __name__ == "__main__":
    unittest.main()
