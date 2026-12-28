# 领航各代配对核对

先核对 **同一份新版代码启用网络，能否提高胜率**。直接看 `shipped` 与 `off`。旧版和新版之间可能同时改变了侦察、采购、控地、出兵及网络。代际比较适合发现回退，无法单独说明某一项改动的贡献。

## 如何运行

在源码根目录使用 Python 3.10 以上版本。核对程序仅用标准库。它不导入控制器、模拟器、训练器或题单生成器。下面的命令不发起对局。运行真实测试时沿用训练进程总资源限制。

```powershell
python.exe -B -X utf8 training/proof10.py --self-test
$panel = 'training/runs/chronicle10'
python.exe -B -X utf8 training/quiet8.py training/proof10.py $panel --order Phoenix preview rc --files
python.exe -B -X utf8 training/quiet8.py training/proof10.py $panel --order flotilla off shipped --group map f side cash_band other --files --output build/three-way.json
python.exe -B -X utf8 training/quiet8.py training/proof10.py $panel --group map f ef side cash_band other --checks "$panel/verified.json" --output build/history.json
```

- 输入为 `methods.json`、`panel.json` 和 `films/v00_0000.json` 等结果文件。分组以开局为单位。先看完整列，允许其他列尚未跑完。`--order` 是方法名称列表，可以取子集或调整呈现顺序。底层列号始终以 `methods.json` 为准。省略后选择全部列。
- `--group` 接受题单中已有的标量字段名，逐项分组。默认按地图、己方阵营和开局资金段列表。单独给出 `--group` 可关闭分组。`cash_band` 依次为 4,000、4,001 至 10,000、10,001 至 25,000、25,001 至 49,999、50,000，决战另列。
- `--files` 核对每个选中结果有非空本地录像。`--checks` 另用逐帧重演已生成的摘要表核对录像全文 SHA-256、裁判版本、初始局面、阵营座位、资金、终局帧、终局校验值和胜者。每组除名称外的录像头应完全相同。该步骤不会再启动一轮模拟。重演工作由 `chronotest10.py confirm` 和 `confirm8.py` 负责。
- `--output` 仅新建 JSON，避免覆盖已有资料。未给路径时只向终端输出总体结果。文件内的开局编号从 1 开始，`films` 下的开局下标从 0 开始。
- 示例中的版本名以实际 `methods.json` 为准。在当前对照中 `Phoenix` 为 0.11.7 的归潮。`preview`、`rc`、`field`、`patrol` 和 `flotilla` 为不同时间的领航版本。最接近本次的对照为 `flotilla`。一个配置多份副本应先查源文件和参数，避免重复计入版本演进。

## 先把程序更新和权重更新分开

本次在本地脚本中比较 `helm_weights.py` 中 `POLICY=` 后的原始字节，剔除两端空白，避免仅因导出文件的来源路径不同而误判权重变动。

| 版本 | 载荷字节数 | 载荷 SHA-256 前 16 位 |
| --- | ---: | --- |
| preview | 527,736 | `fbc7262e6bf37f00` |
| rc、field、patrol | 527,877 | `e06a1d6ab8367795` |
| flotilla、本次首轮完整版本 | 322,028 | `64efbda0e47734c8` |

因此，rc 到 field 到 patrol，以及 flotilla 到本次首轮完整版本，**组内权重各自完全相同**。这些程序之间的胜率差不能归因于采用了新的权重。规则、输入特征、决策触发条件和其他代码仍可改变同一份权重的效果。仅比较脚本大小或导出文件全文摘要容易把配置、来源或注释变化误判为学习。

对应审计字段为 `schedule.model_payload_sha256`。存在历史锁时，归档文件先对照锁中的完整摘要。当前程序只在本地权重文件全文与记录一致时列入。随后若训练换了权重，本表仍只指首次预登记版本。相同文件并不保证每一项功能都已开启，`shipped:no-ppo` 也使用完整权重文件。

## 关闭了哪些决策

| 比较顺序 | 解释 |
| --- | --- |
| `off` → `shipped` | 新版全部启用的运行时学习模块的合并增益，含它们与规则的互动 |
| `off` → `shipped:no-ppo` | 主网络停用时，其他启用的学习模块相对全规则回退的变化 |
| `shipped:no-ppo` → `shipped` | 其他模块保留时，主网络进行作战、侦察和海上任务选择的增益 |
| 各代依次比较 | 同一裁判和对手条件下，程序、参数、权重整体发生变化的后果 |

在本次审查的代码中，`panel8.variants` 传递模型名和显式参数。`Helm.Bot.__init__` 按默认值、`helm_profile.STANDARD`、显式参数的顺序合并。只把新程序的模型替换成旧权重仍会带着新程序的默认行为。`chronicle10.py` 给每份历史代码单独的导入空间，保持同一个公开接口。`proof10` 发现有历史版本锁时，会检查方法名、归档入口和脚本内容摘要。

