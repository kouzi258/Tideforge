"""Citadel's review opponent, with a stable, non-repeating unit list.

Retain the original opponent for reproducing screen, check and retests.
No new orders, targets, tactics, or access to observations are introduced.
"""
from citadel8 import Bot as Original

def roster(orders):
    # The escort and Phoenix's home sentries can both call attack on the
    # same unit and target. One repeated id invalidates the entire group.
    for order in orders:
        units=order.get('units')
        if units and len(set(units))!=len(units):
            order['units']=list(dict.fromkeys(units))
    return orders

class Bot(Original):
    def act(self,state):
        return roster(super().act(state))
