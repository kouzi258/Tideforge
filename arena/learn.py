"""Learn production choices from JSONL trajectories. No third-party dependencies."""
import argparse
import gzip
import json
from pathlib import Path
import random
import sys

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE/"sdk"))
sys.dont_write_bytecode=True
from tideforge import feature_names, data, roster
from policy import choose, vector


def samples(paths):
    for path in paths:
        if path.is_dir():
            yield from samples(sorted(p for p in path.rglob("*.steps.jsonl*") if p.is_file()))
            continue
        opener=gzip.open if path.suffix==".gz" else open
        with opener(path,"rt",encoding="utf-8") as f:
            for line in f:
                row=json.loads(line)
                obs=row["observation"]
                stats=roster(obs["faction"])
                legal=set(obs["trainable"])
                for action,result in zip(row["actions"],row["results"]):
                    # Never feed next_observation, scores, outcomes, or the other side's private state to the policy.
                    if not result.get("ok") or action.get("cmd")!="train":
                        continue
                    kind=action["kind"]
                    if kind in legal and stats[kind]["military"]:
                        yield vector(obs),kind,legal
                        break


def learn(examples,epochs,*,version=None):
    if not examples:
        raise ValueError("没有已受理的作战单位生产样本。请用 --dataset 采集完整对局。")
    n=len(examples[0][0])
    weights={kind:[0.0]*n for kind in sorted({y for _,y,_ in examples})}
    rng=random.Random(17)
    total={k:[0.0]*n for k in weights}
    order=list(examples)
    for _ in range(epochs):
        rng.shuffle(order)
        for x,y,legal in order:
            choice=choose(weights,x,legal)
            if choice!=y:
                for i,value in enumerate(x):
                    weights[y][i]+=value
                    weights[choice][i]-=value
        for k,values in weights.items():
            for i,w in enumerate(values):
                total[k][i]+=w/epochs
    model={k:[round(w,7) for w in row] for k,row in total.items()}
    return {"version":version or data("constants")["version"],"features":feature_names(),"bias":"first",
            "examples":len(order),"epochs":epochs,"weights":model}


def main():
    p=argparse.ArgumentParser(description="从联赛轨迹拟合生产选择，其他战术由 student.py 控制")
    p.add_argument("paths",type=Path,nargs="*",help="单席 .steps.jsonl、.jsonl.gz 或含轨迹的目录")
    p.add_argument("--output",type=Path,default=HERE/"training"/"student.json")
    p.add_argument("--validation",type=Path)
    p.add_argument("--epochs",type=int,default=20)
    opts=p.parse_args()
    if not 1<=opts.epochs<=500:
        p.error("epochs 范围为 1 到 500")
    if opts.output.suffix.lower()!=".json":
        p.error("模型输出文件需要 .json 扩展名")
    demo=HERE/"training"
    examples=list(samples(opts.paths or sorted(demo.glob("duel-*.steps.jsonl.gz"))))
    model=learn(examples,opts.epochs)
    opts.output.parent.mkdir(parents=True,exist_ok=True)
    opts.output.write_text(json.dumps(model,ensure_ascii=False,separators=(",",":"))+"\n",encoding="utf-8")
    print("训练决策",len(examples),"兵种",len(model["weights"]),"特征",len(model["features"]))
    validation=opts.validation or (demo/"holdout.steps.jsonl.gz" if not opts.paths else None)
    if validation:
        check=list(samples([validation]))
        hits=sum(choose(model["weights"],x,legal)==y for x,y,legal in check)
        print("独立轨迹中与示范者选择相同",hits,"/",len(check))
    print(opts.output)


if __name__=="__main__":
    main()
