import json
import sys
import subprocess
import tempfile
from pathlib import Path
import unittest
from test_engine import ROOT, EXE

ARENA=ROOT/"arena"
sys.path.insert(0,str(ARENA/"sdk"))
from tideforge import Env, BridgeError, features, feature_names, train_mask, roster, baselines


class Training(unittest.TestCase):
    def test_step(self):
        self.assertEqual([b["id"] for b in baselines()], ["practice","standard","hard","impossible","impossible_full","impossible_attack"])
        self.assertEqual(roster("gale")["Hero"]["resist"],4)
        with Env(exe=EXE,ticks=100) as env:
            o=env.reset(limit_seconds=10)
            self.assertEqual(len(features(o)),len(feature_names()))
            self.assertEqual(dict(zip(feature_names(),features(o)))["own_holdings"],o["holdings"]/20)
            self.assertEqual(dict(zip(feature_names(),features(o)))["visible_holdings"],0)
            self.assertEqual(len(train_mask(o)),51)
            self.assertEqual(o["enemy"],[])
            a=[{"cmd":"use","actor":next(u["id"] for u in o["own"] if u["kind"]=="MCV")}]
            o,r,end,cut,info=env.step(a)
            self.assertEqual((o["tick"],r,end,cut),(100,0,False,False))
            self.assertTrue(info["results"][0]["ok"])
            self.assertIn("Refinery",o["trainable"])
            self.assertTrue(env.sites("Plant"))
            self.assertEqual(len(env.terrain(radius=2)["terrain"]),5)
            o,r,end,cut,info=env.step([])
            self.assertEqual((end,cut),(False,True))
            self.assertEqual(len(info["checksum"]),16)
            with self.assertRaises(BridgeError):env.step([])
            self.assertEqual(env.reset()["tick"],0)
        self.assertIsNotNone(env.process.poll())

    def test_transports(self):
        values=[]
        for mode in ("engine","mcp"):
            with tempfile.TemporaryDirectory() as d, Env(exe=EXE,transport=mode,replay_dir=d) as env:
                obs=env.reset(opponent="hard",limit_seconds=21,record=True)
                self.assertTrue(env.replay.exists())
                env.step([dict(cmd="use",actor=1)],ticks=90)
                self.assertTrue(env.sites("Plant"))
                env.step([dict(cmd="train",kind="Plant")],ticks=200)
                obs,*_=env.step([dict(cmd="place",actor=1,at=env.sites("Plant")[0])],ticks=200)
                self.assertEqual(obs["result"],"draw")
                values.append((obs["checksum"],obs["final_economies"]))
        self.assertEqual(values[0],values[1])

    def test_seats(self):
        with Env(exe=EXE) as env:
            o=env.reset(opponent="external")
            v=env.observe(1)
            self.assertEqual(o["home"],v["enemy_home"])
            self.assertNotIn("other",o)
            o,*_,info=env.step([],enemy_actions=[])
            self.assertEqual(info["other"]["side"],1)
            self.assertNotIn("other",o)
            self.assertNotIn("final_economies",info["other"])
            self.assertNotIn("other",info["other"])


