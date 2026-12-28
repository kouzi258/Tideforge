# 领航训练实验与复现

本目录运行离线实验。玩家端只需要安装好的游戏和本机 Python。领航推理不需要 NumPy。只有离线训练与数学测试使用 NumPy。完整对战使用发行版 TideforgeMCP.exe。各项实验的预设条件见 [总协议](PLAN_8.md)、[矿区、规避与同局面干预](PLAN_8B.md)、[转产、守备与联合训练](PLAN_8C.md)、[转场、复侦与穿过炮火](PLAN_8D.md)、[多样性自对弈与最终选拔](PLAN_8E.md)、[追击、扩矿与局部救援](PLAN_8F.md) 和 [抢楼、保矿与转产](PLAN_8G.md)。

## 公平对局

在当前源码目录打开 PowerShell，将下面的裁判路径改为本机的 0.11.8 Release。quiet8.py 以低优先级运行，默认在两个或更少的逻辑处理器上，总上限 9%。本次跨代测试使用同一个 Windows 作业对象限制整棵进程树，通过 `$env:TF_CPU_PERCENT="50"` 指定最高 50% 的总配额。用 `$env:TF_WORKERS="6"` 可在本轮实验中设定并行度，最多 8 个，受 CPU 亲和性和各脚本自身限制。后台忙时限额会下降。识别到 Windows 的混合架构时优先选能效核和不同物理核的首个逻辑处理器，减少空闲时停放超线程造成的等待。只设置训练程序本身的亲和性，不改电源计划。无法验证硬上限或有另一批任务开着时停止。整机使用率还会计入其他程序。数据和判据见[同局验证协议](PLAN_10.md)与[配对复核](PROOF_10.md)。

```powershell
$env:TIDEFORGE_MCP = (Resolve-Path .\stage\TideforgeMCP.exe).Path
python.exe -B -X utf8 training/quiet8.py --check
python.exe -B -X utf8 training/quiet8.py training/test_ppo.py
python.exe -B -X utf8 training/quiet8.py training/battery8.py my_battery
python.exe -B -X utf8 training/quiet8.py training/wallcheck8.py --suite my_wall
python.exe -B -X utf8 training/quiet8.py training/panel8.py my_demo shipped off Phoenix --set public --size 8 --workers 2 --ticks 2 --limit 720
```

实验目录使用新的名字。中断后复用同一名字和完全相同的参数，可以恢复已完成的场次。变更控制器后请换一个名字。标准局的选择器支持 `shipped:evade0`、`shipped:fence0`、`shipped:no-boat`、`shipped:eyes-off`、`shipped:no-ppo` 等对照项。模拟器每秒 20 帧，传入 `--ticks 2` 表示每 100 毫秒可以提交命令。主网络在规则先验下选择作战方向和侦察意向，实际出兵和作战还受经济、前置条件、行军和局部危险限制。

## 领航同局验证与补充练习

训练档案、开发对局与独立测试和玩家存档分开。第 10 轮先把历史脚本接入同一裁判，再对同一版本逐个切换模型，随后用新的对局训练和筛选。第 11、12 轮单独检验改变真实战斗指令的效果。各批共用的开局不能重复计入独立样本。协议和复算入口如下。

| 关注点 | 约定与入口 |
| --- | --- |
| 版本、模型和接手 | [历史复测](RECHECK_10.md)、[网络单独开关](WIRING_10.md)、[接手与稳定性](RECOVERY_10.md) |
| 自我训练与候选 | [训练设计](LEARNING_10.md)、[选拔与保留题](FINAL_10.md)、[本地加速器](bridge/README.md) |
| 兵营下单 | [换一张兵单](ORDER_11.md)，核实真实付费、出厂和情报字段的影响 |
| 改变共同起始资金 | [按资金配对复测](CASH_13.md)，固定对手，比较神经网络在两档资金下的收益 |
| 遇到防御工事 | [单兵绕行](RELIEF_12.md)，核实真实坐标、指令回执与最初 12 秒的战况 |

每轮压缩包自带匹配的裁判、控制器、权重和独立目录下的脚本。解压后在各自的包内运行下列命令。第 10 轮可把 `wiring` 换成 `history`、`recheck`、`final`、`transfer` 或 `recovery`。复算权重需要和包内清单相同的 NumPy 版本。源码包单独提供开发方法，完整自动对局和原始权重留在对应实验压缩包中。

