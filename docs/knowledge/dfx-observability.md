# 维测约束（打点/审计/耗时/统计）

本文记录 storage_service 的维测（DFX）硬性约束。日志级别与必打节点见 AGENTS.md「日志必打节点」；日志查看与问题定位命令见 `debugging-guide.md`；本文补充大数据打点、审计日志、耗时上报、看门狗、计数统计五类约束及其代码基准。

**任务分类**：涉及本文档约束的改动属「维测敏感改动」，须跑 fuzz 构建并在工作说明中披露打点变化。

## 维测设施总览

| 设施 | 实现 | 落点/用途 |
|------|------|-----------|
| StorageRadar（大数据打点） | `services/storage_daemon/utils/storage_radar.cpp` | HiSysEvent（domain `FILEMANAGEMENT`）：FAULT `FILE_STORAGE_MANAGER_FAULT`/`FILE_STORAGE_FAULT`/`FILE_STORAGE_STATUS_FAULT`、STATISTIC `FILE_STORAGE_MANAGER_STATISTIC`/`FILE_STORAGE_STATUS_STATISTIC`、BEHAVIOR `FILE_BACKUP_EVENTS`（常量名 `FILE_STORAGE_BEHAVIOR_EVENTS`）。查询 `hisysevent -l` 过滤 `FILEMANAGEMENT` |
| 耗时上报 | `StorageRadar::ReportDuration`（storage_radar.cpp:508） | 返回耗时串供日志打印；超阈值自动上报 behavior 事件 + 审计 |
| 审计日志 | `HiAudit`（`services/storage_daemon/utils/hi_audit.cpp`） | 本地 CSV `/data/log/hiaudit/storagedaemon/storagedaemon_audit.csv`；单行 2KB、单文件 3MB 滚动 zip、保留 10 个 |
| 计数统计 | `StorageStatisticRadar` + `SetUserStatistics` | `/data/service/el1/public/storage_daemon/radar/StorageStatisticFile.json`，每用户 12 类成功/失败计数，随 `ReportStatistics` 上报 STATISTIC 事件 |
| 看门狗 | `StorageXCollie`（storage_xcollie.cpp:20，封装 XCollie） | IPC 处理函数限时：`LOCAL_TIME_OUT_SECONDS=10`/`USER_OPERATE_OUT_SECONDS=30`/`KEY_OPERATE_OUT_SECONDS=60`（storage_daemon_provider.cpp:72-74） |
| C 侧打点 | `RADAR_REPORT(path, reason, errorCode)`（libfscrypt/src/storage_radar_c.h:31） | `ReportSetPolicyResult` 带 `__FUNCTION__`/`__LINE__` 上报 FAULT；用于 key_control.c 等纯 C 模块 |
| 车机限时 worker | `RunWithIoTimeout`/`WrapFuncWithExecRadar`（storage_daemon_provider.cpp:252/281） | CDC_STORAGE 外卡操作超时保护 + worker 全程耗时超时上报（见 `disk-volume-lifecycle.md`） |

## 硬性约束

### C1：HUKS/FBE 接口调用——错误日志 + 耗时 + 大数据三件套

调用 HUKS（含 HDI 三段式、GenHuksOptionParam 等）和 FBE（fbex ioctl）接口，除错误日志外必须打耗时并上报大数据。基准实现：

- `FBEX::InstallEL5KeyToKernel`（crypto/src/fbex.cpp:212）：`open`/`ioctl` 两阶段分别 `RecordCurrentTime` → `ReportDuration`；失败时 `StorageRadar::ReportFbexResult` 上报 FAULT（extraData 含 errno、userId）；open 失败上报 `InstallEL5KeyToKernel::open`。
- `HuksMaster::HuksHalTripleStage`（crypto/src/huks_master.cpp:706）：HUKS INIT/FINISH 两阶段分别 `ReportDuration("HUKS: INIT"/"HUKS: FINISH")`；参数构造失败（`GenHuksOptionParam` 各分支）也 `ReportHuksResult` 上报（huks_master.cpp:681/691/698）。

要点：

