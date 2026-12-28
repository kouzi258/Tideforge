# Tideforge 0.11.8 · Bot API

## 领航、归潮与决策间隔

标准经济下双方开局各有 `starting_cash` 资金。范围 4000 至 50000，整数，默认 4000。该字段位于观测顶层，只描述公开初始值。即时余额只取自己的 `economy.cash`。巅峰决战没有初始资金字段，调用时不能同时传入 `blitz=true` 和 `starting_cash`。

- Python SDK 支持 `env.reset(starting_cash=9357, record=True)`。MCP 用 `arena_new` 的同名参数。
- `py -3 arena/league.py duel --bot Helm --rival Phoenix --cash 9357 --swap --seconds 1200` 换边复测。
- `py -3 arena/league.py play --bot Helm --opponent impossible_full --cash 50000` 测试富裕开局。桌面挑战用 `Tideforge.exe --helm --cash 50000`。

游戏每秒 20 个模拟帧。桌面领航与归潮每 2 帧可下达紧急指令，整队、扩张和生产另有时钟。竞技场有领航或归潮时，`league.py` 默认每轮 2 帧，其他对局默认 20 帧。双席对局采用相同的步长。用 `--ticks 20` 可显式统一为每秒一次。调用 SDK 或 MCP 时由调用者决定推进多少帧，跨过的观察机会不能补发。

- `py -3 arena/league.py duel --bot Phoenix --rival Breaker --swap --seconds 900` 可换边复测。
- `py -3 arena/league.py play --bot Phoenix --opponent impossible_full --map strait --seconds 1200` 运行全力档。
- `arena_baselines` 的 `reaction_ticks` 和 `reaction_seconds` 描述局部警戒的检查间隔。练习沿用原节奏，标准、强敌、不可能分别为 8、4、2 帧。`decision_seconds` 是主决策的名义间隔。波次、技能和生产另受战况、冷却与资金影响。

- 四档原生对手开局都有不同的倾向。竞技场按公开地图、阵营、模式和相同的开局资金选择，同一版本的同一赛题会拿到相同倾向。桌面连续重开轮换倾向。对战期间不读取录像推断对手。赛后在 [录像头](REPLAY.md) 中可查 `native_plan`。原生难度的 `first_wave_schedule` 是参考值，实际出击还受集结、侦察与局部警报影响。

## 个人实战、建筑记忆与出售

玩家从「对手选择」选择「终极 Bot · 领航」时，红方运行 [Helm.py](bots/Helm.py)，每 2 帧观察一次，加载随包权重。桌面版的其余四项对应 `practice`、`standard`、`hard`、`impossible`。开发用陪练和 `impossible_full` 仍可在竞技场调用。桌面通过启动参数指定的 [Phoenix.py](bots/Phoenix.py) 每 2 帧决策，破阵、疾潮、远港每 20 帧决策。对手遵循本局迷雾开关。暂停、查看帮助和读档时不会补发历史操作。更多信息见 [玩家录像](REPLAY.md)。

- `last_seen_buildings` 只含目前已失去视野的敌方建筑。每条有 `kind`、`faction`、`at` 和 `seen_tick`。没有实时耐久、队列或可跟踪的隐藏 ID。再次侦察后更新或删除。建筑在雾中出售、被毁或收起时，旧记录仍可能存在。
- 兵种表的 `weapon.blind_fire` 标明自动炮击资格。Gun、Mortar、Barrage、Bombard、Cruiser 在待命或驻守时会先处理可见敌军，再考虑射程内的旧址。己方单位的 `auto_blind_fire` 表示是否启用。可用 `stop` 暂停自动炮击，`hold` 恢复。手动 `ground` 只认坐标，会持续射击，可能误伤友军。
- 自有非中立建筑提供 `can_sell` 与 `sale_value`。确认出售前请检查 `holdings`。出售指挥部会移除基地车，迁移请用 `use` 收起。普通经济的残值按耐久比例折算半价，再退队列。巅峰决战无返款。
- 观测、模型特征、决策职责保持分离。原有学徒权重沿用 0.11.5 的特征顺序，当前版本未重新训练。

这是训练与复赛使用的接口契约。C++ 负责唯一一份战斗、科技、采矿、迷雾和陪练逻辑。对局固定步长 0.05 秒。每次启动一个进程，同时维护一局。想并行采样时创建多个独立的 `Env`。

## 巅峰决战

0.11.5 支持独立的决战开局。MCP 使用 `arena_new` 并传 `{"blitz":true,"map":"bay","opponent":"impossible_full","faction":"gale","record":true}`，Python SDK 用 `Env.reset(blitz=True)`，本地裁判用 `--blitz`。不传该选项时沿用标准开局。

