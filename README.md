# LeftSplit

把 Windows 11 主屏左侧的原生任务栏分成两段。上段保留开始按钮和应用图标，下段保留系统托盘和时钟。两段之间可以直接点击后面的窗口或桌面。打开或关闭应用时，空白区域会随之变化。

## 开始使用

1. 打开 Windows **设置 → 个性化 → 任务栏 → 任务栏行为**，将任务栏位置设为 **左侧**，图标对齐设为 **顶部**。如果系统里没有位置选项，当前版本无法使用 LeftSplit。
2. 运行 `LeftSplit.exe`。程序常驻系统托盘，点击蓝绿两段的图标可打开菜单。找不到图标时，再运行一次程序也能打开菜单。
3. 按需勾选 **自动隐藏** 和 **登录时启动**。启用自动隐藏后，把鼠标移到屏幕最左边即可唤出两段任务栏。鼠标移开且任务栏失去焦点后，约 0.65 秒自动收起。

LeftSplit 仅处理主屏左侧的原生任务栏。它用 Windows UI Automation 读取按钮位置，再用 `SetWindowRgn` 裁出中间的空白。图标太多或无法确定按钮边界时，会保留完整任务栏，避免遮住按钮。自动隐藏会临时调整主屏工作区，让最大化窗口可以用到左侧空间。

## 从源码构建

需要 Windows x64、Visual Studio 2022 或 Build Tools 的“使用 C++ 的桌面开发”组件、Windows SDK，以及 PowerShell 7（`pwsh.exe`）。运行程序需要 Microsoft Visual C++ x64 运行库。在仓库根目录用 PowerShell 执行以下命令。

```powershell
.\build.cmd
Copy-Item .\build\LeftSplit.exe .\LeftSplit.exe
.\LeftSplit.exe
```

可执行文件生成在 `build\` 下。复制到仓库根目录后，就能和 `ShowTaskbar.cmd`、`Stop.cmd` 一起使用。若更换程序路径，先取消“登录时启动”，再从新位置运行并重新勾选。

运行 `.\build.cmd test` 会编译并执行按钮检测、分段布局和边缘唤出测试。测试使用模拟任务栏，不修改当前桌面。

## 控制与恢复

每次传入一个参数，例如 `.\LeftSplit.exe /auto`。

| 参数 | 功能 |
| --- | --- |
| `/auto`、`/always` | 开启自动隐藏或切回常显，并记住选择 |
| `/pause`、`/resume` | 暂停或恢复分割 |
| `/show` | 临时显示任务栏 |
| `/refresh` | 立即重新检测按钮位置 |
| `/exit` | 退出，恢复任务栏形状和工作区 |

任务栏隐藏后找不到入口时，双击 `ShowTaskbar.cmd` 切回常显。如果程序异常退出后任务栏仍不完整，双击 `Stop.cmd` 或执行 `.\LeftSplit.exe /exit` 尝试恢复。退出会保留 Windows 的左侧位置设置。若要停用，先取消“登录时启动”，再选择“退出并取消分割”。
