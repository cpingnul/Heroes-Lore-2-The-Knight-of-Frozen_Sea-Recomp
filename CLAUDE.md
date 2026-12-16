# CLAUDE.md

本文件为 Claude Code（claude.ai/code）在本仓库中处理代码时提供指引。

## 项目概览

J2ME RPG《Heroes Lore 2: The Knight of Frozen Sea》（Hands-On Mobile Korea，2007；MIDlet `rpg.RPGHero2`）的原生 C++17 + SDL2 重编译（recompilation）项目。游戏逻辑**不是**用 C++ 重写的：`reference/extracted/` 中原始的 109 个混淆 `.class` 文件由自研的 CLDC 1.1 字节码 VM 在运行时解析并执行，J2ME/MIDP API 以原生 C++ 实现。目标平台为 Windows、Linux、Android 和 Nintendo Switch。

先读 `AGENTS.md`——它是有约束力的工作规则。当前进度见 `docs/STATUS.md`，架构指南见 `docs/PORTING_GUIDE_BLUEPRINT.md`，所有逆向发现都应记录到 `docs/LEARNINGS.md`。文档、代码注释和日志信息使用葡萄牙语（pt-BR）。

## 构建与运行

Windows（MSYS2 UCRT64——运行时也需要同样的 PATH，以便解析 SDL2 DLL）：
```bash
# 在 MSYS2 UCRT64 shell 中执行。PowerShell：$env:PATH="C:\msys64\ucrt64\bin;$env:PATH"
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/heroes_lore_2.exe        # 或运行 run_windows.bat（会先 cd 到 build/）
```

Linux：
```bash
sudo apt-get install libsdl2-dev libsdl2-mixer-dev libcurl4-openssl-dev ninja-build cmake
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build
./build/heroes_lore_2
```

Android（NDK 26 / Gradle 8；需先克隆 `third_party/SDL2` 和 `third_party/SDL2_mixer`，与 CI 一致）：
```bash
cd android && ./gradlew assembleRelease
```

Nintendo Switch（devkitPro/devkitA64；需设置 `DEVKITPRO`、`DEVKITA64`、`PORTLIBS`、`LIBNX`）：
```bash
python tools/prepare_switch_romfs.py
make -f Makefile.switch
```

快速迭代：`powershell -File tools/build_run.ps1 8` 会构建 `build/`、运行游戏 N 秒并打印相关日志。游戏始终写入 `heroes_lore_2.log`（启动日志、崩溃原因，以及带字节码 PC 的 Java 调用栈）。

开发辅助：用 `-DCMAKE_CXX_FLAGS=-DHL_DEV_SCREENSHOTS -B build_shot` 配置一个临时构建；它会在固定帧导出 BMP 截图并注入合成的 FIRE（键码 53）按键，从而可无交互验证菜单流程（`tools/input_test.ps1` 封装了此流程）。本项目没有单元测试套件——验证方式是运行游戏，行为存疑时与原版 JAR 在 FreeJ2ME 中的表现对比。

版本号升级（保持 `src/platform/updater.h`、`android/app/build.gradle`、`Makefile.switch` 和 `docs/STATUS.md` 同步）：
```bash
python tools/bump_version.py --current
python tools/bump_version.py patch        # 或 X.Y.Z / minor / major；--git 会自动提交并打标签
```

原生覆盖审计：`python tools/audit_natives.py` 列出 `reference/javap/` 中使用、但 `src/` 中未注册原生实现的 `java/*`、`javax/*` 调用。

## 架构

### 执行模型
`src/main.cpp` 启动 SDL、以资源目录初始化 VM、实例化 `rpg/RPGHero2`、调用 `<init>`/`startApp`，然后进入帧循环：执行挂起的 `callSerially` runnable、`Cheats::update`、对 `g_display->current` 调用 `paint(Graphics)`、`Platform::present()`、帧调速。Java 也可在 `Thread.start` 创建的后台线程上运行（SDL 线程由 VM 的递归 GIL 串行化）。

