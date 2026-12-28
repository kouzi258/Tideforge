"""Black-box tests of the exact native process distributed to bot authors."""
import json
import os
from pathlib import Path
import subprocess
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
EXE = Path(os.environ.get("TIDEFORGE_MCP", ROOT / "build/Release/TideforgeMCP.exe")).resolve()


class Channel:
    def __init__(self, *args):
        self.p = subprocess.Popen([EXE, *args], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                  encoding="utf-8", errors="strict")

    def send(self, msg):
        self.p.stdin.write((msg if isinstance(msg, str) else json.dumps(msg)) + "\n")
        self.p.stdin.flush()

    def ask(self, msg):
        self.send(msg)
        line = self.p.stdout.readline()
        assert line, f"bridge stopped: {self.p.poll()}"
        return json.loads(line)

    def close(self):
        self.p.stdin.close()
        ret = self.p.wait(timeout=10)
        self.p.stdout.close()
        assert ret == 0, ret


class Engine(unittest.TestCase):
    def setUp(self):
        self.bridge = Channel("--engine")
        self.addCleanup(self.bridge.close)

    def raw(self, op, **kwargs):
        return self.bridge.ask(dict(op=op, args=kwargs))

    def call(self, op, **kwargs):
        data = self.raw(op, **kwargs)
        self.assertTrue(data.get("ok"), str(data)[:300])
        return data

    def start(self, **kwargs):
        self.s = self.call("new", **kwargs)
        return self.s

    def step(self, *actions, ticks=20, **kwargs):
        self.s = self.call("step", match=self.s["match"], tick=self.s["tick"],
                           ticks=ticks, actions=actions, **kwargs)
        return self.s

    def test_blitz_rules_both_seats(self):
        obs=self.start(blitz=True,opponent="external",view="full")
        self.assertTrue(obs["blitz"] and obs["auto_reinforce"] and obs["economy"]["unlimited"])
        self.assertEqual((obs["technology"],obs["economy"]["pop"],obs["holdings"],obs["protocols"]["points"]),(3,43,16,3))
        self.assertEqual(sum(u["kind"]=="Airfield" for u in obs["own"]),2)
        self.assertFalse(any(u["kind"] in ("Refinery","Hauler","Plant") for u in obs["own"]))
        now=self.step(dict(cmd="reinforce",enabled=False),dict(cmd="train",kind="Siege"),
                      dict(cmd="train",kind="Refinery"),dict(cmd="reinforce",enabled="no"),ticks=1,enemy_actions=[])
        self.assertEqual([r["ok"] for r in now["results"]],[True,True,False,False],now["results"])
        self.assertFalse(now["auto_reinforce"])
        self.assertEqual(now["economy"]["cash"],0)
        self.assertTrue(self.call("observe",match=now["match"],side=1)["auto_reinforce"])
        self.start(replace=True)
        standard=self.step(dict(cmd="reinforce",enabled=False),ticks=1)
        self.assertFalse(standard.get("blitz",False))
        self.assertFalse(standard["results"][0]["ok"])
        self.assertEqual(standard["economy"]["cash"],4000)

    def test_command_vehicle_deployment_and_life(self):
        obs=self.start(opponent="external",view="full")
        rig=next(u for u in obs["own"] if u["kind"]=="MCV")
        self.assertEqual(obs["holdings"],1)
        self.assertTrue(rig["keeps_in_play"])
        opts=dict(match=obs["match"],kind="Base",actor=rig["id"])
        local=self.call("sites",**opts,limit=1)["sites"]
        self.assertEqual(local,[rig["at"]])
        other=next(u for u in obs["own"] if u["kind"]=="Tank")
        self.assertFalse(self.raw("sites",**{**opts,"actor":other["id"]})["ok"])
        for expected in ["Base","MCV"]:
            next_obs=self.step(dict(cmd="use",actor=rig["id"]),ticks=64,enemy_actions=[])
            current=next(u for u in next_obs["own"] if u["id"]==rig["id"])
            self.assertEqual(current["kind"],expected)
            self.assertEqual(next_obs["holdings"],1)
            self.assertFalse(next_obs["terminated"])

    def test_static_land_regions_are_public_without_contacts(self):
        s=self.start(map="strait",opponent="external")
        def region(pt):
            grid=self.call("terrain",match=s["match"],center=pt,radius=1)
            self.assertEqual(len(grid["land_regions"]),grid["height"])
            return next((idx for x0,x1,idx in grid["land_regions"][1] if x0<=pt[0]<=x1),0)
        mainland=region(s["home"])
        self.assertGreater(mainland,0)
        self.assertEqual(mainland,region(s["enemy_home"]))
        self.assertNotEqual(mainland,region([117,-143]))
        self.assertGreater(region([117,-143]),0)
        self.assertEqual(region([214,-54]),0)
        self.assertEqual(s["enemy"],[])

    def test_industry_investments(self):
        for team in ("seawall","gale"):
            for kind,cost in {"Barracks":500,"Factory":2000,"Airfield":1200,
                              "Academy":2500,"Lab":3200,"Refinery":2500}.items():
                with self.subTest(team=team,kind=kind):
                    unit=self.call("rules",section="unit",faction=team,kind=kind)["unit"]
                    self.assertEqual(unit["cost"],cost)

    def test_protocols_are_seat_scoped(self):
        s = self.start(opponent="external", faction="seawall", enemy_faction="gale", map="strait")
        target = s["enemy_home"]
        s = self.step(dict(cmd="unlock",protocol="hull"),ticks=100,
                      enemy_actions=[dict(cmd="unlock",protocol="racks")])
        self.assertEqual(s["protocols"]["learned"],["hull"])
        self.assertEqual(s["other"]["protocols"]["learned"],["racks"])
        self.assertEqual(s["enemy"],[])
        while s["tick"]<3000:
            s=self.step(ticks=200,enemy_actions=[])
        s=self.step(dict(cmd="unlock",protocol="dome"),
                    dict(cmd="support",protocol="dome",at=target),
                    ticks=1,enemy_actions=[dict(cmd="unlock",protocol="flare"),
                                           dict(cmd="support",protocol="flare",at=target)])
        self.assertEqual([r["ok"] for r in s["results"]],[True,False])
        self.assertEqual([r["ok"] for r in s["other"]["results"]],[True,True])
        self.assertEqual(s["protocols"]["cooldowns"]["dome"],0)
        self.assertEqual(s["protocol_fields"],[])
        self.assertEqual(s["other"]["protocol_fields"][0]["id"],"flare")
        s=self.step(dict(cmd="support",protocol="dome",at=s["home"]),ticks=1,enemy_actions=[])
        self.assertEqual(s["protocol_fields"][0]["id"],"dome")
        self.assertEqual([p["id"] for p in s["other"]["protocol_fields"]],["flare"])

    def test_veterancy_uses_unit_cost(self):
        self.start(opponent="external", view="full")
        s = self.step(ticks=20,enemy_actions=[],view="full")
        for state in (s, s["other"]):
            rookie = next(u for u in state["own"] if u["kind"] == "Rifle")
            tank = next(u for u in state["own"] if u["kind"] == "Tank")
            self.assertEqual((rookie["xp"],rookie["kill_value"],rookie["next_rank_value"]), (0,0,241))
            self.assertEqual(tank["next_rank_value"],1741)
            self.assertNotIn("stars",rookie)
            self.assertEqual(state["protocols"]["xp"],6)
            self.assertEqual(state["protocols"]["points"],1)

    def test_economy(self):
        s = self.start(map="bay", faction="seawall", opponent="standard")
        self.assertEqual((s["tick"],s["side"],s["enemy"],s["economy"]["cash"]), (0,0,[],4000))
        self.assertEqual(s["home"], [-36,11])
        core = next(u["id"] for u in s["own"] if u["kind"] == "MCV")
        self.assertTrue(self.step(dict(cmd="use",actor=core), ticks=90)["results"][0]["ok"])
        s = self.step(dict(cmd="train",kind="Refinery",actor=core), ticks=200)
        self.assertTrue(s["results"][0]["ok"], s["results"])
        if next(u for u in s["own"] if u["id"]==core)["queue"][0]["progress"] < 1:
            s = self.step(ticks=180)
        loc = self.call("sites",match=s["match"],kind="Refinery",near=[-40,-10])["sites"][0]
        s = self.step(dict(cmd="place",actor=core,at=loc),ticks=180)
        self.assertTrue(s["results"][0]["ok"],s["results"])
        self.assertIn("Hauler",[u["kind"] for u in s["own"]])
        self.assertGreater(self.step(ticks=200)["economy"]["earned"],0)

    def test_validation(self):
        s = self.start()
        m = s["match"]
        self.assertFalse(self.raw("new")["ok"])
        for args in [dict(ticks=-3),dict(ticks=201),dict(tick=42),dict(match="bad"),
                     dict(ticks=1.5),dict(extra=True),dict(actions=[{}]*65),dict(enemy_actions=[])]:
            base = dict(match=m,tick=0,ticks=20,actions=[])
            self.assertFalse(self.raw("step",**(base|args))["ok"],args)
        self.assertEqual(self.call("observe",match=m)["tick"],0)
        u=s["own"][1]["id"]
        bad = [dict(cmd="move",units=[u,u],at=[0,0]),dict(cmd="use",actor=999),
               dict(cmd="train",kind="Hero"),dict(cmd="attack",units=[u],target=999),
               dict(cmd="move",units=[u],at=[10000,0]),dict(cmd="use",actor=u,noise=5),
               dict(cmd="train",kind="Rifle",actor=u),dict(cmd="sell",actor=-1),
               dict(cmd="move",units=[u],at=[None,0]),dict(cmd="attack",units=[u],target=u)]
        s=self.step(*bad,dict(cmd="advance",units=[u],at=[0,0]),ticks=1)
        self.assertEqual([r["ok"] for r in s["results"]],[False]*len(bad)+[True],s["results"])
        self.assertEqual(s["economy"]["cash"],4000)
        self.assertFalse(self.raw("step",match=m,tick=0,actions=[])["ok"])
        n = self.start(replace=True)
        self.assertNotEqual(m,n["match"])
        self.assertFalse(self.raw("observe",match=m)["ok"])

    def test_external_and_timeout(self):
        s=self.start(opponent="external",limit_seconds=10,map="strait",faction="gale")
        t=self.call("observe",match=s["match"],side=1)
        self.assertEqual((s["enemy"], t["enemy"]),([],[]))
        self.assertEqual(t["home"], s["enemy_home"])
        self.assertNotIn("enemy_economy",s)
        deploy=lambda v:dict(cmd="use",actor=next(u["id"] for u in v["own"] if u["kind"]=="MCV"))
        s=self.step(deploy(s),enemy_actions=[deploy(t)],ticks=100)
        self.assertEqual(s["other"]["side"],1)
        for q in [s,s["other"]]:
            self.assertIn("Base",[u["kind"] for u in q["own"]])
        s=self.step(ticks=150,enemy_actions=[])
        self.assertEqual((s["tick"],s["terminated"],s["truncated"],s["reward"],s["result"]),(200,False,True,0,"draw"))
        self.assertFalse(self.raw("step",match=s["match"],tick=200,actions=[])["ok"])

    def test_cooldown_boundary(self):
        s=self.start(opponent="external")
        rocket=next(u["id"] for u in s["own"] if u["kind"]=="Rocket")
        use=dict(cmd="use",actor=rocket)
        self.assertTrue(self.step(use,ticks=200,enemy_actions=[])["results"][0]["ok"])
        s=self.step(ticks=180,enemy_actions=[])
        ready=next(u["cooldown"] for u in s["own"] if u["id"]==rocket)==0
        s=self.step(use,ticks=1,enemy_actions=[])
        self.assertEqual(ready,s["results"][0]["ok"])
        if not ready:
            self.assertTrue(self.step(use,ticks=1,enemy_actions=[])["results"][0]["ok"])

    def test_orders_and_hidden_target(self):
        s=self.start(opponent="external",map="bay",faction="seawall")
        scout=next(u["id"] for u in s["own"] if u["kind"]=="Scout")
        s=self.step(dict(cmd="patrol",units=[scout],at=[-20,1]),
                    dict(cmd="move",units=[scout],at=[-18,0],queue=True),
                    dict(cmd="undo",units=[scout]),dict(cmd="stop",units=[scout]),
                    dict(cmd="move",units=[scout],at=[21,-8]),ticks=112,enemy_actions=[])
        self.assertTrue(all(v["ok"] for v in s["results"]),s["results"])
        self.assertGreater(len(s["enemy"]),0)
        victim=s["enemy"][0]["id"]
        for e in s["enemy"]:
            self.assertTrue({"order","target","queue","cooldown","cargo","engaged","shot_cd"}.isdisjoint(e))
        s=self.step(dict(cmd="move",units=[scout],at=[-40,10]),ticks=190,enemy_actions=[])
        self.assertNotIn(victim,[u["id"] for u in s["enemy"]])
        tank=next(u["id"] for u in s["own"] if u["kind"]=="Tank")
        s=self.step(dict(cmd="attack",units=[tank],target=victim),
                    dict(cmd="attack",units=[tank],target=99999),enemy_actions=[])
        self.assertEqual(s["results"][0],s["results"][1])
        self.assertEqual(s["results"][0]["error"],"target_unavailable")

    def test_invisible_construction(self):
        cases=[]
        for deploy in (False,True):
            s=self.start(opponent="external",map="bay",replace=True)
            ms=s["match"]
            self.step(dict(cmd="use",actor=1),ticks=100,
                      enemy_actions=[dict(cmd="use",actor=1)] if deploy else [])
            if deploy:
                self.step(ticks=200,enemy_actions=[dict(cmd="train",kind="Plant")])
                site=self.call("sites",match=ms,side=1,kind="Plant")["sites"][0]
                self.step(ticks=100,enemy_actions=[dict(cmd="place",actor=1,at=site)])
            else:
                self.step(ticks=200,enemy_actions=[])
                self.step(ticks=100,enemy_actions=[])
            obs=self.call("observe",match=ms)
            obs.pop("match")
            cases.append([obs,self.call("terrain",match=ms,center=[36,-11]),self.call("sites",match=ms,kind="Refinery")])
        self.assertEqual(cases[0],cases[1])

    def test_mining_and_defense_lanes(self):
        for stage in ("bay", "strait"):
            s=self.start(opponent="external", map=stage,replace=True)
            info=self.call("rules",section="map",map=stage)["map"]
            stations=[f for f in info["facilities"] if f["service"]=="supply"]
            self.assertEqual(info["stations"],[f["at"] for f in stations])
            self.assertEqual((len(stations),sum(f["sea"] for f in stations)),(3,2))
            self.assertEqual({m["value"] for m in s["mines"]}, {250})
            self.assertEqual(len({tuple(m["pad"]) for m in s["mines"]}),len(s["mines"]))
            self.step(dict(cmd="use",actor=1),ticks=90,enemy_actions=[])
            s=self.step(dict(cmd="train",kind="Refinery",actor=1),
                        dict(cmd="train",kind="Wall",actor=1),
                        dict(cmd="train",kind="Plant",actor=1),
                        ticks=200,enemy_actions=[])
            self.assertEqual([r["ok"] for r in s["results"]],[True,True,False])
            core=next(u for u in s["own"] if u["kind"]=="Base")
            self.assertEqual([(job["lane"],job["progress"]) for job in core["queue"]],
                             [("main",1),("defense",1)])
            m=s["mines"][0]
            wall=self.call("sites",match=s["match"],kind="Wall")["sites"][0]
            s=self.step(dict(cmd="place",actor=1,kind="Wall",at=wall),
                        dict(cmd="place",actor=1,kind="Refinery",at=m["at"]),
                        dict(cmd="place",actor=1,kind="Refinery",at=m["pad"]),
                        ticks=200,enemy_actions=[])
            self.assertEqual([r["ok"] for r in s["results"]],[True,False,True],s["results"])
            self.assertEqual(s["economy"]["earned"],0)
            ref=next(u for u in s["own"] if u["kind"]=="Refinery")
            self.assertEqual(ref["worker"],next(u["id"] for u in s["own"] if u["kind"]=="Hauler"))
            truck=next(u for u in s["own"] if u["kind"]=="Hauler")
            self.assertIsInstance(truck["can_toggle_beacon"],bool)
            self.assertFalse(truck.get("keeps_in_play",False))
            for trip in range(1,7):
                s=self.step(ticks=200,enemy_actions=[])
                self.assertEqual(s["economy"]["earned"],250*trip)

    def test_queue_and_power(self):
        self.start(opponent="external")
        self.step(dict(cmd="use",actor=1),ticks=90,enemy_actions=[])
        s=self.step(dict(cmd="train",kind="Plant",actor=1),dict(cmd="cancel",actor=1),
                    dict(cmd="train",kind="Factory"),dict(cmd="train",kind="Plant",actor=1),
                    ticks=150,enemy_actions=[])
        self.assertEqual([r["ok"] for r in s["results"]],[True,True,False,True])
        self.assertEqual(s["economy"]["cash"],4000-440)
        at=self.call("sites",match=s["match"],kind="Plant")["sites"][0]
        s=self.step(dict(cmd="place",actor=1,at=at),ticks=65,enemy_actions=[])
        building=next(u for u in s["own"] if u["kind"]=="Plant")
        self.assertEqual(s["economy"]["power"],58)
        s=self.step(dict(cmd="sell",actor=building["id"]),ticks=10,enemy_actions=[])
        self.assertEqual(s["economy"]["cash"],4000-220)
        self.assertEqual(s["economy"]["power"],18)

    def test_baseline_contract(self):
        definitions = self.call("baselines")["baselines"]
        expected = ["practice","standard","hard","impossible","impossible_full","impossible_attack"]
        self.assertEqual([b["id"] for b in definitions], expected)
        self.assertTrue(definitions[3]["scripted_showmanship"])
        for rival in definitions[4:]:
            self.assertFalse(rival["scripted_showmanship"])
        for opp in expected:
            s=self.start(opponent=opp,replace=True)
            self.assertFalse(self.raw("observe",match=s["match"],side=1)["ok"])
            self.assertEqual(self.step(ticks=100)["tick"],100)


if __name__ == "__main__":
    unittest.main()