- 用 `if obs.get("blitz", False)` 识别赛制。双方各有 16 座已建成的正规建筑、43 人口、两座机场、两座超武、3 点协议与永久 T3。首轮 Pulse、Orbital 的充能为 48、75 秒。默认有战争迷雾。
- `economy.unlimited` 为真时，资金显示 0，`cash`、`earned` 和 `spent` 不限制生产。无需电力和收入，禁建 Plant、Refinery 和 Hauler。单位原价仍用于晋级和战损。保留训练时间、机位、弹药、人口和各自的真实生产建筑。单位速度倍率见 `constants.json` 中的 `blitz.production_rate`，只影响部队生产。
- `auto_reinforce` 默认开启。每 40 帧空闲工厂补齐初始兵种缺口，包含已经排队的订单。发送 `{"cmd":"reinforce","enabled":false}` 关闭己方补员，已排队的订单继续。标准模式会拒绝此命令。手动排队可超过开局兵数，上限 100 人口。
- 协议数据的 `nodes[].blitz` 提供决战版说明与训练进度增量。海堤 recovery 按战损增加 0.04，岚翼 bounty 按击杀增加 0.06，仅作用于每座正在工作的生产建筑的队首部队。
- [三套脚本共用的决战策略](bots/blitz.py) 与 [开局实战全局日志](replays/巅峰突袭.jsonl) 可直接查阅。保留正式建筑、防御塔和基地车的胜负判定。

```powershell
python arena/league.py duel --blitz --bot Breaker --rival harbor --map bay --faction gale --seconds 900 --swap
python arena/league.py bench --blitz --bot Breaker --opponents practice standard hard impossible_full --ticks 15 --transport mcp --jobs 4
```

## 消灭全部据点

标准模式下，双方各从一辆基地车起步。在整帧结束时检查 `holdings`，一方归零即出局，同帧归零判平。计入基地车、指挥部、已放置的正规建筑、防御塔和超级武器，海陆规则一致。围墙、临时堡、占领或驻军的中立设施、信标矿车、队列中未放置的套件都不计。出售或被工程师接管最后一座也会出局。

- 用 `u.get("keeps_in_play", False)` 判断当前观察到的对象。单位表和 `data("constants")["victory"]` 给出公开规则。敌方在迷雾中的据点总数不会下发。只剩海上设施时，要派有对应攻击能力的舰船或飞机。
- `MCV` 与 `Base` 切换时沿用同一对象编号。重工厂可花 2,850 补建基地车。用 `sites("Base", near=rig["at"], actor=rig["id"])` 核对己方就绪基地车的展开位置，抵达后用 `use`，无需购买 Base。查询不会占地，真实放置失败后应换址或清除阻挡。
- 公开地形 `land_regions` 按 z 逐行排列，每段是闭区间 `[起始 x, 终止 x, 连通区域号]`，使用绝对 x。不同陆块之间需要两栖、海军或空运。该表不包含活动单位、围墙或玩家建筑。矿车展开前先检查己方 `can_toggle_beacon`，不要让负责采矿的唯一车辆停工。

## Python 脚本入口

提交一个 Python 3.10+ UTF-8 文件。可以写模块级 `act(obs)`，也可定义无参 `Bot` 类并实现 `act(self, obs)`。每局重建进程，模块变量与实例字段可用于记忆。当前状态以字典传入，返回最多 64 项命令字典组成的列表。空列表表示等待。输出到 `print` 的调试文字转至标准错误，协议独占标准输入和标准输出。标准库足够运行全部示例，脚本可导入同目录的模块。

```python
from botkit import roster, sites

def act(obs):
    for u in obs["own"]:
        if u["kind"] == "MCV" and u["ready"]:
            return [{"cmd": "use", "actor": u["id"]}]

    base = next((u for u in obs["own"] if u["kind"] == "Base" and u["ready"]), None)
    if not base:
        return []
    if base["queue"]:
        work = base["queue"][0]
        if work["progress"] == 1:
            ore = obs["mines"][obs["side"]]
            spots = sites(work["kind"], ore["at"])
            if spots:
                return [{"cmd": "place", "actor": base["id"], "at": spots[0]}]
    elif "Refinery" in obs["trainable"] and not any(u["kind"] == "Refinery" for u in obs["own"]):
        return [{"cmd": "train", "kind": "Refinery", "actor": base["id"]}]
    return []
```

这是采矿闭环。继续参考 [starter.py](bots/starter.py) 增加军队。`bots/commander.py` 包含两个阵营的经济、集火、技能和集结逻辑。`rush.py`、`harbor.py` 用不同建造与出击计划。`student.py` 结合训练得到的生产策略。

### botkit 只读查询

裁判将查询绑定到调用脚本所在的席位。每轮最多 32 次，查询不消耗游戏时间。默认每轮最多 5 秒真实时间，可用联赛参数 `--timeout` 修改。

| 调用 | 返回内容 |
| --- | --- |
| `roster(obs["faction"])` | 按英文 kind 索引的完整阵营表。使用返回值时视为只读。 |
| `data("protocols")` | 两棵协议树、经验阈值和各节点的生效条件、半径、冷却与具体效果。 |
| `data("damage")` | 伤害类型索引。`data("strait-grid")` 读取大图静态格网。 |
| `sites("Refinery", near=[-40,-10], limit=8, radius=26)` | 坐标数组，按离 near 的距离升序。limit 1 至 64，radius 1 至 64。只查询建造范围和已知障碍，不检查预制进度、科技和现金。 |
| `terrain(center=[0,0], radius=10)` | 局部静态地形和即时可见性。半径 1 至 48，边缘会裁剪，按返回的 origin 定位。 |
| `units(team="enemy", kind="Tank", near=[0,0], radius=30, offset=0, limit=16)` | 页对象含 `total` 和 `units`，按距离排序。team 支持 own、enemy、neutral。可传 `ids` 列表进一步筛选。 |
| `inspect(actor)` | 己方在场对象详情、技能、可生产列表或最近 24 个可见敌人的攻击估算。含 gap、direct、can_hit、can_crush、in_range。 |
| `features(obs)`、`feature_names()`、`train_mask(obs)` | 数值向量、列名、与阵营表顺序相同的生产掩码。用于 brief 或 full 观察。 |
| `baselines()` | 对应引擎版本的四档陪练清单。 |
| `data("benchmarks")` | 随包固定赛程的帧数、时限与各组胜平负。`records` 分别列出内置 AI 和脚本对手。 |