1. 耗时打点模式固定为三步：调用前 `auto startTime = StorageRadar::RecordCurrentTime();` → 调用后 `auto delay = StorageRadar::ReportDuration("TAG", startTime[, threshold][, userId]);` → `LOGI("SD_DURATION: TAG: ... delay time=%{public}s", delay.c_str())`。TAG 全大写、带模块前缀（如 `FBEX: INSTALL EL5 KEY TO KERNEL`、`HUKS: INIT`）。
2. 长流程按内核/外部调用阶段分段计时（EL3/EL4/EL5 各一段，见 storage_daemon.cpp:1065-1099），不得只报一个总时长。
3. 外部 SA（IAM 等）同规则：`IamClient::GetSecureUid/GetSecUserInfo`（crypto/src/iam_client.cpp:111/159）失败 `ReportIamResult` + 耗时 `ReportDuration`。

### C2：关键接口开始/结束上报审计日志

关键 IPC 接口在业务调用前 `HiAudit::GetInstance().WriteStart(funcName, extend)`、调用后 `WriteEnd(funcName, ret[, extend])`，ret 决定审计行 SUCCESS/FAIL。基准：

- Daemon 侧 `StorageDaemonProvider`：`StartUser`（storage_daemon_provider.cpp:686/699）、`StopUser`、`PrepareUserDirs`、`DestroyUserDirs`、`InitGlobalKey`、`GenerateUserKeys`、`UpdateUserAuth`、`ActiveUserKey`、`InactiveUserKey`、`UpdateKeyContext`、`LockUserScreen`、`UnlockUserScreen`、`DecryptEl5UserKey`、`GenerateAppkey`、`DeleteAppkey` 等。
- 位置：`WriteStart` 放在权限/参数校验通过之后、业务调用之前；`WriteEnd` 必须带业务返回值。funcName 两个调用点字符串必须一致，否则审计无法配对。
- detach 线程/长循环同样包裹：`ActiveUserKey` 的 Restorecon/CleanOrphanNode 后台线程（storage_daemon.cpp:1136-1149）、`KeyBackup` 各 while 循环（crypto/src/key_backup.cpp）、`QuotaManager::ParseConfigFile`（quota/quota_manager.cpp:361）、`UserManager::PrepareUserDirsForUpdate`（user/src/user_manager.cpp:87）。
- `RecordFunctionResult` 上报 FAULT 时会自动附带一条审计（storage_radar.cpp:443），FAULT 打点无需重复写审计。

### C3：接口调用失败但未处理错误码——必须补打点

失败被吞掉（降级继续、仅返回默认值、`(void)` 忽略返回值、`use default` 分支）而未转成具体错误码上报的路径，必须上报大数据打点，否则静默失败无法定位。例：`IamClient` 回调失败走 `use default`（iam_client.cpp:107-109/155-157）属降级路径，该类路径须有 radar 事件记录降级原因；新增代码不得只打 LOGE 不打点。

### C4：外部接口调用失败——全部上报大数据打点

跨进程/跨模块外部依赖调用失败，一律走对应 `StorageRadar::Report*`（均落 FAULT `FILE_STORAGE_MANAGER_FAULT`，`toCallPkg` 标记被调方）：

| 外部依赖 | 打点函数（toCallPkg） | 示例 |
|----------|----------------------|------|
| HUKS | `ReportHuksResult`（huks） | huks_master.cpp:681 |
| FBEX 内核接口 | `ReportFbexResult`（fbex） | fbex.cpp:226/253 |
| user_auth（IAM） | `ReportIamResult`（iam） | iam_client.cpp:100/149 |
| os_account | `ReportOsAccountResult`（os_account） | storage_daemon_communication.cpp:198/417-430 |
| tee_client | `ReportTEEClientResult`（tee_client） | recover_manager.cpp:79-418（TEEC_InvokeCommand 等） |
| el5_file_key_manager | `ReportEl5KeyMgrResult` | key_manager.cpp:2085-2170（GenerateAppkey/DeleteAppkey） |
| bundle_mgr | `ReportBundleMgrResult`（bundle_mgr） | storage_manager/storage/src/storage_status_manager.cpp:326-352 |
| MTP/gphoto 库 | `ReportMtpResult` | mtp/src/mtp_device_manager.cpp:85 等 |
| 内核 keyring | `ReportKeyRingResult` | key 挂载/卸载 |
| Daemon↔Manager IPC | `ReportUserManager`（含 `XXX::Connect` 连接失败） | storage_daemon_communication.cpp:89-174 |
| 用户/密钥主流程 | `ReportUserKeyResult`/`ReportActiveUserKey`/`ReportUpdateUserAuth`/`ReportUserManager` | storage_daemon.cpp:1062-1092 |
| 空间统计 | `ReportGetStorageStatus`/`ReportSpaceRadar`/`ReportStorageStatusRadar`/`ReportBundleMgrResult` | storage_manager 侧 |
| 无专属函数的其它失败 | `ReportCommonResult`/`ReportFucBehavior` | — |

