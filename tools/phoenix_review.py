"""Generate an offline paired replay viewer and machine-readable evaluation results."""

from phoenix_frames import BASE, DATA, RUNS, EXE, ARCHIVE, report, load, collect
import csv, json, shutil, gzip, base64, hashlib, subprocess
from collections import Counter
from pathlib import Path
import sys

# Only finished, synthetic games belong in this package. No player logs are imported.
CASES = [
    (
        "拆机场保住矿线",
        "变卖与驻军",
        "compare/fast_043",
        "compare/nosale_043",
        218,
        "92 秒接手时，按剩余生命折算的部队价值落后 3,803。218 秒卖掉机场换回 600，随后收起基地车参战。245 秒开始驻军。关闭出售后，同一局在 266.7 秒告负。",
        "归潮 · 允许出售",
        "归潮 · 禁用出售",
    ),
    (
        "断矿后重开经济",
        "补给站与复产",
        "compare/fast_030",
        "compare/old_030",
        143.5,
        "104 秒接手时，累计收入落后 1,750，部队价值落后 1,710。归潮先取得补给站收入，154 秒恢复采矿。此时破阵也在相同开局下寻找出路。",
        "归潮 · 快反",
        "破阵",
    ),
    (
        "最后的机动防线",
        "基地车反击",
        "compare/fast_018",
        "compare/old_018",
        93,
        "第 90 秒，己方部队价值落后 3,186。归潮收起基地反击，131 秒已有中立设施在手。对手也是破阵，两边复用完全相同的开局指令。",
        "归潮 · 快反",
        "破阵",
    ),
    (
        "还差一辆矿车",
        "开发局 · 紧急复产",
        "repair/fast_024",
        "repair/nosale_024",
        94,
        "94 秒只剩 263，电厂和防御塔合计卖回 417。归潮下单补矿车，102.5 秒恢复采矿。禁用出售的分支整局累计收入停在 250。",
        "归潮 · 允许出售",
        "归潮 · 禁用出售",
    ),
    (
        "卖掉重工的代价",
        "失败样本",
        "compare/fast_002",
        "compare/nosale_002",
        100.5,
        "100.5 秒，归潮只剩 10 资金，卖掉重工厂换回 1,000。它在 359 秒败北，禁用出售反而能赢。两个分支比较的是整套出售决策，不能单独归因于这一笔。",
        "归潮 · 允许出售",
        "归潮 · 禁用出售",
    ),
    (
        "穷兵反攻",
        "反应间隔对照",
        "compare/fast_033",
        "compare/same_033",
        131,
        "归潮在收入劣势下接手，131 秒拿到补给站。快反分支在累计收入仍然落后时取胜。每秒才收到一次新观测的分支打满了 900 秒。",
        "归潮 · 每 0.1 秒",
        "归潮 · 每 1 秒",
    ),
    (
        "快一步也会错失战机",
        "反应间隔对照",
        "compare/fast_026",
        "compare/same_026",
        134.5,
        "同一个开局、同一个归潮。快反分支提前半秒恢复矿线，但没能在时限内清掉全部有效据点。较慢的分支在 851.7 秒取胜。",
        "归潮 · 每 0.1 秒",
        "归潮 · 每 1 秒",
    ),
    (
        "开局直面不可能",
        "完整对战 · 两张地图",
        "native/bay_seawall_gale_impossible_full",
        "native/strait_seawall_gale_impossible_full",
        24.5,
        "这两局都是海堤对岚翼，从零开始对战不放水的「不可能·全力」。小图 24.5 秒收起基地出击，大图利用驻军争夺战场。地图不同，两局不作因果对照。",
        "归潮 · 断潮湾",
        "归潮 · 双岬海峡",
    ),
    (
        "守军离防线有多远",
        "换边复盘 · 破阵",
        "duel/strait_seawall_Breaker_0",
        "duel/strait_seawall_Breaker_1",
        95,
        "双岬海峡上，双方均每 0.1 秒决策。左局第 95 秒，基地 28 格内的机动兵力为 3 对 11，另有 4 人驻扎在约 30 格外。右局交换出生点后结果不同。这是换边对比，开局并不相同。",
        "归潮 · 西侧开局",
        "归潮 · 东侧开局",
    ),
]


def results(folder):
    return [load(p) for p in sorted((RUNS / folder).glob("*.json"))]


def score(games):
    c = Counter(g["result"] for g in games)
    return [c["win"], c["draw"], c["loss"]]


def pack(g):
    s = json.dumps(g, separators=(",", ":"), ensure_ascii=False).encode("utf8")
    return base64.b64encode(gzip.compress(s, compresslevel=7, mtime=0)).decode()