## MCP 工具

直接启动 `TideforgeMCP.exe` 或加 `--stdio`。UTF-8 标准输入输出，每行一个 JSON-RPC 对象，每行最多 1 MiB，嵌套深度上限 48。保持同一连接。初始化后使用 `tools/list`、`tools/call`、`resources/list` 和 `resources/read`。对接普通客户端时由客户端负责协议握手。工具同时给出 `structuredContent` 对象和等价 JSON 文本。先检查外层 `isError` 与结果的 `ok`，再逐一检查 `results`。

| 工具 | 参数与行为 |
| --- | --- |
| `arena_help` | 默认 `quick` 速查。传 `topic` 选 `prompt` 参赛任务、`starter` 最小脚本、`script` 脚本与查询、`mcp` 工具、`observation` 观察、`commands` 命令与技能、`data` 数据表与计算、`training` 训练与复赛。 |
| `arena_rules` | `section` 选 constants、actions、unit、roster、map、damage、protocols。unit 传 kind 和 faction。roster 可传 faction。map 传 map。 |
| `arena_baselines` | 无参数。四个陪练 id、决策节奏与参考赛结果。`reference.records` 的数组顺序为胜、平、负。 |
| `arena_new` | 选 `map`、`faction`、`enemy_faction`、`opponent`、`limit_seconds`、`record`、`view`。已有未结束对局须显式指定 `replace=true`。 |
| `arena_status` | 无参数。找回当前 match、tick、active 与初始 config。 |
| `arena_observe` | 传 match，可选 view。重读本方视角，不推进。 |
| `arena_sites` | 传 match、kind，可选 near、limit、radius。返回 `sites`。 |
| `arena_terrain` | 传 match，可选 center、radius。 |
| `arena_units` | 传 match，可选 team、kind、ids、near、radius、offset、limit。 |
| `arena_inspect` | 传 match、actor。只能查询己方在场对象。 |
| `arena_step` | 传 match、当前 tick、actions，可选 ticks 和 view。一次批量下令并前进一段时间。 |
| `arena_replay` | 录制且完赛后，关闭前传 match、tick。history 回查 0 到 200 帧，limit 和 offset 分页查全局单位。详情见 [回放数据](REPLAY.md)。 |
| `arena_close` | 传 match。释放本局。已启用录像时保存中断位置。 |

新建对局默认 `map="bay"`、`faction="seawall"`，对面使用另一阵营，`opponent="standard"`，限时 900 秒，`record=false`。可选 `bay` 断潮湾、`strait` 双岬海峡，`seawall` 海堤工业、`gale` 岚翼联邦。双方允许同阵营。限时为整数 1 到 3600 秒。MCP 玩家固定为西侧。四档常规对手为 `practice`、`standard`、`hard` 和 `impossible`。同一档不可能另有 `impossible_full` 和 `impossible_attack`，两者均关闭表演，后者从开局采用强攻意图。

下方是一次 `tools/call` 示例。模型须从开局响应取实际编号，并使用最新的 match 与 tick。

```json
{"jsonrpc":"2.0","id":1,"method":"tools/call","params":{"name":"arena_new","arguments":{"opponent":"hard","map":"bay","faction":"gale","record":true}}}
{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"arena_step","arguments":{"match":"g1","tick":0,"ticks":80,"actions":[{"cmd":"use","actor":1}]}}}
{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"arena_step","arguments":{"match":"g1","tick":80,"ticks":200,"actions":[{"cmd":"train","kind":"Refinery"}]}}}
{"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"arena_sites","arguments":{"match":"g1","kind":"Refinery","near":[-40,-10]}}}
```

对话延迟不消耗游戏时间。只有 step 推进。每次 `ticks` 在 1 至 200 之间，默认 20 帧。接近终局时可能提前停止。收到过期帧号或不确定上次请求有没有成功时，先 observe。不要把旧命令直接重发。对局令牌只在当前进程内有效。退出客户端的 stdio 进程将结束该局。

资源地址从 `tideforge://guide` 开始，`tideforge://prompt` 是参赛任务，`tideforge://starter` 是示例脚本，`tideforge://bot-api` 返回整份手册。另有同前缀的 `baselines`、`benchmarks`、`actions`、`constants`、`damage`、`seawall`、`gale`、`bay`、`strait`、`schema`。后期可将 view 设为 summary，先读分组再局部 inspect，减少模型上下文消耗。

## 观察结构

