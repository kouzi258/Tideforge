"""Produce a small UTF-8-only reference bundle for a bot author without the game."""
from argparse import ArgumentParser
from io import BytesIO
import sys
import tempfile
import json
from pathlib import Path
import zipfile

ROOT=Path(__file__).resolve().parents[1]
ARENA=ROOT/"arena"
sys.dont_write_bytecode=True
sys.path.insert(0,str(ARENA))
from replay import export, rows

INTRO="""# 铸潮 · Bot 参赛资料包

给其他模型的任务在 [PROMPT.md](arena/PROMPT.md)。只需交回自己的 `mybot.py`，无需修改引擎。用 `def act(obs)` 返回命令列表。用户检查代码后在《铸潮》0.11.8 的 AI 竞技场运行。示例观察从当前版实战中提取，尾刀规则见 [Bot API](arena/BOT_API.md#尾刀晋级)。

巅峰决战可参考 [分兵脚本](arena/bots/blitz.py) 与 [双方全局战斗数据](arena/replays/巅峰突袭.jsonl)。本地裁判带 `--blitz`，或用支持 0.11.8 的 MCP 传 `blitz=true`。四份决战赛程比分在 `arena/blitz/`，全部 80 局录像随游戏包提供。

## 按需阅读

1. 先看 [Bot API](arena/BOT_API.md)、[最小可运行脚本](arena/bots/starter.py) 和 [命令表](arena/data/actions.json)。用英文 `kind` 出兵。查 [海堤](arena/data/seawall.json)、[岚翼](arena/data/gale.json) 的生产条件与战斗参数。
2. `examples` 有当前版示范局和基准赛的十个真实决策样本。`observation` 是本轮输入，`actions` 是示范者的输出，`results` 和 `next_observation` 是随后发生的结果。文件按主题抽取，时间并不连续，交战样本来自不同席位。只把当前观察传给策略。
3. `arena/data` 含双方数值、伤害表、[战地协议](arena/data/protocols.json)、经济、四档陪练和两图静态网格。按需读取大文件。`arena/benchmarks` 含 112 局基准比分。`arena/sdk` 是官方 Python 接口源码。`arena/training/student.json` 只学习生产选择。`arena/learn.py` 可用于已有轨迹的训练。
4. 阅读[回放与训练数据说明](arena/REPLAY.md)。`arena/replays/showmatch.jsonl` 是一局完整的全局数据，包含双方动作、坐标和战斗事件。按行读取可免去识图。`showmatch.tfr` 是同一场的紧凑日志。单席连续训练样本在 `examples/showmatch.blue.steps.jsonl` 和 `examples/showmatch.red.steps.jsonl`。
5. 本包只含 UTF-8 文本。模拟器、裁判启动环境和完整基准录像随 Windows 游戏包提供。若手边只有本包，只做静态检查，说明尚未实测。不要编造比赛结果。向拥有游戏的用户提供复测命令。

## 交给安装了游戏的用户

保存并检查可信脚本后，从完整安装目录执行。将 `mybot.py` 换成脚本实际路径。

```powershell
python arena\\league.py play --bot mybot.py --opponent practice --dataset --watch
python arena\\league.py bench --bot mybot.py --sparring rush harbor --jobs 4
```
"""


def inputs():
    yield "README.md", INTRO
    for pattern in ("PROMPT.md","BOT_API.md","bots/*.py","data/*.json","sdk/*.py",
                    "sdk/report.html.in","challenge.py","learn.py","league.py","replay.py","REPLAY.md",
                    "replays/showmatch.tfr","replays/showmatch.jsonl","benchmarks/scores.jsonl",
                    "replays/巅峰突袭.tfr","replays/巅峰突袭.jsonl","blitz/*/scores.jsonl",
                    "benchmarks/summary.json","training/student.json"):
        for path in sorted(ARENA.glob(pattern)):
            yield path.relative_to(ROOT).as_posix(), path.read_text("utf-8")
    # Regenerate from verified matches of this build to preserve current prices,
    # fog of war, handle numbering and production rules in every example.
    cases=(
        ("replays/showmatch.tfr","blue",[("use","01-deploy"),("train","02-train"),("place","03-place"),
           ("advance","04-advance"),("use","05-skill"),("unlock","08-protocol"),("support","09-dome")]),
        ("replays/showmatch.tfr","red",[("use","06-opposite-spawn")]),
        ("benchmarks/001-starter-rush-bay.tfr","red",[("attack","07-attack")]),
        ("benchmarks/086-harbor-standard-bay.tfr","blue",[("support","10-run")]))
    for source,view,steps in cases:
        side=int(view=="red")
        with tempfile.TemporaryDirectory() as tmp:
            path=Path(tmp)/"train.steps.jsonl"
            export(ARENA/source,path,view=view)
            if source.startswith("replays/"):
                yield f"examples/showmatch.{view}.steps.jsonl",path.read_text("utf-8")
            transitions=list(rows(path))
        for cmd,name in steps:
            def match(row):
                if name=="05-skill" and row["observation"]["tick"]==0:
                    return False
                if name=="08-protocol" and row["observation"]["tick"]==0:
                    return False
                protocol={"09-dome":"dome","10-run":"run"}.get(name)
                return any(a["cmd"]==cmd and (not protocol or a.get("protocol")==protocol) for a in row["actions"])
            row=next(r for r in transitions if match(r))
            if row["observation"]["side"]!=side or not row["actions"] or not all(r["ok"] for r in row["results"]):
                raise ValueError("Outdated demonstration "+name)
            yield f"examples/{name}.json", json.dumps(row,ensure_ascii=False,indent=2)+"\n"


def build():
    tmp=BytesIO()
    with zipfile.ZipFile(tmp,"w",compression=zipfile.ZIP_DEFLATED,compresslevel=8) as z:
        for name,text in inputs():
            info=zipfile.ZipInfo(name,date_time=(2026,1,1,0,0,0))
            info.compress_type=zipfile.ZIP_DEFLATED
            z.writestr(info,text.encode("utf-8"))
    with zipfile.ZipFile(tmp) as z:
        if z.testzip() or len(set(z.namelist()))!=len(z.namelist()):
            raise ValueError("Bad reference bundle")
        for name in z.namelist():
            text=z.read(name).decode("utf-8")
            if name.endswith(".json"):
                json.loads(text)
            if name.endswith(".py"):
                compile(text,name,"exec")
        print(f"{len(z.namelist())} UTF-8 files, {len(tmp.getvalue())} bytes")
    return tmp.getvalue()


if __name__=="__main__":
    parser=ArgumentParser()
    parser.add_argument("--check",action="store_true")
    parser.add_argument("--output",type=Path,default=ROOT/"铸潮-0.11.8-Bot参赛资料.zip")
    opts=parser.parse_args()
    payload=build()
    if not opts.check:
        if opts.output.suffix.lower()!=".zip":
            parser.error("output must be a .zip file")
        opts.output.write_bytes(payload)
