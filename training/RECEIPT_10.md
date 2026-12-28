# 从策略分歧到实际订单

`receipt10.py` 对照同一个开发面板里的两个控制器。只需 `methods.json`、`panel.json` 和 `films/vNN_MMMM.json`。支持 `record=False, archive=True` 的确定性评估，不需要录像文件，也不会启动游戏。

```powershell
python -B training/receipt10.py training/runs/round10 --reference shipped --candidate epoch6 epoch12 --detail --output receipts_round.json
python -B training/receipt10.py training/runs/landing10 --reference shipped --output receipts_landing.json
```

默认参照为 shipped，缺少时取首个版本。省略 `--candidate` 将其他版本分别配对。省略 `--output` 向标准输出写 JSON，指定时仅新建文件。通过 `impact10.inspect` 校验调度参数、题目、交接初态和存档字段，缺少所选版本中任何一局都会停止。脚本不验证录像或引擎二进制。

## 比较窗口

每对从己方实际开始控制的时刻计时，截止其中一局最早结束的**前一刻**。终局这一帧也排除。不同对照的窗口长度可能不同。交接前的收入、订单和部队不记到新控制器账上。时间单位为游戏秒。下文路径均位于 `candidates[版本]`。

| 字段 | 读法 |
|---|---|
| `coverage`、`first` | 可观测局数与首次分歧时间的 n、median、mean。后者只统计看到了分歧的局。字段缺失表示无可报告事件 |
| `earliest` | 最早出现差别的观测渠道，同秒并列用 + 连接。clock 仅表示决策时刻不同 |
| `first_pair` | 参照 > 候选。按同一秒的品种和数量抵消相同订单，忽略日志排列和单位 ID。如 `Factory*1>-` 表示当时仅参照多一份重工订单。对方以后可能补造。build 包括墙，nonwall_build 单独剔除墙，unit 为已知兵种，mobile 为实见交付 |
| `macro_update` | 首次宏观分歧时双方都更新记为 both，仅一方更新记为 one_updated。比较的是各自最近一次已记录的选择。任一日志达到行数上限后不向尾部延用 |
| `sequence.macro_paid` 等 | before、same_tick、after 表示首次决策分歧相对首次行动分歧的时序。decision_only、event_only、neither 指仅一类或两类都未发现分歧，unobserved 和 log_clipped 单列。intent 合并宏观、侦察和海运三头 |
| `since_macro` | 从首次宏观分歧到同秒或其后首次观察到该项差别的秒数。此前已有差别的项目也可能计入，需与 sequence 和 first 一并看 |
| `attained`、`units` | 两版分别首次观测到各项事件的分布，以及重点兵种的成功订单和已交付数。ordered_no_delivery_games 指共同窗口内已订而尚未观察到该类新单位的局数 |
| `last_delta` | 最后共同采样时刻 t 和当时各指标的候选减参照。earned 为己方接手后累计收入，gap 为接手后双方收入差，cash 为现金，active 为绑定矿车的矿井数，tech 为科技等级 |
| `cases` | 仅 `--detail` 输出。number 为题单下标加一。first 每项依次为首次分歧时刻、参照值、候选值。units 和 attained 先参照后候选，兵种数量按下单、交付排列 |

## 证据边界

- `lab.py` 的 training 记录引擎接受的生产订单，commissioned 只记录首次观察到的新就绪移动单位。未送达可能来自观察截止、取消或单位在两次观察之间损失。未知品种仍保留在 paid，未分类的差异品种列于 unknown_orders。
- 经济只比较双方都有的采样点，earned_250 为累计收入绝对差首次达到 250。内置对手没有 curve，开局只能使用相同的 60、120、180 秒收入里程碑。two_active 为至少两座矿井绑定矿车，second_refinery_order 只代表接手后第二次精炼厂下单。首次采样时已具备的矿和科技可能属于交接遗产。
- occupied_seats 和 fort_occupants 只取从零开局时首次发现房屋或堡垒有人驻扎的时刻。没有逐时人数，无法量化后续增援。factory_evidence 来自接敌快照的已就绪重工或成功坦克订单，只是能确认重工可用的时间上界。双方都没有直接证据时不填时间。
- 截击机、地面防空、反舰机和反潜机分别统计订单与交付，不能代表实际取得制空权或海战胜负。Academy、Lab、Orbital、Pulse 分项保留订单，科技等级另取 curve。建筑订单不能证明建成，更不能证明超武已发射。

**这些是日志中可观测到的先后关系。** 未记录的移动、目标选择、接敌、技能与销售也可能更早改变战局。不能据此推断某次宏观切换造成了后续订单或胜负差异。