```powershell
python training/quiet8.py training/replicate10.py scores --panel wiring
python training/quiet8.py training/replicate11.py scores
python training/quiet8.py training/replicate12.py scores
python training/quiet8.py training/replicate13.py scores
```

## 目录索引

| 程序 | 用途 |
| --- | --- |
| lab.py | 外部脚本双席裁判和局后记录。每席只有自己的观察和查询权限。全局曲线及命令冲突诊断不会进入决策。 |
| elites.py、ambush8.py | MAP-Elites 陪练搜索。后者增加了绕墙、开缺口、转向和假动作。 |
| regatta8.py、turncoat8.py | 依据视野切换生产路线的陪练搜索，按实际下单变化与基地车行动保留不同策略。 |
| ppo8.py、learn8.py、fronts8.py | PPO 的概率、优势函数与更新。保留检查点、优化器和随机数状态。 |
| forecast8.py、outlook.py | 根据己方可见历史预测下一段时间可能见到的威胁。运行时的 outlook.py 位于 arena/bots。 |
| budget8.py、switch8.py、purchases8.py | 按局面分支比较采购方案，统计按兵种下单金额、可见接触与后续 90 秒转产。 |
| breakwater8.py、escort8.py、soundings8.py | 测试矿道防守、追击诱饵、空船、舰队和直升机等。 |
| field8.py、wake8.py、column8.py | 观察弹迹后的后队分散实验，记录真正走到集结点和终局仍存活的数量。 |
| signal8.py、skytrial8.py | 岚翼尝试用协议侦察，观察首次接触、确认后的支援指令与整场战绩。 |
| receiptcheck8.py | 复测科技建筑还未完工时的救急出售。 |
| logistics8.py、survey8.py | 对照转场预留、途中展开和失联复侦，保留未决与失效样本。 |
| zoning8.py、yard8.py、cashout8.py | 比较地图选址、基地车落脚时机和出售前的预估。 |
| powerplay8.py、invoices8.py | 比较打击电网、投资保留以及有订单但未见出厂的差异。 |
| league8.py、prefixes8.py | 根据往期结果调整抽样。保留多种对手并给交接战况逐帧去重。 |
| contest8.py、trainfront8.py | 固定开发题单、启动两个独立的 PPO 阶段并比较候选。 |
| landfall8.py | 复核反复被拒的技能与位置，试验利用电厂把生产线接到岸上。 |
| crossings8.py、landreview8.py、position8.py | 控制开局条件，比较驻军、扩矿、断矿和重工决策。只读取裁判接受的精炼厂落位。 |
| orelog8.py、test_orelog8.py | 在赛后核对卸矿车次，分别记录精炼厂、矿车到位和收款时间。 |
| tune_levels8.py、fieldtrial8.py | 复验四档内置陪练的侦察调整，开发对照与五档正式挑战分列。 |
| fortaudit8.py | 在 MSVC x64 开发终端中，通过 quiet8.py 传 build 参数，可在独立目录编译赛后伤亡观察器。要求同一份 Release 的 forge.lib、arena_core.lib 在裁判程序旁。编译后可对指定 TFR 运行 build/impact8/observe.exe 查看致命命中。已发布的数据包里有重放过的 288 场明细。 |
| airreview8.py | 将对战数据 ZIP 作为唯一参数，离线复算 576 场开局对照、同区连续损失与入选结果。仅需 Python 3.10 以上。 |
| runwaycheck8.py | 在正式封存前，独立复测开局候选，比较矿车损失和直升机反复阵亡。 |
| departure8.py | 比较先兵营、先矿、提前投入装甲或航空，统计新造单位实际到场、矿车损失和整局结果。 |
| bridge8.py、levels8.py | 基地车长途出击的时机，以及独立的五档对手表现对照。 |
| reproduce8.py | 从发布题单重打一场或一个开局的全部分支，检查胜负、帧数和终局校验。 |
| holdout8.py、confirm8.py、report8.py | 固定题单和版本，跑完后以裁判逐帧核对，再导出离线成绩。 |
| fireaudit8.py | 在赛后从原始重炮对局按发射单位编号核对真实弹道，实战 Bot 接触不到这些数据。 |
| traceppo8.py | 从记录的观测、动作概率、动作与收益重算四段 PPO 的 96 批参数，核对文件校验码和入选权重。 |
| evidence8.py | 将所有正式场次按编号与分支打包，附结果 CSV、策略日志、题单和摘要。 |

## 按原轨迹重算神经网络