观察默认采用席位自身视角。编程接口默认 `full`，MCP 默认 `brief`。`summary` 把实体合并为 `groups.own`、`groups.enemy`、`groups.neutral`，以 kind 为键，包含 ids、center，按需提供 idle、engaged、wounded、unready。`production` 只列非空队列的 actor、head 和 length。summary 省略矿床和逐单位列表。地图公开数据用 rules 查询。

| 字段 | 解释 |
| --- | --- |
| `match, tick, seconds, limit_ticks` | 连接内的局号、已经完成的帧数、局内秒数和截止帧。坐标与计时一般保留三位小数，尚未归零的计时至少返回 0.001。 |
| `side, faction, enemy_faction, opponent` | 西方 0，东方 1。opponent 是内置陪练 id，双脚本裁判局为 external。 |
| `map, home, enemy_home, mines` | 初始位置公开，敌方搬家后 enemy_home 不更新。金矿条目包含 mine、at、pad、load、unload、sea、radius、value。`at` 是矿体中心，`pad` 是配套精炼厂的唯一坐标，`load` 和 `unload` 是装卸点。 |
| `economy` | 己方 cash、earned、spent、used、power、online、pop、reserved、kills、losses、crushed、supply_income。`sea_income` 为兼容旧 bot 保留，数值与 `supply_income` 一样，含陆上站和首次奖金。used 为耗电，power 为供电。 |
| `holdings` | 己方仍计入胜负的据点数。 |
| `technology, trainable` | 当前科技与此刻买得起且能下单的类型。预算规划要读取单位表中的 cost、factory、requires 和电力，不能用 trainable 推断缺少哪项科技。 |
| `own, enemy, neutral` | 己方含登乘中的乘员，敌方和中立只含当前可见实体。阵营变化后实体在列表间移动。 |
| `trails` | `full` 视图当前可见的高抛弹、齐射火箭和炸弹轨迹。每条只有外形 `kind` 和按新到旧排列的 `samples`。 |
| `warnings` | 公开战略打击预警中的阵营、武器、落点、剩余秒数。 |
| `traps, smoke, scans` | full 观察里的已知磁雷、可见烟幕和己方扫描区。 |
| `radio` | 不可能档近期公开发言，存在时返回。 |
| `results` | 上一批各指令的执行回执，与输入同序，开局和单独观察时可以缺省。 |
| `result, reward, terminated, truncated` | 进行中 playing 和 0，胜 win 和 1，负 loss 和 -1，平 draw 和 0。战斗判胜负时 terminated，限时未分胜负时 truncated。 |
| `checksum, decisions, final_economies, showmanship` | 终局才提供。状态一致性校验、提交批次数、按西东排列的完整统计、不可能档表演统计。不要把这些字段当作策略输入。 |

实体 `id` 是本席位观察到对象后分配的正整数，在本局内保持稳定。首次获得视野时才分配敌方编号。不要把两边的编号互换。目标脱离视野后，即便记得它的 id 也不能再指定攻击。保留最后可见位置进行侦察或对地射击。公开地图上的矿床编号与单位编号无关。

在新局里，`neutral` 中可见的 `House.free_seats` 按本方已派出与排队的步兵扣减，对方未抵达的命令不会占用本方空位。`garrison` 成功仅表示收到了指令。可以先朝公开的 `towns` 坐标移动，取得视野后再进楼。等楼转入 `own` 且出现 `passengers` 才能确认进驻。若楼转入 `enemy`，重新评估撤退路线和射程。`House` 驻军与工程师接管 `Station`、派基地车或展开矿车延伸建造范围后建造 `Refinery` 是三种独立操作。

每个可见实体至少有 `id, kind, at, hp, max_hp, ready`。条件字段包括 `sea, anchored, alternate, stars, fort, active, shield, emp, smoke, slowed, marked, stimulant, rooted`。`design` 表示实际设计与当前所属阵营不同时采用的原阵营。中立设施的 `kind` 均为 `Station`，用 `service` 区分 `supply`、`hospital`、`workshop`。在 full 中查看 `capture_side, capture_work, contested`。补给站还返回 `first_claim_available`，己方站返回下一次拨款前的 `income_in_ticks`。

- 仅己方对象提供指令与生产资料。`order` 是当前命令，空闲用 stop。`engaged` 为正在接战的可见对象，`target` 为当前命令仍可见的目标，`dest` 为已知地点，`queued_orders` 为后续路径数量。
- `queue` 的元素为 `kind, progress`。指挥部的项目另含 `lane`，`main` 与 `defense` 可同时预制，每栏最多一项。`progress==1` 才能放置建筑。部署中可见 `deploy` 或 `transform`。集结点用 `rally, rally_mine, advance_rally`。
- `cooldown` 是剩余技能冷却。`active` 是当前效果计时。两者可不同。`shot_cd` 是武器冷却，`facing` 是弧度制的朝向，`range, layer, xp, crush, resist` 供战术判断。层编号为地 0、海 1、空 2。`hit_ago, fired_ago` 只在有对应记录时出现。
- 精炼厂返回固定的 `mine` 与 `worker`。矿车可带 `cargo, mine, refinery, harvest`。载具、民房可带 `passengers, free_seats`。登乘单位带 `aboard`，不能直接受令。攻击机可带 `hangar, rounds, flight, resupply`。resupply 是已经补给的秒数。机场用 `occupied_slots`。超级武器用 `powered, pending`。
- 大部分暂时状态使用稀疏字段。不存在的计时或标志通常表示未生效。脚本应用 `u.get("emp",0)`、`u.get("engaged")` 等方式读取。`ready` 只表示单位在场且已部署，技能还需满足冷却、弹药、目标、供电等限制。

