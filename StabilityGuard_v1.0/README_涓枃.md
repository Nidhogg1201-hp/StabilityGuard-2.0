# Fallout 4 Stability Guard v1.0.0

**目标环境：** Fallout 4 Old Gen 1.10.163 + F4SE 0.6.23（x64）

## 重要：版本状态

这是 v1.0.0 的**源码发布候选版（diagnostic release candidate）**，不是已在真实游戏中验证的二进制成品。本项目生成环境没有 Windows/MSVC 和 Fallout 4，因而没有编译、加载或实机稳定性测试。请先在 MO2 的独立测试配置中构建和验证，不能把它描述为已经修复 Havok 崩溃。

## 本版真实功能

- 严格检查 Fallout 4 runtime 1.10.163；其他运行时拒绝加载。
- 通过 F4SE Messaging Interface 记录 NewGame、GameLoaded、GameDataReady、Pre/PostLoadGame、Pre/PostSaveGame 事件。
- 周期性记录进程 Private Bytes、Working Set、系统可用物理内存。
- 记录 crash log 中重点 DLL 的加载存在状态：HighFPSPhysicsFix、SmoothCellLoading、SprintSpeedController、SprintStutteringFix、ActorVelocityFramework、FO4FasterHdtSMP-AVX2、cbp。
- MCM 配置页可调整诊断开关、采样间隔和内存阈值提醒。
- 内存阈值提醒只写日志；不清理内存、不暂停游戏、不杀进程、不修改其他 MOD 配置。
- 附带日志收集脚本，便于把本插件日志和 Buffout crash log 一起打包。

## 本版没有实现的功能

- 不读取真实游戏 FPS / Present 帧时间。
- 不记录玩家 Shift 奔跑、跳跃状态。
- 不监听真实 Cell/Worldspace 进入/离开事件。
- 不监控 Havok 内部对象或物理线程状态。
- 不拦截崩溃异常，不自动重置 Havok，不执行未经证实的内存补丁。
- MCM 是设置页面，不是实时监控 HUD。

这些功能需要额外的、针对 1.10.163 地址与事件接口验证的游戏内 Hook/事件层。贸然做未经验证的 Havok hook 会增加崩溃风险，因此不纳入本候选版。

## 文件结构

- `src/StabilityGuard.cpp`：F4SE 插件源码
- `src/exports.def`：F4SE 导出
- `Data/MCM/Config/StabilityGuard/config.json`：MCM 设置页面
- `Data/MCM/Config/StabilityGuard/settings.ini`：默认设置
- `tools/Build_StabilityGuard.bat`：Windows x64 一键构建脚本
- `tools/Collect-StabilityGuard.ps1`：收集插件日志与 Buffout 日志

## 无需本机安装开发工具的云端构建

项目已附带 `.github/workflows/windows-build.yml`。将项目根目录内容放入 GitHub 仓库（保留 `.github` 目录），在仓库 Actions 页面运行 `Windows x64 build` 工作流。成功后下载名为 `StabilityGuard-MO2-Fallout4-1.10.163` 的构建产物，其中 ZIP 内的 `Data` 目录可直接通过 MO2 的“从压缩包安装新 MOD”导入。详细步骤见 `BUILD_ON_GITHUB.md`。云端构建成功只代表 DLL 编译和打包通过，不代表游戏内加载或修复效果已经验证。

## 构建要求（仅本机编译时需要）

- Windows 10/11 x64
- Visual Studio 2022，安装“使用 C++ 的桌面开发”（MSVC v143）
- CMake 3.21 或更新版本
- Fallout 4 1.10.163 + F4SE 0.6.23
- MCM（仅使用游戏内设置菜单时需要）

在 Visual Studio 2022 的 x64 Native Tools Command Prompt 中，从项目根目录运行：

```bat
tools\Build_StabilityGuard.bat
```

成功后会生成：

`build\package\Data\F4SE\Plugins\StabilityGuard.dll`

并复制 MCM 文件到 `build\package\Data`。

## 安装（只建议 MO2 独立测试配置）

1. 在 MO2 复制一个独立测试配置，保留主配置和主存档不动。
2. 构建成功后，将 `build\package\Data` 文件夹打包为 ZIP，或直接把其中的 `Data` 作为新 MOD 安装到 MO2。
3. 确认 `Data\F4SE\Plugins\StabilityGuard.dll` 存在。
4. 启动 `f4se_loader.exe`，进入主菜单/载入存档。
5. 检查 `Fallout 4\Data\F4SE\Plugins\StabilityGuard.log` 是否出现 `Stability Guard v1.0.0 loaded`。
6. 若 F4SE 日志显示插件加载失败，立即停用本插件并保留 `f4se.log`，不要反复进主存档测试。

## MCM 设置

在游戏暂停菜单的 Mod Configuration 中打开 Stability Guard。默认采样间隔为 10 秒。建议先保持默认值。

配置文件：`Data\MCM\Settings\StabilityGuard.ini`（若 MCM 版本/设置源没有生成用户文件，插件回退到 `Data\MCM\Config\StabilityGuard\settings.ini`）。

## 收集诊断材料

在 PowerShell 中运行：

```powershell
.\tools\Collect-StabilityGuard.ps1 -GameRoot "D:\SteamLibrary\steamapps\common\Fallout 4"
```

脚本会在项目目录创建 `StabilityGuard_Collected_时间戳` 文件夹，复制 Stability Guard 日志、F4SE 日志和可找到的 Buffout crash log。脚本只读文件，不修改游戏目录。也可以单独运行 `python tools\Analyze-BuffoutCrash.py "路径\crash-xxxx.log"` 提取日志摘要。

## 安全说明

本插件不安装 VEH/UnhandledExceptionFilter，不覆盖 Buffout 4 异常处理，不修改 Havok 对象，不 patch 游戏代码，不修改其他 MOD 的 INI。后台线程只调用 Windows 进程/系统 API；游戏生命周期记录通过 F4SE Messaging Interface 回调完成。

**DLL 尚未在目标环境编译与实测。** F4SE ABI 以官方 F4SE 0.6.23 SDK 为准；若构建/加载失败，请提供编译输出、`f4se.log` 和 StabilityGuard.log（若生成）。