新增外部依赖时若表中无对应函数，优先复用 `ReportCommonResult`，不得静默。

### C5：文件内核接口失败必打 errno

`open/read/write/ioctl/mkdir/unlink/rmdir/stat/close/mount/umount2` 等失败日志必须带 `errno`。基准：

- ioctl 失败同时打返回值和 errno：fbex.cpp:249（`ret: 0x%{public}x, errno: %{public}d`）、key_control.c:107。
- errno 必须在失败调用后立即保存到局部变量（`int tmpErrno = errno;`，fbex.cpp:238），防止后续调用（close/LOGE 内部）覆盖 errno。
- `write` 须校验部分写（`ret != len` 即失败，hi_audit.cpp:223-225）。
- 递归/批量删除每个失败分支都带 errno：`FileUtils::RmDirRecurse`（utils/file_utils.cpp:297-336）。
- C 模块（key_control.c）同规则，并在 `FS_IOC_SET_ENCRYPTION_POLICY` 失败时额外 `RADAR_REPORT`（key_control.c:95/105）。
- errno 属非敏感信息，可同时进 extraData（如 fbex.cpp:251-252）供大数据侧分析。

### C6：日志格式与脱敏约定

- 分层前缀 `[LN:模块名]`：L1 SA/IPC 入口（StorageDaemonProvider/StorageDaemon）、L2 业务管理（UserManager/MountManager/QuotaManager）、L3/L4 密钥与恢复（KeyManager/BaseKey/KeyBackup/IamClient）、L6 FscryptExt、L7 FBEX 内核层、L8 HUKS/FileUtils/OpenSSL。新代码沿用所在模块既有前缀，勿新造层级。
- 入口/出口标记：`>>> ENTER <<<`（带关键参数）、`<<< EXIT SUCCESS <<<` / `<<< EXIT FAILED <<<`（带 ret/errno），grep 友好。
- 耗时日志统一前缀 `SD_DURATION: <TAG>: delay time = ...`（与 ReportDuration 的 TAG 一致）。
- 敏感信息禁止打印（AGENTS.md 已约束）：密钥内容、authToken、secret 只打长度/空标志（如 `tokenEmpty=%{public}d, secretEmpty=%{public}d`，storage_daemon.cpp:1110）；radar 的 `extraData` 只放 errno/size/ret/userId 等非敏感值。
- 对外路径类参数脱敏：失败日志用 `GetAnonyString(path)`（storage_daemon_provider.cpp:665，定义 utils/file_utils.h:107）。

### C7：耗时阈值选用

- 默认 `DEFAULT_DELAY_TIME_THRESH = 20ms`（storage_radar.h:25），适用一般内核/文件操作。
- 用户级关键路径（START USER、ACTIVE EL2-EL5 等）用 `DELAY_TIME_THRESH_HIGH = 50ms`（storage_radar.h:26）。
- `ReportDuration` 未超阈值时只返回耗时串（日志仍要打），超阈值才上报 behavior 事件 + 审计。新增打点按路径敏感度选阈值，不得随意调大现有阈值（会漏报）。
- 车机 `WrapFuncWithExecRadar` 以入参 timeoutSec 为阈值，worker 全程耗时（含调用方已返回后）超时才上报（storage_daemon_provider.cpp:289-296）。

### C8：看门狗（XCollie）配对

IPC 处理函数内 `StorageXCollie::SetTimer("storage:XXX", 秒数)` 与 `CancelTimer(timerId)` 必须严格配对（含提前 return 路径）；超时档位按操作类型选 10/30/60s（C2 列表各方法为基准）。`"storage:"` 前缀保持统一。

### C9：计数统计落盘

