# Stick Arcade

**Stick Arcade** 是面向 M5Stack StickS3 的像素风小游戏合集。所有游戏编译进同一份固件，共用启动器、设置系统，并可通过 ESP-NOW 在两台设备间联机。游玩时不需要 Wi-Fi 路由器或互联网。

[English](README.md) · [项目架构](docs/architecture.zh-CN.md) · [添加游戏](docs/adding-a-game.zh-CN.md)

## 游戏

- **LavaToss**：倾斜设备瞄准，在熔岩竞技场中蓄力投掷武器并使用道具。
- **BigBump**：竖屏双人相扑游戏，控制充气斗士移动、冲撞并收集道具。
- **MoonDuel**：月下木桥上的像素风武士 VS 枪手。倾斜控制移动和朝向，B 跳跃（按住跳得更高），A 攻击。武士只能在地面或平台上挥出月牙斩，刀锋可以将子弹反射。枪手可移动和空中射击。两种模式都使用五分制，再战时交换武器和服饰。[玩法说明](docs/samuraiduel.zh-CN.md)。
- **MidDiff**（需要摇杆）：第一人称“中门对狙”（沙漠老城，T 对 CT）。摇杆前后左右移动，按下摇杆跳跃（消耗体力），转动设备改变视角（向两侧各转 30° 对应视角各转 70°，可小幅上下看），A 瞬发射击，开局按 B 并握稳校准，局内短按 B 切换 2× 瞄准镜，长按重新校准。中墙有不定时升降的闸门，非终局倒下后 1.5 秒随机复活。打到终局分数后保留 2 秒，已投出的手雷可以继续结算。[玩法说明](docs/middiff.zh-CN.md)。
- **FragFest**（需要摇杆）。铆钉工厂横版军备竞赛。摇杆移动、跳跃和下蹲，倾斜瞄准，A 攻击，按下摇杆换弹。每次击倒换下一把武器，倒下后 3 秒随机复活并保留进度，最后用小刀取胜。[玩法说明](docs/fragfest.zh-CN.md)

- **TurboRush** 竖握设备，可在铜厂（3 圈）和落潮灯塔（2 圈）间选择。进入单人或匹配成功后，按 B 切换，任一方先按 A 即锁定自己的赛道。先展示全图，再拉近到发车位，随后倒数 3、2、1。比赛中镜头随行进方向缓动。按住 A 加速、松开减速，左右倾斜打方向。低速转弯半径小，高速转弯半径大。B 随时可以按住漂移，也可以从发车前一直按住。松开 B 后车尾会再滑一小段，回正方向可收住；按住 B 时轻微反打可以微调滑移角，大幅反打会把车尾甩到另一侧。漂移越深，轮胎滑动损失的速度越多。出弯后回正并给油可以重新提速。速度越快镜头拉得越远。撞墙会减速并把车头带向墙面方向。右下角仪表量程为 0–200 km/h，正常直线极速约 150 km/h。高速漂移可以集气，每场赛道上还有一个随机放置的汉堡，拾取加一瓶氮气。最多存两瓶，双击 A 喷射 2 秒。车辆可以掉头逆行，也能把轮胎、木箱和对手撞开。单双人都有两辆车。首车冲线 1.5 秒后结算，未完赛的一方标为 DNF。

- **SnowDown**：倾斜控制方向，按住 A 推雪球，滚过新雪让球变大。按住 B 蓄力，松手把雪球推出去。趁冰面缩小，把对手撞下擂台。

所有游戏都支持单人和两台 StickS3 联机。单人对手始终使用空输入，照常参与物理、伤害和计分。五分制游戏达到 5 分并领先的一方获胜，5:5 判平局。启动器中按 B 切换游戏卡片，按 A 进入；需要摇杆的游戏单独成组，用橙色虚线分隔并带摇杆图标，卡片底部有“JOYSTICK REQUIRED”标签和就绪/未检测到状态，没有摇杆时无法进入。等待界面按 B 开始单人游戏，按 A 返回启动器。游戏内快速连续摇晃设备两次打开退出确认，按 A 退出、按 B 取消。单人退出提示会等待按键。当前屏幕文字为英文。