在源码包根目录用下面的命令。依赖 NumPy，生成数据的环境是 Python 3.12.16、NumPy 2.3.5。这个复核过程不需要重跑对战，不写入游戏中的 Bot。若本地工具要求设置裁判路径，沿用上文的环境变量。

```powershell
python.exe -B -X utf8 training/quiet8.py training/traceppo8.py verify
python.exe -B -X utf8 training/quiet8.py training/traceppo8.py verify --stage matchplay
```

`training/published/gradient8/` 里的四份压缩 JSONL 从三个决策分支采用现有结构的阶段开始。依次为 helmsman、harborlight、fronts、matchplay，对应 40、20、24 和 12 批，合计 6,704 局。更早的探索使用了不同的网络结构。每份首行存阶段初始网络和学习参数，其余每行是一批已按原顺序排列的对局和更新前后摘要，不含该批更新后的权重矩阵。

- 轨迹中的 `t` 是本场决策时刻，`dt` 是时长。`x` 是己方观测特征，`prior` 是策略先验，`a` 是作战方向、侦察、海军任务的联合动作编号，`logp` 是采样时该动作的对数概率。`r` 和 `g` 分别是区间奖励和折扣因子。最后一步折扣为零。
- 先用训练时的种子初始化，再用首行中的初始策略重算梯度、价值网络和优化器。逐批验证策略文件与训练记录的 SHA-256。最后仅将作战、侦察、海军任务的共用参数与发行策略比较，独立的导航、采购和其他决策模块另行选拔。
- 这是对参数更新的复核。模拟器、原始回放和校验条件另见下文。不同 CPU 和浮点库可能破坏逐位一致性，发生偏差时脚本会指明阶段与批次。不会用原文件覆盖计算出的结果。

## 重打已发布的对照

在源码根目录运行。用环境变量 `TIDEFORGE_MCP` 指向同版本 Windows 游戏包里的原版裁判。自己重新编译会改变程序摘要，重打工具会指出哪些输入不一致。比赛对照的开局编号从 1 开始，分支从 0 开始。在 `main`、`reversal` 与 `search` 中，第 0 分支是游戏里的领航。独立的 `levels` 比较五档菜单对手，0 至 4 分别为简单、中等、困难、不可能和终极 Bot · 领航。

```powershell
python.exe -B -X utf8 training/quiet8.py training/reproduce8.py --panel main --number 1
python.exe -B -X utf8 training/quiet8.py training/reproduce8.py --panel reversal --number 1 --compare
python.exe -B -X utf8 training/quiet8.py training/reproduce8.py --panel search --number 1 --branch 0
python.exe -B -X utf8 training/quiet8.py training/reproduce8.py --panel levels --number 1 --branch 4
```

每个开局的复盘明细按决策方自己的时间，记录首次派侦察、复查、确认关键目标、转移基地、空降以外的生产、实际观察到出厂和出售。没有触发或旧对手没有相应日志时不会凭空补全。`strategy/selection.json`、权重和适应性陪练的谱系在完整回放包内。

`fieldtrial` 目录保留内置对手调整前后的两个版本，编号按开发开局排列。每个难度 20 组对照，汇总在 `arena/helm/fieldtrial.csv`，不参与排名。

`main` 有 144 个标准对局，`reversal` 有 64 个真实败局交接，`search` 有 8 个末期清场开局。各分支的具体编号见 `arena/helm/results.csv`。`levels` 有 40 种相同条件下的挑战，逐局见 `arena/helm/levels.csv`。挑战者固定用 0 号席，胜负按菜单对手的 1 号席记录。输出在 `training/runs/repeat8`，包含对局记录、模拟器时长、终局校验值和新回放。复验对局时会从头重演交接前的双方行动。文件名、生成时间与发布副本不同，检查时使用实际游戏状态。

源码包内的 `training/published` 保存最终模型来源、批次汇总、训练对手档案及对照清单。逆风题的开局来自脚本互打，`training/runs/rivermouth/films` 只包含上述交接所引用的原始模拟赛。游戏包不含玩家实战记录。训练记录里若提到历史脚本，是为了复测，没有增加游戏菜单里的对手数量。

完整历史实验含数万个局面及多代策略。源码中的小型复测只需要当前裁判。旧实验脚本涉及较早的检查点和中间档案，不能直接用新的控制器重建当时的所有数据。旧版归潮对照使用的规则和程序见下文。

---

# 归潮训练实验与复现

本目录是离线裁判与固定测试集生成器。正式策略位于 `arena/bots/Phoenix.py`，使用同目录下破阵、地图记忆和满编指挥模块。游戏运行不加载本目录的成绩或全局观测。

