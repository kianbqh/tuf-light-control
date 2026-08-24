## TUF Light Control v2.1.0

首个公开版本：一个轻量、快速、无需自身后台常驻的 ASUS Aura 主机灯光开关。

### 功能

- 原生 Win32 单文件程序，仅约 168 KiB；
- 类似系统设置的图形滑块，一键关闭或恢复主机 Aura 灯光；
- 已实测主板、ASUS 显卡、RGB 内存和主板 ARGB 设备；
- 提供 `--on`、`--off`、`--toggle`、`--status` 和 `--release` 命令行接口；
- ASUS GameSDK Service 停止或无响应时，可从窗口请求恢复；
- 关闭窗口后零个 TUF Light Control 常驻进程；
- 无遥测，仅访问本机 ASUS GameSDK 接口。

### 系统要求

- Windows 10 / 11 x64；
- 已安装 ASUS Armoury Crate 相关核心服务；
- `GameSDK Service` 正常安装；
- 至少一个能被 ASUS Aura / GameSDK 枚举的灯光设备。

### 下载

- `TufLight.exe`：便携单文件；
- `TUF-Light-Control-v2.1.0-win-x64.zip`：包含便携程序、安装/卸载脚本和文档；
- `SHA256SUMS.txt`：两项下载文件的 SHA-256 校验值。

当前界面与快捷方式为简体中文。发布文件未经商业代码签名，Windows 可能显示未知发布者；请从本仓库 Release 下载并核对 SHA-256。

### 已测试硬件

- ASUS TUF GAMING Z690-PLUS WIFI D4；
- ASUS RTX 3080；
- Aura RGB 内存；
- 主板 ARGB 灯带与风扇。

其他 Aura 设备可能兼容，但尚未逐一验证。

> 本项目是非官方社区工具，与 ASUS 无隶属或背书关系。ASUS、TUF、Aura 和 Armoury Crate 是其各自所有者的商标。
