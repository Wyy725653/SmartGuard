# 灵犀智家智能语音终端系统

## 功能

- 2.6 秒动态开机页与启动进度
- PIN 解锁、语音解锁，以及在系统设置中验证旧密码后修改密码
- 灯光、窗帘、报警三类设备；窗帘暂用界面动画模拟
- 800×480 全屏家庭相册，支持触控、左右滑动和语音切换
- 红黑唱片风格音乐播放器，支持播放/暂停、停止、上一首、下一首和后台播放
- 音乐页内置语音按钮，支持播放、暂停、停止、上一首和下一首语音控制
- 四首本地 WAV 歌曲，包含用户提供的周杰伦《稻香》，曲目结束后自动连播
- 相册顶部保留独立语音按钮，可直接发起录音并显示聆听、识别状态
- 回家、离家、早安、晚安场景
- 模拟温度、湿度与能耗；支持可开关、可调阈值的高温自动报警
- 触屏发起 4 秒录音，界面显示连接、录音、识别状态
- 主界面显示最近一次语音识别文字，并通过后台 TTS 播报执行反馈
- 自定义精简 18px / 22px 中文字体，不依赖外部图片资源
- 灯光控制写入 `/sys/kernel/gec_ctrl/led_all`
- 报警控制写入 `/sys/kernel/gec_ctrl/beep`
- 设备驱动与语音识别分别运行在后台线程，界面线程只负责 LVGL
- 16 ms 刷新周期、双软件绘制单元和 Release 优化，面向 GEC6818 多核处理器

设备驱动已复制到 `my_code/device.c` 和 `my_code/device.h`。点击后界面会立即显示目标状态和“设备执行中”，后台线程写入设备节点；写入失败时会自动恢复原状态，界面和终端都会给出错误信息。后台线程不会直接调用 LVGL，避免设备 I/O 阻塞或破坏界面线程安全。

## 语音 ID

| ID | 动作 |
|---:|---|
| 1 / 2 | 打开 / 关闭灯光 |
| 3 / 4 | 打开 / 关闭窗帘 |
| 5 / 6 | 开启 / 关闭报警 |
| 7 | 回家模式 |
| 8 | 离家模式 |
| 9 | 早安模式 |
| 10 | 晚安模式 |
| 11 / 12 | 锁定 / 解锁屏幕 |
| 13 / 14 | 打开 / 关闭全部设备 |
| 15 | 打开相册 |
| 16 / 17 | 上一张 / 下一张 |
| 18 | 关闭相册 / 从媒体页返回主页 |
| 19 | 打开音乐播放器 |
| 20 | 播放 / 继续音乐 |
| 21 / 22 | 下一首 / 上一首 |
| 23 | 停止音乐 |
| 24 | 暂停音乐 |

语音服务器当前只返回命令 ID，因此界面显示的是与命令 ID 对应的规范化识别文字，例如 ID 1 显示“打开灯光”。如果后续让服务器同时返回原始识别文本，可以直接将其接入同一显示区域。

完整同义词定义位于 `../Linux_aitalk_exp1227_5f62c65a/bin/call.bnf`。

## 系统设置与配置保存

主页右上角齿轮按钮可以打开系统设置页：

- 修改密码采用“验证当前密码 → 输入新密码 → 再次确认”的流程。
- 初次运行且没有配置文件时，默认密码为 `2026`。
- 高温自动报警默认开启，默认阈值为 `28.0 C`，可按 `0.5 C` 调整。
- 模拟温度在 `23.5 C` 到 `30.2 C` 之间周期变化；达到阈值会自动开启报警，低于阈值 `1.5 C` 后自动解除由规则开启的报警。
- TTS 语音反馈可以在设置页随时开启或关闭。

密码、自动化开关、温度阈值和 TTS 开关默认保存在程序工作目录下的 `.lingxi_config`。可以通过环境变量指定其他位置：

```sh
LINGXI_CONFIG_PATH=/mnt/udisk/lingxi_config.ini ./main
```

## TTS 语音反馈

TTS 在独立线程中调用 `espeak-ng`，不会阻塞 LVGL。开发板需要确保 `espeak-ng` 可执行文件及中文语音可用：

```sh
espeak-ng -v zh "灵犀智家语音反馈测试"
```

默认语速为 160，可以通过环境变量覆盖后端、语音和语速：

```sh
TTS_PROGRAM=espeak-ng \
TTS_VOICE=zh \
TTS_SPEED=160 \
./main
```

如果开发板使用兼容 `espeak-ng` 参数的其他程序，可以通过 `TTS_PROGRAM` 指定。TTS 播放期间音乐会自动暂停，播报结束后恢复；关闭 TTS 不影响识别文字显示和设备控制。

## 构建客户端

```sh
cd /mnt/hgfs/share/demo_r
sh build_release.sh
```

脚本会执行一次干净的 Release 构建，确保 `lv_conf.h` 的线程和刷新配置全部生效。生成文件为 `bin/main`。

也可以使用项目 `Makefile`：

```sh
make -j4
```

将 `bin/main` 复制到开发板 `/mnt/udisk/main`。

相册图片也必须一起复制，并保持 `pic` 目录与程序处于同一级：

```sh
cp -r pic /mnt/udisk/
cp -r music /mnt/udisk/
```

## 3.5 mm 耳机与音乐播放

程序通过 ALSA 的 `aplay` 在独立子进程播放 WAV，不会阻塞 LVGL 界面。开发板上先确认播放器和声卡：

```sh
which aplay
aplay -l
aplay music/morning_light.wav
```

默认使用 ALSA 系统默认输出。如果 3.5 mm 耳机不是默认声卡，可以通过环境变量指定 `aplay -D` 的设备名：

```sh
MUSIC_AUDIO_DEVICE=plughw:0,0 ./main
```

实际的卡号和设备号请以 `aplay -l` 为准。也可以用 `MUSIC_PLAYER=/usr/bin/aplay` 指定播放器路径。

## 启动语音服务

修改 BNF 后必须重启服务以重新构建离线语法：

```sh
cd /mnt/hgfs/share/Linux_aitalk_exp1227_5f62c65a/samples/asr_offline_sample
sh run_server.sh
```

## 开发板运行

```sh
cd /mnt/udisk
VOICE_SERVER_IP=172.130.0.244 VOICE_SERVER_PORT=8888 ./main
```

程序会按 LVGL 下一次定时器的时间自适应休眠，最长 8 ms；语音录音、TCP 通信、灯光和蜂鸣器写入均不会阻塞界面循环。

如果暂时没有加载 LED 或蜂鸣器驱动，可启用演示模式。该模式不写入 `/sys`，但保留所有界面状态、动画与语音控制：

```sh
SMART_HOME_DEMO=1 \
VOICE_SERVER_IP=172.130.0.244 \
VOICE_SERVER_PORT=8888 ./main
```

接入实机时去掉 `SMART_HOME_DEMO=1`，灯光和报警就会恢复调用 `device.c` 中的真实设备节点。

触摸设备默认为 `/dev/input/event0`。如果触摸无响应，先用 `cat /proc/bus/input/devices` 确认事件号，然后运行：

```sh
LV_LINUX_EVDEV_DEVICE=/dev/input/event1 \
VOICE_SERVER_IP=172.130.0.244 \
VOICE_SERVER_PORT=8888 ./main
```
