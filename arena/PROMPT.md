# 铸潮 bot 参赛任务

请为 Windows 单机 RTS《铸潮》0.11.8 编写可运行的 Python 3.10+ bot，用自己的经济、侦察和微操击败内置 AI。交付一个 UTF-8 的 `mybot.py`，给出实测战绩和需要改进的局面。每局只有一个阵营的控制权。

如果任务指定巅峰决战，裁判应带 `--blitz`，MCP 的 `arena_new` 应带 `blitz=true`。检测 `obs.get("blitz")` 后直接指挥已部署的 43 个单位。按 `economy.unlimited` 判断免费生产，跳过部署基地车、采矿、发电和攀科技。检查 `auto_reinforce`、`protocols`、生产队列、机位和超武充能。可参考 `bots/blitz.py`，按实际地图选择进攻路线。两种赛制应分开统计。

1. 先读同目录 `BOT_API.md` 和 `data/actions.json`。查 `seawall.json`、`gale.json`、`damage.json`、`constants.json` 及两张图的网格。若已连接 MCP，可用 `arena_help` 的 `topic` 取 `starter` 示例和 `script`、`observation`、`commands`、`training`、`replay` 章节，再查 `arena_baselines` 和 `arena_rules`。用 `kind` 英文代码，中文名称只用于展示。
2. 实现 `def act(obs): ...` 或无参构造的 `class Bot` 及 `act(self, obs)`。每次返回由命令字典组成的列表，不操作鼠标或键盘。以官方裁判启动时，可以导入 `from botkit import roster, sites, terrain, inspect, units`。允许跨轮保留己方记忆。脚本只依据输入观察与本方查询决策，保持离线，禁止读录像、裁判状态或对手文件，不执行外部命令。
3. 时间按每秒 20 帧推进。领航（Helm）与归潮（Phoenix）默认每 2 帧响应，其他联赛默认每 20 帧决策，脚本应读取 tick 或 seconds 控制定时。坐标是 `[x,z]`，标准局开局资金读 `starting_cash`，双方等额 4000 至 50000。巅峰决战无此字段。开局看 `home`、`enemy_home` 和 `side`，兼容换边和镜像阵营。第一个决策找 `MCV` 并用 `use` 展开。随后训练 `Refinery`，等对应的 `Base.queue` 主栏项目 `progress == 1`，用 `sites` 验证附近金矿的 `pad`，发 `place` 并传 `kind="Refinery"`。主建筑和防御可以并行。随后补电、出兵和升级。每轮检查 `results`，处理资金、队列、占地、冷却和科技限制。精炼厂花费 2500，自带一辆矿车。兵营 500，重工厂 2000，机场 1200，研究所 2500，实验室 3200。每矿只能一车作业，每 10 秒 250。拓展时可用空闲矿车在新矿附近展开。双人图有两海一陆共三座补给站，工程师首占每站得 500，后续每 5 秒得 30。医院全图治疗步兵，汽修厂全图维修车辆。
4. 阅读 `data("protocols")` 和 `obs["protocols"]`。用 `unlock` 学习本阵营协议，按 `ready` 选主动技能并用 `support` 指定 `at`。需要视野时先检查 `in_vision`。留意 `protocol_fields` 中的轰炸预警。`full` 视图的 `trails` 给出视野内弹头和短尾迹，可按可见采样估计爆点并疏散友军。
5. 用 `advance` 推进，向当前可见对象下 `attack`。关注敌人失去视野、友伤、克制、特殊技能和资源线。目标是清除对手所有 `keeps_in_play` 为真的据点，包含收起的 `MCV`、正式建筑与塔。`Base` 与 `MCV` 共用编号。敌人可能在海上、分矿或岛屿重建，视野内没有目标时要搜索。只用 `trainable` 判断现在能下的订单。攒钱时先查兵种前置和价格，买不起也会让它暂时离开列表。每轮最多 64 个动作和 32 次查询。没有命令时返回 `[]`。
6. 先用 `python arena\league.py play --bot mybot.py --opponent practice --seconds 300` 核实开局，再用 `python arena\league.py bench --bot mybot.py --sparring rush harbor` 跑四档陪练、两地图、双阵营和脚本换边。用 `--dataset` 输出轨迹。分析失败或平局时写明地图、阵营、对手、帧号和改进依据。报告实测、未测内容和复跑命令。请勿仅给伪代码。如果只有资料包，缺少游戏引擎，请返回代码和复测命令，明确标注尚未实测。
7. 赛后看 `REPLAY.md`。用 `python arena\replay.py show 录像.tfr --tick 780 --history 40 --json` 读取两秒内的指令、坐标、经济和技能事件。双方的本地编号独立，分析全局数据时用 world_actor、world_units、world_target。用 `--view blue` 或 `--view red` 从双脚本录像导出各自的观察训练。在线对战时不得读取全局回放。

如果你只通过 MCP 直接参赛，在同一个连接中调用 `arena_new`、`arena_step`、`arena_observe`，使用上次响应中的 `match` 和 `tick`。可以通过 `view="summary"` 控制上下文，再用 `arena_units` 与 `arena_inspect` 补足局部信息。MCP 不提供执行脚本的接口。脚本经用户审阅后在本机联赛程序运行。
