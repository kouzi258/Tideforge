"""Fourth corner of the reference ablation. No other option is overridden."""
import Helm

class Bot(Helm.Bot):
    def __init__(self):
        super().__init__(model='off')
    def pick_plan(self):
        assert self.model=='off'
        self.model='shipped'
        try:
            return super().pick_plan()
        finally:
            self.model='off'
