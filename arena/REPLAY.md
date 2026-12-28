# 对局回放与训练数据

## 玩家对战记录

0.11.6 开始，新开遭遇战默认在 `%APPDATA%\Tideforge\Tideforge\Arena\Players` 保存 `.tfr`。主菜单按 L 看最近一场。结算、正常退出、重开都会封存最后一个完整模拟帧。若玩家在指令与下一帧之间退出，该帧尚未执行的操作不计入录像。读档续局会新建一份带已有指令前缀的录像。脚本状态保存在存档，回放只读指令，不调用原脚本。

| 数据 | 读取方式 |
| --- | --- |
| `.tfr` | 可播放、可校验的精确指令流。头部 `config.human=true`，`policy` 标识脚本，`mist` 与 `opening` 记录开局。原生 AI 用 `opponent` 区分难度和全力模式。 |
| `.review.html` | 双击离线打开，时间轴同时更新地图、双方生产与战损。下方可点标记定位。 |
| `.review.json` | `timeline` 从第 0 帧开始，每 100 帧采样，并含最后完整帧。`sides[].positions` 每项依次为世界编号、兵种、x、z、生命百分比、对方是否可见、阵营序号。战报只用于定位，精确数据请从 TFR 导出。 |
| `replay.py export --view world` | 世界编号、具体帧、指令、事件与坐标。手动指令优先级为 0，原生 AI 活动也可查看。是可回放的全局日志。 |
| `--view blue` | 真人操作的时间边界和玩家视野，保留游戏内实体编号。编队、绑定工厂、撤销路点及点击残影属于桌面指令，不能把整条命令流原样转发给 MCP。 |
| `--view red` | 脚本对手真正决策时看到的红方观测。领航、归潮每 2 帧一次，破阵、疾潮与远港每 20 帧一次。玩家在本帧已经下达的命令先处理。对手为内置 AI 时请读全局事件。 |

本版使用 `last_seen_buildings` 表达残影，`blind_fire` 事件记录炮击旧址。`seen_building` 表示指向旧坐标的炮击，`blind_fire_stopped` 表示停止自动炮击。战报同时显示对局双方，切换地图可见单位不影响全局统计。

## 复演与版本

新局录像头的顶层布尔标志 `garrison_race` 为 `true` 时，中立驻军楼按阵营分别登记进楼指令。第一支真正进入的队伍取得控制权。进入前收到成功回执只代表接受了命令。缺少该标志的旧录像仍按当时的共用预留规则复演，载入旧存档续打时也保留原规则。对同一帧的所有权争议以引擎模拟顺序为准。

困难与不可能的新标准局还可带顶层 `field_screen`。值为 `true` 时应用更新后的侦察车损失应对与地面留防，存档保留步兵补侦察的冷却进度。缺少该标记时沿用早先的决策逻辑。简单、中等、外部双席和决战局均不使用该标记。

在 0.11.8 的新版原生 AI 对局中，录像头可额外包含顶层整数 `native_plan`。1、2、3、4 依次表示守矿、施压、扩张、航空倾向。这个值只影响初始偏好，临场防空和反击仍按侦察结果变化。标准桌面对局在同一进程里重开会轮换，竞技场按公开的初始条件稳定选择。读档、倒带和复演都沿用原值。旧录像缺少该字段时使用旧逻辑。双脚本对战没有这个字段。

它不属于 `config` 或对战时的观测。导出的全局 JSONL 把它原样保留在首行的 `record` 中。请不要删除或重新生成该值，这会破坏对初始状态的校验。

《铸潮》0.11.8 在同版本的 C++ 引擎中按原指令复演。地图、双方阵营、经济、寻路、命中、技能、协议、胜负和帧号由模拟决定。观战镜头、倍速、鼠标位置、实时音频和显卡绘制的像素不参与校验。

本版兼容 0.11.4 标准赛、0.11.5 标准赛与巅峰决战录像、0.11.6 和 0.11.7 玩家及竞技场录像。新标准局在录像头的 `config.starting_cash` 记录双方相同的开局资金。0.11.7 的标准局仍按 4400 还原。旧录像继续使用录制时的时钟。巅峰决战的开局设置包含 `blitz:true`，指令流记录手动切换自动补兵，工厂自动补员由同一模拟器逐帧复算。旧录像没有该开关。游戏包 `arena/blitz/` 中的四组成绩各有独立的同名目录，每行 `replay` 指向旁边的原始录像。不要把比分表当成全局日志。

