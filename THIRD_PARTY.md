# 来源与第三方组件

公开树中的原生 C++ 首页、构建脚本、样本测试和文档是在本项目中编写的。窗口使用本项目原创的启动清单图标，通过 Win32 API 读取公开的注册表位置和启动文件夹。公开 EXE 动态链接 Windows 系统组件及 Microsoft C++ 运行库；本发行不打包这些运行库。

原厂 Autoruns 由微软独立提供。微软条款限制将该软件发布给他人复制。这里不包含原厂二进制、图标、反编译代码或原厂文档副本。[原厂下载](https://learn.microsoft.com/sysinternals/downloads/autoruns) · [Sysinternals 软件许可条款](https://learn.microsoft.com/sysinternals/license-terms)

本地进阶工具使用既有 Python 中文管家源码，构建环境为 Python 3.13.2、PyQt5 5.15.11、Qt 5.15.2、pywin32 310、PyInstaller 6.22.3。没有使用 PySide6。原有源码缺少已核实的再分发授权记录；旧管家源码与二进制不在公开包中。

PyQt 提供 GPL 和商业许可选择。Qt 库另有独立条款；选择 LGPL 时需核对所用模块、 notices、对应源码获取方式，以及让接收者修改和替换库等要求。PyInstaller 的 GPL 打包例外并不改变依赖的许可证。现有进阶单文件包的这些条件和商业授权均未核实，因此未列为公开发行资源。完整发行需先核实进阶源码权利，再选择适用的 PyQt/Qt 授权，逐项整理依赖、许可文本、对应源码及替换验证。仅拆分 DLL 不能解决 PyQt 及源码授权问题。

[Riverbank PyQt 许可说明](https://www.riverbankcomputing.com/commercial/license-faq) · [Qt 开源许可义务](https://www.qt.io/development/open-source-lgpl-obligations) · [PyInstaller 打包例外](https://pyinstaller.org/en/stable/license.html) · [Python 许可](https://docs.python.org/3/license.html) · [pywin32](https://github.com/mhammond/pywin32)

## v1.1 公开进阶预览

本次新增 C# 代码按功能需求独立编写，使用系统 .NET Framework、Windows Forms、注册表 API 和 WMI。ZIP 只包含项目编译产物和说明，未捆绑 .NET、Python、PyQt5、Qt、PyInstaller 或 Sysinternals。Python 本身的许可不会授权发布使用它的其他项目或依赖。

[Windows 与 .NET Framework](https://learn.microsoft.com/dotnet/framework/install/on-windows-10) · [Python 官方许可](https://docs.python.org/3/license.html)
