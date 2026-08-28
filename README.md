# 智能安保系统 (Smart Security System)

基于 **瑞芯微 RK3568** 嵌入式平台的智能安保系统，集成实时视频监控、YOLOv8 物体检测、人体红外检测、快照存储与离线识别等功能，使用 LVGL 构建 1024×600 触控交互界面。

## 功能特性

- **实时视频监控** — 通过 V4L2 采集 USB 摄像头画面（640×480 RGB565），30FPS 实时显示
- **YOLOv8 物体检测** — 基于 RKNN NPU 硬件加速，支持 80 类 COCO 物体实时识别，检测框叠加显示
- **人体红外检测** — HC-SR501 PIR 传感器，GPIO 轮询检测人体移动，触发时按钮变红报警
- **快照存储** — 一键抓拍保存为 BMP 图片，自动按时间命名存储到 album 目录
- **相册管理** — 滚动列表浏览历史快照，点击查看大图
- **离线二次识别** — 对相册中任意照片重新运行 YOLOv8 推理，绘制检测框
- **LVGL 触控 UI** — 1024×600 分辨率，深色主题，卡片式布局，状态实时刷新

## 硬件平台

| 组件       | 型号 / 规格                                          |
| ---------- | ---------------------------------------------------- |
| 主控       | 瑞芯微 RK3568 (Cortex-A55 ×4, Mali-G52, NPU 0.8TOPS) |
| 摄像头     | USB UVC 摄像头 (V4L2, /dev/video9, 640×480)          |
| 人体传感器 | HC-SR501 PIR 红外模块 (GPIO36 / GPIO1_A4)            |
| 显示屏     | 1024×600 LCD 触控屏                                  |
| 存储       | eMMC / SD卡                                          |

## 软件依赖

- **操作系统** — Buildroot / Debian (aarch64 Linux)
- **GUI 框架** — LVGL v8.x
- **AI 推理** — RKNN Runtime (librknnrt.so, 支持 RKNN model v6)
- **摄像头** — V4L2 (Video4Linux2)
- **构建系统** — CMake + aarch64-linux-gnu-gcc (Linaro 7.5.0)
- **模型** — YOLOv8n (RKNN 量化模型, 640×640 输入)

## 项目结构

```
.
├── CMakeLists.txt          # CMake 构建配置
├── main.c                  # 程序入口 (智能家居主框架)
├── lv_conf.h               # LVGL 配置
├── lib/
│   └── librknnrt.so        # RKNN 运行时库 (RK3568)
├── model/
│   ├── yolov8.rknn         # YOLOv8 RKNN 量化模型
│   └── coco_80_labels_list.txt  # COCO 80 类标签
├── lvgl/                   # LVGL 图形库源码
└── modules/
    ├── integration.c       # 模块整合层 (安保系统入口/资源管理)
    └── security/
        ├── camera/         # V4L2 摄像头采集 + LVGL 显示适配
        ├── detect/         # YOLOv8 RKNN 推理 + 后处理 + 检测框绘制
        ├── image/          # BMP 图片读写 (RGB565)
        ├── sensor/         # PIR 人体红外传感器驱动 (GPIO sysfs)
        ├── thread/         # 摄像头采集线程 + 检测后台线程
        ├── font/           # 中文字体 (smart_home_font_18/22)
        └── ui/             # LVGL 界面 (主界面/摄像头/相册/控件)
```

## 交叉编译

### 工具链

```bash
# Linaro 7.5.0 aarch64 交叉编译器
export CC=/usr/local/gcc-linaro-7.5.0-2019.12-x86_64_aarch64-linux-gnu/bin/aarch64-linux-gnu-gcc
export CXX=/usr/local/gcc-linaro-7.5.0-2019.12-x86_64_aarch64-linux-gnu/bin/aarch64-linux-gnu-g++
```

### 编译步骤

```bash
mkdir build && cd build
cmake ..
make -j4
# 可执行文件输出到 bin/main
```

## 部署到开发板

```bash
# 1. 复制可执行文件
scp bin/main root@<board-ip>:~/anbao/

# 2. 复制 RKNN 运行时库 (覆盖系统旧版本)
scp lib/librknnrt.so root@<board-ip>:/usr/lib/

# 3. 复制模型和标签
scp model/yolov8.rknn root@<board-ip>:~/anbao/model/
scp model/coco_80_labels_list.txt root@<board-ip>:~/anbao/model/

# 4. 在开发板上运行
cd ~/anbao
./main
```

> **注意**：确保开发板 `/usr/lib/librknnrt.so` 版本支持 RKNN model v6，否则会报 `Invalid RKNN model version 6`。

## 使用说明

1. 启动程序后进入智能家居主页，点击「安保」按钮进入智能安保系统
2. **智能识别** — 点击按钮开启/关闭 YOLOv8 实时物体检测，开启后画面上叠加检测框
3. **安全报警** — 点击按钮开启/关闭 PIR 人体红外检测，检测到有人时按钮变红
4. **保存** — 点击抓拍当前画面（含检测框），保存到 album 目录
5. **相册** — 右侧滚动列表查看历史快照，点击查看大图，大图界面点击「智能识别」对照片进行离线推理

## 技术要点

### RKNN NPU 加速推理

- YOLOv8 模型通过 RKNN Toolkit2 量化为 INT8，部署到 RK3568 NPU
- 检测线程独立运行，通过互斥锁 + 双缓冲与采集线程同步，避免阻塞 UI
- 推理结果（检测框坐标、类别、置信度）直接绘制到 RGB565 帧缓冲

### V4L2 零拷贝显示

- 摄像头通过 V4L2 mmap 方式采集，帧缓冲直接映射到 LVGL image descriptor
- 采集线程与 LVGL 刷新定时器解耦，FPS 限制 30 避免 CPU 占用过高

### PIR GPIO 轮询

- 通过 sysfs (`/sys/class/gpio/gpio36/value`) 读取 HC-SR501 输出
- 独立线程 100ms 轮询，状态变化时通过 LVGL 异步机制更新 UI

### 中文字体

- 使用 LVGL 内置字体转换工具生成包含常用汉字的点阵字体 (18px / 22px)
- 界面文案严格限制在字体包含的字集内，避免缺字显示为方块

## 许可证

MIT License
