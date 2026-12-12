# 磁盘与卷生命周期约束

本文只记录卷状态转换规则、文件系统差异边界和挂载操作约束。枚举定义和非法转换清单见 `enums-and-state-machine.md`，IPC 调用约束见 `ipc-interface-guide.md`。

## 状态转换约束

卷状态转换必须经过合法路径，不可跳步：

| 操作 | 必经路径 | 禁止跳转 |
|------|----------|----------|
| 挂载 | UNMOUNTED → CHECKING → MOUNTED | 禁止 UNMOUNTED → MOUNTED |
| 卸载 | MOUNTED → EJECTING → REMOVED | 禁止 MOUNTED → REMOVED |
| 修复 | DAMAGED → DAMAGED_MOUNTED（TryToFix） | 禁止 DAMAGED → MOUNTED |
| 异常拔出 | MOUNTED → BAD_REMOVAL | 无需经过 EJECTING |
| FUSE 卷移除 | → FUSE_REMOVED | FUSE 后端卷的独立移除态 |

状态预更新原则：Mount 前先置 CHECKING，Unmount 前先置 EJECTING。操作失败时回退到操作前状态，不要停留在中间状态。`VolumeState` 状态机转换实现在 disk_manager SA（跨组件）；本仓库 `VolumeCore::SetState` 无生产调用方，对外卷操作经 `IVolumeOperator` 直接执行。

## 磁盘操作按需加载约束

磁盘/卷底层操作（DiskUtils/operator/ScanDevice/SmartReader/DmDevice）经 `DiskManagerLibLoader` 按需加载 `libstorage_disk_mgr_ext.z.so` 后分发（架构见 `architecture.md`）：

- 首次磁盘操作引入 dlopen 时延（毫秒级）；SO 加载成功后驻留不 dlclose（BR-2），非首次调用无开销。
- SO 缺失/损坏/dlsym 失败：接口返回 `E_NOT_SUPPORT`（进程不崩溃），1s 冷却后由下次调用自愈重试——**不要**把 `E_NOT_SUPPORT` 当作「无盘/容量 0」处理，上层须按非 `E_OK` 走失败分支。
- `GetBlockInfoByType`/`GetDiskSize`/`GetDiskPowerCycleCount`/`GetDiskPowerOnHours` 4 处查询接口在 provider 层有 `EnsureLoaded()` 前置门控；`GetDiskSize` 取值为 0 时返回既有 `E_ERR`（保持原语义）。
- exfat/ntfs 的 QOS 挂载分支（`ExtStorageMountForkExec`/`big_writes`）由 `EXTERNAL_STORAGE_QOS_TRANS` 宏门控，该宏在 **storage_disk_mgr_ext 目标**上生效（陷阱见 `constraints-and-traps.md`）。

## 车机外卡操作超时（CDC_STORAGE）

车机（`car_device_enable` → `CDC_STORAGE`）劣质/慢速外卡会让 sgdisk、blkid、fsck 长时间卡在内核 IO 上。`StorageDaemonProvider` 对下表外卡操作改为在分离的 worker 线程执行并限时（`*Timed` 私有静态方法，非车机路径不变），超时一律返回 `E_TIMEOUT_MOUNT`（13601719，与 `IVolumeOperator::Mount` 的 60s 挂载超时同码；Mount 本身不在下表）：

| IPC | 限时 |
|-----|------|
| CreateBlockDeviceNode / DestroyBlockDeviceNode | 5s |
| ReadPartitionTable / ReadMetadata / GetBlockInfoByType | 5s |
| Unmount | 30s |
| Check | 路径校验 5s + 检查与修复合计 60s（同一 worker 内串行） |

