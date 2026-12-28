import json
import unittest
from test_engine import Channel, EXE, ROOT


class MCP(unittest.TestCase):
    def setUp(self):
        self.io=Channel()
        self.addCleanup(self.io.close)
        self.n=0

    def rpc(self,method,params=None):
        self.n+=1
        msg={"jsonrpc":"2.0","id":self.n,"method":method}
        if params is not None:msg["params"]=params
        r=self.io.ask(msg)
        self.assertEqual((r["id"],r["jsonrpc"]),(self.n,"2.0"))
        return r

    def init(self):
        info=self.rpc("initialize",dict(protocolVersion="2025-11-25",capabilities={},clientInfo={"name":"竞技测试","version":"1"}))["result"]
        self.assertEqual(info["protocolVersion"],"2025-11-25")
        self.assertIn("tools",info["capabilities"])
        self.io.send({"jsonrpc":"2.0","method":"notifications/initialized"})

    def tool(self,name,error=False,**args):
        r=self.rpc("tools/call",dict(name="arena_"+name,arguments=args))
        result=r["result"]
        self.assertEqual(result["isError"],error,str(result)[:230])
        self.assertEqual(json.loads(result["content"][0]["text"]),result["structuredContent"])
        return result["structuredContent"]

    def test_in_process_bot_manual(self):
        self.init()
        quick = self.tool("help")
        for key, path in (("prompt","PROMPT.md"), ("bot-api","BOT_API.md"), ("starter","bots/starter.py"), ("replay","REPLAY.md")):
            expected = (ROOT/"arena"/path).read_text("utf-8")
            stored = self.rpc("resources/read",dict(uri="tideforge://"+key))["result"]["contents"][0]
            self.assertTrue(stored["text"] == expected, key)
            if key != "bot-api":
                self.assertTrue(self.tool("help",topic=key)["guide"] == expected)
        chapters = {"script":"Python 脚本入口", "mcp":"MCP 工具", "observation":"观察结构",
                    "commands":"命令与战斗规则", "data":"数据字典和空间坐标", "training":"训练与复赛"}
        self.assertEqual(set(quick["topics"]),set(chapters) | {"quick","prompt","starter","replay"})
        self.assertIn("--replay-data",self.tool("help",topic="replay")["guide"])
        for topic, title in chapters.items():
            section = self.tool("help",topic=topic)["guide"]
            self.assertTrue(section.startswith("## "+title))
            self.assertNotIn("\n## ",section)
        self.tool("help",True,topic="../PROMPT.md")
        self.assertFalse(self.tool("status")["active"])

    def test_post_match_review(self):
        import tempfile
        with tempfile.TemporaryDirectory() as folder:
            self.io.close()
            self.io=Channel("--stdio","--record-dir",folder)
            try:
                self.init()
                self.assertIn("arena_replay",{t["name"] for t in self.rpc("tools/list")["result"]["tools"]})
                start=self.tool("new",record=True,limit_seconds=15)
                token=start["match"]
                actor=next(e["id"] for e in start["own"] if e["kind"]=="MCV")
                self.assertEqual(self.tool("replay",True,match=token,tick=0)["error"],"match_active")
                self.tool("step",match=token,tick=0,ticks=200,actions=[dict(cmd="use",actor=actor)])
                end=self.tool("step",match=token,tick=200,ticks=100,actions=[])
                review=self.tool("replay",match=token,tick=300,limit=2)
                self.assertEqual(review["verified_ticks"],end["tick"])
                self.assertEqual(review["checksum"],end["checksum"])
                self.assertEqual(review["frame"]["tick"],300)
                self.assertEqual(len(review["frame"]["units"]),2)
                self.assertEqual(review["next_offset"],2)
                before=self.tool("replay",match=token,tick=0,limit=30)
                self.assertEqual(before["commands"][0]["action"]["cmd"],"use")
                self.assertEqual(len([u for u in before["frame"]["units"] if u["kind"]=="MCV"]),2)
                self.assertNotIn("states",str(before))
                with_actions=self.tool("replay",match=token,tick=40,history=40)
                self.assertTrue(any(e["side"]==0 and e["tick"]==0 and e["event"]=="use" for e in with_actions["frame"]["events"]))
                self.assertEqual(self.tool("status")["tick"],300)
                self.tool("replay",True,match=token,tick=301)
                self.tool("replay",True,match=token,tick=0,path="elsewhere.tfr")
                game=self.tool("new",record=False,limit_seconds=1)
                self.tool("step",match=game["match"],tick=0,actions=[])
                self.assertEqual(self.tool("replay",True,match=game["match"],tick=0)["error"],"not_recorded")
                self.tool("replay",True,match=token,tick=0)
            finally:
                self.io.close()

    def test_protocol(self):
        self.assertEqual(self.io.ask("{")["error"]["code"],-32700)
        self.assertEqual(self.io.ask("[]")["error"]["code"],-32600)
        self.assertIn("error",self.rpc("tools/list"))
        self.init()
        self.assertEqual(self.rpc("ping")["result"],{})
        self.assertEqual(self.rpc("no/such/thing")["error"]["code"],-32601)
        tools=self.rpc("tools/list")["result"]["tools"]
        self.assertIn("arena_step",{t["name"] for t in tools})
        self.assertGreaterEqual(len(tools),9)
        self.assertFalse(any("exec" in t["name"] for t in tools))
        self.assertEqual(self.rpc("tools/call",{"name":"run_script"})["error"]["code"],-32602)
        resources=self.rpc("resources/list")["result"]["resources"]
        self.assertIn("tideforge://guide",{r["uri"] for r in resources})
        self.assertIn("tideforge://benchmarks",{r["uri"] for r in resources})
        ref=self.tool("baselines")["reference"]
        self.assertEqual(ref["games"],112)
        # Fixtures 77–80, from the challenger's perspective. The built-in
        # opponent wins #77, rush wins #78, both straits reach the limit.
        self.assertEqual(ref["records"]["rush"]["native"]["impossible"],[1,2,1])
        fixtures=(ROOT/"arena/benchmarks/scores.jsonl").read_text("utf-8").splitlines()
        outcomes={m["number"]:m["result"] for m in map(json.loads,fixtures)
                  if m["bot"]=="rush" and m["opponent"]=="impossible"}
        self.assertEqual(outcomes,{77:"loss",78:"win",79:"draw",80:"draw"})
        self.assertEqual(ref,json.loads((ROOT/"arena/benchmarks/summary.json").read_text("utf-8")))
        self.assertIn("tideforge://protocols",{r["uri"] for r in resources})
        for x in resources:
            data=self.rpc("resources/read",dict(uri=x["uri"]))["result"]["contents"][0]
            self.assertEqual(data["uri"],x["uri"])
            if data["mimeType"]=="application/json":json.loads(data["text"])
        self.assertIn("error",self.rpc("resources/read",dict(uri="file:///invalid")))
        self.assertEqual(self.rpc("resources/templates/list")["result"]["resourceTemplates"],[])

    def test_legacy_versions(self):
        info=self.rpc("initialize",dict(protocolVersion="2025-06-18",capabilities={},clientInfo={"name":"test","version":"1"}))["result"]
        self.assertEqual(info["protocolVersion"],"2025-06-18")

    def test_discovery(self):
        meta={"_meta":{"io.modelcontextprotocol/protocolVersion":"2026-07-28"}}
        info=self.rpc("server/discover",meta)["result"]
        self.assertIn("2026-07-28",info["supportedVersions"])
        self.assertTrue(self.rpc("tools/list",meta)["result"]["tools"])
        self.assertEqual(self.rpc("tools/list",{"_meta":{"io.modelcontextprotocol/protocolVersion":"2099-01-01"}})["error"]["code"],-32022)

    def test_bot(self):
        self.init()
        self.tool("new",error=True,opponent="external")
        self.tool("new",error=True,record="D:\\test")
        s=self.tool("new",opponent="impossible",map="bay",faction="gale")
        m=s["match"]
        self.tool("observe",error=True,match=m,side=1)
        tank=next(u for u in s["own"] if u["kind"]=="Tank")
        s=self.tool("step",match=m,tick=0,ticks=1,actions=[dict(cmd="use",actor=tank["id"])])
        self.assertTrue(next(u for u in s["own"] if u["kind"]=="Tank")["alternate"])
        self.tool("step",error=True,match=m,tick=0,ticks=1,actions=[])
        self.assertEqual(self.tool("observe",match=m)["tick"],1)
        grid=self.tool("terrain",match=m,center=s["home"],radius=5)
        self.assertEqual(len(grid["terrain"]),11)
        self.assertEqual(grid["visible"][5][5],"1")
        self.assertTrue(self.tool("close",match=m)["ok"])

    def test_field_protocols(self):
        self.init()
        sheet = self.tool("rules", section="protocols")["protocols"]
        self.assertEqual(sheet["thresholds"], [0,900,2100,3600,5400])
        self.assertEqual(len(sheet["nodes"]), 18)
        specs = {node["id"]: node for node in sheet["nodes"]}
        self.assertEqual(specs["survey"]["parent"], "aviation")
        self.assertEqual(specs["aviation"]["effect"]["extra_bombs"], 1)
        self.assertEqual(specs["racks"]["effect"]["extra_bombs"], 2)
        self.assertTrue({"unlock", "support"} <= set(self.tool("rules", section="actions")["actions"]))
        s = self.tool("new", faction="seawall", opponent="practice", map="bay")
        m = s["match"]
        self.assertEqual(s["protocols"]["points"],1)
        self.assertEqual(s["protocols"]["learnable"],["hull","aviation","recovery"])
        self.assertFalse(s["enemy"])
        s = self.tool("step",match=m,tick=0,ticks=100,actions=[
            dict(cmd="unlock",protocol=p) for p in ("survey","racks","garbage","aviation","aviation")])
        self.assertEqual([r["ok"] for r in s["results"]],[False,False,False,True,False])
        self.assertEqual(s["protocols"]["learned"],["aviation"])
        while s["tick"]<3000:
            s=self.tool("step",match=m,tick=s["tick"],ticks=100,view="summary",actions=[])
        self.assertGreaterEqual(s["protocols"]["points"],1)
        self.assertIn("survey",s["protocols"]["learnable"])
        recon = dict(cmd="support",protocol="survey",at=s["enemy_home"])
        s = self.tool("step",match=m,tick=s["tick"],ticks=1,actions=[
            dict(cmd="unlock",protocol="survey"),recon,recon])
        self.assertEqual([r["ok"] for r in s["results"]],[True,True,False])
        self.assertTrue(s["enemy"])
        self.assertTrue(any(u["in_vision"] for u in s["enemy"]))
        self.assertGreater(s["protocols"]["cooldowns"]["survey"],40)
        self.assertEqual(s["protocol_fields"][0]["id"],"survey")
        self.assertNotIn("enemy_protocols",s)
        self.assertTrue(self.tool("close",match=m)["ok"])

    def test_compact_and_inspect(self):
        self.init()
        s=self.tool("new",view="summary")
        m=s["match"]
        self.assertEqual(s["groups"]["own"]["MCV"]["ids"],[1])
        self.assertNotIn("enemy",s)
        tank=s["groups"]["own"]["Tank"]["ids"][0]
        self.assertEqual(self.tool("inspect",match=m,actor=tank)["unit"]["kind"],"Tank")
        self.assertEqual(self.tool("inspect",match=m,actor=tank)["targets"],[])
        self.assertFalse(self.tool("inspect",match=m,actor=999,error=True)["ok"])
        s=self.tool("step",match=m,tick=0,ticks=100,view="summary",actions=[
            {"cmd":"use","actor":1},{"cmd":"move","units":[s["groups"]["own"]["Scout"]["ids"][0]],"at":[29,-9]}])
        self.assertEqual(s["groups"]["own"]["Base"]["ids"],[1])
        s=self.tool("step",match=m,tick=100,ticks=12,view="summary",actions=[])
        contacts=self.tool("inspect",match=m,actor=tank)["targets"]
        self.assertGreater(len(contacts),0)
        self.assertIn("direct",contacts[0])
        enemy=contacts[0]["id"]
        self.assertNotIn("order",self.tool("units",match=m,team="enemy",ids=[enemy])["units"][0])
        self.assertFalse(self.tool("inspect",match=m,actor=enemy,error=True)["ok"])
        view=self.tool("units",match=m,team="own",kind="Rifle",offset=2,limit=1)
        self.assertEqual((view["total"],len(view["units"])),(4,1))

    def test_parse_limits(self):
        self.init()
        for line in (" "*1100000, "["*128+"0"+"]"*128, "null", '{"jsonrpc": "2.0", "method": false}'):
            self.assertIn("error",self.io.ask(line))
            self.assertEqual(self.rpc("ping")["result"],{})

    def test_catalog(self):
        self.init()
        self.assertEqual(self.tool("rules",section="unit",faction="gale",kind="Hero")["unit"]["resist"],4)
        self.assertEqual(len(self.tool("rules",section="damage")["damage"]),22)
        self.assertEqual(len(self.tool("rules",section="roster",faction="seawall")["roster"]),51)
        self.assertEqual(self.tool("rules",section="map",map="strait")["map"]["bases"][0],[-174,26])
        self.assertIn("train",self.tool("rules",section="actions")["actions"])
        self.tool("rules",error=True,section="unit",kind="None")


if __name__ == "__main__":
    unittest.main()
