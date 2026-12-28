"""Generate a self-contained, offline league report. Scripts and paths are never embedded as HTML."""
from pathlib import Path
import json
from tideforge import data


def map_overlay(key):
    grid=data(key+"-grid")
    geo=data(key)
    # Stream the two-dimensional public grid into an outline used by the
    # interactive map selector. No match state is baked into the map graphic.
    rows=grid["ground"]
    step=2 if key=="bay" else 5
    spans=[]
    for z in range(0,len(rows),step):
        cells=rows[z][::step]+"0"
        start=None
        for i,bit in enumerate(cells):
            if bit=="1" and start is None:
                start=i
            elif bit=="0" and start is not None:
                spans.append(f"M{step*start} {z}h{step*(i-start)}v{step+.3}H{step*start}Z")
                start=None
    def markers(seq):
        return [[round(x+geo["half_x"]),round(z+geo["half_z"])] for x,z in seq]
    return {"width":grid["width"],"height":grid["height"],"land":"".join(spans),
            "mines":markers(m["at"] for m in geo["mines"]),"bases":markers(geo["bases"])}


def render_report(directory, scores, seconds, ticks, *, version=None):
    # When reproducing an archived table, preserve the engine that played it.
    version=version or data("constants")["version"]
    (directory/"summary.json").write_text(json.dumps(summary(scores,seconds,ticks,version=version),ensure_ascii=False,sort_keys=True,indent=2)+"\n",encoding="utf-8")
    template=Path(__file__).with_name("report.html.in").read_text("utf-8")
    data_out={"version":version, "seconds":seconds, "ticks":ticks, "matches":scores,
              "maps":{m:map_overlay(m) for m in ("bay","strait")}}
    payload=json.dumps(data_out,ensure_ascii=False,allow_nan=False,separators=(",",":"))
    payload=payload.replace("<",r"\u003c").replace(">",r"\u003e").replace("&",r"\u0026")
    (directory/"report.html").write_text(template.replace("__PAYLOAD__",payload),encoding="utf-8")


def summary(scores,seconds,ticks,*,version=None):
    """Comparable series totals from each script's perspective."""
    result={}
    for game in scores:
        challenger,opponent=game["bot"],game["rival"]
        pairs=[(challenger,opponent,game["result"])]
        if game["opponent"]=="external" and challenger!=opponent:
            pairs.append((opponent,challenger,{"win":"loss","loss":"win","draw":"draw"}[game["result"]]))
        for bot,rival,outcome in pairs:
            category="scripts" if game["opponent"]=="external" else "native"
            key=rival if category=="scripts" else game["opponent"]
            totals=result.setdefault(bot,{}).setdefault(category,{}).setdefault(key,[0,0,0])
            totals[("win","draw","loss").index(outcome)]+=1
    return dict(version=version or data("constants")["version"],games=len(scores),frames=sum(g["tick"] for g in scores),
                limit_seconds=seconds,ticks_per_decision=ticks,order=["win","draw","loss"],records=result)