def mapbook():
    data = {}
    for m in ["bay", "strait"]:
        raw = load(DATA / f"{m}-grid.json")
        data[m] = {k: raw[k] for k in ("terrain", "height", "width", "origin")}
        data[m]["mines"] = [v["at"] for v in load(DATA / f"{m}.json")["mines"]]
    for f in ["seawall", "gale"]:
        data[f] = {v["kind"]: [v["name"], v["class"], v["width"]] for v in load(DATA / f"{f}.json")}
    return data


def export():
    ARCHIVE.mkdir(exist_ok=True, parents=True)
    clips = ARCHIVE / "films"
    clips.mkdir(exist_ok=True)
    cache = {}
    metadata = []
    for title, topic, one, two, key, desc, left, right in CASES:
        duel = []
        for item in (one, two):
            folder, tag = item.split("/")
            g = report(folder, tag)
            data = collect(folder, tag)
            slug = data["slug"]
            replay = RUNS / folder / g["replay"]
            to = clips / (slug + ".tfr")
            shutil.copy2(replay, to)
            cache[slug] = pack(data)
            duel.append(slug)
        metadata.append(
            dict(title=title, topic=topic, matches=duel, key=key, desc=desc, labels=[left, right])
        )
    return dict(games=cache, items=metadata, book=pack(mapbook()))


def dataset():
    groups = [
        "initial",
        "repair",
        "unseen",
        "compare",
        "native",
        "blitz",
        "duel",
        "matched",
        "delay",
        "clock",
    ]
    records = {k: results(k) for k in groups}
    allrows = []
    probes = {}
    for k, v in records.items():
        probes[k] = score(v)
        for r in v:
            j = r["job"]
            tag = j["tag"]
            setup = j["bot"]
            who = setup if isinstance(setup, str) else setup["params"].get("policy", setup)["module"]
            since = 0 if isinstance(setup, str) else setup["params"].get("takeover", 0)
            allrows.append(
                dict(
                    group=k,
                    trial=tag,
                    policy=who,
                    start=since,
                    side=j.get("side", 0),
                    map=j["map"],
                    own=j["f"],
                    enemy=j.get("ef", "gale" if j["f"] == "seawall" else "seawall"),
                    rival=j.get("other", j["rival"] if isinstance(j["rival"], str) else j["rival"]["module"]),
                    scenario=json.dumps(j["rival"], ensure_ascii=False, separators=(",", ":")),
                    origin=Path(j["source"]).stem if "source" in j else "",
                    ticks=j.get("rapid", j.get("ticks", 20)),
                    wait=j.get("delay", 0),
                    limit=j["limit"] if "limit" in j else 900,
                    sale_enabled=int(
                        not tag.startswith("nosale") and who == "Phoenix" and not j.get("blitz")
                    ),
                    sales=len(r["sales"]),
                    refund=sum(s[3] for s in r["sales"] if s[4]),
                    result=r["result"],
                    seconds=r["seconds"],
                    earned=r["earned"][0],
                    enemy_earned=r["earned"][1],
                    own_kills=r["kills"][0],
                    enemy_kills=r["kills"][1],
                    commands=sum(r["commands"].values()),
                    rejected=sum(r["bad"].values()),
                    decisions=r["decisions"],
                    max_gap_ticks=r["max_gap_ticks"],
                    checksum=r["checksum"],
                )
            )
    with (ARCHIVE / "results.csv").open("w", newline="", encoding="utf-8-sig") as f:
        out = csv.DictWriter(f, fieldnames=list(allrows[0]))
        out.writeheader()
        out.writerows(allrows)
    for k in ("compare", "matched", "repair", "clock"):
        for mode in ("old", "same", "fast", "nosale"):
            sub = [r for r in records[k] if r["job"]["tag"].startswith(mode + "_")]
            if sub:
                probes[k + "-" + mode] = score(sub)
    for mode in ["Breaker", "Phoenix"]:
        probes["delay-" + mode] = score([r for r in records["delay"] if r["job"]["bot"] == mode])
    info = {"totals": probes, "games": len(allrows), "freeze": load(RUNS / "freeze.json")}
    (ARCHIVE / "scores.json").write_text(json.dumps(info, indent=2, ensure_ascii=False), "utf8")
    return probes


def write():
    obj = export()
    obj["stats"] = dataset()
    page = (BASE / "tools/phoenix_review.html.in").read_text("utf8")
    script = json.dumps(obj, ensure_ascii=False, separators=(",", ":")).replace("<", "\\u003c")
    (ARCHIVE / "index.html").write_text(page.replace("/*DATA*/", script), "utf-8")
    print("Films", len(obj["games"]), "viewer bytes", (ARCHIVE / "index.html").stat().st_size)


if __name__ == "__main__":
    write()