## 命令与战斗规则

每轮的 `actions` 是 0 至 64 个对象组成的列表。`cmd` 必填。`actor` 是一个己方单位或建筑编号，`units` 是 1 至 100 个不重复的己方编号，`target` 是实际可见目标的编号，`at` 和 `end` 是地图上的 `[x,z]`。编号与帧号须为整数，布尔字段传 true 或 false。下例的数字均为占位示意。

| 命令 | 单条动作示例 | 行为 |
| --- | --- | --- |
| unlock | `{"cmd":"unlock","protocol":"hull"}` | 从 protocols.learnable 选一个代号，花费一个协议点。 |
| support | `{"cmd":"support","protocol":"dome","at":[-32,11]}` | 地图任意合法目标点，需已学习该主动协议且冷却完成。 |
| train | `{"cmd":"train","kind":"Tank","actor":14}` | 下单时付全款。actor 可省略，自动选可用生产者。显式指定时不会替你换厂。 |
| place | `{"cmd":"place","actor":1,"kind":"Refinery","at":[-40,2]}` | 示例为断潮湾西侧矿位。actor 是对应 Base。省略 kind 时取最早下单的就绪项目。位置自动取整。 |
| wall | `{"cmd":"wall","actor":1,"at":[-23,4],"end":[-23,12]}` | 预制 Wall 后，沿位移最大的轴每两格一段，最多 25 段。第一段已付，其余在放置时扣费。 |
| cancel | `{"cmd":"cancel","actor":14,"index":0}` | 取消队列中从 0 开始的订单并退款，index 默认 0。 |
| rally | `{"cmd":"rally","actor":14,"at":[10,7],"advance":true}` | 设生产建筑集结点，advance 可省。精炼厂只接受绑定的 mine，可接替缺岗，不可换矿。 |
| clear_rally | `{"cmd":"clear_rally","actor":14}` | 清除集结点。 |
| repair | `{"cmd":"repair","actor":14}` | 切换建筑维修，修复时花钱。 |
| sell | `{"cmd":"sell","actor":14}` | 出售已就绪的己方建筑，含指挥部。中立设施不可售。 |
| use | `{"cmd":"use","actor":2}` | F 技能。根据 `ability.aim` 决定是否传入 at 或 target。 |
| move | `{"cmd":"move","units":[2,3],"at":[-7,3]}` | 按队形移动。 |
| advance | `{"cmd":"advance","units":[2,3],"at":[36,-11]}` | 移动中接敌。 |
| patrol | `{"cmd":"patrol","units":[3],"at":[0,-3],"queue":true}` | 往返巡逻。 |
| attack | `{"cmd":"attack","units":[2,8],"target":23}` | 锁定可见目标。能碾压的基地车或矿车可能改为碾压。 |
| ground | `{"cmd":"ground","units":[18],"at":[16,2]}` | 强制攻击地面。榴弹、齐射、炸弹和舰炮有友伤。 |
| crush | `{"cmd":"crush","units":[2],"target":24}` | 可见目标或改传 at 冲过指定点，二选一。 |
| mine | `{"cmd":"mine","units":[11],"mine":0}` | 矿车接替空缺矿线，矿号从 0 开始。重复派车不增加收益。 |
| board | `{"cmd":"board","units":[5,6],"target":27}` | 登乘己方运输工具。卸载时对运输工具发 use 加 at。 |
| garrison | `{"cmd":"garrison","units":[4,7],"target":20}` | 让步兵进入当前可见的中立或己方 `House`。撤出时对已控制的建筑发 `use`。 |
| engineer | `{"cmd":"engineer","units":[19],"target":21}` | 工程师接管或修复。多个工程师一起受令会选派一人。 |
| follow | `{"cmd":"follow","units":[15],"target":2}` | 支援单位跟随可服务的友军。 |
| hold | `{"cmd":"hold","units":[2,8]}` | 原地警戒。 |
| stop | `{"cmd":"stop","units":[2,8]}` | 停止并清空后续命令。 |
| undo | `{"cmd":"undo","units":[3]}` | 撤销最后一个待执行路径点。 |

移动、攻移、巡逻、攻击、对地、碾压、采矿、驻扎、工程师、跟随、警戒支持 `queue:true`，最多缓存 18 个后续命令。默认立即执行。运输时不接受追加登乘。装载、射击、冲锋、建堡等持续动作可能暂时取代原先的命令。

### 战地协议

`arena_rules(section="protocols")` 或 `tideforge://protocols` 提供两棵树的全部 18 个节点。每列从上到下学习，单局可跨列投入五点，不能洗点。初始一点，累计经验达到 900、2100、3600、5400 时再各得一点。每秒自然增加 6 点，被敌方击毁加速成长。单位表的 `loss_xp` 是该单位由敌方击毁时的基础经验，友伤、出售、主动牺牲、免费空降兵、指挥单位与围墙不计。

