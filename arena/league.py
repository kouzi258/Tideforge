"""Local matches and reproducible benchmarks for trusted Python bots."""
import argparse
from collections import Counter
from concurrent.futures import ThreadPoolExecutor, as_completed
import csv
from datetime import datetime
import json
from itertools import combinations
from pathlib import Path
import subprocess
import sys

sys.dont_write_bytecode = True
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE/"sdk"))
from tideforge import baselines, resolve_exe, data, encode
from referee import match, watch, locate
from report import render_report

FORCES = ["seawall","gale"]
MAPS = ["bay","strait"]
TIERS = [v["id"] for v in baselines()]
# Preserve the published 112-game reference schedule. The challenge profiles
# are opt-in via play --opponent, bench --opponents or challenge.py.
REFERENCE_TIERS = ["practice", "standard", "hard", "impossible"]


def options():
    p = argparse.ArgumentParser(description="铸潮 AI 竞技场 · 只运行你信任的本地 Python 脚本")
    modes = p.add_subparsers(dest="command",required=True)
    for name,title in (("play","单脚本对内置 AI"),("duel","双脚本对打"),("bench","四档基准联赛"),("tournament","脚本循环赛")):
        cp=modes.add_parser(name,help=title)
        cp.add_argument("--exe",type=Path)
        cp.add_argument("--run-dir",type=Path,help=argparse.SUPPRESS)
        if name=="tournament":
            cp.add_argument("--bots",nargs="+",required=True,help="至少两个本地脚本或内置名称，文件名需唯一")
            cp.add_argument("--include-baselines",action="store_true",help="每个脚本再打四档内置陪练")
            cp.set_defaults(bot=None)
        else:
            cp.add_argument("--bot",default="rush",help="bot 文件或内置 Helm、Phoenix、Breaker、Roller、Nomad、Drifter、rush、harbor、student、starter")
        cp.add_argument("--out",type=Path,default=HERE/"runs",help="结果父目录，每次单独建目录")
        cp.add_argument("--blitz",action="store_true",help="巅峰决战，完整基地、海陆空部队与无限资源")
        cp.add_argument("--cash",type=int,help="双方标准局等额开局资金，4000 至 50000")
        cp.add_argument("--seconds",type=int,default=600 if name in ("bench","tournament") else 900,help="游戏时间限制")
        cp.add_argument("--ticks",type=int,help="每轮推进 1 到 200 帧，归潮和领航默认 2，其余默认 20")
        cp.add_argument("--transport",choices=["engine","mcp"],default="engine",help="脚本对内置陪练可直接走 MCP")
        cp.add_argument("--view",choices=["brief","full"],default="full")
        cp.add_argument("--timeout",type=float,default=5,help="每一决策的墙钟秒数")
        cp.add_argument("--dataset",action="store_true",help="每席记录完整状态与动作的 JSONL 轨迹")
        cp.add_argument("--record",action=argparse.BooleanOptionalAction,default=True)
        if name in ("bench","tournament"):
            cp.add_argument("--maps",choices=MAPS,nargs="+",default=MAPS)
            cp.add_argument("--factions",choices=FORCES,nargs="+",default=FORCES)
            if name=="bench":
                cp.add_argument("--sparring",nargs="+",choices=["rush","harbor","student","starter","Helm","Phoenix","Breaker","Roller","Nomad","Drifter"],help="同时挑战指定示例脚本，双方各换边一次")
                cp.add_argument("--opponents",choices=TIERS,nargs="+",default=REFERENCE_TIERS)
            cp.add_argument("--jobs",type=int,default=2)
            cp.set_defaults(watch=False)
        else:
            cp.add_argument("--map",choices=MAPS,default="bay")
            cp.add_argument("--faction",choices=FORCES,default="seawall")
            cp.add_argument("--enemy-faction",choices=FORCES)
            cp.add_argument("--watch",action="store_true",help="同时打开观战窗口")
            if name=="duel":
                cp.add_argument("--rival",default="harbor")
                cp.add_argument("--swap",action="store_true",help="换边再打一次，阵营随选手交换")
            else:
                cp.add_argument("--opponent",choices=TIERS,default="standard")
            cp.set_defaults(jobs=1)
    for action in ("watch","verify"):
        cp=modes.add_parser(action,help="观看或验证本地录像")
        cp.add_argument("path",type=Path)
        cp.add_argument("--exe",type=Path)
    modes.add_parser("list",help="打印全部陪练与脚本位置")
    args=p.parse_args()
    if hasattr(args,"ticks"):
        if args.cash is not None and (args.blitz or not 4000<=args.cash<=50000):
            p.error("--cash 仅适用于标准经济，范围 4000 至 50000")
        if args.ticks is None:
            seats = [args.bot, getattr(args, "rival", None)] + list(getattr(args, "bots", []))
            seats.extend(getattr(args, "sparring", None) or [])
            args.ticks = 2 if any(Path(n).stem.casefold() in ("phoenix","helm") for n in seats if n) else 20
        if not 1<=args.seconds<=3600 or not 1<=args.ticks<=200 or not 1<=args.jobs<=8 or not 0<args.timeout<=3600:
            p.error("需要 seconds 1..3600，ticks 1..200，jobs 1..8，timeout (0,3600]")
        if args.command=="tournament":
            stems={locate(b).stem.casefold() for b in args.bots}
            if len(stems)<2 or len(stems)!=len(args.bots):
                p.error("循环赛至少需要两个脚本，各自的文件名不能重复")
        if args.transport=="mcp" and (args.command in ("duel","tournament") or getattr(args,"sparring",None)):
            p.error("双脚本对战需要本地 engine 通道")
        if args.watch and (not args.record or getattr(args,"swap",False)):
            p.error("--watch 需要启用录像并且只运行一局")
    return args


