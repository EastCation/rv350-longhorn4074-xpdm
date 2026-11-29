# Longhorn 4074 + QEMU RV350 Aero 项目进度

最后更新：2026-11-29

## 目标
在 QEMU 的模拟 ATI RV350 上给 Windows Longhorn 4074 提供显示驱动，最终尝试启用 DWM/Aero。

## 当前状态
- **稳定里程碑：已达成**。4074 开机稳定运行 **1024×768×32** 全屏桌面，
  不再回退到 640×480x4。
- D3D/Aero：进行中。framebuf+D3D HAL 合并版能稳定启动，且已用日志确认
  **DDraw 会调用我们的 DDraw/D3D DDI**（`IICDD`：GetDirectDrawInfo×2、
  EnableDirectDraw、GetDriverInfo×2），但 dxdiag 仍显示 DirectDraw/Direct3D
  “不可用”——原因是尚未实现 DDraw 表面 HAL，且没有暴露离屏显存。

## 运行环境
- QEMU：`D:\qemu-radeon\build\qemu-system-i386.exe`（自编译 fork，QEMU 11.1.50，
  含完整 RV350 2D+3D：`hw/display/rv350_*.c`）
- 设备：`rv350-vga`（PCI 1002:4150，128MB VRAM，BAR0=0xF0000000，
  BAR2=0xFEBE0000，ROM=`H:\rv350-phase33-final\56214.rom`）
- 启动脚本：`H:\Longhorn 4074 QEMU\run_radeon.bat`
  - 关键：用 pflash `bios.bin`+`nvram.bin`（键盘在 ntldr 可用）；
    `-debugcon file:F:\Temp\lh-dbg.log`；`-qmp tcp:127.0.0.1:4457`
- 客户机盘：`H:\Longhorn 4074 QEMU\hdd.vhd`（diskpart 建、Windows 可挂载）
- DDK：`F:\WINDDK\4074`（WLH x86，fre）
- 旧盘备份：`hdd_broken.vhd`

## 已完成的干净成果（稳定显示）
- 源码：`H:\viogpudo-lh4074\build\rvminiport\rv350_miniport.c`
  （XPDM miniport：映射 BAR0/BAR2，ProgramMode 设 CRTC 1024x768x32，
   MAP/QUERY/RESET/指针能力 IOCTL；无调试埋点）
- 显示 DLL：`H:\viogpudo-lh4074\build\vfb`（framebuf + “模式不匹配回退到
   1024x768x32”的功能修改；`DLL_NAME L"vgpu_fb"`）