- `src/vm/vm.cpp` — `.class` 解析/加载器：常量池、方法、字段、类初始化、方法/字段解析、GC、监视器、异常。
- `src/vm/interp.cpp` — CLDC 1.1 操作码解释器。
- `src/vm/natives.cpp` — `java/lang`、`java/io`、`java/util` 等原生实现，以及游戏专用钩子。
- `src/midp/midp.cpp` — LCDUI（Graphics、Image、Canvas、Display）、RecordStore（RMS）、音频 Player。注意：韩国运营商类 `com.skt.m.*` / `com.xce.*` 以真实 Java 类打包在 JAR 内、直接跑在 VM 上；只有标准 API 需要 C++ 实现。
- `src/platform/` — 薄 HAL：`platform.h` 接口；`platform_sdl.cpp`（窗口、渲染器、键盘/手柄/触摸、OSD、资源加载、存储、设置）；`midi_synth.cpp`（通过 TinySoundFont + `assets/soundfont/TimGM6mb.sf2` 合成 MIDI；其他音频走 SDL2_mixer）；`updater.cpp`（通过 GitHub Releases 的 OTA 更新）；`cloud_save.cpp`（Google Drive RFC 8628 设备流）；`cheats.cpp`（无敌、无限 SP、零冷却、金币、荣誉军衔）。

### 原生方法覆盖机制（关键）
类加载时，任何 JAR 方法的键 `Class.method:desc` 若匹配 `VM::registerNatives` 中的条目，其 C++ 函数会被安装为 `Method::native`——原始字节码从此不再执行。这是有意为之的游戏扩展手段：
- `l.<init>:(Lg;Z)V`、`l.a:(II)Z|V`、`l.b:(II)V` — 扩展的设置菜单（FPS、宽高比、云存档、更新、作弊）。
- `bw.a:(Ljavax/microedition/lcdui/Graphics;)V` — 标题画面上的原生版本号徽章。
- `b.b:(I)V`、`b.a:(I)V` — 作弊用的伤害/SP 拦截。
- `bk.a:(Ljavax/microedition/lcdui/Graphics;IIII[BIII)V` 及四个 `bk.a:([B...)I` 测量方法 — 仅在 `zh` 语言下启用的 UTF-8/CJK 文本渲染（见 `src/midp/cjk_font.*`）；其他语言通过 `VM::invokeRaw` 执行原始字节码。

用混淆类名注册原生方法会静默遮蔽真实游戏逻辑，因此新增前务必先查 `reference/javap/`。从 Heroes Lore 1 继承的钩子（`aj.a`、`bl.a`、`bf.a`、`bx.a`、`be.a`）与 HL2 方法冲突，已停用并标记为 `[[maybe_unused]]`。

混淆成员以**名称和描述符**为键（`"a:I"` ≠ `"a:Z"`）。从 C++ 调用游戏方法时，使用 javap 的规范名称/描述符（`u.k:()V`、`b.n:()V`），绝不要用 CFR 合成名（`void_a`、`var_int_a`）。移植/重命名任何内容时，在注释中保留原始标识符。

绝不要在 `tctx` 为空且未持有 GIL 的代码路径（如 SDL 事件处理器）中调用 `vm.invoke*`——会触发致命错误。请将工作推迟到主循环，或复用 `gilLock()`/`tctx` 模式。

### 图形与宽屏
渲染为软件方式：`GraphicsObj` 绘制到 32 位帧缓冲（`g_screenBuffer`，最大 640x320；`GraphicsObj::target == nullptr` 表示屏幕，否则为 `ImageObj`）。原始分辨率为 240x320；真宽屏为 568x320。宽屏的实现方式是向游戏自身渲染器读取的静态字段写入尺寸/中心值——`com.xce.lcdui.XDisplay.width/height2`、`bw.g/h/i/j`、`bd.a..d`，以及 `u` 中的摄像机偏移——由 `Platform::updateViewport(vm)` 完成（启动和宽高比切换时调用）。地图/瓦片裁剪读取这些字段，所以改变视口要更新这些静态值，而不是改 SDL 层。