def schedule(a):
    if a.command=="tournament":
        games=[("external",layout,f,FORCES[1-FORCES.index(f)],swap,right,left)
               for left,right in combinations(a.bots,2) for layout in a.maps for f in a.factions for swap in (False,True)]
        if a.include_baselines:
            games.extend((op,layout,f,FORCES[1-FORCES.index(f)],False,None,bot)
                         for bot in a.bots for op in REFERENCE_TIERS for layout in a.maps for f in a.factions)
        return games
    if a.command=="bench":
        games=[(op,layout,f,FORCES[1-FORCES.index(f)],False,None)
               for op in a.opponents for layout in a.maps for f in a.factions]
        games.extend(("external",layout,f,FORCES[1-FORCES.index(f)],swap,bot)
                     for bot in a.sparring or [] for layout in a.maps for f in a.factions for swap in (False,True))
        return games
    opponent=a.opponent if a.command=="play" else "external"
    f=a.faction
    return [(opponent,a.map,f,a.enemy_faction or FORCES[1-FORCES.index(f)],bool(i))
            for i in range(2 if getattr(a,"swap",False) else 1)]


def verify_series(exe,directory):
    table=directory/"scores.jsonl"
    games=[json.loads(x) for x in table.read_text("utf-8").splitlines() if x.strip()]
    if not games or len({row["number"] for row in games})!=len(games):
        raise ValueError("比分为空或包含重复局号")
    def check(row):
        name=row.get("replay","")
        path=(directory/name).resolve()
        if not name or path.parent!=directory or path.suffix!=".tfr" or not path.is_file():
            raise ValueError(f"第 {row['number']} 局缺少同目录录像")
        proc=subprocess.run([exe,"--verify-replay",path],capture_output=True,encoding="utf-8",timeout=180)
        if proc.returncode:
            raise ValueError(f"第 {row['number']} 局未通过录像检查。{proc.stdout[:150]}")
        verified=json.loads(proc.stdout)
        side=row["side"]
        outcome="draw" if verified["winner"] not in (0,1) else "win" if verified["winner"]==side else "loss"
        if (not verified["ok"] or verified["result"]=="interrupted" or outcome!=row["result"] or
                any(verified[k]!=row[k] for k in ("tick","checksum","decisions","showmanship"))):
            raise ValueError(f"第 {row['number']} 局与成绩不一致")
        return verified["tick"]
    with ThreadPoolExecutor(max_workers=4) as pool:
        frames=sum(pool.map(check,games))
    print(f"已复演 {len(games)} 局，共 {frames} 帧。胜负、时长、决策次数与校验值一致。")
    return 0


