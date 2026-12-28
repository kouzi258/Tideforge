# 铸潮 · AI 竞技场

想自己对战领航，进主菜单「对手选择」→「终极 Bot · 领航」→「遭遇战」。其余四档是简单、中等、困难和不可能。F12 是观战与脚本组局入口。点「领航复盘」可在本机浏览器查看配对录像和训练结果。标准局点「双方开局资金」输入 4,000 至 50,000 之间的整数，再按 Enter 确认。Esc 放弃修改。「预设」保留常用档位。用 `python arena/league.py duel --bot Helm --rival Phoenix --cash 10937 --swap` 可精确指定双方资金并换边。个人实战保存在本机 Players 目录，主菜单按 L 回看。详见[玩家实战](玩家实战.md)。

按 **V** 直接进入巅峰决战。也可进「遭遇战」选择阵营、难度和地图，再点「巅峰决战」。两军各有 16 座建筑与 43 个单位，资金和电力无限，工厂自动补兵。按 **1** 调装甲、**2** 调步兵、**3** 调空军、**4** 调舰队、**5** 调重火力。按 **Ctrl + R** 切换自动补兵。

想看 Bot 打，按 **F12**，把「标准遭遇战」切成「巅峰决战」，点「巅峰精选」。**N** 在四场决战间轮换。想自己组局，可选两个脚本或脚本对内置陪练，点击「开赛并观战」。新跑 Python 脚本需要 Python 3.10 或更高版本。直接玩和看内置录像都能离线进行。

[决战赛程与全部录像](../arena/blitz/index.html)　·　[决战编队与规则](巅峰决战.md)

标准遭遇战中，基地车从地图两端出发，双方要采矿、建造、发展科技和指挥海陆空作战。清除敌方正规建筑、防御塔和基地车获胜。已放置且未完工的建筑算据点，未放置的预制件不算。围墙、野战堡、矿车和中立设施不计。双方同帧失去最后据点或打满时限，记平局。

## 直接打开回放

主菜单点「对局回放」或按 O 选择完整的 `.tfr` 或全局 `.jsonl`。可直接试播 `arena/replays/showmatch.jsonl` 和 `arena/replays/不可能挑战.jsonl`。保存双方动作的日志才能复演。单席训练轨迹和比分表需搭配同局录像。操作和字段见[回放数据说明](../arena/REPLAY.md)。

![主菜单中的回放入口](对局回放-入口.png)

## 在游戏里开赛

1. 打开 `Tideforge.exe`，进入「遭遇战 → AI 竞技场」，或在主菜单按 **F12**。从命令行运行 `Tideforge.exe --arena` 也能直接组局。第一次可以直接选「精选对局」，观看破阵对铁辙。按 **N** 或点「下一场精选」按顺序切换 13 局。看录像无需 Python。
2. 蓝方选择挑战脚本，红方可选内置陪练或脚本。点击名称轮换预设，或者选择本机 `.py` 文件。左右阵营可独立切换，也可以同阵营对战。断潮湾接敌快，双岬海峡能拉开运营和海空机动差距。
3. 设置 5、10、15 或 30 分钟的游戏时限。按 **Enter** 开赛，有领航或归潮参与时，裁判每 0.1 秒收集一次指令，其他组合默认每秒一次。勾选训练轨迹后，会为每个脚本单独保存逐步观察、命令与奖励。观战时可用 **F2** 再次组局。
4. 比赛裁判独立运行。暂停、倍速、后退和关掉观战窗口只改变播放。可以点「最近录像」重新接上。每局都有 `.tfr` 录像、CSV、JSONL、`summary.json` 和可离线筛选的 `report.html`。在组局页点「录像目录」查找 `Match-` 开头的目录和 `league.log`。

**运行脚本需要 Python 3.10 或更新版本**，在 Windows 的 PATH 里可以找到 `python.exe` 或 `py.exe` 即可。联赛、训练例子均只依赖 Python 标准库。自选脚本拥有当前账户权限，每个参赛者独立进程，未提供系统沙箱。只运行你已检查且信任的代码。若只想让外部模型通过 MCP 下游戏指令，不需要运行它提供的脚本。

![游戏内组局](AI竞技场-组局.png)

## 选手与陪练

