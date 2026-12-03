<!-- Player guide for Plasma Burster FPS Optimization. -->
# Plasma Burster FPS Optimization · 贯穿爆破帧数优化

[![最新版本](https://img.shields.io/github/v/release/LostPatrol/PlasmaBursterFPSOptimization?label=release&color=58a6ff&logo=github)](https://github.com/LostPatrol/PlasmaBursterFPSOptimization/releases/latest)
[![GitHub 星标](https://img.shields.io/github/stars/LostPatrol/PlasmaBursterFPSOptimization?style=flat&label=GitHub%20stars&color=2ea043)](https://github.com/LostPatrol/PlasmaBursterFPSOptimization/stargazers)
[![mod.io 订阅入口](https://img.shields.io/badge/mod.io-subscribe-00b0b9)](https://mod.io/g/drg/m/plasma-burster-fps-optimization)

![贯穿爆破帧数优化封面，原版与性能档对照](docs/images/cover.png)

《深岩银河》飓风「贯穿爆破」的客户端画面优化，缓解多枚火箭在近距离反复贯穿目标时的掉帧。默认「性能」档关闭命中粒子灯光和火箭弹飞行灯光，保留粒子效果、弹道和音效。档位只调整本地视觉效果，伤害和制导沿用原版。

封面帧率来自一次 4K 压测。19 枚火箭在近距离对同一目标每秒合计贯穿约 38 次，120 FPS 上限下，关闭两种灯光后平均帧率从 25.23 提升至 91.55 FPS。实际收益取决于硬件、画质和战斗场景。

## 安装与切换

1. 从 [GitHub Releases](https://github.com/LostPatrol/PlasmaBursterFPSOptimization/releases/latest) 下载安装 ZIP，直接在 [MintCat](https://www.mintcat.work/docs/) 中添加为本地模组并应用。
2. 如需切换档位，启用 [Mod Hub](https://mod.io/g/drg/m/mod-hub)，在空间站按默认的 **H**，打开 **Plasma Burster FPS Optimization → Presets**。v1.0.0 的菜单项名称为 **Plasma Burster Performance**。
3. 拖动滑杆选择档位。松开后自动保存，应用于新发射的贯穿弹。设置页随游戏语言在简体中文与英文之间切换。

![游戏内 Mod Hub 档位滑杆和六档说明](docs/images/mod-hub-settings.jpg)

| 档位 | 画面 |
| --- | --- |
| 0 原版 | 使用原版效果。 |
| 1 均衡 | 关闭命中粒子灯。 |
| 2 性能 | 关闭命中粒子灯和 3 米飞行灯。 |
| 3 性能+ | 双灯关闭，减少闪电并缩短长火花。 |
| 4 极致帧率 | 双灯关闭，闪电和一组火花减半，最长火花寿命减半。关闭飞行粒子和尾灯，用小亮点显示命中。 |
| 5 我是核显 | 弹体和附属网格换成一个 28 三角形、单材质的浅蓝色圆柱。关闭命中粒子、飞行粒子和灯光，保留飞行与命中音效。 |

覆盖 `PRJ_MicroMissile_PlasmaBurster` 的其他模组可能冲突。

## English

Client-side FPS optimization for the Hurricane's **Plasma Burster Missiles** overclock. The default **Performance** preset disables the impact particle lights and rocket flight lights while keeping the particles, trails, and sounds. Damage and guidance use the game's original behavior.

Download the ZIP from [GitHub Releases](https://github.com/LostPatrol/PlasmaBursterFPSOptimization/releases/latest) and add it as a local mod in MintCat. With [Mod Hub](https://mod.io/g/drg/m/mod-hub) enabled, press **H** on the Space Rig and open **Plasma Burster FPS Optimization → Presets**. In v1.0.0, the menu entry is **Plasma Burster Performance**. Choose from six settings, from Original to iGPU. The preset saves on release and applies to newly fired missiles. Other mods that replace the same projectile blueprint may conflict.

![In-game Mod Hub settings with the six English presets](docs/images/mod-hub-settings-en.jpg)

## Build from source · 从源码构建

See [Building the mod](docs/build.md) for prerequisites, build commands, and the source layout.