def main():
    a=options()
    if a.command=="list":
        print(json.dumps(data("baselines"),ensure_ascii=False,indent=2))
        print("示例脚本",HERE/"bots")
        return 0
    a.exe=resolve_exe(a.exe)
    if a.command in ("watch","verify"):
        file=a.path.resolve(strict=True)
        if a.command=="watch":
            watch(a.exe,file)
            return 0
        if file.is_dir():
            return verify_series(a.exe,file)
        return subprocess.run([a.exe,"--verify-replay",file]).returncode
    games=schedule(a)
    directory=a.run_dir.resolve() if a.run_dir else a.out.resolve()/datetime.now().strftime("%Y%m%d-%H%M%S-%f")
    directory.mkdir(parents=True)
    if a.run_dir:
        sys.stdout=sys.stderr=(directory/"league.log").open("x",encoding="utf-8",buffering=1)
    print(f"赛程 {len(games)} 局  ·  {directory}",flush=True)
    (directory/"config.json").write_text(json.dumps(
        {"engine":data("constants")["version"],"options":vars(a),"schedule":games},
        default=str,ensure_ascii=False,indent=2),encoding="utf-8")
    scores=[]
    with (directory/"scores.jsonl").open("xb") as file, ThreadPoolExecutor(max_workers=a.jobs) as pool:
        tasks=[pool.submit(match,a,directory,i,*options) for i,options in enumerate(games,1)]
        try:
            for task in as_completed(tasks):
                r=task.result()
                file.write(encode(r))
                file.flush()
                scores.append(r)
                print(f'[{r["number"]:02d}] {r["bot"]} ({r["faction"]}) vs {r["rival"]}  '
                      f'{r["map"]}  {r["result"]}  {r["seconds"]:.1f}s  '
                      f'击杀/损失 {r["kills"]}/{r["losses"]}   退回指令 {r["rejected"]}',flush=True)
        except BaseException:
            for task in tasks:
                task.cancel()
            raise
    scores.sort(key=lambda d:d["number"])
    with (directory/"scores.csv").open("x",encoding="utf-8-sig",newline="") as f:
        writer=csv.DictWriter(f,fieldnames=list(scores[0]))
        writer.writeheader()
        for row in scores:
            out=dict(row,showmanship=json.dumps(row["showmanship"],ensure_ascii=False))
            # Keep bot filenames literal when opened in a spreadsheet.
            for k in ("bot","rival"):
                if out[k].lstrip().startswith(("=","+","-","@")):
                    out[k]="'"+out[k]
            writer.writerow(out)
    render_report(directory,scores,a.seconds,a.ticks)
    if a.command=="tournament":
        print(f"循环赛结束，共 {len(scores)} 局。")
        print(directory/"report.html")
        return 0
    stats=Counter(row["result"] for row in scores)
    print(f'胜 {stats["win"]}  平 {stats["draw"]}  负 {stats["loss"]}')
    print(directory/"scores.csv")
    print(directory/"report.html")
    return 0


if __name__=="__main__":
    try:
        sys.exit(main())
    except (OSError,RuntimeError,ValueError) as exc:
        print("比赛中止",exc,file=sys.stderr)
        sys.exit(1)