### 存档
RMS 文件存放在 `rms/` 目录（`Platform::getRmsDir`；桌面用存储目录，Switch 用 `sdmc:/switch/heroes_lore_2`）。HL2 通过 `com.xce.io.XFile` 存档，它把 `/g1` 之类的路径映射为哈希命名的存储（`XF48409.rms` 等），并用固定密钥做 XOR 加密。`XFile.store` 是静态内存 Hashtable 缓存；恢复云存档时必须清除它（并用 `u.k:()V` 重新扫描槽位），否则游戏会一直读取旧字节。

网络仓库（原版连接 211.239.150.70:30000）由 `src/midp/local_net.cpp` 本地模拟：注册 `af`（连接/发送）、`j.run`、`g.a:(BI[[B)V`、`r.b:(B)V` 原生钩子，按 `r.java` 协议应答。物品与金币分别持久化在 `rms/heroes_warehouse.bin`（100 格上限，blob 原样存储）和 `rms/heroes_gold.bin`（int32 大端）；这两个文件不在游戏存档内，换机或删除目录会丢失。协议要点：op 10/19/11 为物品列表/存入/取出（status 0=成功，19 失败时客户端退回物品），op 17/20 为金币余额查询/转账（delta>0 存入，<0 取出，失败时客户端回滚角色金币）。

### 本地化
界面默认 English（设置中仅保留 English 与中文两项循环）。原始英文数据位于 `reference/extracted/{t,itm,m/m}`；译文位于 `assets/lang/{en,zh}/{t,itm,m/m}`，目录结构与原始布局一致。`Platform::readAsset` 会规范化请求路径，并把 `t/`、`itm/`、`m/m/` 路径重定向到当前语言；热切换调用 `Platform::reloadLanguage(vm)`，它会就地更新存活的 `e`/`ck` 字符串实例和当前地图的对话数组。EN 译文必须保持 ASCII（12px 位图字体）；ZH 译文为 UTF-8，仅当语言为 `zh` 时由 `src/midp/cjk_font.*` 通过 bk 原生钩子用 Fusion Pixel 12px 字体（OFL，覆盖 GB2312 全集）渲染；新增语言需扩展 `platform_sdl.cpp` 中的语言循环与显示名。所有译文都必须保留颜色/换行控制字符 `@ | $ { } ' ;`。`tools/build_translations.py` 生成英文包，`tools/build_zh_pack.py` 生成 zh 样张包。

### 平台差异
- `__ANDROID__`：资源来自 APK（`android/app/src/main/assets/` 含解包的 JAR + `lang/`），存储通过 `SDL_AndroidGetInternalStoragePath()`，虚拟触摸手柄。模态框命中测试必须使用渲染器输出尺寸并忽略合成鼠标事件。
- `__SWITCH__`：资源通过 `romfs:/`（`tools/prepare_switch_romfs.py` 把 `reference/extracted` + `assets` 镜像进 `romfs/`），存档在 `sdmc:`，竖屏（TATE）旋转经 `s_rotateTarget` 合成——所有模态框也必须在该代码块内绘制；通过 libnx `appletGetOperationMode()` 检测底座模式，隐藏虚拟控件并强制横屏。
- 桌面端：Windows 使用 WinHTTP，Linux 使用 libcurl 处理云存档与 OTA 更新。

### 资源管线
CMake 的构建后步骤会复制运行时 DLL，并把 `reference/extracted` + `assets` 合并到 `build/assets`，因此游戏能从 `build/` 独立运行。Android 从 `android/app/src/main/assets/` 打包资源；Switch 打包 `romfs/`。`tools/generate_app_icons.py` 从 `assets/heroes_lore_2_icon_1024.png` 重新生成所有平台图标（需要 Pillow）。

## 工作规则（摘自 AGENTS.md）

- 绝不猜测游戏行为：反编译到 `reference/decompiled_cfr/`，以 `reference/javap/` 为最终事实，逐方法移植，并在 `docs/CLASS_MAP.md` 记录类职责。
- 每个发现或解决的问题都记入 `docs/LEARNINGS.md`，工作推进时更新 `docs/STATUS.md`。
- J2ME 平台 API 必须置于 `src/platform/` 的接口之后。
- 任何改动都要通过构建相应平台并运行游戏来验证；有疑问时以原版 JAR 在 FreeJ2ME 中的行为为准。
