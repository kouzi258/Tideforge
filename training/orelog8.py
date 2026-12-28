"""Confirmed unloads for the optional post-match mine panel.

Only the post-match world stream enters this module. Nothing here is a
policy input. Sampling can miss a truck killed immediately after unloading.
Amounts are conservative, never filled in by a timer or income estimate.
"""
from math import dist

class OreLog:
    def __init__(self,side,arena):
        self.side=side
        self.mines={m['mine']:m for m in arena['mines']}
        self.sites={}
        self.waiting={}
        self.credit=0
        self.time=None
        self.rows=[]

    def observe(self,frame):
        t=frame['seconds']
        if self.time is not None and not 0<t-self.time<=.500001:
            raise ValueError('Mine log requires increasing samples at most half a second apart')
        crew={u['id']:u for u in frame['units'] if u['side']==self.side and u['kind']=='Hauler'}
        sites={u['mine']:u for u in frame['units'] if u['kind']=='Refinery' and
               u['side']==self.side and u.get('ready') and u.get('mine') in self.mines}
        earned=frame['sides'][self.side]['economy']['earned']
        entries=[]
        # Cargo can only be cleared by the game at a refinery. The previous
        # frame must show that same loaded unit at this exact unloading dock.
        # A lost or unobservable worker is not a receipt.
        for uid,(idx,load) in self.waiting.items():
            if uid in crew and crew[uid].get('cargo')==0:
                entries.append([t,idx,'paid',load])
        # Stations and protocol refunds can also increase earned. This is
        # only a consistency check on independently confirmed loads.
        if sum(e[3] for e in entries)>earned-self.credit:
            raise ValueError(('Unreconciled delivery',self.side,t,entries,self.credit,earned))
        self.rows.extend(entries)
        self.waiting.clear()
        current={}
        for idx,ref in sites.items():
            d=self.mines[idx]
            truck=crew.get(ref.get('worker'))
            current[idx]=(ref['id'],truck['id'] if truck else None)
            if (truck and truck.get('cargo')==d['value'] and truck.get('mine')==idx
                    and dist(truck['at'],d['unload'])<=.01):
                self.waiting[truck['id']]=(idx,d['value'])
        for idx in sorted(self.sites.keys()|current.keys()):
            before,worker=self.sites.get(idx,(None,None))
            after,assigned=current.get(idx,(None,None))
            if before!=after:
                if before is not None:self.rows.append([t,idx,'lost'])
                if after is not None:self.rows.append([t,idx,'site'])
            if assigned!=worker or after!=before:
                if assigned is not None:self.rows.append([t,idx,'worker'])
                elif after is not None and worker is not None:self.rows.append([t,idx,'idle'])
        self.sites=current
        self.credit=earned
        self.time=t

    def data(self):
        return dict(sites={i:dict(pad=d['pad'],sea=d['sea']) for i,d in self.mines.items()},events=self.rows)