| 选手 | 用途 |
| --- | --- |
| 破阵 `Breaker` | 分列集结，规避碾压，失去指挥部后组织重建。 |
| 铁辙 `Roller` | 收车配合步兵冲锋，测试射手会不会被碾压。 |
| 远帆 `Nomad` | 离开出生地，尝试另建基地，测试追踪和搜岛能力。 |
| 游弋 `Drifter` | 基地车沿海岸变向，专门测试搜捕。不发展经济。 |
| 新兵 `starter` | 最小示例。展示基地展开、采矿、建筑预制和步兵推进。 |
| 疾潮 `rush` | 提早压制，利用初始兵力抢主动权。 |
| 远港 `harbor` | 积累经济，建防线，转攻城炮和高科技。 |
| 学徒 `student` | 从示范轨迹学习生产选择，建造与交战仍由脚本控制。 |
| 练习 `practice` | 扩张较缓，适合检查采矿和生产是否正常。 |
| 标准 `standard` | 常规扩张与多线进攻。 |
| 强敌 `hard` | 更早出击，更频繁补兵和施压。 |
| 不可能 `impossible` | 根据观察调整战术，优势过大时保留原游戏中的表演行为。 |
| 不可能 · 全力 `impossible_full` | 保留自适应决策，关闭表演和放水。 |
| 不可能 · 强攻 `impossible_attack` | 同样关闭表演，从开局采用强攻意图。 |

四档陪练直接使用本版 C++ 遭遇战 AI。内置陪练固定在东侧，外部挑战者从西侧出发。纯脚本对战支持换边。内置陪练调用引擎的原生决策接口，遵循自己的决策间隔。脚本从观察中下令。分开比较这两类赛程，更容易判断对手和出生侧的影响。

[破阵战报](../arena/challenge.html)列出 612 场完整对局，含 144 场基地车战术对照。双脚本比赛里，红蓝换边时选手跟着阵营移动。游弋只用来测试搜捕。观看无需 Python，再次开赛需要安装 Python 3.10 以上版本。

```powershell
python arena\league.py duel --bot Breaker --rival Nomad --map strait --swap --seconds 900
python arena\league.py bench --bot Drifter --opponents practice standard hard impossible_full --sparring Breaker --maps strait --seconds 900
python arena\challenge.py --ticks 20 15 25
python arena\challenge.py --seeds 101 8 --delays 5 40
```

## 观战操作

| 操作 | 按键或鼠标 |
| --- | --- |
| 暂停与继续，终局后重播 | 空格 |
| 逐帧后退或前进，重新播放 | 逗号、句号，R |
| 定位时间 | 按住进度条拖动，松开跳转。左右方向键快退或快进 15 秒，Home 和 End 到头尾 |
| 调速 | 减号、加号，或点底部按钮，支持 0.25、0.5、1、2、4、8、16 倍 |
| 自动跟拍、全图 | A、T |
| 比较协议 | F9 或点右栏「战地协议」，再按一次切回战场对比。图标下的线表示充能进度。观战时切换不会暂停 |
| 定位事件 | 点击右侧战况条目移到事发位置，A 恢复自动跟拍。自动跟拍会优先观察战略打击、轰炸、空降和电磁预警 |
| 蓝方或红方基地 | 1、2，或点击两队的名称 |
| 自由视角 | 拖战场、滚轮缩放、点小地图，或用 I、J、K、L 平移 |
| 打开回放、最近录像 | O、F5，也可把 .tfr 或全局 .jsonl 拖到主菜单或观战窗口 |
| 静音、全屏、退出 | M、F11、Esc |

![实机观战](AI竞技场-观战.png)

![观战时比较双方协议](AI竞技场-协议.png)

## 一分钟接入其他模型

将游戏包中 `arena/PROMPT.md` 的内容和 `arena/BOT_API.md` 交给模型。它可以写一份 `mybot.py`，保存在本机任意目录。用组局页选文件，或者从游戏目录打开 PowerShell，运行下列任一命令。把示例中的 `mybot.py` 换成实际脚本路径。路径含空格时用引号。

```powershell
python arena\league.py play --bot rush --opponent standard --watch
python arena\league.py play --bot mybot.py --opponent hard --transport mcp
python arena\league.py duel --bot mybot.py --rival harbor --swap --dataset
python arena\league.py bench --bot mybot.py --jobs 4 --sparring rush harbor
python arena\league.py tournament --bots starter rush harbor student --include-baselines --jobs 4
```