- 用户/密钥关键流程成功失败须计数：`SetUserStatistics(userId, KEY_LOAD_SUCCESS/...)`（storage_daemon_provider.cpp:515，共 12 类 `RadarStatisticInfoType`），随 `ReportStatistics` 上报 STATISTIC 并写 `StorageStatisticFile.json`。
- 统计落盘由 `isNeedUpdateRadarFile_` 标记驱动、在统一出口刷新（storage_daemon_provider.cpp:610-616），业务代码只置标记，勿自行写统计文件。
- 崩溃后经 `ReadStatisticFile` 恢复累计值，勿绕过该机制重置。

### C10：打点自身不阻塞业务、失败要可见

- radar/审计/统计均为 fail-open：上报失败仅 `LOGE("StorageRadar ERROR, res:%{public}d")`，不影响业务返回值（storage_radar.cpp:444-448）。
- 但打点调用不得被 `(void)` 吞掉结果之外的错误——Report* 内部失败已有 LOGE，业务侧禁止删除该日志链。
- 打点在持锁路径上只做参数组装与写事件，禁止在打点内再做 IPC/重 IO。

### C11：事件枚举与 C/C++ 双侧同步

`BizScene`/`BizStage`（C++，storage_radar.h:32-103）与 C 侧副本（storage_radar_c.h:33-53，含 `BIZ_STAGE_SET_POLICY=72`）各自维护、值必须不冲突；新增 stage 两边同步。事件名（`FILE_STORAGE_MANAGER_FAULT` 等）为大数据侧契约，不得改名；`RadarParameter` 字段名（ORG_PKG/FUNC/BIZ_SCENE/BIZ_STAGE/KEY_ELX_LEVEL/TO_CALL_PKG/FILE_STATUS/ERROR_CODE/STAGE_RES/BIZ_STATE）为固定表结构。

### C12：Manager 侧同规则覆盖

- `StorageManagerProvider` 每个 IPC 方法 Begin/End `ReportFucBehavior`，失败分支叠加 `ReportUserManager`/`ReportGetStorageStatus`（storage_manager/ipc/src/storage_manager_provider.cpp:208-1173）。
- Manager→Daemon IPC 连接失败打点：`StorageDaemonCommunication::PrepareAddUser::Connect` 等（storage_manager/storage_daemon_communication/src/storage_daemon_communication.cpp:89-174）。
- 空间/监控上报走 `dfx_report/storage_dfx_reporter.cpp`，勿绕过。

## 打点模板

错误打点（外部依赖失败）：

```cpp
int32_t ret = SomeExternalCall(...);
if (ret != E_OK) {
    LOGE("[L2:MyMgr] Func: <<< EXIT FAILED <<< ret=%{public}d", ret);
    StorageService::StorageRadar::ReportCommonResult("MyMgr::Func", ret, userId,
        "detail=..., errno=" + std::to_string(errno));   // extraData 只放非敏感值
    return ret;
}
```

耗时打点（内核/加密操作）：

```cpp
auto startTime = StorageService::StorageRadar::RecordCurrentTime();
int32_t ret = KernelOrHuksCall(...);
if (ret != E_OK) { /* C1/C4 错误打点 */ }
auto delay = StorageService::StorageRadar::ReportDuration("MYTAG: OP NAME", startTime,
    StorageService::DEFAULT_DELAY_TIME_THRESH, userId);
LOGI("SD_DURATION: MYTAG: OP NAME: delay time=%{public}s", delay.c_str());
```

审计打点（关键接口）：

```cpp
HiAudit::GetInstance().WriteStart("FuncName", "userId: " + std::to_string(userId));
int32_t ret = RealWork(...);
HiAudit::GetInstance().WriteEnd("FuncName", ret);
```

## 修改前检查

1. 新增外部依赖调用：失败路径是否都有对应 `Report*`（C4 表）？
2. 新增 HUKS/FBE/内核接口调用：是否 ReportDuration + SD_DURATION + 失败 FAULT 三件套（C1/C5）？
3. 新增/修改关键 IPC 方法：WriteStart/WriteEnd 是否配对且 funcName 一致（C2）？XCollie 是否配对（C8）？
4. 是否存在失败被吞的降级路径未打点（C3）？
5. 打点是否携带敏感信息（C6）？阈值是否沿用基准（C7）？
6. 是否改了事件名/枚举值/字段名（C11，大数据契约）？