- `obs["protocols"]` 是本席位的 `level, points, xp, loss_xp, next_xp, learned, learnable, ready, cooldowns, casts`。`next_xp` 为下一级的累计阈值，满级为 null。`loss_xp` 为实收的战损经验。`ready` 先筛资源与冷却，仍需自行检查目标。`cooldowns` 用秒表示。
- `obs.get("trails", [])` 只列弹头在己方当前视野内的范围弹。`arc` 包括榴弹与舰炮，`salvo` 为齐射火箭，`bomb` 为炸弹。友伤弹也可能来自己方。每个 `samples` 有一到三个 `[x,z,高度]` 点，相邻点间隔 0.05 秒，第一个是弹头当前位置。轨迹到达迷雾边缘即截断。没有发射者、目标、落点、剩余时间或内部编号。允许按可见轨迹估计落区。不要把它当作命中预告，弹道可能被拦截，目标也可能移动。
- `obs["protocol_fields"]` 只返回己方或当前视野内的区域。`delay` 为预警剩余秒，`remaining` 含预警期。`run` 的 `impacts` 按先后列出仍待命中的坐标和秒数。避开航线以及两端的溅射。
- `in_vision` 说明敌方或中立对象的坐标当前是否处于己方视野。标记能跟踪离开视野的对象，向这类对象所在地点释放 `drop`、`run` 等需要视野的指令会被拒绝。`survey` 和 `flare` 可以探入迷雾。
- `max_hp`、`capacity` 使用升级后上限。拦截机用 `rounds` 判断剩余弹药，轰炸机仍只有一个弹舱。`bombs`、`special_bombs` 是齐射数量，投弹中的 `current_salvo` 和 `bombs_pending` 是已确定的总枚数及未释放枚数。`reinforcement` 标记免费空降兵，`momentum` 为击毁加速剩余秒数。
- 海堤 `aviation → survey → turnaround` 适合空军。岚翼 `racks → flare → run` 可在侦察后呼叫轰炸。`unlock` 与 `support` 无需单位编号，按列表顺序结算，失败不消耗点数和冷却。不会授予脚本读取对方协议树的权限。

```python
def air_orders(obs):
    plan = ("aviation", "survey", "turnaround") if obs["faction"] == "seawall" else ("racks", "flare", "run")
    state = obs["protocols"]
    choice = next((p for p in plan if p in state["learnable"]), None)
    commands = [{"cmd":"unlock", "protocol":choice}] if choice else []
    if plan[1] in state["ready"] and obs["seconds"] > 25:
        commands.append({"cmd":"support", "protocol":plan[1], "at":obs["enemy_home"]})
    return commands
```

把返回列表合并到自己的生产和作战指令里。参见 `bots/commander.py` 的防护、压制、轰炸避伤和空降选点。

### F 技能

- `self` 不带坐标。`MCV` 展开，`Base` 收起并取消预制，`Hauler` 展开或收起建造信标，`Tank` 切换武器。普通可维修建筑等同于切换维修。
- `point` 需要 `at`，用于炮击、运输卸载、超级武器、岚翼英雄突袭等。技能有最小、最大射程或地形限制。
- `optional_point` 用于海堤 Rifle 建堡和 Scout 照明弹。带 at 指定地点，省略时用备用即时动作。
- `enemy` 需要可见对手的 `target`。岚翼 Sapper 与 Interceptor 分别实施冲锋与俯冲，后者还需弹药。
- `structure` 传建筑 `target`。工程师也可直接用 engineer 命令。

### 结果处理

批次先验证 match、tick、ticks、actions 长度和控制席位，失败时整轮不走时。通过后，按数组顺序处理各动作，某一项失败不会回滚上一项，也不会阻塞后续动作。组命令可能部分受理，`accepted` 是实际接令的单位或放置的墙段数量。单项失败通常返回 `{"ok":false,"error":"…","message":"…"}`。

| 代号 | 恢复方法 |
| --- | --- |
| stale_tick、no_match | 先 status 再 observe，获取最新帧或重新开局。 |
| match_active、game_over | 显式 close 或选择 replace。已结束的对局可直接 new。 |
| unknown_protocol、prerequisite、no_points、already_learned | 检查阵营、前置与剩余点数，按 learnable 选节点。 |
| unknown_kind、unexpected_field、invalid_aim | 核对大小写、字段、单位技能的目标形式。 |
| requirement、not_ready、cooldown | 先满足科技、现金和队列条件，或等待部署与冷却。 |
| target_unavailable | 对象可能处于迷雾、登乘、易主或已被摧毁。只信任当前视野。 |
| invalid_group、duplicate_id | 过滤已死亡或不可控对象，去重再下令。 |
| rejected、out_of_bounds、no_vision | 检查移动层、通路、弹药、射程、部署位置与视野。 |

## 数据字典和空间坐标

`data/` 中所有 JSON 由同版 C++ 规则导出，随包可离线读取。`TideforgeMCP.exe --check arena\data` 检查是否与引擎一致。仅在需要重新生成时用 `--export`，它会写入目标目录。