`off` 在 `Helm.py` 的 `Intel.pick_plan` 调用规则选择。它还会计算观测特征，进入策略诊断日志，跳过模型前向计算。当前 `helm_net.read_model` 的其它调用位置也有单独开关。

| 文件及位置 | 功能 |
| --- | --- |
| `options8.py` 41–45 | 开局投资 |
| `littoral.py` 216–220 | 运兵船任务 |
| `navigation.py` 80–89 | 基地车决策 |
| `procurement.py` 97–109 | 威胁预测和采购 |
| `investment.py` 65–66 | 追加投资 |
| `riposte.py` 42–45 | 逆风应对 |

这一版的发行配置把 `comeback` 设为 `off`。因此，完整版本的逆风战绩也不能归功于这枚单独的逆风模型。关掉网络后，仍保留已经通过搜索选好的规则、开局参数及微操。`shipped:no-ppo` 只传入 `tactics=False`。常规节奏下每 2 帧可提交命令，游戏为每秒 20 帧。主网络通常每 18、26 或 36 秒重新选择战略。新警报触发且距离上次至少 7 秒时也可能提前评估。具体行为以本次录制的脚本为准。

## 如何读结果

1. 先看 `network`，它等于 `overall.contrasts` 中以 `off` 为参照，`shipped` 为候选的那一项。仅选了部分历史列时，该值可能为空。每个差值均为候选减参照。比较普通历史方法时采用指定顺序，三条功能开关对照固定指向上表右侧。
2. 主要观察 `delta_win_pp` 及 `win_ci95_pp`，单位为百分点。分母包括所有未决。再看 `delta_net` 表示胜场减负场的变化。`delta_score_pp` 和 `score_ci95_pp` 用胜 1 分、未决 0.5 分、负 0 分的均分乘以 100。该读数用于辨别输转未决和未决转胜。
3. `transition` 外层为参照结果，内层为候选结果。只看晋级或降级方向有 `better`、`worse`、`tied`。只看能否获胜有 `win_up`、`win_down`。两种口径分开。逐局对照见 `improved_cases` 与 `regressed_cases`。
4. `same_checksum` 只说明终局校验相同。要判断决策是否实际变化，可以继续比较命令序列和首次分歧帧。`rejected` 与 `rival_rejected` 保留双方命令被拒总数。出售和攻击同帧发生的情况仍可能触发被拒。
5. `schedule.repeated_descriptors` 提示多个对局共用同一套影响模拟的主要开局字段。存在重复时附带 `one_per_descriptor`，每组只取第一次出现。主表不删除任何开局。不同脚本仍可能产生相同前缀。逆风接手另需按 `turning.verify_prefix` 复核交接前的每一帧，并按 `prefixes8` 去重。逆风、标准、清场和决战分别解读。

## 不确定性和结论边界

固定有 n 组开局。令 u 为候选将非胜变成胜的组数，d 为候选将胜变成非胜的组数。观测胜率差是 (u−d)/n。把开局视为来自同一混合分布的独立抽样，令 q 为胜负指示发生变化的概率，p 为发生变化时由非胜变成胜的条件概率。总体胜率差为 q(2p−1)。对 q 用 u+d 次变化与 n 组开局，对 p 用 u 次改善与 u+d 次变化，分别反演二项分布得到 97.5% 的双侧 Clopper–Pearson 区间。取两个区间四种端点组合的最小值和最大值。按 Bonferroni 界，联合覆盖至少为 95%。没有变化时 p 保留整个 0 至 1 范围，避免把观测到的零差异当成确定值。

半分制均分差等于胜率提升和负率降低之和的一半。两项分别采用 97.5% 的保守配对区间，内部四个二项区间各用 98.75%，同样按联合覆盖取界。程序对两种效应分别给出 95% 区间，未对所有组别与版本作同时覆盖承诺。

`p_win` 是仅在交换胜负指示的组上进行的双侧精确 McNemar 检验。`p_order` 在胜、未决、负三档改善与退步中进行双侧符号检验，不区分实际变化幅度。`p_win_holm` 对当前表内的全部两两胜率比较做 Holm 调整。缩小 `--order` 的范围会改变这项校正，不能事后挑选有利的比较范围。

固定脚本、重复对手和分层开局可能相关。区间量化的是明确抽样假设下的不确定性。若对全部固定题逐一作答，则该题单的实际战绩可以直接清点。胜率差接近零或区间跨越零时，应表述为尚未确认提升。旧版本总体差异和单个局面的胜利都不能代替本次直接配对。观察分组、查看失败局并针对性改动后，使用另一批未参与选择的开局复测。
