"""Create the offline Blitz match index from the four published schedules."""
from pathlib import Path
import json, sys

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "arena/blitz"
SCHEDULES = {"cup":24, "cup-fast":24, "native":16, "native-fast":16}
FEATURED = [
    ("native",14,"巅峰突袭","七十秒突袭","00:10","第一座据点已经失守。看两翼飞机如何借地面部队掩护，切到防线后方。"),
    ("cup",11,"巅峰对拆","海空对拆","01:20","两边都已打出首轮超武。切到全图，观察远港与破阵同时压向对方基地。"),
    ("cup",7,"巅峰逆转","海峡拉锯","01:30","双方保有 13 和 16 座据点。看打到第四分钟时，海峡两岸的阵地如何变化。"),
    ("native",15,"巅峰反推","超武争夺","04:00","击杀数和据点数指向不同的优势方。盯住右侧的超武发射次数。"),
]
def payload():
    games=[]
    for code, expected in SCHEDULES.items():
        path=OUT/code
        cfg=json.loads((path/"config.json").read_bytes())["options"]
        scores=[json.loads(s) for s in (path/"scores.jsonl").read_bytes().splitlines()]
        assert sorted(g["number"] for g in scores)==list(range(1,expected+1))
        assert cfg["blitz"] and cfg["seconds"]==900
        assert cfg["ticks"]==(15 if code.endswith("-fast") else 20)
        assert set(g["replay"] for g in scores)==set(p.name for p in path.glob("*.tfr"))
        for g in sorted(scores,key=lambda x:x["number"]):
            assert g["blitz"] and not g["earned"] and not g["enemy_earned"]
            assert g["tick"]==round(g["seconds"]*20)
            replay=path/g["replay"]
            with replay.open("rb") as f:
                head=json.loads(next(f))
                end=json.loads(list(f)[-1])["end"]
            assert head["config"]["blitz"] and head["version"]=="0.11.5" and end["tick"]==g["tick"] and end["checksum"]==g["checksum"]
            by_id=(code,g["number"])
            feature=None
            for idx, (group,no,alias,title,at,note) in enumerate(FEATURED):
                if by_id==(group,no):
                    assert (OUT.parent/"replays"/(alias+".tfr")).read_bytes()==replay.read_bytes()
                    feature={"index":idx,"alias":alias,"title":title,"at":at,"note":note}
            fields=("number","bot","rival","map","opponent","faction","enemy_faction","side","result","tick","kills","rival_kills","replay","checksum")
            games.append(dict({k:g[k] for k in fields},feature=feature,group=code,ticks=cfg["ticks"],transport=cfg["transport"]))
    assert sum(g["feature"] is not None for g in games)==len(FEATURED)
    return json.dumps(games,ensure_ascii=False,separators=(",",":")).replace("<",r"\u003c")

if __name__=="__main__":
    template=Path(__file__).with_suffix(".html.in").read_text(encoding="utf-8")
    html=template.replace("<!--DATA-->",payload())
    target=OUT/"index.html"
    if "--check" in sys.argv:
        assert target.read_text(encoding="utf-8")==html,"Run python tools/blitz_report.py first"
    else:
        target.write_text(html,encoding="utf-8",newline="\n")
    print("Blitz index checked",sum(SCHEDULES.values()),"games",len(FEATURED),"picks")
