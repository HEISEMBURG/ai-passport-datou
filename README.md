# 口袋粒子实验室 · Dr. Datou

AI Passport · ESP32-C3 · V4.4 社区版

慢冷和骤冷，能排出一样的结构吗？

在 AI Passport 上做一次掌心实验。按上键加热，看粒子散开。短按下键，让它们慢慢聚拢。再加热一次，长按下键瞬间降至最低温。对照两次的排列和屏幕下方的势能曲线，哪一次的最低势能更低？

试试把一颗粒子换成杂质，或短按中键切到零重力。可选 7 种体系、7 / 13 / 19 / 24 个粒子，全程离线运行。

升降温时再按同一键恒温。长按上键重置，让粒子向外炸开。中键短按切换重力，长按打开菜单。菜单里上下选择，中键确认，长按返回。采用简化的二维 Lennard-Jones 模型，数值为模拟单位，仅供科普体验。

![加热](docs/heat.png) ![零重力](docs/zero.png) ![菜单](docs/menu.png) ![待机设置](docs/second.png)

## 一分钟实验

选 Pure 和 19 个粒子，短按中键切到 0 g。两次都先加热至 T* = 1.25，再分别慢冷和骤冷到 0.02。观察各次曲线的低点和最终排列。若比较 Umin，先在 FLASH DATA 中清除当前组合的旧记录，并在每次实验后记下读数。初始示例记录仅供演示。初态有随机性，可多试几次。

## 使用说明

右侧从上到下为上、OK、下。长按阈值约 0.65 秒。长按下键可瞬间降至 0.02 并恒温。长按 OK → 短按上键 → 短按 OK 进入待机。深睡计时只在待机时启动，默认 10 秒，可关闭或调整为 5 秒至 5 分钟。断电会清空本次会话。更多设置见 [按键说明](GUIDE.md)。

## 从源码构建

安装 PlatformIO Core，进入含 platformio.ini 的目录运行以下命令。合并步骤使用 esptool 5。

```sh
pio run -e c3
python -m pip install "esptool>=5,<6"
python -m esptool --chip esp32c3 merge-bin -o full.bin 0x0 .pio/build/c3/bootloader.bin 0x8000 .pio/build/c3/partitions.bin 0x10000 .pio/build/c3/firmware.bin
```

适用于 8 MB 的 FoloToy AI Passport ESP32-C3。完整镜像由官方 factory 分区布局、引导程序和应用组成，起点为 0x0。优先使用官方社区安装器。安装会替换原固件和分区表，可能清除原设置，先备份所需数据。请勿将单独的 firmware.bin 当成完整镜像。社区构建使用开源位图字形，移除了串口注入按键等开发测试命令。

## 代码导航

- src/model.h 实现二维截断 LJ 相互作用、限幅、速度缩放和势能采样。圆形边界与重力是额外约束。Ionic 等名称表示示意性配对参数，不包含真实电荷求解。
- src/controls.inc 和 src/ButtonState.h 处理按键与菜单。src/ui.h 和 src/display.h 绘制粒子与曲线。
- src/sleep.h 管理深睡和会话恢复。

本项目为独立社区作品。应用代码按 MIT 开源。第三方驱动及字形许可见 [第三方说明](THIRD_PARTY_NOTICES.md) 和 LICENSES 目录。
