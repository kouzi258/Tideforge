"""从示范录像学习生产选择。部署、矿场与战斗控制复用示例指挥逻辑。"""
import json
from pathlib import Path
from commander import Commander
from policy import pick


class Bot(Commander):
    def __init__(self):
        super().__init__()
        self.policy=json.loads((Path(__file__).resolve().parents[1]/"training/student.json").read_text("utf-8"))

    def plan(self,s):
        build=["Refinery","Plant","Barracks","Factory","Refinery","Academy","Plant","Bastion","Lab","Plant"]
        next_unit=pick(self.policy,s)
        return build,[next_unit or "Rocket"],24,58,16
