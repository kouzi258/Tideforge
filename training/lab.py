"""Offline referee. Observations stay seat-local. Diagnostics never enter act()."""

from pathlib import Path
from collections import Counter
from concurrent.futures import ProcessPoolExecutor, as_completed
import os, sys, json, time, importlib, hashlib

HERE = Path(__file__).resolve().parent
sys.dont_write_bytecode = True
ARENA = HERE.parent / "arena"
sys.path[:0] = [str(ARENA / "sdk"), str(ARENA / "bots")]
if (HERE.parent / "stage/TideforgeMCP.exe").is_file():
    os.environ.setdefault("TIDEFORGE_MCP", str(HERE.parent / "stage/TideforgeMCP.exe"))
import botkit, tideforge as tf
if os.environ.get("TF_TRAIN_FREEZE"):
    sys.path.insert(0,os.environ["TF_TRAIN_FREEZE"])

EXE = tf.resolve_exe()
TIERS = {v["id"] for v in tf.baselines()}


def opposite(f):
    return "seawall" if f == "gale" else "gale"


def load_bot(spec):
    if isinstance(spec, dict):
        name = spec.get("module", "Phoenix")
        return importlib.import_module(name).Bot(**spec.get("params", {}))
    return importlib.import_module(spec).Bot()


def snapshot(s):
    r = tf.roster(s["faction"])
    army = workers = assets = 0
    for u in s["own"]:
        k = u["kind"]
        if k not in r:
            continue
        v = r[k]
        val = v["cost"] * max(0, min(1, u["hp"] / max(1, u["max_hp"])))
        if v["military"] and v["weapon"]["base_damage"] > 0 and (u["ready"] or u.get("aboard")):
            army += val
        if k == "Refinery" and u.get("worker"):
            workers += 1
        if u.get("keeps_in_play"):
            assets += val if k != "Base" else 2850 * u["hp"] / u["max_hp"]
    return [
        s["economy"]["earned"],
        round(army),
        workers,
        s["holdings"],
        round(assets),
        s["economy"]["cash"],
        s["technology"],
    ]


def position_assets(s):
    """Own recovery options at handoff. Stored for review, never sent to a bot."""
    units=s["own"]
    kinds=Counter(u["kind"] for u in units)
    yards=[u for u in units if u["kind"] in ("Base","MCV")]
    factory=kinds["Factory"]
    recover="yard" if yards else "factory" if factory else "capture" if kinds["Engineer"] or kinds["Barracks"] else "cut"
    return dict(capacity=recover,yard=len(yards),factory=factory,camp=kinds["Barracks"],
        engineer=kinds["Engineer"],airfield=kinds["Airfield"],dock=kinds["Shipyard"],
        health=max([round(100*u["hp"]/max(1,u["max_hp"])) for u in yards] or [0]),
        queued=sum(q["kind"]=="MCV" for u in units for q in u.get("queue",[])),
        income=sum(bool(u.get("worker")) for u in units if u["kind"]=="Refinery"),
        current=s["economy"]["cash"])


def deficits(curve):
    runs = [None, None]
    result = [None, None]
    worst = [0, 0]
    for t, a, b in curve:
        if t < 60 or t > 240:
            continue
        for i, (pct, delta) in enumerate(((0.25, 1000), (0.4, 1200))):
            gap = b[i] - a[i]
            worst[i] = max(worst[i], gap)
            if gap >= delta and gap >= pct * b[i]:
                if runs[i] is None:
                    runs[i] = t
                if t - runs[i] >= 30 and result[i] is None:
                    result[i] = runs[i]
            else:
                runs[i] = None
    return result, worst


