<p align="center">
  <img src="docs/images/app-icon.png" width="88" alt="TUF Light Control icon">
</p>

<h1 align="center">TUF Light Control</h1>

<p align="center">
  一个开关，关掉主机的 Aura 灯光。<br>
  A native Windows on/off switch for ASUS Aura lighting.
</p>

<p align="center">
  <a href="https://github.com/kianbqh/tuf-light-control/releases/latest">下载最新版</a> ·
  <a href="#运行要求">兼容性</a> ·
  <a href="#命令行">命令行</a> ·
  <a href="#english-summary">English</a>
</p>

<p align="center">
  <a href="docs/VALIDATION.md"><img src="docs/images/verified-lighting.png" width="1040" alt="真实控制窗口和单机实测。GameSDK 枚举了内存 8、主板 4、主板灯带 120、显卡 4 个逻辑灯。窗口在 154 毫秒时可见，159 毫秒时开关可用，关闭窗口后 TufLight 进程数为零。"></a>
</p>

[查看原始窗口截图](docs/images/app-window.png) · [查看这台主机的实测记录](docs/VALIDATION.md)

图中每个绿点代表 ASUS GameSDK 在这台 Windows 11 主机上枚举的一个逻辑灯。2026 年 8 月 23 日的测试分别验证了开灯、关灯和退出，关闭窗口后 TufLight 自身的进程数为零；灯光控制依赖本机的 ASUS GameSDK 服务。

想临时关掉机箱灯光时，打开这个小窗口，点一下滑块即可。TUF Light Control 通过本机 ASUS GameSDK 服务控制 Aura 灯光；开灯时归还控制权，让 ASUS 恢复默认灯效。

- **单文件运行**：原生 Win32 C 程序，无需安装 Electron、.NET 或额外运行库。
- **用完即走**：关闭窗口后，TUF Light Control 自身没有后台常驻进程。
- **图形界面与命令行**：可以点击开关，也可以用脚本执行开、关、切换和状态查询。
- **内置服务恢复**：ASUS 服务停止或接口无响应时，可在窗口中请求恢复。
- **兼顾其他灯效程序**：日常开关操作会识别外部 Aura 会话，提示先退出占用程序。

## 下载与使用