class League(unittest.TestCase):
    def setUp(self):
        d=tempfile.TemporaryDirectory(prefix="bot 测试 ")
        self.addCleanup(d.cleanup)
        self.work=Path(d.name)

    def league(self,*args,fail=False):
        p=subprocess.run([sys.executable,"-X","utf8","-B",ARENA/"league.py",*args,
                          "--exe",EXE,"--out",self.work,"--seconds","45","--ticks","40"],
                         cwd=self.work,timeout=40,capture_output=True,encoding="utf-8")
        self.assertEqual(p.returncode==0,not fail,(p.stdout+p.stderr)[-1500:])
        return p

    def records(self):
        return [json.loads(line) for f in self.work.rglob("scores.jsonl") for line in f.read_text(encoding="utf-8").splitlines()]

    def test_play(self):
        self.league("play","--dataset","--opponent","practice","--bot","rush")
        match,=self.records()
        self.assertGreater(match["earned"],0)
        self.assertIn("checksum",match)
        self.assertTrue(list(self.work.rglob("*.tfr")))
        dataset,=self.work.rglob("*.steps.jsonl")
        rows=[json.loads(s) for s in dataset.read_text(encoding="utf-8").splitlines()]
        self.assertIn("observation",rows[0])
        self.assertIn("next_observation",rows[0])
        self.assertNotIn("final_economies",rows[0]["observation"])
        self.assertTrue(rows[-1]["truncated"])
        self.assertEqual(rows[0]["next_observation"]["tick"],rows[1]["observation"]["tick"])

    def test_duel(self):
        self.league("duel","--bot","harbor","--rival","rush","--swap")
        rows=self.records()
        self.assertEqual(len(rows),2)
        self.assertEqual({r["side"] for r in rows},{0,1})
        for r in rows:
            self.assertGreater(r["earned"],0)
            self.assertGreater(r["enemy_earned"],0)

    def test_bench(self):
        self.league("bench","--bot","rush","--maps","bay","--factions","seawall","--jobs","2")
        self.assertEqual({r["opponent"] for r in self.records()},{"practice","standard","hard","impossible"})

    def test_sparring(self):
        self.league("bench","--bot","starter","--maps","bay","--factions","gale",
                    "--opponents","practice","--sparring","rush","harbor","--jobs","2")
        scripts=[r for r in self.records() if r["opponent"]=="external"]
        self.assertEqual({(r["rival"],r["side"]) for r in scripts},{(p,s) for p in ("rush","harbor") for s in (0,1)})
        self.assertEqual(len(list(self.work.rglob("*.tfr"))),5)

    def test_script(self):
        path=self.work/"我的脚本.py"
        path.write_text('from botkit import sites, terrain\n'
                        'def act(s):\n'
                        '    assert "other" not in s and "enemy_actions" not in s\n'
                        '    assert terrain(radius=1)["width"]==3\n'
                        '    print("日志")\n'
                        '    return [{"cmd":"use","actor":1}] if not s["tick"] else []\n',encoding="utf-8")
        self.league("duel","--bot",path,"--rival",path)
        self.assertEqual(self.records()[0]["accepted"],1)

    def test_learn(self):
        policy=self.work/"model.json"
        def fit():
            subprocess.run([sys.executable,"-B","-X","utf8",ARENA/"learn.py","--output",policy],
                           check=True,timeout=20,stdout=subprocess.PIPE)
            return json.loads(policy.read_text("utf-8"))
        model=fit()
        self.assertGreater(model["examples"],20)
        self.assertEqual(model["features"],feature_names())
        self.assertNotIn("Hauler",model["weights"])
        self.assertEqual(model,fit())
        self.league("play","--bot","student","--opponent","practice")
        self.assertGreater(self.records()[0]["accepted"],4)

    def test_native_launcher(self):
        run=self.work/"Match-主场"
        self.league("play","--bot","rush","--run-dir",run,"--opponent","hard")
        self.assertTrue((run/"league.log").is_file())
        self.assertTrue((run/"scores.csv").is_file())
        self.assertTrue(list(run.glob("*.tfr")))
        self.league("play","--bot","rush","--run-dir",run,fail=True)
        self.assertEqual(len(self.records()),1)

    def test_tournament(self):
        self.league("tournament","--bots","rush","harbor","student","--maps","bay",
                    "--factions","seawall","--jobs","2","--include-baselines")
        scores=self.records()
        self.assertEqual(len(scores),18)
        scripts=[r for r in scores if r["opponent"]=="external"]
        self.assertEqual(len(scripts),6)
        self.assertEqual(len({(r["bot"],r["rival"],r["side"]) for r in scripts}),6)
        report,=self.work.rglob("report.html")
        html=report.read_text(encoding="utf8")
        self.assertIn("铸潮",html)
        self.assertIn(scores[0]["checksum"],html)
        self.assertNotIn("__PAYLOAD__",html)
        probe=[sys.executable,"-B","-X","utf8",ARENA/"league.py","verify",report.parent,"--exe",EXE]
        self.assertEqual(subprocess.run(probe,capture_output=True,timeout=15).returncode,0)
        first=next(report.parent.glob("*.tfr"))
        first.write_bytes(first.read_bytes()[:-10])
        self.assertNotEqual(subprocess.run(probe,capture_output=True,timeout=15).returncode,0)

    def test_bot_failure(self):
        path=self.work/"bad.py"
        path.write_text('def act(s): return "oops"',encoding="utf-8")
        self.league("play","--bot",path,fail=True)
        path.write_text('def act(s):\n    import time\n    time.sleep(10)',encoding="utf-8")
        self.league("play","--bot",path,"--timeout","0.6",fail=True)


if __name__=="__main__":
    unittest.main()