| 文件 | 用途 |
| --- | --- |
| `seawall.json`、`gale.json` | 每阵营 51 条兵种与建筑数据，包括建造耗时、能量、移动、技能、伤害、驻防与运输。 |
| `protocols.json` | 两阵营、六条分支、18 项协议的机器可读条件和效果。 |
| `damage.json` | 22 种伤害与 12 类护甲的倍率百分数、友伤与烟幕规则。 |
| `constants.json` | 经济、人口、战斗、星级、科技、机位、野战堡和两类中立建筑。 |
| `bay.json`、`strait.json` | 地图边界、双方起点、港位建议、矿区与专用地基、补给站、医院、汽修厂和民房。 |
| `bay-grid.json`、`strait-grid.json` | 静态地形和陆地、海面、两栖通行位图，1 可通行，0 为阻挡。 |
| `actions.json`、`schema.json` | 25 种动作签名、动作结构和 MCP 工具参数约束。 |
| `baselines.json`、`benchmarks.json` | 版本、四档 AI 设置和基准成绩。 |

`[x,z]` 的原点在地图中心，向东 x 增大，向南 z 增大。小图边界 ±82 和 ±59，大图 ±300 和 ±208。格网从 `origin=[x0,z0]` 开始，`grid["ground"][z-z0][x-x0]` 查询整数格。局部查询的 `visible` 只分当前可见 1 和不可见 0。静态网格不含墙体、部署建筑和实时单位。预览候选位置也不显示隐藏单位，实际落地可能被占位阻止。

### 经济与伤害计算

指挥部陆地半径 27 格，水面半径 44 格。一般建筑延伸 18 格。普通设施之间留 3.15 格，指挥和超武留 3.45 格。遇塔按 2.35 格，遇围墙按 0 格。实际可用地块请用 `sites`。`constants.site_gaps` 另列中立建筑和施工信标的保护距离。

标准开局资金默认 4000，可调到 50000，人口上限 100。建造先生产再放置。每座 `Refinery` 花费 2500，自带一辆矿车。只有金矿的 `pad` 能放置对应精炼厂。每矿一车，畅通时每 200 帧一趟，到账 250。空闲矿车可在远矿附近展开以延伸建造范围，不额外提供生产栏。

双人图固定三座补给站，两海一陆。公开地图的 `stations` 只列三处补给站，`facilities` 同时列出两家医院和两家汽修厂。四秒接管成功后，每座补给站首次奖励 500，之后每 100 帧发放 30，换手不重复发首奖。海上站同时维修附近舰艇。医院每秒回复己方步兵 0.65% 最大生命，汽修厂每秒回复己方车辆 0.45%。同类全图效果不叠加。

`speed` 为基础速度。计算实际移动时间时按地图使用 `speed_bay` 或 `speed_strait`，另计效果和地形。兵营 500，重工厂 2000，机场 1200，精炼厂 2500，研究所 2500，供电正常时需 55 秒。实验室 3200，需 65 秒。基地车与指挥部共用上限 3。缺电时生产速率降至 38%，防御塔停火、超武暂停充能。T2 需要 Academy，T3 需要 Academy 和 Lab。另看各条目的 `factory`、`requires`。机场有 5 个固定翼机位。截击机有 4 发，轰炸机有 1 发，打空后自动返航。

`weapon.vs[armor].direct` 给出基础直接命中的总估值，已考虑基础武器类型选择、护甲和双管。普通基础单发可按 `floor(raw * percent / 100 + 0.5)` 估算。战场还有星级、烟幕、标记、护盾、海上防护转换、溅射衰减、拦截和友伤。`inspect` 根据目标当前状态估计，不能保证实际打中。`crush` 必须小于本单位的 `resist`，对敌需达到或超过目标 resist。碾压只对陆上合适的敌方移动单位生效。英雄为 0 / 4，矿车为 1 / 2。

## 尾刀晋级

完整观察中，己方单位的 `kill_value` 和兼容字段 `xp` 记录完成最后一击的敌军造价总和。`next_rank_value` 是下一星所需的累计值，满星时为 `null`。未晋升时 `stars` 省略。可见敌人只公开已获得的星级。己方队伍的 `protocols.xp` 仍按时间和战损结算。

装备表的 `stars_xp` 列出该兵种三个门槛，按累计金额严格大于自身造价 2 倍、达到 3.5 倍和达到 5 倍分别授予一、二、三星。造价 120 的单位对应 `[241,420,600]`。敌方付费建筑和运输工具内一同阵亡的单位计入，基地按基地车计，野战堡按建造费计。助攻、队友、中立物、免费援军和幸存驻军不计。武器的基础数值仍可在装备表查询。

## 训练与复赛

从游戏根目录运行 Python。下面的例子用纯标准库创建一局。`Env.reset` 返回观察字典，`Env.step` 返回新的观察、即时奖励、战斗结束、超时和辅助信息。每个 Env 管理一个独立的引擎进程，使用 with 确保关闭。示例展开基地车后会等待到超时。实际策略应每轮依据最新观察继续下令。

```python
import sys
sys.path.insert(0, "arena/sdk")
from tideforge import Env, features, feature_names, train_mask

with Env(ticks=20, transport="engine") as env:
    obs = env.reset(opponent="practice", limit_seconds=30)
    while True:
        x = features(obs)
        assert len(x) == len(feature_names()) == 179
        can_train = train_mask(obs)
        orders = [{"cmd":"use", "actor":u["id"]} for u in obs["own"]
                  if u["kind"] == "MCV" and u["ready"]]
        obs, reward, terminated, truncated, info = env.step(orders)
        if terminated or truncated:
            print(obs["result"], reward, info["checksum"])
            break
```

