# 模块边界与线程模型

以下是目标目录。第一阶段按用例创建实际代码，避免提前堆放空模块。

| 目录 | 所有权与主要接口 |
|---|---|
| core/domain | Message、Offer、Delivery、Transfer，纯 C++ 转移规则。无平台依赖 |
| core/ports | MessageStore、FileSource、DownloadSink、SecureChannel、DeviceIdentity 抽象 |
| core/application | SendMessage、DispatchPending、AcceptOffer、ExportSelection 等用例，依赖 domain 和 ports |
| core/adapters | SQLite 事务、发现、TLS、消息编解码、传输队列。各自独立子目录 |
| apps/desktop | Qt 对话窗口、消息列表模型、系统文件选择器、软链接实现 |
| apps/android | Compose、ViewModel、系统文档选择器、URI 授权、前台传输生命周期 |
| bindings/jni | 命令与事件转换、句柄生命周期。不得持有 Activity 强引用 |
| tests | domain 单测、协议向量、模拟断线与三设备集成、平台冒烟测试 |
| docs | 需求、设计决策、测试记录和发布操作分别维护 |

## 一次接收的调用路径

界面调用 AcceptOffer(messageId)。应用服务检查卡片归属、连接设备和当前状态，通过 DownloadSink 预留临时文件，再发送请求。传输任务只持有本次会话、文件句柄和取消令牌。校验完成后提交文件和状态，界面订阅结果事件。存储失败要保留可恢复记录，重启时对照临时文件与最终路径修复状态。

## 调度与资源

- UI 线程只呈现状态。领域写操作在单一串行执行器中排序，网络连接由异步 I/O 驱动，复制、图片解码与摘要进入有界工作池。
- JNI 传入描述符时约定复制所有权，原持有者关闭原描述符，核心用 RAII 关闭副本。不可 seek 的内容源按顺序读取，不承诺断点续传。
- 每次连接分配独立会话编号，旧回调不能操作新连接。传输进度最多每秒刷新十次，结束事件立即发送。
- SQLite 分页读取时间线。messages 保存方向、种类、内容和本地顺序。outbox 保存目标公钥标识、状态与重试时间。objects 保存文件引用及引用计数。receipts 按发送设备和消息 ID 唯一。transfers 独立保存接收进度。
- 对 outbox 的状态和目标建索引。配对只查询未定向项及目标匹配的待确认项。副本先暂存、再改名、再提交数据库，崩溃遗留物由启动恢复任务清理。
- 平台层拒绝无法持久授权、来源不在本机或长度不明确的大文件引用，明确提示用户先选本地文件。不能偷偷复制超限文件。文件引用的大小和修改时间只能发现部分变化，严格版本校验需额外读取源文件，M1 测量后确定策略。