试播 [巅峰突袭](replays/巅峰突袭.tfr) 或 [同局全局日志](replays/巅峰突袭.jsonl)。两者都记录岚翼破阵对海堤不可能全力，结局为第 1414 帧。主菜单按 F12，切到巅峰决战再打开精选，可用 N 在四场决战里切换。

## 在游戏里看

1. 打开 `Tideforge.exe`，点主菜单「对局回放」或按 O。选 `.tfr` 或导出的全局 `.jsonl`。也可以把文件拖到主菜单或观战窗口。
2. 试播 `arena/replays/showmatch.jsonl` 看一局双脚本短战。按 N 或点「下一场精选」切到下一份完整录像，标准入口共 13 场。完整游戏包里的 `arena/replays/不可能挑战.jsonl` 记录破阵对战不放水的全力不可能。纯观看不需要 Python，日志不会运行参赛脚本。
3. 空格暂停，减号和加号切换 0.25、0.5、1、2、4、8、16 倍。按住底部进度条拖动，松开跳转。左右方向键跳 15 秒，Home 和 End 到头尾，逗号和句号逐帧退进。暂停时跳转仍然暂停。A 跟拍，T 看全图，F9 对比协议，R 重播，Esc 退出。
4. 旧版录像用录制时的游戏版本打开。中途主动关闭且已封口的对局标记为 `interrupted`，只复演已录下的部分。缺行、缺尾、版本不符或校验失败的日志不能当作完整胜负记录。

## 先录一局

从游戏安装目录打开 PowerShell。运行经过检查的脚本需要 Python 3.10+ 和标准库。联赛默认保存录像，`--dataset` 另外输出每个脚本自己的训练轨迹。用 F12 组局也能勾选训练轨迹。

```powershell
python arena\league.py duel --bot rush --rival harbor --seconds 600 --dataset --watch
python arena\league.py play --bot mybot.py --opponent hard --dataset
```

命令行比赛默认写入 `arena/runs/时间戳`。可在 `scores.jsonl` 的 `replay` 字段找到对应录像。游戏内组局可点「录像目录」。MCP 开局传 `record=true`，返回的 `replay` 对应本局录像名。对局每秒 20 帧，只有下令推进才流逝模拟时间。

| 文件 | 用途 | 可放入播放器 |
| --- | --- | --- |
| `.tfr` | 紧凑指令日志。保留双方外部指令、执行回执、每帧状态校验和终局记录 | 可以 |
| 全局 `.jsonl` | 在指令日志基础上展开坐标、单位、事件和经济。首行为 `tideforge.frames/1` | 可以 |
| `*.steps.jsonl` | 一个脚本席位的观察和学习样本，遵循其视野 | 需要同局完整日志 |
| `scores.jsonl`、`summary.json` | 比分索引、聚合统计 | 通过索引找到对应完整日志 |

## 查任意一帧

下列命令以安装目录为工作目录。每次 `show` 先验证原局，再返回指定帧。即使全局文件只每 20 帧打印一张快照，也能还原夹在中间的第 97 帧。

```powershell
$log = 'arena\replays\showmatch.tfr'
python arena\replay.py verify $log
python arena\replay.py show $log --tick 97 --history 40 --unit 1
python arena\replay.py show $log --tick 780 --history 20 --side red --kind Tank --json
python arena\replay.py watch $log
```

`--history` 收集之前 0 到 200 帧和当前帧的指令。快照是该帧完成后、该帧号上新一批指令提交前的局面。新指令的实际影响从随后的模拟帧开始展示。`--unit` 使用全局编号，可以重复传入。`--side` 和 `--kind` 只筛选实体列表。输出仍含全局信息，不要当作在线 Bot 的观察。

## 导出和训练

```powershell
python arena\replay.py export $log --out review.jsonl --every 20
python arena\replay.py export $log --view blue --out blue.steps.jsonl
python arena\replay.py export $log --view red --out red.steps.jsonl
python arena\learn.py blue.steps.jsonl --output demo-model.json
```

默认 `--view world --every 1` 输出第 0 帧至终局的每一帧，大局文件可能很大。`--every 1..200` 调整快照间隔，必保留首帧、末帧、指令、事件和逐帧校验。写入先用临时文件，成功后才发布。默认拒绝覆盖，`--replace` 可替换已有输出，输入不可覆盖。

`blue` 对应席位 0，`red` 对应席位 1。按原始决策间隔一行一条，字段为 `observation`、`actions`、`results`、`reward`、`next_observation`、`terminated`、`truncated`。每行只保留该方自己的输入和命令，复演导出使用 full 观察，省略会话令牌和路径。用前一观察预测动作，下一观察和奖励只用于评价。遇到内置陪练时，红方没有脚本观察，选 world 查看实际执行事件。学徒示例只拟合生产选择，独立评估请按整局切分训练集与验证集。