- 签名包：`F:\Temp\rv350-solid\`（rv350.sys / vgpu_fb.dll / rv350.inf / rv350.cat，
   已用 `F:\Temp\vgpu-sign\vgpu.pfx`，口令 `vgpu` 签名）
- 注册表默认显示模式已离线固化为 1024×768x32@60（`ControlSet001` 下 58 个键）

## D3D 合并版（进行中）
- 目录：`H:\viogpudo-lh4074\build\vfb3d`（framebuf 副本）
  - `d3dhal.c`：从 `build\disp\vgpu_fb.c` 移植的 DDraw/D3D9 HAL + 软件光栅
    （SwDrawPrimitives2），适配 framebuf 的 PPDEV
  - `enable.c`：DRVFN 增加 DrvGetDirectDrawInfo/EnableDirectDraw/DisableDirectDraw
  - 现状：编译通过，稳定启动；DDraw 会调用 DDI（日志 `IICDD`）；
    当前 `d3dhal.c` 里带临时 `PMark`（out 0xE9）探针
- 待办（让 dxdiag 显示“已启用”并推进 DWM）：
  1. miniport 的 MAP 长度改大（如 32MB），让 framebuf 的 cScreenSize>主屏，
     给 DDraw/D3D 提供离屏显存堆
  2. 实现 DDraw 表面回调：CanCreateSurface/CreateSurface/DestroySurface/
     Lock/Unlock/Blt/GetBltStatus/GetFlipStatus/Flip/SetColorKey，
     正确设置 surface 的 `lpGbl->fpVidMem`（内核 VA=主屏+偏移）等
  3. D3D9 设备/渲染状态/D3DDP2OP（含 PS2.0）完善
  4. 开 DWM：注册表
     `HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer` `MILExplorer=1`
     + 运行 `C:\Windows\i386\sbctl start`

## D3D 最新进展/卡点（2026-11-29 晚）
- 合并版已实现并部署：DDaps.dwCaps(BLT/3D...)、fpPrimary=0、DDHALINFO_ISPRIMARYDISPLAY、
  DDraw 表面回调(CanCreate/Create/Destroy/Lock/Unlock/Blt/Flip/…)、miniport MAP 扩到 32MB。
- 探针日志（`out 0xE9`）恒为 `IICDD`：DDraw 会调 DrvGetDirectDrawInfo×2、EnableDirectDraw、
  GetDriverInfo×2，但**始终判定 DirectDraw/Direct3D “Not Available”**；dxdiag 无具体原因。
- 结论：HAL 被 DDraw 运行时拒绝，缺的是更正确的 DDraw/HAL 语义或 caps 细节，
  需要用一个 DDraw 测试程序抓 `DirectDrawCreate`/`GetCaps` 的 HRESULT 与 DDCAPS 才能定位。

## DDraw 探测（关键结论，2026-11-29）
- 工程：`F:\Temp\ddprobe.cpp`（无 CRT 的 Win32 程序，link DDK `ddraw.lib`），
  部署为 `C:\ddprobe.exe`，结果写 `C:\ddprobe.txt`；取回脚本 `get_ddprobe.bat`、
  放置脚本 `put_ddprobe.bat`。
- 探测结果（部署了 ISPRIMARYDISPLAY+表面回调+32MB+ROP 后仍一致）：
  ```
  DirectDrawCreate/SetCooperativeLevel/GetCaps = S_OK
  HAL.dwCaps = 0x02000000   <-- DDCAPS_NOHARDWARE（被判无硬件 HAL）
  HAL.ddsCaps = 0
  HAL.dwVidMemTotal = 0     <-- 我们设的 32MB 完全没被采用
  HEL.dwCaps = 0xF4C08241   <-- 用的是软件 HEL
  CreateSurface(primary) = S_OK（软件 surface）
  Lock = 0x887601B3（失败）
  CreateSurface(offscreen vidmem) = 0x88760233（失败）
  ```
- **结论**：4074 的 DDraw 运行时**整块无视我们的 `ddCaps`**，无论怎么补 caps 位都判
  NOHARDWARE。问题在更底层的 HAL 结构/路径（DDraw 内部），无源码/符号难以继续定位。
  这条“手写 XPDM D3D9 HAL”路线在本环境未跑通。
- 备选思路（都很大/未验证）：在 QEMU 实现 VMware SVGA3D 以复用 VMware 6.5.2 XPDM
  驱动；或把 RV350 模拟做到能让真实 ATI 驱动运行；或换支持软件 DWM 的 4088–4093。
- 稳定成果保持：1024×768×32 显示驱动（见上），不受此影响。

## 5112 Beta1 方向（2026-11-29 深夜）
- LDK ISO（build 5112 Beta1）挂 K:；官方安装器在 Win11 上装不了（SetICFEnabled/AppSearch/WTT+SQL 卡死）。
- **绕过安装器**：用 MSI 的 File/Media/Component/Directory 表把 cab 还原成 DDK 树
  （脚本 `F:\Temp\extract_ldk_tree.ps1`），成功铺出 `F:\WINDDK\5112`：
  - `bin`（setenv.bat、makefile.def、x86 cl/link/nmake/build 等）
  - `lib` 2756 个、`inc` 1004 个（仅 inc/lib/bin 子树；跳过 docs/samples/tests/WTT）
- 5112 安装面：`H:\Longhorn 5112 QEMU\hdd5112.vhd`（MBR+active+NTFS）+
  `run_5112.bat`（rv350-vga，`-rtc base=2005-07-25` 规避时间炸弹）。
- **关键限制**：这份公开 5112 LDK
  - KMD/DXGK DDI：有（在 `inc\ddk\dispmprt.h`，`DXGKDDI_INTERFACE_VERSION 0x1026`），
    另有 `d3dkmdt.h/d3dukmdt.h`；
  - **UMD（D3D 用户态）DDI：缺失**（无 `d3dumddi.h/d3d10umddi.h`，无
    `D3DDDIARG_CREATEDEVICE/pfnCreateDevice/D3DDDI_DEVICECALLBACKS`）。
  → 用它无法编译 WDDM 的 D3D UMD，故 5112 上无法自行实现 DWM/Aero 的 3D 后端。

## 独立 D3D 驱动（已放弃，供参考）
- `H:\viogpudo-lh4074\build\disp\vgpu_fb.c`：完整的 DDraw/D3D9 HAL + 软件光栅。
  其 `DrvEnablePDEV` 路径会蓝屏 0x8E（win32k AV），因此弃用、改为把 HAL 合并进
  framebuf。崩溃分析见下。
- 崩溃：`0x8E (0xC0000005, 0xBF8C18F8, <变址>, 0)`，win32k RVA 0xC18F8，
  故障指令 `cmp dword ptr [esi+0x14],0`，ESI 为用户态坏指针。
  已排除：DDI 版本(NT4/NT5)、GDIINFO/DEFINFO 字段、CompletePDEV 里的 IOCTL、
  DDraw 注册。见 `F:\Temp\win32k.sys`（PE TimeDateStamp=0x408CDB4A，与崩溃模块一致）。

## 常用部署/调试（重要）
- 离线部署（需管理员挂载 VHD，含 chkdsk 清脏位）：
  `F:\Temp\deploy_rv350.bat` / `deploy_rv350.ps1`
  （默认从 build\rvminiport\obj…\rv350.sys 和 build\vfb\obj…\vgpu_fb.dll 复制）
- 回滚到稳定版：把 `F:\Temp\rv350-solid\rv350.sys` 和
  `build\vfb\obj…\vgpu_fb.dll.clean` 放回对应 obj 路径再 deploy。
- 注册表默认模式离线补丁：`F:\Temp\regmode.bat` / `regmode.ps1`
- 连拍/抓帧：`F:\Temp\spy.py`、`F:\Temp\qmp_shot_now.py`、`qmp.py`、
  `analyze_shot.py`、`topcolors.py`
- 蓝屏 minidump 分析：客户机 `F:\...\hdd\WINDOWS\Minidump\Mini*.dmp`，
  用 `cdb`：`C:\Program Files (x86)\Windows Kits\10\Debuggers\x86\cdb.exe`
- 反汇编：`F:\Temp\disasm_win32k.py`（capstone）；OCR：tesseract/`ocr_check.py`
- 客户机系统盘已释放到：`H:\Longhorn 4074 QEMU\hdd\`（可直接读 WINDOWS 文件）
- 注意：不要在 VHD 被挂载/部署时启动 QEMU；强关后务必 chkdsk /f

## 关键事实/坑
- 4074 用 boot.ini（非 BCD）。DWM 需要 D3D9Ex + PS2.0；**5098 之前允许 XPDM**
  （4074 在范围内，VMware 的 XPDM 就能开 DWM），5098+ 才强制 LDDM/WDDM。
- 4074 的“在 VGA 上软件渲染 DWM”是 4088–4093 才有，4074 没有。
- miniport：VDM=0xA0000/0x20000；VideoPortGetDeviceBase 要在 HwInitialize 调用；
  MAP 用 VideoPortMapMemory(BAR0)；不得在屏幕起始写探针（会闪像素）。
- 显示 DLL：QUERY_NUM_AVAIL_MODES 返回 VIDEO_NUM_MODES；属性要含
  VIDEO_MODE_GRAPHICS|LINEAR|COLOR；模式不匹配时回退首个可用模式（现已无回退需求）。

## 2026-11-29 晚：4088 软件 DWM / 4074 移植 / WHPX（本轮结论）

### 4074 稳定显示（已完成）
- 1024×768×32 稳定 2D 显示驱动已发布（rv350 miniport + vgpu_fb + 签名包），
  本地盘 `H:\Longhorn 4074 QEMU\hdd.vhd`。
- 修复了 `build\disp` 手写驱动的两个致命问题：
  - win32k 0x8E 崩溃（`win32k RVA 0xC18F8, cmp [NULL+0x14],0`）根因 = `DrvEnablePDEV`
    未设置 `DEVINFO.hpalDefault`；win32k 对该 palette 句柄不做 NULL 检查。
    修复：`EngCreatePalette(PAL_BITFIELDS,0,NULL,0xFF0000,0xFF00,0xFF)`，DisablePDEV 删除。
  - 模式枚举失败（只出 640×480×16）根因 = `DrvGetModes` 用 4 字节 ULONG 查
    `IOCTL_VIDEO_QUERY_NUM_AVAIL_MODES`，miniport 要 `VIDEO_NUM_MODES`(8字节)，
    且 `pdm==NULL` 时应返回字节数而非模式数。修复后 1024×768×32 正常枚举。
- 手写 XPDM D3D HAL 仍被 4074 DDraw 判 `DDCAPS_NOHARDWARE`（补 `DDCAPS_3D`/`ISPRIMARYDISPLAY`/
  表面回调/`fpPrimary=0`/framebuffer 自映射均无效；`ddprobe`：`HAL.dwCaps=0x02000000`,
  `dwVidMemTotal=0`）。**4074 XPDM D3D 路线判定不可行。**

### 4088 托管 DWM / Aero（已成功，软件渲染）
- 4088（6.0.4088.0.lab02_n.040706-1655）用 `install.wim` 的软件托管 DWM：
  `C:\build\filerepository\windowmanager_a2ea4897\windowmanager.exe`（49KB .NET）+
  `DwmDsk.xaml`/`DwmWin.xaml`。
- 4088 PE 不能格式化磁盘 → 安装前用 diskpart 预建 NTFS 活动分区（32G VHD）。
- Aero 包（4088Aero.7z：`aero.msstyles` + 修好的 `Microsoft.Windows.WCPClient.dll` 815104 +
  两个 xaml）离线铺入：Themes\Aero、5 处 WCPClient、`DemoCheckOverride=64222`、
  `MilExplorer=1`、改名 `NativeImages_v2.0.40209_32\...\WCPClient.ni.dll`。
- 启动后应用 `aero.theme` 并运行 `windowmanager.exe a` → Aero 成功（软件托管 DWM），
  但 TCG 下卡顿；`Ctrl+Shift+F10` 关特效。
- 注意：用 **4088 专用** Aero 包；用 4093 的 WCPClient（880640）会 CLR 崩溃（0x80131506）。

### 把 4088 托管 DWM 移植到 4074（失败，已判定不可行）
- 4074 有 Avalon v6.0.4030 + WCPClient 6.0.3708.0，但没有 `windowmanager` 目录、
  也没有 .NET 2.0.40209（只有 2.0.31113）。
- 尝试离线补齐：.NET 2.0.40209 框架+注册表、WCPClient(815104)、windowmanager+xaml+component.man、
  4088 Avalon（Windows\v6.0.4030 + GAC PresentationCore/Framework/WindowsBase）、
  原生 `milcore.dll`(2456064)/`WindowsCodecs.dll`(1113600)。
- 结果：`windowmanager.exe a` 始终 `CLR Error 0x80004005 (E_FAIL)`；还连带弄坏了 4074 副本的主题服务。
- 结论：托管 DWM 还依赖 4088 的**原生 milcore 合成器 + win32k 的 DWM 支持**，这些是内核/原生组件，
  无法靠拷文件补进 4074。**4074 移植不可行。**

### WHPX 加速（已放弃）
- 本机 QEMU fork 原为 TCG-only；用 `H:\MSYS2-MINGW64-Portable`（gcc 16.2.0）重配
  `--enable-whpx`（WHPX 只在 x86_64 目标编入，用 `qemu-system-x86_64.exe` 跑 32 位 guest）。
- 同时启用 slirp：该 fork 无 slirp 子模块，手工用 meson 把 libslirp 4.7.0 编成
  **共享库**装到 `/mingw64`（Windows 头强制 dllimport，静态库不行），`libslirp-0.dll` 放到 QEMU 目录。
- 结果：`-accel whpx` 能启动、`-netdev user` 可用，但 **4088 在 WHPX 下纯黑屏**
  （试过 host/qemu64/qemu32、smp 1/4、kernel-irqchip=off、带/不带自定义 pflash、SeaBIOS）。
  x86_64+TCG 能正常进桌面（略快）。
- 结论：**WHPX 在本机跑不了这个 32 位 Longhorn guest**；只能用 TCG。

### 相关脚本/文件
- 4088：`H:\Longhorn 4088 QEMU\`（`hdd4088.vhd`、`install4088.bat`、`recover4088.bat`、
  `run4088_tcg_fast.bat`（x64+tb-size+MTTCG+slirp，最终用）、`run4088_whpx*.bat`/`run4088_x64tcg.bat`（对照）、`run4088_dual.bat`）
- 4074 移植实验副本：`H:\Longhorn 4074 QEMU\hdd4074aero.vhd`（可删，3G）
- Aero 包：`C:\Users\Celestia\Downloads\4088Aero.7z`、`F:\Temp\4088aero`；4088 步骤存档 `F:\Temp\4088-aero-steps.txt`
- `F:\Temp\melcher652.iso` = VMware Tools 6.5.2 驱动（`Drivers\video_xpdm`）+ 4074 APPA fixed Aero 主题 + 4074 MUI；
  `F:\Temp\4074appa`（Aero.msstyles/Aero.theme/fixed.bin=XAML 边框）。
- `qemus/qemu-vmvga` 的预编译是 **Linux**（KVM+DXVK-native），Windows 不可直接用。
- WHPX QEMU 构建：`D:\qemu-radeon\build\qemu-system-x86_64.exe`（含 whpx+slirp），
  slirp 源码 `subprojects/slirp`，安装于 `H:\MSYS2-MINGW64-Portable\mingw64`。

### 最终结论
- 4074：保留稳定 1024×768×32 XPDM 显示驱动；XPDM D3D/Aero 不可行（DDraw NOHARDWARE）。
- Aero：只有 4088 的软件托管 DWM 可行（TCG），4088 Aero 已跑通（略卡）。
- 硬件加速：WHPX 本机不可用；要让真 ATI 驱动跑需寄存器级 RV350 仿真（不现实）。
