# Windows 本地推演加速

这条通道只供同一位开发者信任的离线训练脚本使用。联网、陌生 Bot、玩家对局与公开裁判仍使用独立引擎进程。不能把不受信任的脚本放进训练进程。扩展不提供额外视野、不改变命令频率，沿用同一份 `forge.lib` 和 `src/arena` 消息处理代码。它减少了进程间传输和等待时间。

## 复测方法

在 Windows x64 上使用完整源码树，按项目方式在 `build/rel9` 配置 MSVC 单配置 Release 并编译 TideforgeMCP。运行开发环境需有匹配 CPython 的头文件、导入库与 NumPy，以及第 10 轮研究的已验证对局和录像。证据压缩包附带的是原测量摘要及扩展源码，不包含本机的 Python 二进制扩展、原始全部开发录像或编译中间件。

```powershell
$env:TIDEFORGE_MCP = (Resolve-Path build/rel9/TideforgeMCP.exe).Path
$env:TF_CPU_PERCENT = '50'
$env:TF_WORKERS = '6'
$env:OPENBLAS_NUM_THREADS = '1'
$env:OMP_NUM_THREADS = '1'
python -B -u training/quiet8.py training/bridge/build.py
python -B -u training/quiet8.py training/bridge/prove.py
```

串行执行，每次退出码必须为 0。编译时保存所用引擎、接口、源文件、库和扩展的 SHA-256。验证分两组进行。

- 12 局逐条对比标准 SDK 请求响应，略去每个独立运行的录像路径。覆盖双方席位、两张地图和领先、逆风接手。另检查非法输入和查询行为。
- 16 局交替先跑独立引擎或本地扩展。两种通道都保持正式对局的指令频率，并按字节对比录像。CPU 时间包含独立引擎进程。累计耗时是各局耗时相加，重叠运行的时间也计入，不能当成整批实际用时。

本轮共有 28 对、184,500 帧、71,608 次逐条核对，16 个计时样本全部加速。独立引擎与本地扩展计时样本的 CPU 时间分别约为 92.38 秒和 68.13 秒。具体数值见 `build/bridge/certified.json`，复算包内对应 `training/bridge/evidence`。编译材料变化后先重新编译并核对。不要沿用旧证据来认可新扩展。

`LocalEnv` 仅在脚本主动设置时启用。每个进程在第一场前校验指纹，每局新建独立 Session。长任务设有 Windows 作业对象总 CPU 上限。正式对照使用标准引擎，开发样本保存实际买单结果和前缀，以便重新核对。
