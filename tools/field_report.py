"""Build the offline challenge browser from published match records and replays."""
from collections import Counter
from pathlib import Path
import json
import sys

ARENA = Path(__file__).resolve().parents[1]/"arena"
GROUPS = {"native":48,"validation":128,"extra":128,"tuning":128,"duels":24,"coast":12,"counter":144}
# File, short label, event cue (seconds), spectator note.
PICKS = [
    ("showmatch","收车反击",45,"铁辙收起基地车反击。失去指挥部后，继续看红方还能守多久。"),
    ("铁辙反冲","碾压与散开",52,"红方连续下达碾压命令。看前排让出车道，后排如何保持射界。"),
    ("双基地接力","双基地接力",220,"蓝方远帆开出第二辆基地车，随后两座指挥部同时运转。"),
    ("无指挥部坚守","无指挥部坚守",460,"破阵早期策略对照局。远帆失去全部指挥部，剩余据点撑到 12 分 13 秒。"),
    ("不可能挑战","海堤内战",590,"破阵对全力不可能。指挥部被击毁后，战斗还要继续约一分钟。"),
    ("强攻换家","两线交战",105,"不可能强攻开出基地车，在两处战场之间切换观察。"),
    ("外海追捕","外海追捕",455,"红方破阵沿海岸拦截岚翼基地车。按 T 查看搜索路线。"),
    ("岚翼反攻","岚翼反攻",75,"海堤的步兵攻势被塔和守军化解。看岚翼如何利用海堤攒钱开矿的空档反推。"),
    ("收车对照","收车对照",70,"红方收车，三秒后开始机动。与旧版同一组开局，观察蓝方怎样让开车头再集火。"),
]


def build():
    rows=[]
    for group,count in GROUPS.items():
        dst=ARENA/"challenge_results"/group
        games=[json.loads(s) for s in (dst/"scores.jsonl").read_text("utf8").splitlines()]
        if len(games)!=count or {r['number'] for r in games}!=set(range(1,count+1)):
            raise ValueError("Incomplete schedule "+group)
        for r in sorted(games,key=lambda row:row["number"]):
            replay=dst/r['replay']
            with replay.open("rb") as stream:
                header=json.loads(stream.readline())
                stream.seek(max(stream.tell(),replay.stat().st_size-4096))
                end=json.loads(stream.read().splitlines()[-1])["end"]
            if header["labels"][r["side"]]!=r["bot"] or r["checksum"]!=end["checksum"]:
                raise ValueError("Replay does not match "+str(replay))
            result="draw" if end["winner"] not in (0,1) else "win" if end["winner"]==r["side"] else "loss"
            if result!=r["result"]:
                raise ValueError("Wrong result "+str(replay))
            rows.append(dict(group=group,idx=r["number"],map=r["map"],bot=r["bot"],rival=r["rival"],
                scenario=r.get("scenario",""),blue=r["side"]==0,team=r["faction"],other=r["enemy_faction"],time=r["seconds"],
                result=result,orders=r["accepted"],rejected=r["rejected"],kills=r["kills"],
                cadence=f'随机 {r["seed"]}' if r.get("seed") is not None else f'{r.get("interval",20)} 帧',
                file=replay.relative_to(ARENA).as_posix()))
    picks=[]
    for file,name,at,note in PICKS:
        path=ARENA/"replays"/(file+".tfr")
        end=json.loads(path.read_bytes().splitlines()[-1])["end"]
        if at*20>=end["tick"]:raise ValueError(file)
        picks.append(dict(file=path.relative_to(ARENA).as_posix(),name=name,at=at,note=note,duration=end["tick"]/20))
    totals=Counter(r["result"] for r in rows if r["group"] in ("native","validation","extra","tuning"))
    template=Path(__file__).with_name("field_report.html.in").read_text("utf8")
    for token,x in (("ROWS",rows),("PICKS",picks),("TOTALS",totals)):
        text=json.dumps(x,separators=(",",":"),ensure_ascii=False).replace("<",r"\u003c")
        template=template.replace("@"+token+"@",text)
    return template


if __name__=="__main__":
    dest=ARENA/"challenge.html"
    result=build().encode("utf8")
    if "--check" in sys.argv:
        if dest.read_bytes()!=result:raise SystemExit("Run python tools/field_report.py")
    else:
        dest.write_bytes(result)
    print("Offline match report:",sum(GROUPS.values()),"matches and",len(PICKS),"featured replays")
