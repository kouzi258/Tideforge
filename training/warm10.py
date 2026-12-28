"""Compatibility fix for old rule variants during prefix observation only.

The original controller calls settle_workers() in observe_opening() before
read_front() has run. init_income mirrors Breaker and Phoenix using only the
receiving seat. No property is synthesised during the actual match.
"""
import os,argparse,sys,hashlib
from pathlib import Path
import lab,turn10,chronotest10 as chrono
from holdout8 import lock
from chronotest10 import digest
plain_game=lab.game

def init_income(bot,state):
    live=[u for u in state['own']if u['ready'] and not u.get('aboard')]
    bot.refs=bot.primary_income=[u for u in live if u['kind']=='Refinery']
    bot.income=sum(bool(u.get('worker'))for u in bot.refs)
    bot.supply=sum(u.get('service')=='supply'for u in live)
    bot.stream=bot.income*25+bot.supply*6

def warm(bot):
    plain=bot.observe_opening
    def observe(state,actions):
        init_income(bot,state)
        return plain(state,actions)
    bot.observe_opening=observe
    return bot

def game(job):
    if 'overture' not in job:return plain_game(job)
    loader=lab.load_bot
    first=True
    def load(spec):
        nonlocal first
        obj=loader(spec)
        if not first:return obj
        first=False
        assert spec==job['bot']
        return warm(obj)
    try:
        lab.load_bot=load
        return plain_game(job)
    finally:
        lab.load_bot=loader

def prepare():
    chrono.verify()
    items=['brigade.py','maneuver.py','warm10.py','turn10.py','turning.py','proof10.py',
           'network_probe10.py','confirm8.py','holdout8.py']
    lock(chrono.R/'supplement.json',dict(root=digest(chrono.R/'lock.json'),
        note='Added after standard games. Restore own income fields only when observing the common prefix.',
        source={f:digest(lab.HERE/f)for f in items}))

if __name__=='__main__':
    assert os.getenv('TF_QUIET')=='1' and not os.getenv('TF_TRAIN_FREEZE')and __debug__
    prepare()
    lab.game=game
    n=int(os.environ.get('TF_WORKERS',2))
    p=argparse.ArgumentParser()
    p.add_argument('mode',choices=['lead','behind','both','check'])
    opt=p.parse_args()
    for k in ('lead','behind'):
        if opt.mode in (k,'both'):turn10.test(k,n)
    prepare()
