<p align="center">
  <img src="docs/images/app-icon.png" width="112" alt="TUF Light Control icon">
</p>

<h1 align="center">TUF Light Control</h1>

<p align="center">
  Ultra-lightweight native Windows switch for ASUS Aura host lighting.<br>
  面向 ASUS Aura 主机灯光的极轻量 Windows 开关。
</p>

<p align="center">
  <a href="https://github.com/kianbqh/tuf-light-control/releases/latest"><img alt="Release" src="https://img.shields.io/github/v/release/kianbqh/tuf-light-control"></a>
  <img alt="Windows x64" src="https://img.shields.io/badge/Windows-x64-0078D4?logo=windows">
  <img alt="Native Win32" src="https://img.shields.io/badge/Native-Win32-5C2D91">
  <a href="LICENSE"><img alt="License" src="https://img.shields.io/badge/license-MIT-green"></a>
</p>

![TUF Light Control window](docs/images/app-window.png)

## 它解决什么问题

Armoury Crate 很完整，但为了临时关闭机箱灯光而启动整套控制中心并不轻便。TUF Light Control 提供一个专注于“开 / 关”的原生 Win32 小窗口：

- 单个 EXE，无 Electron、.NET 或附带 DLL；
- 窗口通常约 150 ms 可见；
- 关闭窗口后没有 TUF Light Control 常驻进程；
- 通过 ASUS 本机 GameSDK 控制主板、显卡、内存和 ARGB 灯带；
- ASUS 服务停止或接口无响应时，窗口提供一键恢复，不再直接显示 `Windows error 12029`；
- 检测到其他 Aura 程序正在控制灯光时不会强行抢占。

> 当前界面语言为简体中文。项目只控制 ASUS Aura 枚举到的主机装饰灯；电源灯、硬盘灯、主板诊断灯和网口灯等硬件状态指示灯不在控制范围内。

## 运行要求

- Windows 10 / 11 x64；
- 已安装 ASUS Armoury Crate 相关核心服务；
- `GameSDK Service` 存在且支持本机 Aura 设备；
- 至少一个受支持的主机灯光设备。

已实测环境：

- ASUS TUF GAMING Z690-PLUS WIFI D4；
- ASUS RTX 3080；
- Aura RGB 内存；
- 主板 ARGB 灯带 / 风扇。

其他 ASUS Aura 机型欢迎测试反馈，但尚不能保证全部兼容。完整本机验证记录见 [docs/VALIDATION.md](docs/VALIDATION.md)。

## 下载与使用

### 便携运行

1. 从 [Releases](https://github.com/kianbqh/tuf-light-control/releases/latest) 下载 `TufLight.exe`；
2. 双击运行；
3. 点击滑块：绿色为开启，灰色为关闭。

### 安装快捷方式

下载并解压 `TUF-Light-Control-v2.1.0-win-x64.zip`，然后在解压目录执行：

```powershell
powershell -ExecutionPolicy Bypass -File .\scripts\Install.ps1
```

这会安装到当前用户的 `%LOCALAPPDATA%\Programs\TufLight`，并创建桌面及开始菜单快捷方式。卸载：

```powershell
powershell -ExecutionPolicy Bypass -File .\scripts\Uninstall.ps1
```

本项目目前没有代码签名证书，因此 Windows 可能显示“未知发布者”或 SmartScreen 提示。请只从本仓库 Release 下载，并用同一 Release 中的 `SHA256SUMS.txt` 校验文件。

## 命令行

| 参数 | 作用 |
| --- | --- |
| `--gui` | 打开窗口，默认行为 |
| `--off` | 关闭可枚举的主机 Aura 灯光 |
| `--on` | 释放本工具持有的会话，恢复默认灯效 |
| `--toggle` | 切换当前状态 |
| `--status` | 查询状态 |
| `--release` | 明确归还 Aura 控制权，仅用于恢复 |
| `--quiet` | 与一个明确命令组合，禁止消息框 |
| `--version` | 显示版本 |

未知参数、冲突参数或单独使用 `--quiet` 都会返回错误，并且不会改变灯光。

退出码：`0` 成功、`2` 错误或参数无效、`3` 另一个操作正在进行、`10` 已开启、`11` 已关闭、`12` 由外部 Aura 程序控制。脚本查询状态时可使用 `--status --quiet`。

## 工作原理与安全边界

程序仅连接 ASUS 在 `127.0.0.1:27339` 暴露的本地 GameSDK REST 接口，不访问互联网、不上传遥测数据。关灯流程为：

1. 确认当前 Aura 状态和本机服务身份；
2. 写入原子事务标记；
3. 取得 SDK 控制权并枚举设备；
4. 按每个设备一次的直接应用请求写入全黑；
5. 记录与 GameSDK 进程 ID、精确创建时间绑定的关闭状态。

开灯时会归还控制权，由 ASUS LightingService 恢复用户原有灯效。服务重启或状态标记不可信时，程序不会误释放其他应用的 Aura 会话。

为了在应用退出后继续保持全黑，Aura SDK 会话由 ASUS 服务保留；TUF Light Control 自身不会驻留。服务或系统重启后，ASUS 可能恢复默认灯效，此时重新运行并关闭即可。

## 常见问题

### 滑块不可用，提示 ASUS 服务停止或接口无响应

点击窗口中的“重新启动 ASUS 服务”。只有这一恢复操作会请求 UAC。随后建议在 Armoury Crate 的更新中心更新核心服务。

### 提示 Aura 正由其他程序控制

先退出游戏灯效、Armoury Crate 动态效果或其他 Aura 应用，再重试。程序不会默认抢占外部会话。

### 找不到灯光设备

确认 Armoury Crate 能识别这些设备，并检查 Windows 服务中的 `GameSDK Service`。不同主板或非 ASUS 控制器可能不会出现在 GameSDK 枚举中。

## 从源码构建

需要 x64 MinGW-w64 的 `gcc.exe` 和 `windres.exe`：

```powershell
.\build.ps1 -Clean
```

输出为 `dist\TufLight.exe`。构建使用 C11、`-Os`、`-Werror`，并关闭 PE 实时时间戳；相同源码与工具链会生成相同哈希。运行时仅依赖 Windows 系统 DLL。

生成 GitHub Release 使用的 ZIP、便携 EXE 和 SHA-256 文件：

```powershell
.\scripts\Package-Release.ps1
```

主要目录：

```text
src/                 Win32 C 源码、manifest 与图标资源
scripts/             安装、卸载和 GUI 验收脚本
assets/              原始图标资产
docs/VALIDATION.md   本机验证与故障分析记录
```

## 贡献与反馈

提交问题时，请附上 Windows 版本、主板 / 显卡型号、GameSDK Service 版本、复现步骤，以及窗口中显示的完整错误文字。请勿上传账号令牌、个人路径或其他敏感日志。

贡献指南见 [CONTRIBUTING.md](CONTRIBUTING.md)，安全问题见 [SECURITY.md](SECURITY.md)。

## English summary

TUF Light Control is a tiny native Win32 utility that turns supported ASUS Aura host lighting on or off through the local ASUS GameSDK service. It is distributed as a single x64 executable, opens quickly, has no resident TUF Light Control process after the window closes, avoids stealing external Aura sessions, and provides an in-app recovery path for a stopped or unresponsive GameSDK service. The current UI is Simplified Chinese.

## License

[MIT](LICENSE). This is an independent community project and is not affiliated with or endorsed by ASUS. ASUS, Aura and Armoury Crate are trademarks of their respective owners.