`transport="mcp"` 会改用 MCP 的握手和工具调用。训练批量推演可用 `engine`，两者在 C++ 中共用同一套验证与仿真。`env.reset(record=True)` 开启录像，`env.replay` 给出实际路径。`Env(replay_dir=...)` 可由本地裁判选择输出目录。`env.observe()`、`env.sites(...)`、`env.terrain(...)`、`env.units(...)`、`env.inspect(...)` 为直接查询接口。

### 双脚本对战

两名选手在各自的 Python 进程决策。两边观察取自同一帧，双方都交完指令后才执行。每轮轮换同帧冲突的优先顺序。每一局换边时，脚本和所用阵营一起交换。内置陪练有固定东侧逻辑，因此换边仅用于外部脚本互打。

自己实现裁判时可使用本地 `--engine` 专有的 external 模式。`west = env.reset(opponent="external")` 与 `east = env.observe(1)` 取得首轮两个视角。之后 `west, reward, done, cut, info = env.step(a, enemy_actions=b)`。给东侧的下一轮观察只取 `info["other"]`。不要将全局 info、另一方命令或 Env 本身交给选手。MCP 客户端无法调用双席裁判接口。

### 数据与训练

`features(obs)` 展开 18 项局势与经济特征、本方和当前可见敌方各 53 类对象计数、51 个可生产标志，最后再加 4 个据点特征，共 179 个浮点数。前 175 列顺序与原版相同。新增列依次为己方据点数、当前可见敌方据点数、附近 18 格内有敌方机动单位的己方据点数（各除以 20），以及当前是否可以生产基地车（0 或 1）。当前版本使用固定比例缩放，部分值可以大于 1。精确列名用 `feature_names()`。特征不读取终局统计。`train_mask` 是这一时刻的生产可用性，不代表同一批里能购买任意组合。

`--dataset` 生成每个外部席位各自的 `*.steps.jsonl`。每行包含 `observation, actions, results, reward, next_observation, terminated, truncated`。下一轮的 observation 与本轮的 next_observation 相接。训练集与评估集应按整局拆分，避免同一场的相邻帧或换视角副本跨集合泄漏。不要喂给策略下一帧或终局双方的统计。

```powershell
python arena\learn.py --output arena\training\trial.json
python arena\league.py play --bot student --opponent hard --dataset
python arena\league.py tournament --bots starter rush harbor student --include-baselines --jobs 4
```

训练例子从 `training/duel-side0.steps.jsonl.gz` 与 `duel-side1.steps.jsonl.gz` 读取示范局双方观察。采用带生产可用性掩码的多类感知机，学习每轮首个被接受的战斗单位订单。用单独的 `holdout.steps.jsonl.gz` 做样本外检查。每个类别的首个权重是偏置，其余依次对应特征列。参数是普通 JSON。示范只学习选兵，不学习移动、采矿或技能。实际战斗仍由 `bots/student.py` 和 `bots/commander.py` 负责。

不指定 `--output` 时将写入 `training/student.json`，下一局学徒就会使用新权重。用自己的数据训练时，把轨迹文件或联赛目录传给 `learn.py`，可用 `--validation` 指定另一批完整比赛。复测随包基准时使用原始权重、相同决策步长和地图。训练更多种策略时，请另存模型和脚本，避免覆盖基准。

### 回放日志和其他语言

主菜单点「对局回放」打开 `.tfr` 或全局 `.jsonl`，支持 0.25 倍到 16 倍、逐帧和拖动进度条。读 [回放数据说明](REPLAY.md) 或 `arena_help(topic="replay")` 查看两套编号、采样间隔与复演校验。全局数据只能用于赛后分析。

```powershell
python arena\replay.py show arena\replays\showmatch.tfr --tick 780 --history 20 --json
python arena\replay.py export arena\replays\showmatch.tfr --view blue --out blue.steps.jsonl
```

本机程序可用管道启动 `TideforgeMCP.exe --engine`，发送单行 JSON `{"op":"new","args":{"opponent":"practice"}}`。每条请求只返回一个 JSON 对象。op 对应工具去掉 arena_ 后的名称。该模式没有 JSON-RPC 外壳。可选的 `--record-dir` 只在进程启动时指定。请明确选择通道，不能在同一条连接上混用两种协议。

`.tfr` 按行存储版本、初始设定、每批帧号与双方命令、结束记录。`--verify-replay` 重新模拟并校验。`python arena\league.py verify 对局目录` 可以复查同一目录中的 scores.jsonl 与所有录像。中途关闭的局显示为 interrupted，不算平局。录像记录双方命令，训练或竞赛时不要把录像与对手策略文件传给参赛 bot。

## 协议参考

- [MCP 标准输入输出传输](https://modelcontextprotocol.io/specification/2025-11-25/basic/transports)
- [MCP 初始化握手](https://modelcontextprotocol.io/specification/2025-11-25/basic/lifecycle)
- [MCP 按请求声明版本](https://modelcontextprotocol.io/specification/2026-07-28/basic/versioning)
- [Codex 的 MCP 配置](https://developers.openai.com/codex/mcp/)
