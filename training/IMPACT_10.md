# 领航网络的行动与经济诊断

`training/impact10.py` 只读取指定面板的 `methods.json`、`panel.json` 和对应的 `films/vNN_MMMM.json`，不启动引擎，不导入 Bot，不读 TFR。脚本输出单份 `impact10/v1` JSON。它检查同一题、同一席位、控制器和交接状态。录像完整性、前缀逐帧一致性和统计显著性另由 `proof10.py`、`turn10.py` 验证。

## 使用

从 `source-0.11.8` 目录，在统一资源限制下运行。以下各条互相独立。省略 `--output` 时输出到标准输出，指定时只新建文件。

```powershell
python -B training/impact10.py --self-test
python -B training/impact10.py training/runs/chronicle10 --order field --case 4 --group --detail --output field_sample.json
python -B training/impact10.py training/runs/chronicle10 --detail --output economy_opening.json
python -B training/impact10.py training/runs/chronicle10/lead --detail --output economy_ahead.json
python -B training/impact10.py training/runs/chronicle10/behind --detail --output economy_behind.json
```

- 若面板有 `off`、`shipped:no-ppo`、`shipped` 三版，默认只选这三版。否则默认选全部。用 `--order 版本甲 版本乙` 明确指定要比较的版本，允许只选一版。新旧面板必须各自汇总。
- `--case 4` 选题单下标 4，即文件名后缀 0004。报告的 `number`、`improved_cases`、`regressed_cases`、`missing` 均从 1 计数，与 proof10 一致。仅 `--detail` 输出 `cases` 明细。
- `--partial` 只纳入所选版本全部存在的题，缺项列在 `missing`，当前无完整交集时停止。调度可能优先派发高资金长局，部分面板尤其不能外推胜率。
- `--horizon 120` 指开始控制后的 120 游戏秒。默认按 `cash_band f other map severity` 分组。可用 `--group f ef other` 自选，单写 `--group` 关闭分组。资金区间与 proof10 一致，分别为 4000、4001–10000、10001–25000、25001–49999、50000，决战单列。分组看的是共同开局资金，接手时现金另列。
- 调用 Python 接口时可直接用 `impact10.read_panel(path, order=[...], groups=["f","other"], horizon=120, detail=True)` 取得同结构字典。脚本内置合成自检只在内存进行。

## 先看成对结果

`chronotest10.py:48–114` 用固定种子抽取开局资金和部分对手参数，随后为了调度按地图、资金排序。每个版本复用同一题单。统计严格按 methods 里的原下标和 panel 里的原下标配对，文件写入顺序无关。对每个文件检查题目、时限、步长、策略配置、无训练采样、归档开关、交接状态与当前局控制器。各组别与整体使用同样的配对方式。

| JSON 路径 | 读法 |
|---|---|
| `overall.methods[版本]` | n 局的 win、draw、loss 和 score。胜计 1，平计 0.5，负计 0 |
| `overall.contrasts[]` | 差值方向为 candidate 减 reference。三版依次对照关闭全部、保留辅助网络、完整网络。后两者之差才衡量当前执行逻辑下 PPO 的增量 |
| `delta_score_pp`、`delta_win_pp` | 配对均分差和胜率差，单位为百分点。better、worse 以胜平负顺序计局。same_checksum 仅表示终局校验值相同 |
| `first_both_logged`、`first_at_start` | 双方都记录了首个宏观决策的题数，以及双方都恰好在接手时作出首决策的题数 |
| `comparable_at_start`、`different_at_start`、`first_transition` | 同一题同一控制起点分别比较宏观、侦察、海运。各头都有独立分母。三头齐备时才纳入 complete_at_start 和 joint_changed_at_start |
| `common_duration` | 每题取两版都在对局中的秒数与 horizon 的最小值。delta_buyers 是该时间内成功买过相应品种的局数差。delta_tank_delivered 是见到新坦克服役的局数差。delta_earned、delta_active 是同一题双方最后一个共同观测时刻的均值差，分母分别为 income_n、active_n |
| `equal_time`、`both_at_horizon` | 前者保留全部配对，使用每对的共同时间窗。后者只保留两局都活到 horizon 的配对。截断时间和生存本身也会受到策略影响，两者都应与全部终局结果并列看 |
| `groups[维度][值]` | 含该层的配对、首轮及后续意图、整段 whole_period 统计与固定时点结果。分组可能很小，不把个别资金档或对手的差异当成稳定普适优势 |

首轮之后，即使两版在同秒决策，视野、部队和资金也可能已经分化。两版同场景的终局对照能够描述替换控制器后发生的差异。**赛后按意图、胜负或存活时间再分组，只能描述相关性。** 主面板和接手面板共用部分起始对局，不能直接相加当成独立样本。