第一张卡片 **RANDOM** 会搜索同样选择了 RANDOM 的玩家。配对后双方进入同一款随机抽中的游戏。搜索时按 B 可抽一款进行单人对战。双人都具备摇杆时才会把 MidDiff 和 FragFest 纳入候选，单人只检查本机。Android 屏幕摇杆也算可用。抽中 MidDiff 后先完成陀螺仪校准，再开始游戏。再战沿用已抽中的游戏。

## 硬件

- M5Stack StickS3 和可传输数据的 USB-C 线。
- 双机可以使用两台协议兼容的 StickS3，也可以开启 PHONE LINK，用 Android 手机作为第二名玩家。APK、热点连接、签名和真机验收见[手机调试说明](android/README.md)。
- MidDiff 和 FragFest 需要 [M5Stack Unit Joystick2](https://shop.m5stack.com/products/i2c-joystick-2-unit-stm32g030) 接在 Grove 接口（I2C 地址 `0x63`），横屏握持时摇杆在左手边。仅在选中需要摇杆的游戏或 RANDOM 搜索期间才打开 Grove 的 5 V 输出。
- 当前提供 Windows 开发流程；固件使用 PlatformIO、ESP32 Arduino 平台和 M5Unified 构建。

## 构建和烧录

安装 [PlatformIO Core](https://platformio.org/install/cli) 和 Python。在项目目录的 PowerShell 中执行：

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install platformio
.\.venv\Scripts\pio.exe run -e m5stack-sticks3
```

连接 StickS3 后烧录（将 `COM9` 替换为设备当前串口）：

```powershell
.\.venv\Scripts\pio.exe device list
.\.venv\Scripts\pio.exe run -e m5stack-sticks3 -t upload --upload-port COM9
```

首次构建会下载 ESP32 工具链、Arduino 框架和 M5Unified。若无法连接设备，请用侧边复位键让 StickS3 进入 USB Bootloader 后重试。也可以用 `dev-throwhalla`、`dev-bumperduel`、`dev-samuraiduel`、`dev-middiff`、`dev-hwydrift`、`dev-fragfest` 单独构建某一款游戏。

## 项目结构

`src/core` 包含硬件无关的游戏接口、输入类型、网络编码、设置以及显示和输入支持；`src/net` 负责设备配对并通过 ESP-NOW 传输由主机权威模拟产生的状态；`src/ui` 实现启动器、设置和游戏流程；`src/games` 下每个游戏目录包含规则和画面实现。详细组件职责和数据流见[架构说明](docs/architecture.zh-CN.md)。

## 扩展游戏

实现 `arcade::IGame` 接口，将模拟规则和状态编解码保持为可脱离硬件测试的代码，再添加画面、注册游戏并编写主机端规则和网络测试。[添加游戏指南](docs/adding-a-game.zh-CN.md)包含具体步骤、协议编号、按键约定和验证流程。

## 测试

电脑交互测试可使用 [StickS3 桌面模拟器](simulator/README.zh-CN.md)：运行 `python simulator/run.py`，通过键盘和面板操作完整启动器、设置和所有游戏，支持模拟 IMU、Joystick2、暂停逐帧和本机双设备联机。

主机端测试需要 C++17 编译器（`g++` 或 Windows 上的 Visual Studio C++）：

```powershell
python test_host/run_tests.py
```

使用 `pio run -e m5stack-sticks3` 构建包含所有游戏的固件。`test_host/` 中的串口脚本属于开发工具；部分脚本需要连接两台设备。

## 版本与兼容性

固件当前标记为 1.1。联机设备需要使用兼容的固件、游戏 ID 和游戏协议版本；BigBump、MidDiff 和 TurboRush 的结算状态需要新版游戏协议。游玩这三款时，两端都需更新。

## 许可证

本项目采用 [MIT 许可证](LICENSE)。