命令行比赛默认输出在 `arena/runs/时间戳`，可用 `--out` 指定父目录。`play`、`duel` 默认 900 秒，`bench`、`tournament` 默认 600 秒。`--seconds` 允许 1 至 3600，`--ticks` 允许 1 至 200。`--timeout` 是每次脚本决策的实际秒数，默认 5 秒。`--jobs` 控制并行对局数，最多 8。`--no-record` 可关录像。脚本报错或超时会中止该次运行，已完成的局保留在 `scores.jsonl`，失败局不算作获胜。

## MCP 连接

将解压目录中的 `TideforgeMCP.exe` 作为本机 stdio 服务，启动参数留空。一个连接拥有一局，无需密码、监听端口或 Python 服务。以下命令各打印一份适配**当前安装目录**的配置片段。选一份合并到对应客户端的配置，保留原有的其他服务器。

```powershell
.\TideforgeMCP.exe --print-config
.\TideforgeMCP.exe --print-codex
```

连接后先调 `arena_help` 和 `arena_baselines`。已有 MCP 连接的模型可直接调 `arena_help(topic="prompt")` 领取任务，再用 `topic="starter"` 读可运行示例，`topic="script"` 查脚本入口和只读查询。直接操作一局时，选 `arena_new`，再按观察结果调用 `arena_step`。模型思考或查询期间仿真暂停。将 `record` 设为 `true` 后，用游戏内「最近录像」接入观看。完赛后调用 `arena_replay` 按帧复盘。用 `arena_help(topic="replay")` 获取字段说明。MCP 工具不能加载或执行外部脚本。

## 如何读基准成绩

打开[随包循环赛战报](../arena/benchmarks/report.html)。点击地图或选阵营，再点一格对阵结果。阵营筛选以表格行方为准。点击「定位录像」复制路径，进观战窗口按 O，把路径粘贴到文件名框即可。程序会自动复演相同指令，并在终局核对状态。

- 每组脚本对手在两张地图、两种对立阵营搭配下各换边一次。四个脚本共 48 局，不同对局里的选手和阵营跟着换边。
- 四档原生 AI 各对阵四个脚本，两图双阵营共 64 局。从脚本方看，新兵 3 胜 5 平 8 负，疾潮 5 胜 6 平 5 负，远港 2 胜 13 平 1 负，学徒 4 胜 7 平 5 负。全套 112 局共 876,463 帧，双方脚本合计 19,966 条指令，退回 0 条。
- 原有标准赛与学徒样本使用 0.11.4，巅峰决战和重训后的学徒模型使用 0.11.5。当前版本支持以上录像和 0.11.6、0.11.7 个人录像。领航或归潮参赛时，组局界面默认两席每 2 帧同时行动。学徒只学习可生产兵种的选择，部署与搜敌等动作由脚本控制。
- 每场限时 600 游戏秒，每 20 帧决策。胜记 1 分，平记半分，负不计分。结果是固定赛程的可复跑记录，不能代表随机对局或真人胜率。「不可能」档可能在领先时放慢进攻。
- 第 78 局看疾潮在 206.85 秒拿下“不可能”，第 63 局看新兵坚持到 577.85 秒。另有[破阵、铁辙、远帆换边赛](../arena/challenge_results/duels/report.html)和[战术复盘](全线决战.md)。

```powershell
python arena\league.py verify arena\benchmarks
.\TideforgeMCP.exe --verify-replay arena\replays\showmatch.tfr
.\Tideforge.exe --watch arena\replays\showmatch.tfr
```

录像使用版本化的初始条件和命令日志。完整回放要求匹配的引擎版本。校验值用于复演一致性和发现意外损坏，不具备比赛仲裁或防篡改签名功能。MCP 默认录像写入 `%APPDATA%\Tideforge\Tideforge\Arena`，不占用玩家存档槽。

## 进一步阅读

- [脚本与训练接口](../arena/BOT_API.md)
- [直接发给其他模型的参赛说明](../arena/PROMPT.md)
- [离线接入指南](../arena/start.html)
- [游戏规则和模型图鉴](指挥官手册.html)