## 运行

先按项目说明构建 Windows x64 Release，在新的源码目录中打开 PowerShell。明确指定当前版本的裁判程序。也可以使用已解压的游戏包中的 `TideforgeMCP.exe`。

```powershell
$env:TIDEFORGE_MCP = (Resolve-Path .\stage\TideforgeMCP.exe).Path
python.exe -B -X utf8 training/quiet8.py training/validation.py --workers 2
python.exe -B -X utf8 training/quiet8.py tools/check_phoenix.py --workers 2
python.exe -B -X utf8 training/quiet8.py tools/phoenix_review.py
```

完整验证会生成 796 场录像和相应统计。仅需部分项目时，在第一条 Python 命令末尾追加一个或多个组名。核对脚本需要在根目录有可写的 `build` 子目录。复盘页制作使用这次发布的固定战例和说明。如改变策略或种子，请同时重选战例并重写对应说明。

| 组名 | 内容 |
| --- | --- |
| dev | 38 个保留原开局的开发样本，接手后测试同频、快反及关闭出售 |
| prefix | 固定种子 905281 生成两个留出组合各 72 个开局，自动筛选自然逆风分支并核对接手前的状态 |
| native | 标准经济 16 局与满编决战 8 局，对战两个不放水基准 |
| duel | 对破阵、疾潮、远港等 6 个脚本换边各打一轮 |
| equal | 种子 873860 和 742451，每个地图 22 个开局加 10 个机动对手，比较破阵、同频归潮和双方快反 |
| delay | 主动不操作 20 或 40 秒的额外压力测试 |
| pace | 在同样的不可能全力配置上比较旧版、慢速和快速归潮 |

`training/runs/freeze.json` 绑定当次实验的可执行文件和源码。中断后保持输入不变即可再次运行。切换构建或策略时请使用新的实验目录，保留旧实验。随包的 `scores.json` 记录跑分引擎指纹，`audit.json` 记录逐帧复验引擎指纹。发布前重新链接过嵌入帮助文档的裁判，全部 796 个终态和胜负已用发布程序重验。

## 设计

`PLAN.md` 是实验前的开发与留出规则。`gambit.py` 组合生产路线、出击时间、绕行与攻击目标。`maneuver.py` 独立控制驻军、骚扰、占领、出售和机动基地。`cross.py` 生成交叉开局，`handoff.py` 和 `relay.py` 只交接己方情报。`lab.py` 的统计与对手观测不传给被测 Bot。收入与兵力比较在局外进行。选拔统计不与真正的留出成绩混合。

这个套件复现冻结候选的评测，不重新执行全部开发期的策略搜索。测试的是同一对战引擎，未承诺不同 CPU、编译设置及解释器间浮点行为完全相同。跨版本观看以原始 .tfr 记录和 `--verify-replay` 为准。

## 完整训练数据包

`films/组名/局号.tfr` 对应 `results.csv` 的 `group` 与 `trial`。下列命令适用于解压后的训练数据目录。把 `$exe` 设为游戏包中裁判的路径。为避免旧版 PowerShell 把输出重定向成 UTF-16，示例以 Python 按字节保存 JSONL。

```powershell
$exe = (Resolve-Path ..\play-0.11.7\TideforgeMCP.exe).Path
& $exe --verify-replay films/compare/fast_043.tfr
python.exe -c "import subprocess,sys; subprocess.run([sys.argv[1], '--replay-data', 'films/compare/fast_043.tfr', 'world', '20'], stdout=open('043.world.jsonl','wb'), check=True)" $exe
```

`world` 只用于赛后复盘。训练时使用 `blue` 或 `red` 的单席视角，或从官方 SDK 读取观测。被测方在 `side=1` 时是红方。`runs.jsonl` 每行一局，提供开局定义、关键事件、各类命令次数、被拒命令、出售和按时间采样的经济兵力。外部双脚本局的 `curve` 每个样本为 `[秒, 本方, 对方]`，双方数值顺序为累计收入、按血量折算的战斗造价、配矿车的矿线、胜负判定据点数、按血量折算的据点价值、现金、科技等级。单席对内置 AI 的局不从另一席采集隐藏曲线。

只对已经完整写完最后一条指令、缺少结束记录的本机玩家 .tfr，可单独构建 `recover_player` 目标。运行 `recover_player.exe 原始.tfr 新副本.tfr`。工具验证每个输入和模拟帧，只在新文件中追加中断结束标记，不覆盖原件，也不推测未记录的操作。
