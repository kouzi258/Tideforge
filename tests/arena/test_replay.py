import json
import os
import subprocess
from pathlib import Path
import tempfile
import unittest
from test_engine import Channel, EXE


class Replays(unittest.TestCase):
    def setUp(self):
        d=tempfile.TemporaryDirectory(prefix="铸潮 录像 ")
        self.addCleanup(d.cleanup)
        self.dir=Path(d.name)

    def record(self,external=False,interrupt=False):
        p=Channel("--engine","--record-dir",self.dir)
        self.addCleanup(p.close)
        s=p.ask(dict(op="new",args=dict(opponent="external" if external else "hard",
            record=True,labels=["A · 先锋","B · 防御"],limit_seconds=20)))
        assert s.get("ok"),s
        path=self.dir/s["replay"]
        self.assertTrue(path.is_file())
        self.assertTrue(path.is_relative_to(self.dir))
        self.assertNotIn("checksum",s)
        self.assertNotIn("native_plan",s)
        self.assertNotIn("field_screen",s)
        while s["result"]=="playing":
            actions=[dict(cmd="use",actor=1)] if s["tick"]==0 else []
            args=dict(match=s["match"],tick=s["tick"],ticks=85,actions=actions)
            if external:args["enemy_actions"]=actions
            s=p.ask(dict(op="step",args=args))
            self.assertTrue(s["ok"],s)
            if interrupt:
                p.ask(dict(op="close",args={"match":s["match"]}))
                break
        return path,s

    def verify(self,path,ok=True):
        p=subprocess.run([EXE,"--verify-replay",path],capture_output=True,encoding="utf-8",timeout=15)
        self.assertEqual(p.returncode==0,ok,p.stdout+p.stderr)
        return json.loads(p.stdout)

    def test_reproducible(self):
        for external in (False,True):
            path,s=self.record(external)
            v=self.verify(path)
            self.assertEqual((v["tick"],v["checksum"],v["result"]),(400,s["checksum"],"draw"))
            self.assertEqual(self.record(external)[1]["checksum"],s["checksum"])

    def test_opening_is_replay_only_and_stable(self):
        path, end = self.record()
        header, tail = path.read_bytes().split(b"\n", 1)
        start = json.loads(header)
        self.assertIs(start["field_screen"], True)
        chosen = start["native_plan"]
        self.assertIn(chosen, (1, 2, 3, 4))
        self.assertNotIn("native_plan", start["config"])
        other, _ = self.record()
        self.assertEqual(json.loads(other.read_bytes().splitlines()[0])["native_plan"], chosen)
        data, rows = self.export(path, "world", "200")
        self.assertEqual(rows[0]["record"]["native_plan"], chosen)
        rich=self.dir/"原生开局.jsonl"
        rich.write_bytes(data.encode("utf8"))
        self.assertEqual(self.verify(rich)["checksum"], end["checksum"])
        altered=self.dir/"错误开局.tfr"
        before=start.copy()
        del before["field_screen"]
        altered.write_bytes(json.dumps(before).encode("utf8")+b"\n"+tail)
        self.verify(altered,False)
        for value in (None,0,1+chosen%4,5):
            changed=start.copy()
            if value is None:
                del changed["native_plan"]
            else:
                changed["native_plan"]=value
            altered.write_bytes(json.dumps(changed).encode("utf8")+b"\n"+tail)
            self.verify(altered,False)
        path,_=self.record(True)
        self.assertNotIn("native_plan",json.loads(path.read_bytes().splitlines()[0]))
        self.assertNotIn("field_screen",json.loads(path.read_bytes().splitlines()[0]))

    def test_tick_integrity_and_receipts(self):
        path,s=self.record(True)
        rows=list(map(json.loads,path.read_text("utf8").splitlines()))
        self.assertEqual(rows[0]["format"],"tideforge.orders/2")
        self.assertEqual(rows[0]["tick_rate"],20)
        self.assertEqual(sum(len(b["states"])//16 for b in rows[1:-1]),s["tick"])
        self.assertTrue(rows[1]["results"][0]["ok"])
        self.assertTrue(rows[1]["enemy_results"][0]["ok"])
        self.assertEqual(self.verify(path)["verified_ticks"],400)
        # A single changed state must be detected at that frame, before the footer.
        original=rows[2]["states"]
        at=16*8
        rows[2]["states"]=original[:at]+("a" if original[at]!="a" else "b")+original[at+1:]
        altered=self.dir/"offset.tfr"
        altered.write_text("".join(json.dumps(r,ensure_ascii=False,separators=(",",":"))+"\n" for r in rows),"utf8")
        failure=self.verify(altered,False)
        self.assertEqual(failure["error"],"frame_mismatch")
        self.assertIn("94",failure["message"])

    def export(self, path, *args):
        cmd = [EXE, "--replay-data", path, *args]
        p = subprocess.run(cmd, capture_output=True, encoding="utf-8", timeout=20)
        self.assertEqual(p.returncode, 0, p.stderr)
        return p.stdout, list(map(json.loads, p.stdout.splitlines()))

    def test_world_data_is_a_replay(self):
        path,s = self.record(True)
        data,rows = self.export(path,"world","20")
        self.assertEqual(rows[0]["format"],"tideforge.frames/1")
        self.assertEqual(rows[0]["tick_rate"],20)
        self.assertTrue(rows[0]["map"]["mines"])
        frames = [r for r in rows if r["type"]=="frame"]
        self.assertEqual([f["tick"] for f in frames],list(range(0,401,20)))
        self.assertEqual(len(frames[0]["sides"]),2)
        first=[e for e in frames[0]["units"] if e["kind"]=="MCV"]
        self.assertEqual({e["side"] for e in first},{0,1})
        decisions=[r for r in rows if r["type"]=="decision"]
        self.assertEqual([r["tick"] for r in decisions],[0,85,170,255,340])
        self.assertEqual([r["priority"] for r in decisions],[0,1,0,1,0])
        for c in decisions[0]["commands"]:
            u=next(e for e in first if e["side"]==c["side"])
            self.assertEqual(c["action"],{"cmd":"use","actor":1})
            self.assertEqual(c["world_actor"],u["id"])
            self.assertTrue(c["result"]["ok"])
            self.assertEqual(len(u["at"]),2)
        self.assertEqual(len(decisions[0]["commands"]),2)
        self.assertEqual(len([e for e in frames[-1]["units"] if e["kind"]=="Base"]),2)
        events=[e for f in frames for e in f["events"]]
        self.assertEqual({e["side"] for e in events if e["event"]=="transform"},{0,1})
        self.assertEqual(rows[-1]["record"]["end"]["checksum"],s["checksum"])
        rich=self.dir/"全局回放.jsonl"
        rich.write_bytes(data.encode())
        self.assertEqual(self.verify(rich),self.verify(path))
        rich.write_bytes(data.replace('"hp":','"edited_hp":',1).encode())
        self.assertEqual(self.verify(rich,False)["error"],"data_mismatch")
        _,full=self.export(path)
        self.assertEqual(sum(r["type"]=="frame" for r in full),401)

    def test_native_commands_and_short_last_interval(self):
        path,_=self.record(False)
        data,rows=self.export(path,"world","37")
        frames=[f for f in rows if f["type"]=="frame"]
        self.assertEqual(frames[-1]["tick"],400)
        self.assertTrue(any(e["side"]==1 and e["event"]=="train" for f in frames for e in f["events"]))
        rich=self.dir/"native.jsonl"
        rich.write_bytes(data.encode())
        self.assertEqual(self.verify(rich),self.verify(path))
        bad=subprocess.run([EXE,"--replay-data",path,"red"],capture_output=True,encoding="utf-8",timeout=20)
        self.assertNotEqual(bad.returncode,0)
        self.assertIn("native_seat",bad.stderr)

    def test_training_data_hides_opponent(self):
        path,_=self.record(True)
        for seat,view in enumerate(("blue","red")):
            data,rows=self.export(path,view)
            self.assertEqual(len(rows),5)
            self.assertEqual(rows[0]["observation"]["side"],seat)
            self.assertEqual(rows[0]["observation"]["enemy"],[])
            self.assertEqual(rows[0]["actions"],[dict(cmd="use",actor=1)])
            self.assertEqual(rows[0]["next_observation"],rows[1]["observation"])
            self.assertEqual(rows[0]["results"],rows[1]["observation"]["results"])
            self.assertEqual(rows[-1]["next_observation"]["checksum"],self.verify(path)["checksum"])
            self.assertEqual(rows[-1]["next_observation"]["decisions"],len(rows))
            self.assertNotIn("enemy_actions",data)
            self.assertNotIn("world_actor",data)
            self.assertTrue(rows[-1]["truncated"])
            self.assertEqual(rows[-1]["next_observation"]["tick"],400)
            side=self.dir/"seat.steps.jsonl"
            side.write_bytes(data.encode())
            self.assertEqual(self.verify(side,False)["error"],"perspective_only")

    def test_lookup_exact_tick_and_atomic_export(self):
        import sys
        script=Path(__file__).resolve().parents[2]/"arena"/"replay.py"
        path,s=self.record(True)
        def run(*args,ok=True):
            p=subprocess.run([sys.executable,"-B","-X","utf8",script,*args,"--exe",EXE],
                capture_output=True,encoding="utf-8",timeout=30)
            self.assertEqual(p.returncode==0,ok,p.stderr)
            return p.stdout
        target=self.dir/"世界.jsonl"
        run("export",path,"--out",target,"--every","40")
        self.assertEqual(self.verify(target)["checksum"],s["checksum"])
        run("export",path,"--out",target,ok=False)
        item=json.loads(run("show",target,"--tick","13","--history","13","--unit","1","--json"))
        self.assertEqual(item["frame"]["tick"],13)
        self.assertEqual([e["id"] for e in item["frame"]["units"]],[1])
        self.assertEqual(item["commands"][0]["action"]["cmd"],"use")
        self.assertEqual(item["verified_ticks"],400)
        self.assertIn("Base",run("show",path,"--tick","255","--kind","Base"))
        out=self.dir/"red.steps.jsonl"
        run("export",path,"--view","red","--out",out)
        self.assertEqual(json.loads(out.read_text("utf8").splitlines()[0])["observation"]["side"],1)
        broken=self.dir/"half.tfr"
        broken.write_bytes(path.read_bytes()[:-30])
        run("export",broken,"--out",target,"--replace",ok=False)
        self.assertEqual(self.verify(target)["checksum"],s["checksum"])
        run("export",target,"--out",target,"--replace",ok=False)
        run("show",path,"--tick","401",ok=False)

    def test_interrupt(self):
        path,s=self.record(interrupt=True)
        self.assertEqual(self.verify(path)["result"],"interrupted")

    def test_corruption(self):
        path,_=self.record()
        data=path.read_text(encoding="utf-8")
        for i,bad in enumerate((data[:data.rfind("\n",0,-1)],data.replace('"use"','"sell"',1),
                               data.replace('"tick":0','"tick":1',1),data+"{}\n",data[:36])):
            broken=self.dir/f"broken{i}.tfr"
            broken.write_text(bad,encoding="utf-8")
            self.assertFalse(self.verify(broken,False)["ok"])


if __name__=="__main__":
    unittest.main()