def sight_history(stats, obs):
    # This is an observer-side record of the evidence a policy received.
    # It is only used for post-match evaluation, never as input to act().
    t=obs['seconds']
    visible={u['kind'] for u in obs['enemy'] if u.get('in_vision',True)}
    for channel,types in (
        ('capital_ship',('Cruiser','Carrier')),('submarine',('Sub',)),
        ('shipyard',('Shipyard',)),('naval_transport',('Lander',)),
        ('gunship',('Gunship',)),('strike_air',('Mariner','Bomber','Interceptor')),
        ('artillery',('Gun','Barrage','Bombard','Mortar','Cruiser')),
        ('fire_base',('Bastion','Citadel')),('mcv',('MCV',)),
        ('armor',('Siege','Tank')),('foot',('Rocket','Rifle','Warden'))):
        if visible.isdisjoint(types):continue
        if channel not in stats:
            counts=Counter(u['kind'] for u in obs['own'] if u['ready'])
            pending=Counter(k['kind'] for u in obs['own'] for k in u.get('queue',[]))
            stats[channel]=dict(first=t,tag=sorted(visible.intersection(types)),
                 money=obs['economy']['cash'],tech=obs['technology'],owned=dict(counts),pending=dict(pending),
                 samples=0,last=t)
        stats[channel]['last']=t
        stats[channel]['samples']+=1

def concurrent_sale(before_me, before_them, issued, replies, attack):
    """Post-step audit only. A seat's id is not shared by its opponent."""
    target=next((u for u in before_me["enemy"] if u["id"]==attack.get("target")),None)
    if target is None:return
    for a,r in zip(issued,replies):
        if a["cmd"]!="sell" or not r.get("ok"):continue
        actor=next((u for u in before_them["own"] if u["id"]==a["actor"]),None)
        if actor and (actor["kind"],actor["at"])==(target["kind"],target["at"]):
            return [target["kind"],target["at"]]


