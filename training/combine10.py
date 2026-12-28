"""Candidate composition. All additional behaviour is disabled by default."""
import pilot10,bastion10,eco10

class Bot(bastion10.BastionMixin,pilot10.PilotMixin,eco10.Bot):
    def __init__(self,*,drop_guard=False,house_guard=False,bridge=False,**kwargs):
        super().__init__(drop_guard=drop_guard,house_guard=house_guard,bridge=bridge,**kwargs)
    def pick_plan(self):
        super().pick_plan()
        if self._eco_note:
            self._eco_note['arm']=eco10.ARMS.get(eco10.net.MACRO[self.posture])