- **超时码是跨仓契约**：disk_manager 对 CreateBlockDeviceNode/ReadPartitionTable/ReadMetadata/GetBlockInfoByType 收到 `E_TIMEOUT_MOUNT` 会复位该盘所在的 USB hub 端口（处理细节见 disk_manager 仓 `storage-daemon-adapter.md`）。改超时码必须两仓同步；在这几个接口新增返回该码前须与 disk_manager 对齐。
- **worker 不可中断**：超时后调用方先返回，worker 继续阻塞直到 IO 返回（fsck 等子进程照常跑完）；worker 内的路径与参数校验与原同步路径一致，返回码不变。
- **线程上限**：分离 worker 全局最多 32 个；达到上限时在调用线程同步执行，**不返回超时**——若把上限当超时返回，disk_manager 会复位与本次请求无关的端口。
- **诊断与耗时上报**：ReadPartitionTable/ReadMetadata/Unmount/Check 超时经 `ReturnWithOpDiag` 上报失败诊断；`WrapFuncWithExecRadar` 在 worker 内计时，整次执行超过限时才上报 `StorageRadar::ReportFucBehavior`（`userId=0`，`extraData` 含实际耗时与限时阈值，`ret=E_OK`），耗时含调用方已超时返回之后的部分。`StorageDaemonProvider::GetBlockInfoByType` 的打点覆盖内置盘或外置盘查询及结果序列化，实际执行超过 5s 时在任务结束后上报。

## Netlink 事件约束

Netlink 回调中不可执行阻塞操作（mount、fsck、格式化），必须投递到工作线程后再处理。

## 磁盘类型处理边界

| 类型 | 分区限制 | 格式化限制 | 挂载方式 | 不可折叠进通用路径的规则 |
|------|----------|------------|----------|--------------------------|
| SD_CARD | ≤8 分区（动态读 `/sys/module/mmcblk/parameters/perdev_minors`，典型 8） | 支持 | 内核 mount | 分区/格式化逻辑 |
| USB_FLASH | ≤15 分区（`MAX_SCSI_VOLUMES=15`） | 支持 | 内核 mount | 分区数限制、60s 超时 |
| CD_DVD_BD | 不支持 | 不支持 | `mount -t` 命令（非 FUSE） | 只读、Eject 弹出、刻录/擦除 |
| DATA_DISK_SSD | 同 SCSI 规则 | 支持 | 内核 mount | 数据盘 SSD |
| DATA_DISK_HDD | 同 SCSI 规则 | 支持 | 内核 mount | 数据盘 HDD |

MTP/gphotofs 由独立的 FUSE 守护进程模块（`services/storage_daemon/gphotofs/`）处理，**不**作为 `DiskType` 也**不**经 `VolumeOperatorFactory` 注册。

不要把不同磁盘类型的处理规则折叠进通用路径，每种类型的限制必须保持显式。

## 文件系统差异边界

| 文件系统 | 挂载超时 | fsck 要求 | 特殊约束 |
|------|:------:|------|------|
| ext4 | 60s | 无（`Ext4Operator` 未实现 `Check`，默认 `E_OK`） | SELinux context `u:object_r:mnt_external_file:s0` |
| exFAT | 60s | `fsck.exfat` | `uid/gid` 参数必须设置 |
| NTFS | 60s | `fsck.ntfs`（Check）/ `ntfsfix -d`（Repair） | 不支持格式化 |
| VFAT/FAT32 | 60s | 无（`VfatOperator` 未实现 `Check`） | `uid/gid,dmask=0006,fmask=0007,utf8` |
| HMFS(f2fs) | 60s | `fsck.f2fs -p7`（Check）/ `fsck.f2fs -p1`（Repair） | 内部分区专用，RO 迁移模式 `MOUNT_FLAG_MIGRATION_RO` |
| UDF | 60s | 无 | 只读、光盘刻录（wodim/growisofs/genisoimage） |
| ISO9660 | 60s | 无 | 只读、光盘刻录/校验 |

挂载超时 60s 后必须回退状态并返回 `E_TIMEOUT_MOUNT`，不要停留在 CHECKING。

## 修改前检查

- 卷当前处于什么状态？转换路径是否合法？
- 磁盘类型是什么？是否应用了类型特定限制？
- Netlink 处理是否在工作线程？
- 挂载失败是否回退了状态？

## 测试指引

- 状态转换：`VolumeState` 跳转在 disk_manager SA（跨组件），本仓库通过 `storage_manager_provider_test`、`storagemanagerstub_fuzzer` 及 `disk_manager/test/`（`ext_volume_operator_factory_test` 等）覆盖；非法跳转拒绝必须覆盖
- 磁盘热插拔：需要板侧验证（真实 SD 卡/USB）
- 车机外卡操作超时：`storage_daemon_provider_test` 在车机下编入的 `storage_daemon_provider_cdc_test.cpp`（覆盖范围见 `testing-guide.md`）；劣质卡真实卡死需板侧验证