def game(job):
    tag = job["tag"]
    root = Path(job["root"])
    root.mkdir(exist_ok=True, parents=True)
    target = root / (tag + ".json")
    if target.exists():
        saved = json.loads(target.read_text("utf8"))
        if saved["job"] != job:
            raise RuntimeError("run name collision")
        return saved
    milestones = {}
    descriptors = Counter()
    touched=set()
    events={}
    rival_bad = Counter()
    conflicting=[]
    build_contention=[]
    learn=job.get("archive",False)
    measures = Counter()
    started = time.monotonic()
    who = job["bot"]
    op = job["rival"]
    side = int(job.get("side", 0))
    ext = isinstance(op, dict) or op not in TIERS
    assert ext or not side
    scripts = [load_bot(who)]
    before=load_bot(job['overture']) if 'overture' in job else None
    handoff=None
    assets=None
    purchases=[]
    commissioned=[]
    purchased_kinds=Counter()
    inherited=Counter()
    issued_ids=set()
    first_worker=None
    contacts={}
    if before:
        assert ext
        assert job['turnover']*20%job['ticks']==0
    factions = [job["f"], job.get("ef", opposite(job["f"]))]
    if ext:
        scripts.append(load_bot(op))
    if job.get("rollout") is not None:
        from rollout import Sample
        sampler=Sample(job["rollout"])
        scripts[0].sample_policy=sampler
    names = [
        job.get("label", who if isinstance(who, str) else "Phoenix"),
        job.get("other", op if isinstance(op, str) else "Challenger"),
    ]
    if side:
        scripts.reverse()
        factions.reverse()
        names.reverse()
    ticks = job.get("ticks", 20)
    delay = job.get("delay", 0)
    curve = []
    sales = []
    bad = Counter()
    examples = {}
    commands = Counter()
    end = None
    queries = 0
    actions_sent = 0
    previous_tick = -1
    largest_gap = 0
    fast_after = job.get("after", 0)
    with tf.Env(exe=EXE, ticks=ticks, replay_dir=root) as env:
        first = env.reset(
            map=job["map"],
            faction=factions[0],
            enemy_faction=factions[1],
            opponent="external" if ext else op,
            limit_seconds=job.get("limit", 900),
            labels=names,
            starting_cash=job.get("cash"),
            record=job.get("record", True),
            blitz=job.get("blitz", False),
        )
        obs = [first] + ([env.observe(1)] if ext else [])
        while True:
            me = obs[side]
            t = me["seconds"]
            # Seat-local receipt of the first active observation of each
            # newly trained platform. Never count an initial scout, a yard
            # changing shape, a protocol drop or a queued unit as a delivery.
            # The simulator can destroy a unit before the next observation,
            # so this is a conservative check, not an exact spawn timestamp.
            if learn:
                if not issued_ids or t<=job.get('turnover',0):
                    issued_ids.update(u['id'] for u in me['own'])
                    if t==job.get('turnover',0):
                        # The new controller should not be credited for the
                        # predecessor's orders. With two identical factories
                        # treat ambiguous deliveries as the earlier orders.
                        inherited.update(w['kind'] for u in me['own'] for w in u.get('queue',[]))
                for u in me['own']:
                    if u['id'] in issued_ids or not u['ready']:continue
                    issued_ids.add(u['id'])
                    kind=u['kind']
                    if u.get('reinforcement'):continue
                    if inherited[kind]:
                        inherited[kind]-=1
                    elif purchased_kinds[kind]:
                        purchased_kinds[kind]-=1
                        commissioned.append([t,kind,u['id']])
            if ext and (end or me["tick"] % (20 if t <= 240 else 200) == 0):
                curve.append([t, snapshot(me), snapshot(obs[1 - side])])
            if job.get("metrics") and (end or me["tick"] % 10 == 0):
                if t>=job.get('turnover',0):sight_history(contacts,me)
                seats = sum(len(x.get("passengers", ())) for x in me["own"] if x["kind"] == "House")
                forts = [x for x in me["own"] if x.get("fort")]
                mines = sum(bool(x.get("worker")) for x in me["own"] if x["kind"] == "Refinery")
                if t<=180:
                    if first_worker is None:
                        first_worker=next((u['id'] for u in me['own'] if u['kind']=='Hauler'),None)
                        if first_worker is not None:milestones['first_worker']=t
                    elif not any(u['id']==first_worker for u in me['own']):
                        milestones.setdefault('worker_loss',t)
                    measures["opening_walls"]=max(measures["opening_walls"],sum(x["kind"]=="Wall" for x in me["own"]))
                tracked = {
                    "mines": mines,
                    "occupied_seats": seats,
                    "forts": len(forts),
                    "fort_occupants": sum(len(f.get("passengers", ())) for f in forts),
                    "stations": sum(x["kind"] == "Station" for x in me["own"]),
                    "scout_contact": sum(x["kind"] == "Scout" for x in me["enemy"]),
                    "refineries": sum(x["kind"] == "Refinery" and x["ready"] for x in me["own"]),
                    "mobile": sum(x["kind"] == "MCV" and t > 30 for x in me["own"]),
                }
                for task, number in tracked.items():
                    if number:
                        milestones.setdefault(task, t)
                        measures[task] = max(measures[task], number)
                if 30 <= t <= 180:
                    measures["working_samples"] += int(mines > 0)
                    measures["opening_samples"] += 1
                if t in (60, 120, 180):
                    milestones[str(int(t)) + "s_earned"] = me["economy"]["earned"]
            if learn and (end or me["tick"] % 20==0):
                from math import dist
                mepos=me["home"]
                reach=max(50,dist(mepos,me["enemy_home"]))
                if me["enemy"]:descriptors["contact_seconds"]+=1
                for u in me["own"]:
                    k=u["kind"]
                    if k in ("Base","MCV"):
                        descriptors["max_migration"]=max(descriptors["max_migration"],round(dist(mepos,u["at"])/reach,3))
                        if u.get("sea"):descriptors["water_mcv"]+=1
                        if k=="MCV" and t>4:
                            if u["order"]=="crush":descriptors["ram_seconds"]+=1
                            if any(e["kind"]=="Barracks" and dist(e["at"],u["at"])<10 for e in me["enemy"]):descriptors["gate_seconds"]+=1
                    if k=="House"and u.get("passengers"):descriptors["garrison_seconds"]+=1
                    if k in ("Carrier","Cruiser","Frigate","Gunship","Bomber","Airfield","Shipyard","Academy","MCV","Engineer"):
                        events.setdefault(k,t)
                    if k in ("Scout","Hauler","MCV","Engineer","Gunship"):
                        for m in me["mines"]:
                            if dist(m["pad"],u["at"])<12:touched.add(m["mine"])
                descriptors["mines_checked"]=len(touched)
                descriptors["income_peaking"]=max(descriptors["income_peaking"],sum(1 for u in me["own"] if u["kind"]=="Refinery" and u.get("worker")))
                if ext:
                    enemy=obs[1-side]
                    if enemy["economy"]["losses"]>0:events.setdefault("enemy_loss",t)
            if learn and ext:
                for v in obs[1-side].get('results',[]):
                    if not v.get('ok'):rival_bad[str(v.get('error'))]+=1
            if end:
                break
            orders = []
            for i, (bot, s) in enumerate(zip(scripts, obs)):

                def query(key, args):
                    nonlocal n
                    n += 1
                    if n > 32:
                        raise ValueError("query limit")
                    return getattr(env, key)(**args, side=i)

                n = 0
                botkit._query = query
                first_act=bool(i==side and before and t<job['turnover'])
                if before and i==side and t>=job['turnover']:
                    a,b=snapshot(me),snapshot(obs[1-side])
                    handoff=[t,a,b]
                    assets=position_assets(me)
                    assert handoff==job['position'], (job['tag'],handoff,job['position'])
                    before=None
                player=before if first_act else bot
                actions = (
                    []
                    if (i == side and t < delay or i != side and s["tick"] % job.get("rival_period", 1))
                    else player.act(s)
                )
                if first_act and hasattr(bot,"observe_opening"):
                    bot.observe_opening(s,actions)
                if i == side and t >= max(fast_after, delay):
                    queries += 1
                    if actions:
                        actions_sent += 1
                    if previous_tick >= 0:
                        largest_gap = max(largest_gap, s["tick"] - previous_tick)
                    previous_tick = s["tick"]
                assert len(actions) <= 64
                orders.append(actions)
            rival_state=obs[1-side] if ext else None
            first, _, term, trunc, info = env.step(
                orders[0],
                ticks=job.get("rapid", ticks) if t >= job.get("after", 0) else ticks,
                enemy_actions=orders[1] if ext else None,
            )
            obs = [first] + ([info["other"]] if ext else [])
            end = term or trunc
            for a, r in zip(orders[side], obs[side]["results"]):
                k = a["cmd"]
                commands[k] += 1
                if r["ok"] and k=="wall":
                    count=r.get("accepted",1)
                    measures["walls_placed"]+=count
                    if t<60:measures["walls_before_60"]+=count
                if learn and r["ok"] and k=="train":
                    unit=tf.roster(me["faction"])[a["kind"]]
                    if t>=job.get("turnover",0):
                        purchases.append([t,a["kind"],unit["cost"]])
                        if unit["class"]!="building":
                            purchased_kinds[a["kind"]]+=1
                    if unit["military"] and unit["class"]!="building":
                        descriptors[unit["class"]]+=unit["cost"]
                if not r["ok"]:
                    if k=='place' and ext and any(b.get('cmd')=='place' and
                            b.get('kind')==a.get('kind') and b.get('at')==a.get('at') and accepted.get('ok')
                            for b,accepted in zip(orders[1-side],obs[1-side]['results'])):
                        build_contention.append([t,a['kind'],a['at']])
                    key = k + " " + str(r.get("error", r.get("reason", "?")))
                    bad[key] += 1
                    examples.setdefault(key, [t, a, r])
                    if ext and k=='attack' and r.get('error')=='target_unavailable':
                        sold=concurrent_sale(me,rival_state,orders[1-side],obs[1-side]['results'],a)
                        if sold:conflicting.append([t,*sold])
                if k == "sell":
                    u = next(u for u in me["own"] if u["id"] == a["actor"])
                    sales.append(
                        [t, u["kind"], u["id"], u["sale_value"], r["ok"], me["economy"]["cash"], me["holdings"]]
                    )
        a, b = me["final_economies"][side], me["final_economies"][1 - side]
        com, worst = deficits(curve)
        stats = dict(
            job=job,
            decisions=queries,
            active_steps=actions_sent,
            max_gap_ticks=largest_gap,
            result=me["result"],
            seconds=t,
            checksum=me["checksum"],
            earned=[a["earned"], b["earned"]],
            handoff=handoff,
            handoff_assets=assets,
            evidence=contacts,
            post_orders=getattr(scripts[side],'post_orders',0),
            post_hits=getattr(scripts[side],'post_hits',0),
            shifts=getattr(scripts[side],"shift_log",[]),
            training=purchases,commissioned=commissioned,
            budget={k:getattr(scripts[side],k,0) for k in ("delay_count","foot_paid")},
            kills=[a["kills"], b["kills"]],
            sales=sales,
            commands=commands,
            bad=bad,
            simultaneous_sales=conflicting,simultaneous_construction=build_contention,
            examples=examples,
            deficit=com,
            worst=worst,
            curve=curve,
            trace=getattr(scripts[side], "trace", []),
            strategy=getattr(scripts[side],"reasons",[]),
            navigation=getattr(scripts[side],"motion_history",[]),
            travel=round(getattr(scripts[side],"migration_delta",0),2),
            intelligence=getattr(scripts[side],"notices",[]),
            fire_steps=getattr(scripts[side],"avoided_log",[]),
            evasions=getattr(scripts[side],"evaded",0),
            spacing=getattr(scripts[side],"spread_count",0),
            transport=getattr(scripts[side],"boat_events",[]),
            rival_transport=getattr(scripts[1-side],"boat_events",[]) if ext else [],
            intel={k:round(getattr(scripts[side],k,0),2) for k in ("discoveries","valuable_intel","recon_legs","vision_time","industry_dark","intel_debt","lookout_count","improvements")},
            metrics=measures,
            descriptors=descriptors,
            events=events,
            rival_bad=rival_bad,
            maneuvers=getattr(scripts[side],"reason",[]),
            opposing_maneuvers=getattr(scripts[1-side],"reason",[]) if ext else [],
            milestones=milestones,
            interrupts=getattr(
                getattr(scripts[side], "player", getattr(scripts[side], "current", scripts[side])),
                "handled",
                {},
            ),
            replay=env.replay.name if env.replay else None,
            wall=round(time.monotonic() - started, 2),
        )
    if job.get("rollout") is not None:
        from rollout import trajectories
        stats["trajectory"]=trajectories(sampler, stats)
        if not job.get("record"):
            stats["curve"]=stats["strategy"]=stats["trace"]=stats["intelligence"]=[]
    tmp = target.with_suffix(".tmp")
    tmp.write_text(json.dumps(stats, ensure_ascii=False, separators=(",", ":")), "utf8")
    tmp.replace(target)
    return stats


