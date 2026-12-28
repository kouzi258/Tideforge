"""Local post-match review for humans and text-only agents. Python 3.10+."""
from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent / "sdk"))
from tideforge import resolve_exe


def compact(value):
    return json.dumps(value, ensure_ascii=False, separators=(",", ":"), allow_nan=False)


def _invoke(exe, *args, stream=None):
    result = subprocess.run([resolve_exe(exe), *args],
                            stdout=subprocess.PIPE if stream is None else stream,
                            stderr=subprocess.PIPE)
    if result.returncode:
        raw = (result.stderr or result.stdout or b"").decode("utf-8", "replace").strip()
        raise RuntimeError(raw or f"引擎退出码 {result.returncode}")
    if stream is None:
        return json.loads(result.stdout)


def verify(path, *, exe=None):
    """Validate the entire order journal and every simulated tick."""
    return _invoke(exe, "--verify-replay", Path(path).resolve(strict=True))


def read_frame(path, tick, *, history=0, exe=None):
    """Return complete data at an exact game tick, including unsampled ticks."""
    return _invoke(exe, "--replay-at", Path(path).resolve(strict=True), str(tick), str(history))


def export(path, out, *, view="world", every=1, replace=False, exe=None):
    """Stream a verified journal to disk. Never publish a partial training set."""
    src = Path(path).resolve(strict=True)
    target = Path(out).absolute()
    if view not in ("world", "blue", "red"):
        raise ValueError("view 应为 world、blue 或 red")
    if not 1 <= every <= 200 or (view != "world" and every != 1):
        raise ValueError("仅 world 可使用 --every 1 到 200，单席样本按每次决策输出")
    if target.suffix.lower() != ".jsonl":
        raise ValueError("输出文件请使用 .jsonl 扩展名")
    if target.exists() and src.samefile(target):
        raise ValueError("不能覆盖输入文件")
    if target.exists() and not replace:
        raise FileExistsError(f"{target} 已存在。确认覆盖请加 --replace")
    target.parent.mkdir(exist_ok=True, parents=True)
    temp = None
    try:
        with tempfile.NamedTemporaryFile(dir=target.parent, prefix=".review-", delete=False) as f:
            temp = Path(f.name)
            _invoke(exe, "--replay-data", src, view, str(every), stream=f)
        if view == "world":
            info = verify(temp, exe=exe)
        else:
            info = {"ok": True, "replayable": False}
        if replace:
            os.replace(temp, target)
        elif os.name == "nt":
            os.rename(temp, target)  # Windows refuses to overwrite another file.
        else:
            os.link(temp, target)
        return dict(info, view=view, path=str(target), bytes=target.stat().st_size)
    finally:
        if temp is not None:
            temp.unlink(missing_ok=True)


def rows(path):
    """Iterate a JSONL export without holding a match in memory."""
    with Path(path).open(encoding="utf-8-sig") as source:
        for line in source:
            yield json.loads(line)


def describe(result):
    frame = result["frame"]
    names = {-1: "中立", 0: "蓝方", 1: "红方"}
    def at(p):
        return f"[{p[0]:.3f},{p[1]:.3f}]"
    print(f"第 {frame['tick']} 帧   {frame['seconds']:.2f} 秒   已复核 {result['verified_ticks']} 帧   {result['checksum']}")
    for side in frame["sides"]:
        v = side["economy"]
        print(f"{names[side['side']]} {side['faction']} T{side['technology']}  资金 {v['cash']}  "
              f"电力 {v['used']}/{v['power']}  人口 {v['pop']}  击毁 {v['kills']}  损失 {v['losses']}")
    print("单位和建筑   全局编号   阵营   类型   坐标 [x,z]   生命   指令")
    for entity in frame["units"]:
        order = compact(entity.get("current_order") or entity.get("queue") or {})
        print(f"#{entity['id']}  {names[entity['side']]}  {entity['kind']}  {at(entity['at'])}  "
              f"{entity['hp']:.1f}/{entity['max_hp']}  {order}")
    print(f"第 {result['from_tick']} 至 {frame['tick']} 帧的脚本指令与回执")
    for c in result["commands"]:
        print(compact(c))
    print("引擎实际执行的事件")
    for event in frame["events"]:
        print(compact(event))


def main():
    cli = argparse.ArgumentParser(description="铸潮对局回放。验证、观看、读取任意帧，或导出训练样本。")
    subs = cli.add_subparsers(dest="op", required=True)
    commands = {}
    for name, help_text in (("verify", "逐帧复演与校验"), ("watch", "在游戏中播放"),
                            ("show", "打印指定帧与操作"), ("export", "流式导出 JSONL")):
        sub = subs.add_parser(name, help=help_text)
        sub.add_argument("file", type=Path, help="同版本完整 .tfr 或全局 .jsonl")
        sub.add_argument("--exe", type=Path, help="指定 TideforgeMCP.exe 的位置")
        commands[name] = sub
    show = commands["show"]
    show.add_argument("--tick", type=int, required=True, help="帧号，20 帧为一秒")
    show.add_argument("--history", type=int, default=0, help="一并回看之前 0 到 200 帧的指令和事件")
    show.add_argument("--unit", type=int, action="append", help="按全局编号筛选实体，可重复")
    show.add_argument("--side", choices=("blue", "red", "neutral"), help="仅筛选实体，不隐藏全局信息")
    show.add_argument("--kind", action="append", help="按英文类型筛选实体，可重复")
    show.add_argument("--json", action="store_true", help="输出可解析的 JSON 对象")
    write = commands["export"]
    write.add_argument("--out", type=Path, required=True)
    write.add_argument("--view", choices=("world", "blue", "red"), default="world")
    write.add_argument("--every", type=int, default=1, help="每 N 帧输出快照。保留全部指令和校验。")
    write.add_argument("--replace", action="store_true", help="允许覆盖已有输出文件")
    args = cli.parse_args()
    exe = resolve_exe(args.exe)
    path = args.file.resolve(strict=True)
    if args.op == "watch":
        from referee import watch
        watch(exe, path)
        return
    if args.op == "verify":
        result = verify(path, exe=exe)
    elif args.op == "export":
        result = export(path, args.out, view=args.view, every=args.every, replace=args.replace, exe=exe)
    else:
        result = read_frame(path, args.tick, history=args.history, exe=exe)
        frame = result["frame"]
        side = {"blue": 0, "red": 1, "neutral": -1}.get(args.side)
        frame["units"] = [u for u in frame["units"]
                          if (not args.unit or u["id"] in args.unit)
                          and (side is None or u["side"] == side)
                          and (not args.kind or u["kind"] in args.kind)]
        if not args.json:
            describe(result)
            return
    print(compact(result))


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    sys.stderr.reconfigure(encoding="utf-8")
    try:
        main()
    except (RuntimeError, ValueError, OSError) as exc:
        print(str(exc), file=sys.stderr)
        raise SystemExit(1)