从 [GitHub Releases](https://github.com/kianbqh/tuf-light-control/releases/latest) 获取程序。v2.1.0 提供以下文件：

| 文件 | 用途 |
| --- | --- |
| [`TufLight.exe`](https://github.com/kianbqh/tuf-light-control/releases/download/v2.1.0/TufLight.exe) | 便携程序，下载后双击运行 |
| [`TUF-Light-Control-v2.1.0-win-x64.zip`](https://github.com/kianbqh/tuf-light-control/releases/download/v2.1.0/TUF-Light-Control-v2.1.0-win-x64.zip) | 程序、快捷方式安装/卸载脚本与文档 |
| [`SHA256SUMS.txt`](https://github.com/kianbqh/tuf-light-control/releases/download/v2.1.0/SHA256SUMS.txt) | 上述 EXE 和 ZIP 的 SHA-256 校验值 |

双击 `TufLight.exe` 打开窗口。滑块绿色表示开启，灰色表示关闭；当前界面为简体中文。

程序目前未经代码签名，Windows 可能显示未知发布者或 SmartScreen 提示。下载来源和校验文件均在上方 Release 中；可用 `Get-FileHash .\TufLight.exe -Algorithm SHA256` 核对哈希。

### 安装快捷方式

解压 ZIP，进入包含 `dist` 和 `scripts` 的目录，运行：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\Install.ps1
```

程序会复制到 `%LOCALAPPDATA%\Programs\TufLight`，并创建桌面入口，以及开始菜单中的窗口、开灯和关灯快捷方式。只需要开始菜单入口时，在命令末尾添加 `-NoDesktopShortcut`。

卸载时，在解压目录运行：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\Uninstall.ps1
```

卸载脚本会先尝试恢复本工具关闭的灯光；恢复失败时会保留程序和状态标记，方便再次处理。

## 运行要求

- Windows 10 / 11 x64。
- 已安装 ASUS Armoury Crate 相关核心服务，且包含 `GameSDK Service`。
- 至少一个能被本机 ASUS Aura / GameSDK 枚举的主机灯光设备。

仓库已有的实测配置为 **ASUS TUF GAMING Z690-PLUS WIFI D4 + ASUS RTX 3080**，覆盖主板灯光、显卡、Aura RGB 内存和主板 ARGB 灯带 / 风扇。其他机型的兼容性取决于 ASUS 服务能否识别和控制相应设备。

本工具控制主机装饰灯光。电源灯、硬盘灯、主板诊断灯和网口灯等硬件状态指示灯不在控制范围内。

完整硬件与 GUI 验证记录见 [docs/VALIDATION.md](docs/VALIDATION.md)。其中性能数据来自 2026-08-23 的单机测量。

## 命令行

| 参数 | 作用 |
| --- | --- |
| `--gui` | 打开窗口；不带参数时的默认行为 |
| `--off` | 关闭可枚举的主机 Aura 灯光 |
| `--on` | 释放本工具持有的 Aura 会话，恢复默认灯效 |
| `--toggle` | 切换当前灯光状态 |
| `--status` | 查询状态，以消息框和退出码返回结果 |
| `--release` | 强制归还 Aura 控制权；也可能中断其他程序的灯效，仅在主动恢复时使用 |
| `--quiet` | 配合开关或状态命令使用，禁止操作结果和错误消息框 |
| `--help` | 显示帮助；也支持 `-h` 和 `/?` |
| `--version` | 显示版本 |

每次只接受一个动作。未知参数、重复或冲突动作，以及单独使用 `--quiet`，都会返回错误且不会切换灯光。

在 PowerShell 中等待状态查询完成并读取退出码：

```powershell
$result = Start-Process -FilePath .\TufLight.exe -ArgumentList '--status', '--quiet' -Wait -PassThru -WindowStyle Hidden
$result.ExitCode
```

| 退出码 | 含义 |
| --- | --- |
| `0` | 操作成功 |
| `2` | 操作失败或参数无效 |
| `3` | 另一个灯光操作正在进行 |
| `10` | 状态查询：已开启，使用 Aura 默认灯效 |
| `11` | 状态查询：已由本工具关闭 |
| `12` | Aura 当前由外部灯效程序控制 |

## 常见问题

**ASUS 服务停止或接口无响应，滑块不可用？**

点击窗口中的“重新启动 ASUS 服务”。日常开关灯无需管理员权限；启动或重启 ASUS 服务会请求 UAC。若问题反复出现，可通过 Armoury Crate 更新中心更新核心服务。

**提示 Aura 正由其他程序控制？**

先退出游戏灯效或其他 Aura 应用，再尝试切换。`--release` 是主动强制恢复入口，会影响当前 Aura 会话。

**找不到灯光设备？**

先确认 Armoury Crate 能识别目标设备，再检查 Windows 服务中的 `GameSDK Service`。非 ASUS 控制器和部分机型可能不会出现在 GameSDK 枚举中。

**关闭程序后还能保持关灯吗？**

可以，关闭状态由 ASUS 服务保留。ASUS 服务或系统重启后可能恢复默认灯效，此时重新运行本工具关灯即可。

## 工作原理

程序通过 WinHTTP 连接 `127.0.0.1:27339` 上的 ASUS GameSDK REST 接口，不访问互联网或上传遥测。关灯时获取 SDK 会话、枚举设备，并为每个设备写入全黑；开灯时释放会话，由 ASUS LightingService 接管灯效。

状态标记记录在 `%LOCALAPPDATA%\TufLight`，并绑定 GameSDK 进程 ID 与精确创建时间。事务标记用于处理未完成操作和服务重启，避免日常开关误认其他应用持有的会话。实现见 [src/main.c](src/main.c)。

## 从源码构建

准备 x64 MinGW-w64，将 `gcc.exe` 和 `windres.exe` 加入 `PATH`，然后在仓库根目录运行：

```powershell
.\build.ps1 -Clean
```

输出为 `dist\TufLight.exe`。构建使用 C11、`-Os` 和 `-Werror`，关闭 PE 时间戳，运行时仅链接 Windows 系统 DLL。

生成 Release 的 ZIP、便携 EXE 和校验文件：

```powershell
.\scripts\Package-Release.ps1
```

产物写入 `release` 目录。安装、卸载和 GUI 验收脚本位于 `scripts`；GUI 验收中的 `Toggle` 模式会实际切换硬件灯光。版本变化见 [CHANGELOG.md](CHANGELOG.md)。

## 反馈与贡献

欢迎报告兼容机型或提交改进。反馈问题时，请附上 Windows 版本、主板 / 显卡型号、GameSDK Service 版本、复现步骤和窗口中的完整错误文字。

[贡献指南](CONTRIBUTING.md) · [安全问题](SECURITY.md) · [本机验证记录](docs/VALIDATION.md)

## English summary

TUF Light Control is a small native Win32 utility for switching supported ASUS Aura host lighting on or off. Download `TufLight.exe` from [Releases](https://github.com/kianbqh/tuf-light-control/releases/latest), or use the ZIP to install per-user shortcuts. It requires Windows 10/11 x64 and the ASUS GameSDK service installed with Armoury Crate components. The UI is Simplified Chinese.

The application uses the local GameSDK REST API and has no resident process after its window closes. It includes GUI controls, CLI commands and service recovery. Compatibility has been tested on a TUF GAMING Z690-PLUS WIFI D4 system with an ASUS RTX 3080, Aura memory and motherboard ARGB devices; other configurations depend on GameSDK support.

## License

[MIT License](LICENSE) · Copyright © 2026 kianbqh.

This is an independent community project, not affiliated with or endorsed by ASUS. ASUS, TUF, Aura and Armoury Crate are trademarks of their respective owners.
