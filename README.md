<img src="assets/startup.svg" width="72" height="72" alt="启动清单图标">

# 启动项管家：轻量首页与进阶预览

**署名：九术一华**

在 Windows x64 上查看登录时可能自动运行的应用，以及系统配置的计划任务、服务和驱动。首页展示应用图标、日常用途和开机状态。点一行可查看来源或管理个人启动快捷方式。本项目是独立中文工具。[Microsoft Autoruns 官方下载](https://learn.microsoft.com/sysinternals/downloads/autoruns)

## 下载与双击使用

从 [v1.1.0-preview.3 发布页](https://github.com/nineanswerer/startup-manager-zh/releases/tag/v1.1.0-preview.3) 下载 **StartupManager-zh-x64.zip**。右键“全部解压”，双击 **StartupManager.exe**。把 **进阶工具.exe** 留在同一文件夹。v1.0.0 的单文件下载只有首页。

首页使用 Windows 原生控件。若系统提示缺少 VCRUNTIME140 或 MSVCP140，请安装 [Microsoft 官方 x64 Visual C++ 运行库](https://learn.microsoft.com/cpp/windows/latest-supported-vc-redist)。进阶窗口使用 Windows 上的 .NET Framework 4.x、Windows Forms 和本机 WMI；推荐已启用 .NET Framework 4.8 的 Windows 10/11 x64。无需 Python、Qt 或联网扫描。请用普通账户运行。

### 首页

输入应用名或用途来搜索。点一行或选中后按回车查看来源。只有自己的启动快捷方式能直接停止或恢复，确认后才移动文件，应用仍可手动打开。其他条目可以从详情前往 Windows 启动应用设置。“无法确认”表示当前证据不足，签名只能帮助识别来源。

优先读取原快捷方式的本地图标，再找目标完整路径一致且不带参数的开始菜单快捷方式，最后尝试程序自身的图标。同名但不同路径的程序分开处理。取不到时显示中性四格。开始菜单查找限制在个人和公共程序菜单的三层子目录，每个根目录最多检查 2000 项。按 **F5**、点击“刷新”或重新打开程序，会重新识别；刷新间隔内可能保留旧图标。

首页读取当前用户和本机的 Run、RunOnce，以及个人和公共启动文件夹。实际是否启动还受权限、策略及应用自身条件影响。

### 进阶窗口

点“更多工具”开始本机扫描。可按类别或关键词筛选，并将当前可见行导出为 UTF-8 CSV。导出含本机路径，分享前请检查。读取失败的类别显示在状态栏；WMI 服务或权限限制可能影响任务、驱动和服务的枚举。任务列表展示状态及所在文件夹；服务和驱动展示配置的启动方式及路径，其中也有手动或已禁用项目。进阶注册表列表显示已配置入口，不推断运行状态。

**只想查看时，打开、筛选、刷新与关闭都不会改变启动设置。** 变更仅针对个人启动文件夹直属的普通 .lnk 快捷方式。选择一项后点“停止或恢复开机打开”，逐项核对名称、源路径、目标路径和 SHA-256，再选择是否移动。默认按钮是“否”。停用会把原快捷方式移入启动文件夹同级的 StartupManager-LinkBackup/内容散列/；选择“个人快捷方式备份”可在重开后恢复。请保留备份目录。旧程序的备份格式与本工具不同。重定向路径、文件内容不符或同名冲突会阻止移动。这里移动的是快捷方式本身，不会停止已运行的程序。服务、驱动、任务、注册表值和公共文件夹只提供查看。

## 已覆盖与待补足

| 旧管家功能 | 本次公开版 |
| --- | --- |
| 登录项与启动文件夹 | 首页和进阶列表；部分启停状态只在首页识别。未枚举 Active Setup、组策略及商店启动任务。 |
| 计划任务、服务、驱动 | 只读枚举、筛选、CSV 导出；不编辑配置，不解析任务触发器和全部动作。 |
| Explorer、Internet Explorer、Office、Winlogon、Image Hijacks、AppInit | 尚未实现。 |
| Boot Execute、Known DLLs、Winsock、LSA、Network Providers、Print Monitors、Codecs | 尚未实现。 |
| WMI 持久化订阅 | 尚未实现。通过 WMI 查询服务等配置与枚举 WMI 订阅是两项不同功能。 |
| 启停、恢复、删除 | 支持个人 .lnk 的可逆移动；其他启停、配置删除、提权修改均未实现。 |
| 名称检索和详情 | 支持类别、名称、位置、状态、命令或说明检索；发布者、签名校验、在线信誉、文件属性与定位尚未实现。 |
| 报告、快照与比较 | 可见行 CSV 导出；JSON/TSV 基线、快照比较及 HTML 报告尚未实现。快捷方式备份只用于恢复该文件。 |
| 其他界面功能 | 支持手动刷新；尚无主题切换、扫描取消或旧版风险分组。 |

## 实测口径

在同机默认界面，v1.0.0 公开原生首页预热后 31.01 秒平均私有工作集 1.64 MiB；此前中文独立版为 60.29 MiB，微软 Autoruns64 为 15.73 MiB。不同首页载入范围不同。前者仍高于“微软原版的百分之一”（约 0.157 MiB）；空闲 CPU 计时也不足以证明百倍下降。新进阶窗口仅在用户打开时运行；上述数值不代表它扫描时的资源用量。

## 构建与测试

在 VS 2022 的 **x64 Native Tools Command Prompt** 中，从仓库根目录运行：

```bat
build.cmd
tests\test.cmd
tests\icon_rules.cmd
powershell -NoProfile -File advanced\build.ps1 -Test
out\StartupManager.exe
```

需要 Windows SDK、MSVC 及 Windows 的 .NET Framework 4.x 编译器。公开进阶程序独立使用 Windows 系统 API 实现；编译无需下载 NuGet 包。测试使用隔离临时目录内的虚构快捷方式内容，覆盖预览、内容变动、冲突、停用、恢复、路径范围和 CSV 转义。测试不执行快捷方式。真实电脑仅验证只读枚举和用户入口；未在真实启动配置上测试停用、登录或重启效果。

| 路径 | 内容 |
| --- | --- |
| src/daily.cpp、build.cmd | Win32 原生首页及构建命令 |
| advanced/Inventory.cs | 本机数据读取、CSV、个人快捷方式备份与恢复 |
| advanced/Window.cs、advanced/build.ps1 | 按需启动的中文进阶窗口与构建命令 |
| tests/ | 原生搜索测试、进阶隔离测试 |
| THIRD_PARTY.md | 来源、依赖及旧组件的发布边界 |

公开源码本次未附加新的项目再分发许可。

## 项目标记

深青色清单与向前箭头为本项目原创。矢量源位于 `assets/startup.svg`。如需修改图形，可在有 Python 和 Pillow 的开发环境中运行 `python assets/make_icon.py` 重建九种尺寸的 ICO；常规构建直接使用仓库中的 ICO。
