# Stick Arcade

**一份固件，七款像素游戏。两台 StickS3，当面对战。**

![Stick Arcade 游戏启动首页，像素街机屏幕显示 PRESS ANY KEY](assets/screenshots/cover.png)

Stick Arcade 是为 **M5Stack StickS3** 制作的开源体感游戏合集。双人对战时，两位玩家各用一台 StickS3，通过 **ESP‑NOW** 无线直连，无需路由器或互联网。七款游戏都支持在一台设备上单人对战，对手使用空输入。五分制游戏先到 5 分并领先的一方获胜，双方 5:5 判平局。

[看七款游戏](#七款游戏) · [开始玩](#开始玩) · [English](#english)

## 七款游戏

### LavaToss · 熔岩投掷战

在熔岩上方的两座平台隔空交手。倾斜设备瞄准，蓄力投出武器，用场上的道具改变战局。

![LavaToss 游戏截图，两位玩家在熔岩上方的平台交手](assets/screenshots/throwhalla.png)

### BigBump · 竖屏相扑

竖握 StickS3，按 A 并倾斜设备移动，按 B 充气冲撞。抢道具、避开尖刺，把对手撞向带刺的场边得分。

![BigBump 游戏截图，两个充气斗士在竖屏擂台上对峙](assets/screenshots/bigbump.png)

### MoonDuel · 月下刀枪对决

在月下木桥扮演武士或枪手。倾斜移动，B 跳跃，A 攻击。武士能用月牙斩反弹子弹，枪手能在空中开火。单双人都在结算缓冲后判定胜负，再战互换武器。

![MoonDuel 双人画面，武士和枪手站在月下木桥两端](assets/screenshots/moonduel.png)

### TurboRush · 双赛道漂移竞速

竖握设备，倾斜转向、按住 A 加速、按住 B 漂移。高速漂移可以积攒氮气，双击 A 喷射。铜厂跑 3 圈，落潮灯塔跑 2 圈。首车冲线 1.5 秒后结算，未完赛的一方标为 DNF。

![TurboRush 双人画面，两辆赛车在落潮灯塔赛道过弯](assets/screenshots/hwydrift.png)

### SnowDown · 雪球擂台

倾斜控制方向，按住 A 推雪球，滚过新雪让球变大。按住 B 蓄力，松手把雪球推出去。趁冰面逐圈缩小，把对手撞下擂台。

![SnowDown 游戏截图，两位玩家在圆形冰面上推雪球和对峙](assets/screenshots/snowduel.png)

### MidDiff · 第一人称中门对狙 · 需要外接摇杆

在沙漠老城隔着升降闸门对狙。用摇杆移动，转动 StickS3 瞄准，A 开火，B 切换 2× 瞄准镜。达到终局分数后保留 2 秒，让已投出的手雷继续结算。

![MidDiff 双人画面，从第一人称视角看向沙漠老城的中门](assets/screenshots/middiff.png)

### FragFest · 铆钉工厂横版射击 · 需要外接摇杆

倾斜移动，摇杆瞄准，A 自动步枪，B 跳跃。在滚动镜头下穿梭于走道和钢铁掩体，击倒后 3 秒随机复活，先到 5 分并领先者获胜。[玩法说明](docs/fragfest.zh-CN.md)

以上均为游戏在 StickS3 模拟器中运行时的截图。

## 开始玩

- **双人对战**：两台 StickS3 使用兼容固件。双方在启动器按 B 选同一款游戏，按 A 进入等待室，设备会自动配对。想随机打一局，双方都选 **RANDOM**。
- **Android 联机**：一台 StickS3 也能和一部 Android 手机对战。在 StickS3 的设置中开启 **PHONE LINK**，手机加入设备热点后用 Stick Arcade Android 客户端进入同一款游戏。
- **单人对战**。在游戏等待室按 B 进入。
- **摇杆要求**。MidDiff 和 FragFest 需要把 **M5Stack Unit Joystick2** 接到 StickS3 的 Grove 接口，双机对战时两边都要接。

[固件发布](https://github.com/veryniubia/Stick-Arcade/releases) · [Android 联机说明](https://github.com/veryniubia/Stick-Arcade/blob/main/android/README.md) · [项目架构](https://github.com/veryniubia/Stick-Arcade/blob/main/docs/architecture.zh-CN.md) · [添加游戏](https://github.com/veryniubia/Stick-Arcade/blob/main/docs/adding-a-game.zh-CN.md) · [MIT 许可证](https://github.com/veryniubia/Stick-Arcade/blob/main/LICENSE)

## English

**Seven pixel-art games in one firmware. Two StickS3s for head-to-head play.**

Stick Arcade is an open-source collection of motion-controlled games for the **M5Stack StickS3**. Each player holds their own device and connects directly over **ESP‑NOW**. No router or internet connection is needed. Every game supports solo play with neutral input for the second player. In five-point games, a player wins by reaching five with a lead, and 5–5 ends in a draw.

### LavaToss · Lava arena duel

Fight from platforms above a lava pit. Tilt to aim, charge your throw, and use arena power-ups to turn the fight.

![LavaToss gameplay, with two fighters on platforms above lava](assets/screenshots/throwhalla.png)

### BigBump · Portrait sumo

Hold the StickS3 upright. Hold A and tilt to move, then press B to puff up and bump. Grab items, dodge spikes, and knock your rival into the spiked walls to score.

![BigBump gameplay, with two inflatable fighters in a portrait arena](assets/screenshots/bigbump.png)

### MoonDuel · Samurai versus gunslinger

Tilt to move, press B to jump, and press A to attack on a moonlit bridge. The samurai can reflect bullets with a crescent slash, and the gunslinger can fire in midair. Both modes resolve points after a settlement window. Players swap weapons on a rematch.

![MoonDuel multiplayer, with a samurai and a gunslinger on a moonlit bridge](assets/screenshots/moonduel.png)

### TurboRush · Drift racing on two circuits

Tilt to steer, hold A to accelerate, and hold B to drift. Build nitro with high-speed drifts and double-tap A to boost. Race three laps at Copper Mill or two at Low Tide Light. The result appears 1.5 seconds after the first kart crosses, with DNF for a kart that has yet to finish.

![TurboRush multiplayer, with two karts cornering at Low Tide Light](assets/screenshots/hwydrift.png)

### SnowDown · Snowball showdown

Tilt to steer and hold A to push your snowball through fresh snow to grow it. Hold B to charge, then release to send it rolling. Knock your rival off the rink as the ice shrinks.

![SnowDown gameplay, with two players and a snowball on a round rink](assets/screenshots/snowduel.png)

### MidDiff · First-person sniper duel · Joystick required

Line up a shot through the gate of a desert old town. Move with the joystick, turn the StickS3 to aim, press A to fire, and press B to switch the 2× scope. At match point, two seconds remain for any thrown grenade to resolve.

![MidDiff multiplayer, looking toward the desert town gate in first person](assets/screenshots/middiff.png)

### FragFest · Rivet factory platform shooter · Joystick required

Tilt to move, aim with the joystick, hold A to fire the automatic rifle, and press B to jump. Fight across a scrolling factory arena with steel cover and elevated catwalks. Respawn three seconds after a knockout and reach five points with a lead to win.

All screenshots were captured in the StickS3 simulator.

### How to play

- **Versus**. Run compatible firmware on two StickS3s. Both players use B to select the same game and A to open its lobby. Pairing starts automatically. Pick **RANDOM** on both devices to draw a game.
- **Android multiplayer**. One StickS3 can play against an Android phone. Turn on **PHONE LINK** in the StickS3 settings, join the device's hotspot on the phone, and open the same game in the Stick Arcade Android app.
- **Solo play**. Press B in the game lobby.
- **Joystick**. MidDiff and FragFest require an **M5Stack Unit Joystick2** connected to the Grove port on each participating StickS3.

[Firmware releases](https://github.com/veryniubia/Stick-Arcade/releases) · [Android setup (Chinese)](https://github.com/veryniubia/Stick-Arcade/blob/main/android/README.md) · [Architecture](https://github.com/veryniubia/Stick-Arcade/blob/main/docs/architecture.md) · [Add a game](https://github.com/veryniubia/Stick-Arcade/blob/main/docs/adding-a-game.md) · [MIT License](https://github.com/veryniubia/Stick-Arcade/blob/main/LICENSE)
