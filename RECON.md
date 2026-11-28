# 民主心灵控制器取证

## v0.3.0 G-23 触发与个人召唤

### G-23 与任务边界

SDK 20 将 G-23 眩晕手雷引爆映射到 `HF_EXPLOSION_G23_STUN_DETONATION = 220u`。`HF_ON_EXPLOSION` 在原版爆炸请求之后提供行号、来源、爆心与投递更新序号。DLL 在游戏线程且当前为单人或房主任务时接受有限坐标。若两次投递相差不超过 500 ms、两个游戏更新和 0.05 m，且来源一致或至少一条来源未知，则合并投递。收到事件时入队一发爆心脉冲，视觉资源就绪后由同一份 Lua 播放。 [SDK 爆炸类型](<E:/Hellforge/HellForge/app/sdk/hellforge_content.h:1360>) · [事件来源](../SuperEarthDefenseTest/.work/HellForge-d8a8b46/native/mod-loader/event_sources.c#L125) · [更新序号与投递线程](../SuperEarthDefenseTest/.work/HellForge-d8a8b46/native/mod-loader/events.c#L38)

扫描按更新切片，使用 `10.0 m` 三维距离筛选并由近到远排序。提交前重查身份、位置、存活与阵营。单次转换数量由剩余的 48 个存活名额决定。Scout Strider 与骑手继续做双向唯一几何匹配和成对事务，边界外的成员只参与配对。待处理引爆队列为 32 项，满时记录限频 `queue_full`。清除 Q 键轮盘、个人导航、Character 移动、巡逻解绑和小队航点。原版公共目标清理与 AI 预算回收守卫继续使用。

### 游戏构建 25480438 的召唤证据

| 单位或路径 | AbilityId | 证据 |
| --- | --- | --- |
| 阿尔法指挥官 `0xf79cd8bb654397df`（`warrior_big_tier2`） | `463 / 0x1cf` | 本机 `editor-catalog-terminids.json` 的 `EnemySummon::463` 与 SDK 一致。`AbilityTick` 跳表进入 `0x10B9190`，在 tick 20、32、40 以族键 `0x8F7704F8` 调 `0x11C8230`，由房主从任务阵营名册生成。 |
| 母巢指挥官 `0xd522fd4748d443a5`（`warrior_big`） | `463 / 0x1cf`，共享能力的离线推断 | HellForge 的同构建取证记录两种指挥官的记录差异集中在行为和战斗设置，`EnemyControlCapabilities.json` 列出相同 `AbilityComponentData` 和 `IdleAbilityComponentData`，行为分别为 139 和 138。历史解码表只有一个 `AbilityId_bug_warrior_summon_warriors`。当前拦截按能力号和已策反实体身份生效，离线用例覆盖两种指挥官。母巢实机的实际调用入参仍待捕获。 |
| 穿刺虫 `0xdcf8e74212fbee3b`（`Impaler`） | `333 / 0x14d` | 本机同一目录的 `EnemySummon::333` 与 SDK 一致。`0x10B03B0` 在 tick `0x91` 以族键 `0xAFF5B26B` 调同一生成函数。 |
| 其他 `0x11C8230` 调用 | `1702`、`1922`、`1923` | 同构建 HellForge 源码列出其族键 `0x319EF181`。当前原版名册没有该族键，现有名单保留已证实能生成的两项。 |

本机能力目录显示构建 `25480438`，旧 `EnemyControlCapabilities.json` 的内部构建标记为 `F5FEE03DCFDB`，用于组件和行为对照。`SuperEarthDefenseTest/.work` 的 `mappings/entities.json` 核对两个资源 ID，`native/mod-loader/abilities.c` 列出 `StartAbility` 与 `AbilityTick` 链路。旧版离线桩复现 `463` 进入原函数。v0.3.0 在 `StartAbility` 对身份、代际与三份友军值均经验证的策反单位拦截 `333`、`463` 和原有 15 项增援。`BehaviourStartAbility` 按 SDK 说明转到同一入口。 [本机实体映射](../SuperEarthDefenseTest/.work/HellForge-d8a8b46/mappings/entities.json#L39711) · [Brood 能力组件](../.tools/sdk/EnemyControlCapabilities.json#L801222) · [Alpha 能力组件](../.tools/sdk/EnemyControlCapabilities.json#L971916) · [HellForge 同构建召唤实现](https://github.com/SkyeShade/HellForge/blob/2436b97/native/mod-loader/enemy_summons.c) · [HellForge 召唤取证提交](https://github.com/SkyeShade/HellForge/commit/26f497cc2dbb499ebb02dbabc78660dbb0f365cf) · [历史枚举名称](https://github.com/shalzuth/HelldiversData/blob/master/data/enums/AbilityId.json) · [SDK 行为能力入口](<E:/Hellforge/HellForge/app/sdk/hellforge_functions.h:2976>)

`AbilityTick` 执行已启动的能力，SDK 20 将它列为只调用入口。策反前已进入队列的召唤与策反同帧的竞态待实机验证。工厂跨步者 `Spawner` 变体另有 `AiSpawnerComponentData`，SDK 将其小队生产归入 `AiSpawnerUpdate → SpawnSquad`。该通道与地图刷怪器共用。SDK 20 公开的是整个生成系统的更新入口，工厂跨步者的小队生产仍走原版通道。 [本机工厂跨步者组件](../.tools/sdk/EnemyControlCapabilities.json#L773563) · [SDK AI 生成器入口](<E:/Hellforge/HellForge/app/sdk/hellforge_functions.h:4961>)

### v0.3.0 成品验包

| 项目 | 结果 |
| --- | --- |
| ZIP | `build/DemocraticMindControl-0.3.0-HellForge.zip` |
| ZIP SHA-256 | `1373f6deec0dd1a474f42ddc5726beff8f5e4b856dfb5c793912ed3a8dc767a4` |
| DLL SHA-256 | `183de9c085b60752eb87496d39a35b808ba0be7c09dbe40fac115a8d52039b61` |
| HellForge `mod-hash` | `ab4cee897aa01701274273cd0d2e43d1739db02a07fdb6c480995689fde9f742` |

Windows PowerShell 5.1 下通过构建与独立 `-VerifyOnly`。使用 Zig 0.17.0 C11 `-Wall -Wextra -Werror` 和安装中的 SDK 20、游戏 LuaJIT 及 HellForge CLI（`app-build.json` 标注 `806685d8`）。打包前及从成品解包后的 C 与 LuaJIT 回归均通过，另通过 `7z t`、PE32+ 三个导出、`mod-hash`、v0.2.2 单份升级与 Bingus `mods-stage`。Lua 和三个补丁条目与 v0.2.2 逐字节一致，发现哈希为 `5e6d343be216fa2b`。`build/` 无临时目录。

## 原版光能粒子取证


资源来自 HellForge 本机安装的游戏构建 `25480438`。安装根目录下的 `hellforge-install.json` 和 `setup-state.json` 均记录了这个构建号。游戏数据目录为 `E:\Hellforge\HellForge\game\data`。从 DSAA 索引和 DSAR 数据块读取的 `046d4441a6dae0a9` 基础归档含 13 种资源、1,706 条资源记录，其中 248 条为 `particles`（类型哈希 `0xa8193123526fad64`）。该归档在现有本地代码中标为 Illuminate 共享包。 [AlliedFactionStratagems 包定义](../AlliedFactionStratagems/src/package_loading.h#L12)

| 用途 | 资源 ID | 归档记录偏移 | 主数据偏移 | 主数据长度 | 主数据 SHA-256 |
| --- | --- | ---: | ---: | ---: | --- |
| 施放脉冲 | `0xcb933d06c9985a06` | `0x154a8` | `0x45926c0` | `0x3130` | `d288f61039e408b1d9ee5a0bc79cc278fc3927db8049556e9dc4763b2e92dbb6` |
| 跟随光效 | `0x57ab76de596a437d` | `0x133d8` | `0x43c4e70` | `0x2148` | `3a0898f0b19ae3d6cc7352bb9a76d6db92265e8945ee388735184904faf26328` |

两条记录的流和 GPU 分片长度均为 0。下文的粒子内部偏移均相对于各自的主数据起点。

## 施放脉冲

`0xcb933d06c9985a06` 的两个效果寿命字段均为约 0.85 秒。八个粒子子系统中六个绘制公告板粒子，上限合计 64。四个紫色层均从效果中心附近发射，不透明度从 0 上升至 1 再回落至 0，且各有一个在局部时间 0 发射一粒的 Burst 发射器。四个紫色层的局部初始位置偏移均为 `(0, 0.038, 0)` 米。

| 紫色层 | Burst 记录偏移 | 紫色 RGB 键偏移 | RGB |
| --- | ---: | ---: | --- |
| 1 | `0x300` | `0x7a0` | `(136.093, 0, 255)` |
| 2 | `0xa4c` | `0xed8` | `(109.14, 52.6575, 255)` |
| 3 | `0x1194` | `0x1564` | `(187.374, 63.75, 255)` |
| 4 | `0x1984` | `0x1d68` | `(187.374, 63.75, 255)` |

这些层在后期还有蓝色键。本机 Filediver 路径表未解析出该 ID 的原始名称，以上粒子语义来自归档资源和颜色、发射及寿命字段。

## 跟随光效

`0x57ab76de596a437d` 对应原始路径 `content/effects/fac_illuminate/vehicles/illuminate_ship_engine_idle_spawner`，将该路径按游戏的 Murmur64 算法计算可得到上表 ID。两个效果寿命字段均为 `1e10` 秒。四个公告板子系统中，紫色层的 Rate 发射器在 `0x125c`，速率范围为每秒 5 至 8 粒，速率曲线的两个有效控制点均为 1。其 RGB 键位于 `0x166c`，值约为 `(186.15, 28.05, 221.85)`，归一化缩放曲线从 0 升至约 `0.3429` 后回落至 0。其他层包含蓝色和白色。四层最大粒子数依次为 3、5、12、5，合计 25，局部初始位置偏移最大为 0.035 米。 [本机 Filediver 路径表](../SuperEarthDefenseStandalone/.work/patrol-reference/filediver-hashes.txt#L154377)

两项资源所有可绘制子系统引用的公告板材质均在同一归档的 `material` 表中。上述位置和缩放字段不能用于推断完整屏幕覆盖或世界空间半径。色彩、大小、可见距离、粒子尾迹、跟随效果及销毁均需在目标构建实机进图观察。 [Stingray 粒子属性](https://help.autodesk.com/cloudhelp/ENU/Stingray-Help/stingray_help/creating_effects/particle_system_properties.html)

## Lua 接口证据

本地 `AlliedFactionStratagems` 的 Lua 源码使用 `stingray.Application.main_world()` 获取世界，通过 `stingray.IdString64.from_hex` 和 `stingray.Vector3` 调用 `stingray.World.create_particles`，并以返回的句柄调用 `stop_spawning_particles`。源码说明创建时可省略旋转和缩放，传入缩放时应使用 `Vector3`。 [本地粒子调用](../AlliedFactionStratagems/src/allied_options.lua#L49)

三参创建调用在 `allied_options.lua:64`，停止发射在 `allied_options.lua:77`，镜头投影在 `allied_options.lua:133–156`。本地简体中文补丁的 `staging/lua_ui/pack.5cf9cc6e-1ace-5eb4-b3da-d83ac7b1cb9e/Source/vehicle.lua:933` 调用 `World.are_particles_playing(world, id)`，第 999 行停止发射。

Autodesk 文档说明 `move_particles` 更新发射点，已发射粒子按自身寿命播放。`destroy_particles` 销毁效果，`stop_spawning_particles` 停止发射并等待粒子播放结束。构建 `25480438` 的 `helldivers2.exe` 与 `game.dll` 中未找到这些接口的明文 ASCII 或 UTF-16LE 名称。目标运行时的 Lua 绑定、参数接受和实机表现仍待验证。 [Stingray World Lua API](https://help.autodesk.com/cloudhelp/2019/ENU/Max-Interactive-Help/lua_ref/obj_stingray_World.html)

## 离线复核

从项目目录执行以下命令。脚本从目标安装数据读出两个原始资源，验证条目、SHA-256、发射器、颜色和同包公告板材质。脚本默认复用工作区 SDK 的 DSAA/DSAR 读取器，其他工作区可用 `--reader` 指定同一读取器路径。

```powershell
python -B .\tools\verify_particles.py --game-data 'E:\Hellforge\HellForge\game\data'
```

粒子主数据格式为 `0x73`，效果寿命是 `0x04`、`0x08` 处的小端浮点值，公告板 Visualizer 类型为 `0`，Burst 与 Rate 发射器类型分别为 `0x0c` 与 `0x0b`。 [资源头与子系统循环](https://github.com/RaidingForPants/hd2-particle-modder/blob/main/particle_modder.py#L481-L512) · [子系统记录](https://github.com/RaidingForPants/hd2-particle-modder/blob/main/particle_modder.py#L276-L306) · [公告板 Visualizer](https://github.com/RaidingForPants/hd2-particle-modder/blob/main/particle_modder.py#L101-L125) · [RGB 与发射器](https://github.com/RaidingForPants/hd2-particle-modder/blob/main/particle_modder.py#L202-L247) · [尺度和不透明度曲线](https://github.com/RaidingForPants/hd2-particle-modder/blob/main/particle_modder.py#L375-L412)

## 战备与包引用

按键码 `RLLRUD` 已与本机 `.tools/sdk/StratagemAuthoringCapabilities.json` 中 94 条有值的原版战备码及 Allied 源码中六条码做双向前缀比对。游戏线程通过 `HfStratagemCode.packed` 审阅全部 149 条原版码，再查运行时登记的其他模组战备码。SDK 20 的 packed 格式由最低位起依次读取五进制数位。 [HellForge 806685d8 的 StratagemCode 实现](https://github.com/SkyeShade/HellForge/blob/806685d8/native/mod-loader/stratagem_codes.c#L162)

零投送使用 SDK 20 的 `ActivateStratagemBeacon` 命名 Hook。原生调度仅对该模组的运行时战备类型改传 `0`，其他调用完整透传。信标登记的任务包值为 `UINT64_MAX`。光能共享包 `0x046d4441a6dae0a9` 在该构建的原版归档索引中，官方 `kRefPackages` 仅覆盖 SDK 会话级加载目录。任务私有引用使用 SDK 命名的 `RequestPackages` 与 `ReleasePackages`，在游戏线程核验引用表容量，退出时仅释放自己请求的引用。 [本地信标先例](../AlliedFactionStratagems/src/allied_faction_stratagems.c#L1277) · [本地包加载先例](../AlliedFactionStratagems/src/package_loading.h#L83) · [HellForge 包管理实现](https://github.com/SkyeShade/HellForge/blob/806685d8/native/mod-loader/packages.c)

## v0.1.1 阵营与攻击排障

安装根记录游戏构建 `25480438`、HellForge `0.5.0-beta`、SDK `20`。目标文件 `game/data/game/game.dll` 的 SHA-256 为 `2e2c3b7c2500646dadd5f2b4c6e0504dbb7e7896139f64cddc0d1813c718f51e`。该 PE 的首代码段在 RVA `0x1000`，磁盘长度 `0x850800`，虚拟长度 `0x210FA93`。例如 `0x472F60` 的磁盘字节与解码后已知入口不同，`0x887760` 和 `0x11509E0` 超出首段原始字节覆盖范围。本机 `generated_entities.dl_bin` 和 `dl_library.dl_typelib` 也没有对应的 `LDLD`、`DLTL` 明文头。已检查的历史小型转储缺少任务所需的代码和阵营/感知全局页。下面的原生指令证据来自同构建解码代码留档，结合本机 SDK 签名、原版归档和本地参考包复核。 [HellForge 事件签名说明](../SuperEarthDefenseTest/.work/HellForge-d8a8b46/native/mod-loader/event_sources.c#L1)

### SEAF、玩家、炮塔与三份阵营值

| 数据 | 精确位置 | 证据 |
| --- | --- | --- |
| 阵营全局与映射 | `game.dll+0x3326CB8`，管理器 `+0x12050` 实体映射，`+0x1203C` 实例计数 | SDK 20 与 Chaos Divers 同构建探针 |
| 阵营主值 | `*(FactionManager+0x12078) + 4*fi` | 原版超地 `0x01`、虫 `0x02`、光 `0x04`、机械 `0x08` |
| 逐实体阵营副本 | `*(FactionManager+0x12070) + 0x60*fi + 0x0C` | Chaos Divers 同构建 `read_units` 和三处写入回读 |
| 观察者友军值 | `*(PerceptionManager+0x50) + 0x13F8*pi + 0x13E8`，索引从 `+0x30` 映射 | SDK 20 与 Chaos Divers `detector_copy_at` |

同构建 Chaos Divers 的反向策反实例把原版 SEAF 这三份值从 `0x01` 切到敌方位并回读。绝地潜兵 `0x4d1c334d294dfa97` 的阵营主值与副本也验证为 `0x01/0x01`。标准 SEAF `0x75f7e96af7dcd303` 及其他兵种的本地实体映射标为 `super_earth`，普通兵、队长、医疗兵和专家的原生行为分别为 `615/616/617/618`。Gatling Sentry `0xef85d6cf58e31d70` 的组件数据同样标为 `SuperEarth`。已找到的材料未逐实例观测玩家是否具备 Perception 记录或每类炮塔的观察者值，v0.1.1 在第一次遇到原版 SEAF、潜兵和 Gatling 样本时各写一条 `stage=dmc.side`。 [Chaos Divers 源码](https://github.com/VibeSlacker/chaos-divers/blob/main/addon/src/chaos_divers.lua#L637-L763) · [Chaos Divers 同构建签名](https://github.com/VibeSlacker/chaos-divers/blob/main/addon/data/sigs.json) · [本地 SEAF 映射](../SuperEarthDefenseTest/.work/HellForge-d8a8b46/mappings/entities.json#L6430) · [炮塔与玩家组件数据](https://github.com/shalzuth/HelldiversData/blob/master/data/entities/FactionComponentData.json)

v0.1.0 只写阵营主值和观察者值，逐实体副本保留旧敌方位。它也不处理在交战时已选中的感知和行为目标。v0.1.1 要求转换前的两个阵营读数与原版资源阵营吻合，将三处值提交为 `0x01` 并回读。两人组沿用同一事务。失败时仅比较并撤销本次写入的字，异步更新留下的不同值保留。原生索敌走目标阵营和观察者友军值的交集，超地观察者已有 `0x01` 时可以识别转换后的单位。 [HellForge 炮塔敌对判定](../SuperEarthDefenseTest/.work/HellForge-d8a8b46/native/mod-loader/behaviour_turret.c#L117)

### 感知组与当前锁定

`PerceptionManager` 全局槽为 `game.dll+0x3326548`，管理器 `+0x48` 为所有者描述符指针数组。单条观察者记录步长 `0x13F8`。`FindPerceptionEntry` 的 SDK 入口是 `0x8891C0`。本地 SEAF Companion `0.17.2` 的 `PERC_GROUPS` 在 Lua `1153` 行提供组三元交叉线索，Smarter Guard Dogs & Sentries `5.3.0` 资源 `0x127de8a0c2af16c9` 的 `1458–1567`、`5449–5536` 与 HellForge 炮塔遍历补全了占用和传感器字段。 [HellForge 候选遍历](../SuperEarthDefenseTest/.work/HellForge-d8a8b46/native/mod-loader/behaviour_turret.c#L134)

| 组 | 计数位置 | 条目起点 | 限制 |
| --- | ---: | ---: | --- |
| A | `0x310` | `0x318` | 16 条 |
| B | `0x818` | `0x820` | 16 条 |
| C | `0xD20` | `0xD28` | 16 条 |
| 固定槽 | 固定 3 条 | `0x1228` | 条目 `+0x48` 非零才占用 |

每条 `0x50` 字节，目标实体 ID 在 `+0x00`，位置在 `+0x04`，感知位集在 `+0x4C`。HD2Runtime by SkyeShade 的同构建指令记录显示 `PerceptionUpdate` 从 `0x887BE2` 调用接近传感器处理 `0x886A70`，在 `0x886BFD` 设置 `+0x4C` 的位，在 `0x886C17` 清位。`0x8859C0` 消费感知位，敌对判定 `0x4B4FD0` 独立进行。旧 Lua 参考对 `+0x4C` 的命名来自筛选用途，该字与 `FactionManager` 的势力位属于不同字段。 [感知指令](https://github.com/SkyeShade/HD2Runtime/blob/master/scripts/research_sentry_components.py#L213-L224) · [打分路径](https://github.com/SkyeShade/HD2Runtime/blob/master/scripts/research_custom_payloads.py#L380-L415)

v0.1.1 在 SDK 的 `PerceptionUpdate` 原生调用返回后工作，限单人或房主的游戏线程。被控单位侧逐次处理，友军观察者侧每次审查最多 128 个阵营桶。只清除仍指向当前友军的感知位。写入前复核表头、分配指针、所有者、计数、实体和槽值，并使用 32 位 CAS。该更新保留计数、ID、位置、占用和其他候选。转换失败的单位不参与刷新。离线夹具覆盖槽位被更换、计数越界和同时改写阵营值，尚未证明所有原生任务的并发顺序。

当前锁定有独立行为记录。`BehaviourManager` 全局槽 `0x3326740`、映射 `+0x40`、所有者 `+0x58`、记录 `+0x60`，每条 `0x1F8`。SEAF Commander `1.3.3` 的 `runtime_ai_candidate.lua` 在记录 `+0x18` 读 80 字节候选，在 `+0x78` 读分配标志。原生通用更新在 `0x843210` 检查此标志，`0x843220` 从感知记录刷新候选，`0x8432B0` 刷新目标，随后分派具体行为。`runtime_ai_candidate_pins.lua` 保存了 `0x4AF4E0` 和 `0x4AF390` 的解码字节。 [通用行为更新](https://github.com/SkyeShade/HD2Runtime/blob/master/scripts/research_custom_payloads.py#L344-L353)

`BehaviourSetTarget(ctx, NULL)` 在 `0x4AF504` 跳到 `0x4AF6D1`。它从 `game.dll+0x3483C20` 取无效实体，将其写入记录 `+0x18` 和 `+0x70`，清除 `+0x60` 的标志字及 `+0x78` 的分配字节，然后跳入 `0x4AF390` 通用刷新。刷新识别无效目标并跳过目标描述符解析，仍调用 `0x8859C0` 并处理 `+0x28`、`+0x74` 的计时字段。DLL 复核该 NULL 分支和后续刷新入口的字节，在热路径校验记录所有者、当前及上次目标、分配标志、可写页与友军身份后调用原生函数并回读。仅清理由该通用布局确认的友军目标，具体行为的私有攻击状态仍由原生行为维护。 [SDK 原生目标清理入口](<E:/Hellforge/HellForge/app/sdk/hellforge_functions.h:475>)

### 光能探机 `0xac60e78435098c9d`

该资源为 `content/fac_illuminate/cha_observer/cha_observer`。共享归档 `046d4441a6dae0a9` 含对应模型、骨骼、物理与动画状态机，动画资源引用 Idle、walk、ragdoll、timer。实体配置列出原生行为 `262`，含 `SearchlightEnemy`、`Detector`、`SensorEye`、`Targeting`、`Ability`、`IdleAbility`、`Mount` 和 `WeaponWielder`。另一个 `packages/generated/enemies/cha_observer` 包中的 `0x34dfd23365472e9e` 是不同资源，不能作为普通探机的运行时挂载 ID。 [SDK Watcher 记录](../.tools/sdk/EnemyControlCapabilities.json#L623726) · [实体攻击映射](../SuperEarthDefenseTest/.work/HellForge-d8a8b46/mappings/entities.json#L3613)

| 攻击记录 | 关联 |
| --- | --- |
| 挂载电击 | `ArcWeapon` 来源成员 `0` → `DamageInfo 44`，标准 `30`、耐久 `15` |
| 挂载充能输出 | `WeaponCharge` 来源成员 `200` → `ExplosionSettings 269`、`DamageInfo 352` |
| 原生能力爆炸 | `enemy/watcher/ability` → `ExplosionSettings 289`、`DamageInfo 413` |
| 坠毁爆炸 | `enemy/watcher/vehicle_crash` → `ExplosionSettings 332`、`DamageInfo 413` |

这些是有数据证据的不同攻击来源。v0.1.0 实机日志仅有每次转换数量，无法把玩家命中与某个探机实体、目标状态和伤害来源对齐。当前能确认旧实现在探机身上同样遗漏第三份阵营及公共锁定刷新。行为 `262` 的私有目标、扫描或电击是否绕过公共感知，以及状态是否重写阵营，仍需实机事件和探机状态同帧对照。 [攻击和爆炸目录](../.tools/sdk/ExplosionCatalogue.json#L12324)

探机走同一感知与公共目标清理。对遗留攻击，`HF_ON_DAMAGE_PRE` 在队列消费前将来源和所有者网络 ID 解析成当前实体，只对能核验为已策反来源或当前挂载、且目标为超地友军的正伤害取消扣血。普通狙击、未策反探机、敌人目标及无法归属的事件透传。`stage=dmc.watcher` 记录策反前后、限定频率的公共锁定与感知数据、阵营变化和拦下的命中。SDK 的该事件只覆盖伤害量，闪光、状态和推力仍需实机确认。 [SDK 伤害事件语义](<E:/Hellforge/HellForge/app/sdk/hellforge_mod.h:909>)

## v0.2.0 原版轮盘与地面导航

本机 Steam 构建 `25480438` 的 `game/data/game/game.dll` 磁盘 PE 标识为 AMD64、16 节、时间戳 `0x6AB3B43F`、映像大小 `0x4744000`。磁盘代码在目标 RVA 处与 SEAF 的解码字节不同，运行时字节守卫读取已加载映像。下列布局和字节来自 SEAF Commander v1.3.3 的源码与 QA 记录。对照的 11 份本机解压模块与 ZIP 的 `Source/modules/` 内容一致。该包的 `QA/v133-player-log-audit.json` 记录了 6 次 FOLLOW、2 次 GUARD 及导航提交。 [本机 SEAF Commander v1.3.3 参考包](../AlliedFactionStratagems/ref/SEAF-Commander-v1.3.3.zip)

### 轮盘与发令方

| 项目 | 取证与实现 |
| --- | --- |
| 轮盘根 | `root_wheel_trace.lua` 简读槽 `game.dll+0x346D538`。详读从 `+0x346D520` 起取 32 字节，UI owner 位于块内 `+0x18`，两种路径读到同一个槽 |
| 轮盘状态 | `owner+0x263C68+0x1CD0` 的 33 字节。关闭字节在 `+0`，选项数在 `+4`，带符号选择值在 `+8`，轮盘种类在 `+0x10`，编辑状态在 `+0x20`。语音轮盘选项数 8、种类 1、编辑状态 0 |
| 指令表 | `game.dll+0x3317C30 + index*0x20`。动作键在 `+0`，文字键在 `+0x18`。跟随索引 7，键 `0xD6208139 / 0x0B3555B2`。保持阵位索引 1，键 `0x0DAE042E / 0xC39089A5`，参考源码称 GUARD |
| 正常关闭 | 同一个 owner 的打开到关闭沿。行从 UI `+0x1208` 起，步长 `0x158`。选中行的动画 ID 为零，其余 7 行的 `+0xB0` 句柄指向 `+0x347CD88` 动画池中步长 `0x70` 的退场记录。复读动作键、指针、状态及动画记录，验证 owner、目标 alpha 字段、时长和标记 |
| 发令方坐标 | SDK 20 `LocalUser+0xB398` 的 peer 在 `PlayerManager` 最多 4 行中唯一匹配。已生成状态 3 的行通过潜兵网络 ID、`entity_of_network`、代际和存活检查解析到 `UnitNodeWorldPosition(unit, 0)`。原版声音队列在参考实现中仅提供佐证，本模组从本机 UI 确认发令 |

只在现有游戏线程回调里采样，轮盘和动作表均通过只读接口访问。候选在当前关闭帧消耗，重复关闭帧、取消、其他选项或不可读样本不会再发令。每次任务/权限交接时清理轮盘历史和任务级状态。 [SDK 20 玩家布局](<E:/Hellforge/HellForge/app/sdk/hellforge_globals.h:48>)

### 地面导航、巡逻与交战

- `global_follow_native.lua` 的 22 处 setter/submit 字节全部进入运行时守卫并额外核对 `0x5B34F0` 辅助函数入口。原生参数为 `(NULL, actor_entity, float[3])`。`NavigationManager` 固定槽 `0x3326418`，实体映射 `+0x30`、描述符数组 `+0x48`、记录数组 `+0x50`，记录步长 `0xA8`。每次提交前核对完整实体 ID、描述符、行索引、记录读回、记录类型 0、`+0x08` agent、`+0x91` active、`+0x16` gate、目标字段可写性，以及 `+0x33263D8` 引擎导航表的可执行入口。记录和函数的校验分别对应 `global_follow_preflight.lua` 与 `global_follow_runtime.lua`。对飞行、悬浮、探机、Scout Strider 骑手及无核验个人代理的单位跳过导航。
- `runtime_character_binding.lua` 提供 Character 根 `0x3326D18`、步长 `0x40` 的绑定行、驱动门及最多 4 个忽略碰撞项的取证。`runtime_personal_navigation.lua` 和 `runtime_squad_control.lua` 提供已就绪个人代理和成员位掩码 `21` 的依据。解绑前核对成员关联 `0x33264C8`、SDK AI 小队记录、编队描述符与网络 ID、碰撞单位及唯一成员。两处 CAS 只写该成员的掩码和 Character 绑定行首字，要求私有可写页并回读。绑定 CAS 失败时，仅在原编队记录和预期写值仍可核验时回滚本次成员位更新。没有创建代理、删除碰撞单元或调用小队原生解绑入口的路径。 [SDK 20 小队布局](<E:/Hellforge/HellForge/app/sdk/hellforge_globals.h:1364>)
- 复用 v0.1.1 的 `BehaviourManager` 公共目标。已分配且有效、存活、仍属原版敌方阵营的目标使本轮导航让权。行为记录、锁定目标或阵营读数不确定时也暂缓。指令导航使用 4 个环、每环 12 个槽，每单位间隔 500 ms，每帧最多处理 4 个单位。驻守以单位位置为锚，偏离超过 3 米且停止交战时提交回归目标。诊断 `stage=dmc.order` 每 3 秒内最多汇总一次，统计的是最近检查的单位状态和本段提交次数。

这些结构的证据来自本机构建标识、SDK、SEAF 源码与其 QA 记录。DMC 的原生调用、不同敌种采样与导航实际响应、低帧率的关闭采样、双模组同发指令和联机表现均**待实机验证**。

## v0.2.1 距离回收、锁定与原版小队航点

基线为 HellForge `0.5.0-beta`（`2436b97`）、SDK `20`、Steam 构建 `25480438`。旧版 ZIP SHA-256 为 `2edc5cac01573fe357947cc489f5074d0bcbfe38c7a07bee74ac5f2fcabaa8bc`。指定会话 `9d51c756c0004a3099104938d4bcf1be` 的日志第 7 行记录目标清理拒签，第 23、26、27、32 行的 `blocked` 依次为 `3/2/1/2`，第 44–53 行累计 `sent=39`，最后一只单位的个人导航分类在 `ground` 和 `no_agent` 间切换。`sent` 只计 `void` setter 调用。泰坦未移动及超过 150 米后消失来自该次实机观察。v0.2.0 日志把目标记录、驱动、巡逻关联和提交前复核统一计入 `blocked`，无法把历史数字逐个归到分支。后续会话 `89d7dddd03c54a5dad7323222dcd6437` 的加载日志也重现拒签。该运行映像用于下列解码字节与组件取证。 [指定会话日志](<E:/Hellforge/HellForge/logs/sessions/9d51c756c0004a3099104938d4bcf1be/game/mod-local.democratic-mind-control.log>) · [同构建交叉取证会话](<E:/Hellforge/HellForge/logs/sessions/89d7dddd03c54a5dad7323222dcd6437/game/mod-local.democratic-mind-control.log>)

### AI 导演回收

- `0x572C69` 在主机的预算计数达到门槛时调用 `AiEnemyBudgetDespawnPass`（`0xA2C030`）。原版从 `count >= despawning + 100` 启动筛选，距离阈值 `150` 米，`+110` 时可跨过距离门。HellForge `EnemyLimits` 可调整这些门槛。
- `ComponentWorld+0x75D380` 是 `budget`。`+0x1654` 是回收中计数、`+0x1664` 是条目数、`+0x1688` 是描述符指针数组、`+0x1690` 是独立的评分条目数组指针。评分条目步长 `0x10`，`+0` 是 Avatar 评分键、`+4` 是评分、`+8` 是距离平方、`+0xC` 低字节是回收标记。运行中读到多条评分键相同、描述符 `+8` 实体不同的行，证明评分键不能用于识别待回收单位。
- 原版循环在 `0xA2C0D5` 读取 `game.dll+0x3483C4C` 的空评分键，遇到该键时直接越过该行。该次采样值为 `0`。选定后，`0xA2C220` 从并行描述符数组取实体，再选择通过 `StartAbility` 执行类型自身的回收能力或走 `0xFDC4E0` 删除 RPC。两条路径汇合后，原生函数写入回收标志、增加 `+0x1654`、把评分设为 `-1` 并写空评分键。
- DMC 对 SDK 20 的命名 Pass Hook 校验同构建指令区间，保留 `EnemyLimits` 的已知可调阈值字节。每轮仅对通过描述符、实体代际、存活和三份友军值核对的条目临时把评分键 CAS 成空值，再执行原版 Pass 一次。返回后复核两张表、行身份和旧值，逐行 CAS 回读恢复。普通行继续使用原版评分、阈值、能力和删除路径。`despawn_saved` 统计成功临时屏蔽并恢复的行次数，无法据此断言该行本来会赢得本轮筛选。

[SDK 20 回收函数](<E:/Hellforge/HellForge/app/sdk/docs/sdk-reference.md:6290>) · [HellForge 806685d8 原版阈值取证](https://github.com/SkyeShade/HellForge/blob/806685d8/native/mod-loader/enemy_limits.c)

### 公共锁定

SDK 的 `hf_fn_BehaviourSetTarget` 核验 `0x4AF4E0` 的函数入口。DMC v0.2.0 额外核验其 `NULL` 分支和尾跳 `0x4AF390`。旧表在 `0x4AF397` 误录为 `7C`。SEAF Commander `runtime_ai_candidate_pins.lua` 与运行映像均为 `74`，对应把 `RSI` 保存到栈上的指令。`0x4AF501` 至 `0x4AF6D1` 的分支和尾跳字节与旧表一致。本版修正该字节，并在有权限的游戏线程按 500 ms 间隔重试 SDK 和附加守卫，最多 120 次，避免因解码晚于加载事件而永久失去入口。

主动 FOLLOW 普通每帧调度之外增加一次 3 秒的释放机会。只在行为记录仍拥有同一已分配目标、目标/上次目标一致且原生会写的字可写时调用 `BehaviourSetTarget(ctx, NULL)`，回读目标、上次目标和分配位。确认陈旧或观测距离超过 40 米的原版敌方目标可释放。40 米内有效敌对目标继续由原版 AI 处理。无法证实身份、阵营或远距条件时等待。40 米和 3 秒是本版调度参数。

[SDK 20 目标入口](<E:/Hellforge/HellForge/app/sdk/hellforge_functions.h:475>) · [本机 SEAF Commander 参考包](../AlliedFactionStratagems/ref/SEAF-Commander-v1.3.3.zip)

### 路线 A

实际泰坦 `0x9E2E17F2CCCCAFDD` 的一条 Navigation 行 `+0x08` 有代理 `0x80000849`、`+0x91=1`，采样时 `+0x16=0`。工厂配置 `+0x94` 是 `7.0 / 2.52 / 0x9BDAB0E9`，静态资源的半径覆盖是 `2.7`。两者出现在不同层。游戏 `0x5B2012–0x5B2030` 通过引擎表 `+0x68` 把代理快照写到记录 `+0x0C`。`helldivers2.exe+0x7E04D2–0x7E04DB` 用引擎代理 `+0x1E0` 是否为零生成 `+0x16`，路径操作会清零并在清理后恢复。`0x5B3534` 在门关闭时跳过即时提交。这能解释有代理时仍出现旧 `no_agent`，以及 `0x5B36C0` 调用次数与实际位移脱节。具体每次闪烁仍需用新版 `nav_busy` 对照。

泰坦行为 `133` 的更新分派 `0x47476C` 在状态 3 调用 `0x221B80`，后者的感知评分分支在 `0x223001` 调 `BehaviourSetTarget`。猎虫 `110`、拾荒虫 `118`、武士 `136` 的同表分支直接走公共返回 `0x479592`。对照 `BehaviourStage` 分派、SDK 与 HD2Runtime 的通用目标刷新，尚未找到这些单位共享的单体调查状态与调用 ABI。SDK `BehaviourMoveTo` 文档描述的是飞行 mover。导航工厂 `0x5B30B0` 适用已证实的 absent + idle 布局，活着且代理有效、提交门暂闭的泰坦不满足它的激活条件。

原版小队 `0x8034F0` 在 `0x8035A1–0x8035B2` 写入小队行 `+4/+8/+0xC` 的坐标和 `+0x10` 的另一个字段。调用点 `0x80470A` 进入 `0x8035D0`，以 `RCX=AiSquadManager*`、`EDX=组索引` 解出 `0x2510` 步长行，遍历 `+0x20` 的 24 字节成员和 `+0x320` 计数，跳过 `+0x30` 标志含 `0x1C` 的成员。原版根据距小队目标的距离和成员状态，在 `0x803734` 提交个人导航目标，也在 `0x803870` 进入 `0x7DE2E0` 更新 Character 输入 `+6`。原版自己处理进入和离开回队态。

因此 DMC 在原版函数调用期间临时替换已核验小队的航点三字，保留原版成员位、行为状态、导航引擎门和 `+0x10`。原版通常每次接收一份短期请求，回调返回时 compare-exchange 恢复旧坐标。整队仅接受身份、阵营、存活、Character 绑定、交战状态均已验证且待生成数为零的全策反组。多成员 FOLLOW 共用一个航点，单人成组可用原版方式驻守。混合组和真正单体沿用经守卫的个人导航路径。当前确认的是原生数据消费者和原版驱动条件。泰坦与普通步兵是否在实际任务中命中该路径并位移仍待实机验证。

`stage=dmc.order` 每 3 秒汇总 `drive_patrol`（原版小队更新使用替换航点）、`drive_personal`（个人导航调用）、`nav_busy`（代理存在且原生门关闭）、`despawn_saved` 和 `reset`。`block_target`、`block_character`、`block_driver`、`block_patrol`、`block_recheck` 分别对应交战记录、Character 绑定、驱动门、巡逻解绑和最后一次复核。守卫状态随同输出。飞行单位及未获证据的单体路径继续由原版处理。

[SDK 20 小队和生成队列](<E:/Hellforge/HellForge/app/sdk/hellforge_globals.h:1364>) · [SkyeShade 的 HD2Runtime 通用行为与感知取证](https://github.com/SkyeShade/HD2Runtime/blob/master/scripts/research_custom_payloads.py#L329-L355)

### 最终验包

| 项目 | 结果 |
| --- | --- |
| ZIP | `build/DemocraticMindControl-0.2.1-HellForge.zip` |
| ZIP SHA-256 | `dc224181acbd235f9ef1408263eff43b336cae21a0db5c945e33a49cd614b932` |
| DLL SHA-256 | `c82c6c411f984a7dad920fdc02f711dcd8312f692f321c738a13370fa1611e73` |
| HellForge `mod-hash` | `1dd3d2f4f894fa54e1ff99bd616df6a2d490fb43a080812491c3302ba67f8904` |

Windows PowerShell 5.1 下完成构建和独立 `-VerifyOnly`。Zig C11 `-Wall -Wextra -Werror`、打包前与成品解包后的 C 和游戏 LuaJIT 回归、`7z t`、PE32+ 三个导出、CLI 同 ID 单份升级和 Bingus `mods-stage` 均通过。旧包与新包的 Lua 和三个补丁条目逐字节相同。变更已离线复核，v0.2.1 安装后实机效果待验证。

## v0.2.2 个人导航与 Character 回队输入

指定会话 `bc534055f3154ad3b882923f6783f4ad` 加载 v0.2.1，基线为 HellForge `2436b97`、SDK 20、游戏构建 `25480438`。144 行日志记录了 `target_reset_verified`、`nav_guard=verified`、`waypoint_guard=verified`。`AiEnemyBudgetDespawnPass` 的命名 Hook 已安装，所见 `despawn_guard` 仍为 `pending` 且 `despawn_saved=0`。全局 `drive_patrol=0`。L57–L78 累计 `drive_personal=159`，L78 起出现 `no_agent=4`，单位原地不动来自该场实机观察。个人导航计数是 `void` 调用次数，无法证明引擎成功创建路径或单位位移。 [指定会话日志](<E:/Hellforge/HellForge/logs/sessions/bc534055f3154ad3b882923f6783f4ad/game/mod-local.democratic-mind-control.log>)

### 原版调用链

- 使用 v0.2.1 取证留存的会话 `89d7dddd03c54a5dad7323222dcd6437` 解码段 `0x7de2e0.bin`、`0x803590.bin`、`0x803739.bin`、`0x7d9fa0.bin` 复核。该会话转储的模块表记录 `game.dll` 映像大小 `0x4744000`、时间戳 `0x6AB3B43F`。磁盘 PE 里的代码与解码段不同。
- `0x7DE2E0–0x7DE3CE` 共 `0xEF` 字节，SHA-256 为 `b99b7b51ab9c89f9e058df7d4bdc5695dfb6d5bbaa0d394157ac63ea782e95d2`。Windows x64 可按 `void (*)(void *, uint32_t, uint8_t)` 调用。入口忽略传入的 `RCX`，`EDX` 为完整实体 ID，`R8B` 原样写入 Character 输入。函数以 `game.dll+0x3326D18` 取管理器，查 `+0x30` 实体映射，核对描述符 `+0x14` 的 bit 0。在 `0x7DE38F` 只写 `inputs[index * 0x14 + 6]`，输入池位于管理器 `+0x60`。`0x7DE3AF` 调用 `0xFD97E0`，传描述符 `+0x10` 的网络编号、字段 `0xA0CA5130` 和该字节的实时地址。SDK 确认入队值在 flush 时读取，`0x7FFF` 不入队。参数 `0` 会清 `+6`。此入口没有速度、朝向、驱动模式或导航路径写入。 [SDK 20 QueueFieldWrite](<E:/Hellforge/HellForge/app/sdk/hellforge_functions.h:3053>)
- `0x8035D0` 在成员回队 bit 0 已置位的分支提交 `0x5B36C0`（`0x803734`）。原版以水平距离和两个资源阈值控制进入和离开回队。跨过阈值后，在 `0x8037F0` / `0x80374C` 设或清成员 bit 0，经 `0x804D60` 更新绑定，再由 `0x803870` 调 `0x7DE2E0` 写 `1` 或 `0`。`0x804D60` 根据小队行 `+0x18` 或成员 `flags & 5` 选择 SELF，必要时经 `0x7DDE30` 切换导航绑定及代理激活，并维护小队碰撞忽略项。绑定已是 SELF 且位掩码要求 SELF 时，它走 `0x804E89` 的返回分支。DMC 的混合小队路径以已验证的活动个人代理为前提，用原有的成员掩码 21 与 SELF 绑定事务。现有事务保留碰撞忽略项。 [SEAF Commander 同构建字节表](../AlliedFactionStratagems/ref/SEAF-Commander-v1.3.3.zip)
- `0x7DA099` 对 Character 输入的 `+4` 做非零门检查。`+8` 是独立模式。模式 2 和 3 分别在 `0x7DB047–0x7DB087`、`0x7DAECA–0x7DAF15` 读取绑定 Navigation 目标，模式 4 可消费绑定的引擎代理。回队调用段没有直接设置 `+4`、`+8` 或 `BehaviourManager` 状态。已确认 `+6` 是原版回队切换时发布的输入字节，正式字段名、最终动画消费者及单靠此输入触发迈腿的充分性仍待核验。

### 守卫与停止

DMC 保留原版 `0x5B36C0` 路径，额外核验 `0x7DE2E0` 从入口到 `ret` 的全部 239 字节及其队列依赖入口。两者位于同一匹配 PE 的可执行映像页。调用 Character 入口前，要求同一存活策反实体、代际、控制权限、Character 所有者、SELF 绑定、输入池地址及私有可写页，并核对网络编号。开启时还复核驱动门和模式跨导航调用一致。签名不符只拒绝新增输入入口。个人目标距槽位或锚点大于 3 米时，先提交目标，复核同一 Navigation 行 `+0x60–+0x68` 的坐标和交战状态，再在输入为 `0` 时原生写 `1` 并回读。`drive_loco` 统计该开启边沿的成功回读，`drive_personal` 仍统计所有个人目标调用。距离回到 3 米内、切到空闲、失去发令者位置或进入交战时，只对仍由 DMC 持有的同一输入行调用原生 `0`。代理有效且提交门暂闭时保留已有请求。写 `0` 释放该输入，剩余路径如何结束由游戏接管，步态和停稳待实机验证。

### `block_target` 与代理状态

L112–L123 跨 `33.007 s` 的 12 个采样均有 `engaged=0 block_target=1`，L112 前一统计窗有一次 `drive_personal`，随后为 `0`。旧代码把确定无行为记录、映射或记录读失败、归属不符、分配位异常及无法验证目标身份或阵营统一为 `NAV_UNKNOWN`。状态汇总没有实体或失败子分支，且 `GROUND_BLOCK_TARGET` 会覆盖导航分类。离线用例复现了稳定空桶被持续误判为 `block_target`。v0.2.2 将稳定映射的确定空桶视为无行为记录。行为行存在时先读分配位，未分配时按空闲处理，旧目标读值仅用于释放已分配目标。不可读、探测预算耗尽、映射不稳定或身份不符仍让权。日志无法判断现场 33 秒具体触发哪一子分支。 [L112 附近的原始日志](<E:/Hellforge/HellForge/logs/sessions/bc534055f3154ad3b882923f6783f4ad/game/mod-local.democratic-mind-control.log:112>)

SEAF Commander 的 `0x5B30B0` 激活入口会进入 `0x5B31B0` 的代理生命周期与工厂调用。参考要求句柄 `0xFFFFFFFF`、active `0`、type `0`、有效同步镜像及白名单工厂配置。其发布包的 `verify_guards` 为空实现。已取证泰坦是有效活动代理、门关闭，且其工厂配置不在参考白名单内。`no_agent` 汇总无法证明 `absent + idle`。本版沿用可用代理并等待引擎状态，代理活性延长和休眠后的恢复均待实机验证。 [SEAF Commander 激活参考](../AlliedFactionStratagems/ref/SEAF-Commander-v1.3.3.zip)

### 最终验包

| 项目 | 结果 |
| --- | --- |
| ZIP | `build/DemocraticMindControl-0.2.2-HellForge.zip` |
| ZIP SHA-256 | `8947620809433ed8dbac21f0f2ddd173eb053fd1f7668c249c8c37ca30eec5ab` |
| DLL SHA-256 | `db613c57adc52f22474b1e3155188208818db43c621757d26e910c1df77fe98e` |
| HellForge `mod-hash` | `a964e6a5478de25b6c6a7e2a783df1044c316813458432cb1e6129d8b589092b` |

构建与独立 `-VerifyOnly` 均通过。Zig C11 使用 `-Wall -Wextra -Werror`。打包前与从最终 ZIP 解包后的 C、游戏 LuaJIT 回归均通过，包含 Character 入口逐字节拒签、导航与输入配对、到位与交战释放、混合小队和行为记录读态。`7z t`、PE32+ 三项导出、`mod-hash`、v0.2.1 到 v0.2.2 隔离单份升级及 Bingus `mods-stage` 均通过。清单仅版本变化，Lua 和三个补丁条目与 v0.2.1 逐字节一致。
