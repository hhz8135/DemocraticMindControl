# 民主心灵控制器 0.3.0

适配 HD2 构建 **25480438**、HellForge **0.5.0-beta / SDK 20**、Bingus Shared Loader **v20+**。

在单人或房主任务中装备并引爆原版 **G-23 眩晕手雷**。爆心触发一发光能紫色脉冲，并按距离从近到远策反爆心 **10.0 米**内所有合格的存活原版敌方 AI。当前任务最多追踪 **48** 个存活单位。可唯一配对的 Scout Strider 与骑手一起转换，合计占两个名额。靠近半径边缘时，配对对象也随同转换。

本版移除了自定义战备与 Q 键跟随、驻守指令。策反单位继续使用原版 AI。DLL 在游戏线程核验实体代际、阵营和存活状态，对三份阵营值执行 CAS、回读和失败回滚，并在原版感知更新后双向清除友军感知与已确认的友军锁定。

- `StartAbility` 拦截已策反单位的 15 项呼援及已核验的个人召唤能力，原版敌军沿用原调用。
- 策反光能探机时，`HF_ON_DAMAGE_PRE` 取消可归属到探机或其挂载、命中超地友军的正伤害。
- 在原版 AI 预算回收期间，命名 Hook 临时屏蔽已核验的存活策反单位。原版清理其余敌人，Hook 返回前回读并恢复评分键。
- Lua 在镜头 50 米范围内维护紫光循环和蓝青倒三角。视效由执行策反的一端绘制，光能共享包延迟驻留并在退图后释放。

## 构建与复核

在项目根运行 `.\build.ps1`。构建器使用 Zig C11 和游戏自带 LuaJIT，并从最终 ZIP 解包复跑两套回归。保留 `build/` 内的 v0.2.2 原包供逐字节视效比对，以及隔离安装中的同 ID 单份升级和 Bingus `mods-stage` 验证。运行 `.\build.ps1 -VerifyOnly` 可重新验证成品。

| 路径 | 内容 |
| --- | --- |
| `hellforge-mod.json` | HellForge 清单、身份和构建门槛 |
| `src/democratic_mind_control.c` | G-23 事件、扫描和阵营事务、感知和能力防线、探机友伤、包引用与 Lua 桥接 |
| `src/despawn.h` | AI 预算回收保护 |
| `src/vanilla_ai.h` | 构建 25480438 的合格原版敌方 AI 资源表 |
| `src/democratic_mind_control.lua` | Bingus 入口、特效生命周期、三角与高度 |
| `tests/regression.c`、`tests/despawn_regression.h` | 原生回归与成品 DLL 装载验证 |
| `tests/visuals.lua`、`tests/lua_runner.c` | 视觉测试桩与游戏 LuaJIT 运行器 |
| `build.ps1`、`tools/package_mod.py` | 构建、打包、PE 和 HellForge 隔离验包 |
| `RECON.md` | 能力 ID、阵营、感知、探机与粒子取证 |
| `build/DemocraticMindControl-0.3.0-HellForge.zip` | 安装包 |

**待实机验证**包括 G-23 实际事件与爆心视效、三族单位和 Scout Strider 骑手的转换、与 SEAF 的实际交战关系、召唤与探机攻击、预算压力下的 150 米回收、退图资源释放和联机双端表现。