## 逐行读取全局日志

| type | 内容 |
| --- | --- |
| `header` | 版本、双方名、`map` 地图与矿坪、`tick_rate`、`stride`、`record` 初始配置 |
| `frame` | `tick`、`seconds`、`units`、`sides`、`shots`、`traps`、`warnings`、`events` |
| `decision` | 本批发令的 `tick`、先处理的席位 `priority`、按执行顺序排列的 `commands` 和原始 `record` |
| `events` | 两次快照间事件特别多时提前输出的一批，读取后与下一帧内的事件顺序拼接 |
| `end` | `record.end` 包括终局帧、蓝方视角结果、胜方、局面校验值和决策次数。另含指令校验与数据校验 |

坐标均为战场 `[x,z]`，x 向东，z 向南，原点在中央。实体 `id` 是本局全局编号，`side` 为 0、1 或中立的 -1。`kind` 可关联 `arena/data/seawall.json` 或 `gale.json`。`at`、`hp`、`max_hp`、`ready`、`visible_to` 表示位置、当前和最大生命、就绪和获知它的席位。按类型还会给出当前指令、目标、队列、弹药、星级、状态、乘员与返航机场。死亡单位可通过事件追踪。每方的 `economy` 提供资金、电力、人口、收入、损失等，`protocols` 提供协议点和冷却。

终局的 `winner` 取 0 或 1 表示蓝方或红方获胜。2 表示同帧失去全部有效据点。到时限仍未决出胜负时是 -1，结合 `result`、`terminated` 和 `truncated` 区分淘汰平局、截断和中止。是否计入胜负以对象 `keeps_in_play` 标志为准，旧基地展开或收起时沿用同一全局编号。

`commands[].action` 是原始脚本命令，里面的编号只在发令席位内有意义。双方都可能把自己的基地车称作 1。用同一条命令旁的 `world_actor`、`world_units`、`world_target` 关联全局单位。无法解析的编号为 null。`result` 保留成功或退回原因。`events` 列出引擎实际执行的建造、调动、占领、技能、协议、生成与移除等，含内置陪练和自动行为。每条事件有自身的 `tick`，按它归时，不要把采样快照的时间代替事件时间。

```python
import json

with open("arena/replays/showmatch.jsonl", encoding="utf-8") as f:
    for row in map(json.loads, f):
        if row["type"] == "decision":
            for cmd in row["commands"]:
                print(row["tick"], cmd["side"], cmd["action"], cmd["result"])
        if row["type"] == "frame" and row["tick"] == 780:
            for u in row["units"]:
                print(u["id"], u["side"], u["kind"], u["at"], u["hp"])
```

## MCP 与原生接口

`arena_help(topic="replay")` 或 `tideforge://replay` 返回本说明。先调用 `arena_new(record=true)`，使用 `arena_step` 完成对局。保留该连接，在 `arena_close` 或开新局之前调用 `arena_replay`。

```json
{"match":"g1","tick":97,"history":40,"offset":0,"limit":24}
```

使用本局返回的 match。结果包含 `frame`、`commands`、`unit_count`、`next_offset`、`verified_ticks` 和 `checksum`。每页 1 到 64 个单位。把 `next_offset` 传给下一次，直到为 null，其他字段按页重复。该工具拒绝未完赛、未录制、无效会话以及用户传入的文件路径。查看其他本地文件请使用播放器或命令行。

其他语言可启动以下进程，按 UTF-8 读取标准输出。`--replay-data` 逐行输出，其余两个命令输出一个 JSON 对象。只有退出码为 0 才接收整份结果。文件写入优先用 Python 的 export，避免旧版 PowerShell 重定向改变编码。

```powershell
.\TideforgeMCP.exe --verify-replay $log
.\TideforgeMCP.exe --replay-at $log 97 40
.\TideforgeMCP.exe --replay-data $log world 20
```

`.tfr` 的首行格式为 `tideforge.orders/2`。每批包含 `tick`、请求推进的 `ticks`、`actions`、`enemy_actions`、`results`、`enemy_results`、`states`。交战提前结束时实际帧数可能少于请求值，`states` 每 16 个十六进制字符对应一个实际模拟帧。内置陪练按相同版本的 AI 与初始配置重算。播放器从头或已验证的本机检查点重放指令，不执行文本中的代码。校验用于检测意外损坏和模拟偏差，不提供对恶意改写的身份认证。
