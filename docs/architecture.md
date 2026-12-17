# 架构与模块边界

桌面 Qt Widgets 和 Android 原生 Views 共享 C++20 核心。界面提交命令并渲染状态，核心维护消息、会话和传输。发现及帧格式见[协议](protocol.md)。

## 从功能定位代码

| 位置 | 当前职责 |
|---|---|
| core/domain/types.hpp | 公共标识、阈值、文件和摘要工具 |
| core/adapters/auth.cpp | 本地 Ed25519 身份、临时证书、口令认证 |
| core/adapters/discovery.cpp | 枚举本地接口和发现目标 |
| core/adapters/link.cpp | IPv4 监听、发现应答、TLS 流与帧边界 |
| core/adapters/store.cpp | SQLite 历史、回执、待投递索引 |
| core/application/engine.cpp | 串行命令、绑定设备、投递与消息去重 |
| core/application/sessions.cpp | 持续发现、独立加密会话、按设备收发与回执 |
| core/application/transfer.cpp | 原件请求、读写、进度、取消与完整性校验 |
| apps/desktop | Qt Widgets、后台运行时、聊天与导出 |
| apps/android | Kotlin 原生 Views、HandlerThread、文档选择器和 URI |
| bindings/jni | UTF-8 命令、状态和只读文件描述符桥接 |

## 从选文件到保存原件

1. 平台选择器提供路径或 URI。Android 的 `Attachments.kt` 在后台准备预览、小文件临时副本或大文件长期授权。桌面通过 `actions.cpp` 提交路径和预览。
2. `engine.cpp` 生成消息并确定收件设备。`store.cpp` 将消息存入 SQLite，`history` 维护历史和待发状态，`seen` 记录去重信息。一条群发消息只保存一次。
3. `sessions.cpp` 为各个已认证的公钥维护独立会话、队列和传输状态。对端收到卡片后回执，新图片自动请求原图，其他文件点击下载才触发 `transfer.cpp` 读取原件。
4. 接收端写入临时文件，核对长度和摘要后改名并更新记录。启动时清理残留的 `.part`。若改名后、更新数据库前崩溃，可能留下未关联文件。

## 线程和平台边界

桌面运行时和 Android 的 `Native.kt` 分别驱动核心。Android 通过 HandlerThread 串行执行 JNI 命令，主线程更新界面。JSON 状态包含消息和压缩预览，原件经路径或文件描述符读写。历史窗口初始显示最近 60 条，按需向前扩展。

配对码由 Ubuntu 系统密钥环、Windows 凭据管理器或 Android Keystore 保护。Android 的设置页与聊天页共用核心。界面重建不应被当作退出应用。平台差异集中在凭据、路径、URI、窗口和生命周期管理。

## 实现限制

核心串行管理连接和数据库，大批量导入、摘要及读写可能延迟其他消息。当前没有可靠的 Android 后台常驻服务、断点续传或动态带宽调度。Android 重新打开大文件时检查长度，无法识别同长度替换。桌面还会核对修改时间。批量导出目前汇总成功和失败数量，图片预览依赖平台解码器。