## 再看网络选了什么、最终做了什么

以下字段位于 `overall.methods[版本]`。

- `intent` 只读取 `strategy` 内名为 decision 的行，排除 mcv-decision。macro、recon、sea 各有首轮 first、后续事件次数 later、出现过该动作的局数 games_with_action、后续出现过该动作的局数 games_with_later、发生过切换的局数 changed_games 及切换次数 switches。长局会贡献更多事件。缺失的旧版输出头不计入对应分母，显式 `none` 属于有效海运选择。possibly_clipped 统计日志达到 260 行的局数。
- `intent.dispatch` 统计实际记录的侦察派遣，`boat_intent` 和 `boat_events` 统计运输模块接受的意图与后续行动。网络意图和执行可能不同。
- `posthoc_action_windows` 将决策后的事件归到当前策略窗口，截止下一次决策、36 秒或终局，右端不含。日志已满时舍去末个可能截断的窗口。每种动作下的 windows、seconds 给出次数与总暴露秒数。paid_Factory、matching_dispatch、event_sail 等均为窗口数，每窗每种事件最多计一次。既有订单、原有运输任务和其他规则也能产生这些事件。
- `orders.accepted` 来自 `lab.py:346–353` 的成功 train 回执。games 为购买过的局数，two_plus 为至少两笔的局数，count 为总笔数，median_first 为购买局首次下单相对控制起点的中位秒数。list_cost 为阵营表价合计，不扣出售、取消或退款，决战模式也不可视为实际现金消耗。
- `orders.commissioned_mobile` 来自 `lab.py:215–232` 首次观测到的新就绪移动单位。排除初始单位、交接时的队列、已知增援等。刚出生即阵亡的单位可能漏记。建筑不进入这张表。初始坦克、继承的坦克都不能算作本版新坦克。
- `economy.factory_evidence` 的 confirmed_ready 表示至少一次接敌快照记录了已就绪重工，或引擎接受了需要重工的坦克订单。unknown 表示缺少证据。absent_then_confirmed 进一步要求开局或交接时无重工。上述记录无法区分建造和占领，也不提供精确完工时间。下单 Factory 和 strategy 中的 build 都不能单独证明重工建成。

## 经济、交接和时间偏差

`lab.py:33–71,233–265,307–321` 记录的 curve 每行含时间、己方与对手快照。快照依次为累计收入、按剩余血量折算的武装力量价值、绑定矿车的矿井数、胜负判定建筑数、这些资产的折算值、现金、科技等级。内置对手没有 curve，缺失的均值输出 null。首局双方共同起始资金不会算作新增收入。

1. `economy.start` 只汇总交接局。earned 和 enemy_earned 是终局累计收入各自减去交接时累计收入的全样本均值。income_gap 是两者之差。finish 单列有终局快照的 n、现金、绑定矿车的矿井及兵力差。handoff_conversion 按交接时有无重工、单矿或多矿拆分，这些分组会重叠。by_result 只适合复盘。
2. `fresh_start_metrics` 只用于从零开局，refineries_ready_peak 为就绪精炼厂峰值分布，assigned_peak 为绑定矿车矿井峰值分布。交接局不使用整局峰值，改看 `post_curve` 中接手后实际采样的峰值和高于控制起点的局数。绑定矿车不会保证每次都能交矿。接手后建成的项目可能来自前一控制器留下的队列。
3. `at_horizon.ended_before` 单列提前胜平负，`at_risk` 只看达到该秒数的对局。accepted_games 按窗口内成功下过单的局数计，refinery_paid_twice 是窗口内两笔以上精炼厂订单的局数。commissioned_games 使用新单位交付记录。下单时间取左闭右开，观测与交付包含截止时点。开局不满 120 秒就赢的局不会被记作在 120 秒仍未扩矿。
4. `observed` 的 n 为能读取收入的局数，with_curve 为能读到更完整快照的局数。以实际采样时刻 age 为准，不插值。内置对手从零开局可使用 60、120、180 秒收入里程碑。若两边都没观察满 60 秒，这类对照的收入可以缺失，但其成功订单与最终胜负仍保留。

## 单例人工核对

按允许的 `chronicle10/films/v03_0004.json` 字段，field 在 99.45 秒获胜。首轮为 pressure、economy、land，后续还有 6 次 pressure。第 8.5 秒支付精炼厂，工作矿和已就绪精炼厂的整局峰值均为 1。第 89 秒支付重工，缺乏其就绪或新坦克交付的证据。该局没有 curve，累计收入分别为 2620 和 750，默认 120 秒分析应归入提前获胜。这是单文件字段核对，不能代表整体结果。