def series(jobs, workers=6, verbose=True):
    if os.environ.get('TF_QUIET')=='1':workers=min(8,max(1,int(os.getenv('TF_WORKERS','2'))),workers)
    output = []
    with ProcessPoolExecutor(max_workers=workers) as pool:
        pending = {pool.submit(game, j): j["tag"] for j in jobs}
        for f in as_completed(pending):
            v = f.result()
            output.append(v)
            if verbose:
                print(
                    pending[f],
                    v["result"],
                    v["seconds"],
                    v["earned"],
                    v["deficit"],
                    len(v["sales"]),
                    sum(v["bad"].values()),
                    v["wall"],
                    flush=True,
                )
    return sorted(output, key=lambda g: g["job"]["tag"])


DEV = [("bay", "seawall"), ("strait", "gale")]
TEST = [("bay", "gale"), ("strait", "seawall")]


def jobs(root, name, bot, foes, pairs=DEV, **kw):
    for m, f in pairs:
        for foe in foes:
            yield dict(
                root=str(HERE / "runs" / root),
                tag=f"{name}_{m}_{f}_{foe}",
                bot=bot,
                rival=foe,
                map=m,
                f=f,
                **kw,
            )


if __name__ == "__main__":
    series(
        list(
            jobs(
                "baseline",
                "original",
                "Breaker",
                [
                    "Breaker",
                    "rush",
                    "harbor",
                    "Nomad",
                    "Roller",
                    "guard114",
                    "impossible_full",
                    "impossible_attack",
                    "hard",
                ],
            )
        )
    )
