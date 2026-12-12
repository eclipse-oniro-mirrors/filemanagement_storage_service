/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <string>
#include <sys/stat.h>
#include <thread>
#include <vector>

#include <gtest/gtest.h>

#include "disk_manager/disk_manager_lib_loader.h"
#include "ipc/storage_daemon_provider.h"
#include "storage_service_errno.h"

void SetCallingUid(int32_t uid);

namespace OHOS {
namespace StorageDaemon {
using namespace testing::ext;

namespace {
constexpr int32_t CDC_CALLER_UID = 1091;
constexpr int32_t DISK_MAJOR = 8;
constexpr int32_t DISK_MINOR = 0;
constexpr int32_t INVALID_MAJOR = -1;
constexpr int32_t INVALID_MINOR = -1;
constexpr uint32_t NODE_MODE = 0600;
constexpr mode_t DIR_MODE = 0771;
constexpr int32_t TABLE_MAX_VOLUME = 4;
constexpr int32_t UNTOUCHED_MAX_VOLUME = -1;
constexpr uint32_t PROVIDER_IO_THREAD_CAP = 32;
constexpr const char *BLOCK_DIR = "/dev/block";
constexpr const char *MOUNT_DIR = "/mnt/data/ut_cdc_mnt";
constexpr const char *DEV_FAST = "/dev/block/ut_cdc_fast";
constexpr const char *DEV_STUCK = "/dev/block/ut_cdc_stuck";
constexpr const char *INVALID_PATH = "/data/ut_cdc_invalid";
constexpr const char *STUCK_MARK = "stuck";
constexpr const char *FAKE_TABLE = "DISK gpt\n";
constexpr const char *UNTOUCHED = "untouched";
constexpr const char *FS_TYPE = "exfat";
constexpr const char *FAKE_UUID = "uuid-cdc";
constexpr const char *FAKE_LABEL = "label-cdc";
constexpr const char *DATA_TYPE = "data";
constexpr const char *EXT_DEV_NAME = "sda";
constexpr const char *EXT_DEV_STUCK = "sdb_stuck";
constexpr const char *EXT_DISK_ID = "disk-8-0";
constexpr auto STUCK_MAX_WAIT = std::chrono::seconds(20);
constexpr auto POLL_INTERVAL = std::chrono::milliseconds(10);
constexpr auto WORKER_EXIT_WAIT = std::chrono::milliseconds(200);

// 假磁盘库状态：worker 线程与用例线程共享，全部字段由 mutex 保护
struct FakeDiskMgr {
    std::mutex mutex;
    std::condition_variable cv;
    bool stuckReleased = true;
    int32_t stuckInFlight = 0;
    int32_t calls = 0;
    int32_t repairCalls = 0;
    int32_t ret = E_OK;
    int32_t checkRet = E_OK;
    int32_t repairRet = E_OK;
    std::string lastPath;
    std::string lastDiskId;
    std::thread::id lastThread;
    std::string uuid;
    std::string type;
    std::string label;
};

FakeDiskMgr &Fake()
{
    static FakeDiskMgr fake;
    return fake;
}

void RecordCall(const std::string &path)
{
    std::lock_guard<std::mutex> lock(Fake().mutex);
    Fake().calls++;
    Fake().lastPath = path;
    Fake().lastThread = std::this_thread::get_id();
}

// 路径含 stuck 时阻塞到 ReleaseStuckAndDrain，模拟卡住的外卡 IO；等待有上限，用例异常时也不会永久挂住
void BlockIfStuck(const std::string &path)
{
    if (path.find(STUCK_MARK) == std::string::npos) {
        return;
    }
    std::unique_lock<std::mutex> lock(Fake().mutex);
    Fake().stuckInFlight++;
    (void)Fake().cv.wait_for(lock, STUCK_MAX_WAIT, [] { return Fake().stuckReleased; });
    Fake().stuckInFlight--;
}

int32_t FakeRet()
{
    std::lock_guard<std::mutex> lock(Fake().mutex);
    return Fake().ret;
}

int32_t FakeCreateBlockDeviceNode(const std::string &devPath, uint32_t mode, int32_t major, int32_t minor)
{
    (void)mode;
    (void)major;
    (void)minor;
    RecordCall(devPath);
    BlockIfStuck(devPath);
    return FakeRet();
}

int32_t FakeDestroyBlockDeviceNode(const std::string &devPath)
{
    RecordCall(devPath);
    BlockIfStuck(devPath);
    return FakeRet();
}

int32_t FakeReadPartitionTable(const std::string &devPath, std::string &output, int32_t &maxVolume)
{
    RecordCall(devPath);
    BlockIfStuck(devPath);
    output = FAKE_TABLE;
    maxVolume = TABLE_MAX_VOLUME;
    return FakeRet();
}

int32_t FakeReadMetadata(const std::string &devPath, std::string &uuid, std::string &type, std::string &label)
{
    RecordCall(devPath);
    BlockIfStuck(devPath);
    std::lock_guard<std::mutex> lock(Fake().mutex);
    uuid = Fake().uuid;
    type = Fake().type;
    label = Fake().label;
    return Fake().ret;
}

int32_t FakeUnmountVolume(const std::string &mountPath, const std::string &fsType, bool force)
{
    (void)fsType;
    (void)force;
    RecordCall(mountPath);
    return FakeRet();
}

int32_t FakeCheckVolume(const std::string &devPath, const std::string &fsType)
{
    (void)fsType;
    RecordCall(devPath);
    std::lock_guard<std::mutex> lock(Fake().mutex);
    return Fake().checkRet;
}

int32_t FakeRepairVolume(const std::string &devPath, const std::string &fsType)
{
    (void)devPath;
    (void)fsType;
    std::lock_guard<std::mutex> lock(Fake().mutex);
    Fake().repairCalls++;
    return Fake().repairRet;
}

std::vector<BlockInfo> MakeBlockInfos(const std::string &diskId)
{
    BlockInfo info {};
    info.diskId = diskId;
    return {info};
}

std::vector<BlockInfo> FakeGetDataDisks()
{
    RecordCall(DATA_TYPE);
    return MakeBlockInfos(DATA_TYPE);
}

std::vector<BlockInfo> FakeGetExternalDisks(const std::string &devName, const std::string &diskId)
{
    RecordCall(devName);
    BlockIfStuck(devName);
    {
        std::lock_guard<std::mutex> lock(Fake().mutex);
        Fake().lastDiskId = diskId;
    }
    return MakeBlockInfos(diskId);
}

const DiskMgrApi *FakeApi()
{
    static const DiskMgrApi api = [] {
        DiskMgrApi fake {};
        fake.CreateBlockDeviceNode = FakeCreateBlockDeviceNode;
        fake.DestroyBlockDeviceNode = FakeDestroyBlockDeviceNode;
        fake.ReadPartitionTable = FakeReadPartitionTable;
        fake.UnmountVolume = FakeUnmountVolume;
        fake.CheckVolume = FakeCheckVolume;
        fake.RepairVolume = FakeRepairVolume;
        fake.ReadMetadata = FakeReadMetadata;
        fake.GetDataDisks = FakeGetDataDisks;
        fake.GetExternalDisks = FakeGetExternalDisks;
        return fake;
    }();
    return &api;
}

void ResetFake()
{
    std::lock_guard<std::mutex> lock(Fake().mutex);
    Fake().stuckReleased = true;
    Fake().calls = 0;
    Fake().repairCalls = 0;
    Fake().ret = E_OK;
    Fake().checkRet = E_OK;
    Fake().repairRet = E_OK;
    Fake().lastPath.clear();
    Fake().lastDiskId.clear();
    Fake().lastThread = std::thread::id();
    Fake().uuid = FAKE_UUID;
    Fake().type = FS_TYPE;
    Fake().label = FAKE_LABEL;
}

void HoldStuckCalls()
{
    std::lock_guard<std::mutex> lock(Fake().mutex);
    Fake().stuckReleased = false;
}

bool WaitStuckInFlight(int32_t expected)
{
    const auto deadline = std::chrono::steady_clock::now() + STUCK_MAX_WAIT;
    while (std::chrono::steady_clock::now() < deadline) {
        {
            std::lock_guard<std::mutex> lock(Fake().mutex);
            if (Fake().stuckInFlight == expected) {
                return true;
            }
        }
        std::this_thread::sleep_for(POLL_INTERVAL);
    }
    return false;
}

// 放行卡住的 worker 并等其退出，保证后续用例开始时 provider 的 worker 计数已归零
void ReleaseStuckAndDrain()
{
    {
        std::lock_guard<std::mutex> lock(Fake().mutex);
        Fake().stuckReleased = true;
    }
    Fake().cv.notify_all();
    (void)WaitStuckInFlight(0);
    std::this_thread::sleep_for(WORKER_EXIT_WAIT);
}

template <typename T>
T ReadFake(T FakeDiskMgr::*field)
{
    std::lock_guard<std::mutex> lock(Fake().mutex);
    return Fake().*field;
}

template <typename T>
void WriteFake(T FakeDiskMgr::*field, const T &value)
{
    std::lock_guard<std::mutex> lock(Fake().mutex);
    Fake().*field = value;
}
} // namespace

/*
 * 车机外卡操作超时用例：DiskManagerLibLoader 的 api_ 换成假 DiskMgrApi 表，worker 内的磁盘调用全部落到
 * 本文件的 Fake*；超时类用例要等满 provider 的 5 秒超时，单条耗时约 5 秒。
 */
class StorageDaemonProviderCdcTest : public testing::Test {
public:
    void SetUp() override
    {
        (void)mkdir(BLOCK_DIR, DIR_MODE);
        (void)mkdir(MOUNT_DIR, DIR_MODE);
        ResetFake();
        auto &loader = DiskManagerLibLoader::GetInstance();
        std::lock_guard<std::mutex> lock(loader.mutex_);
        savedApi_ = loader.api_;
        loader.api_ = FakeApi();
        SetCallingUid(CDC_CALLER_UID);
    }

    void TearDown() override
    {
        ReleaseStuckAndDrain();
        auto &loader = DiskManagerLibLoader::GetInstance();
        std::lock_guard<std::mutex> lock(loader.mutex_);
        loader.api_ = savedApi_;
    }

protected:
    StorageDaemonProvider provider_;
    const DiskMgrApi *savedApi_ = nullptr;
};

/**
 * @tc.name: CreateBlockDeviceNode_CdcSuccess_001
 * @tc.desc: 车机：建节点在 worker 线程执行，校验后的路径下发到磁盘库，结果透传。
 * @tc.type: FUNC
 * @tc.require: NA
 */
HWTEST_F(StorageDaemonProviderCdcTest, CreateBlockDeviceNode_CdcSuccess_001, TestSize.Level1)
{
    EXPECT_EQ(provider_.CreateBlockDeviceNode(DEV_FAST, NODE_MODE, DISK_MAJOR, DISK_MINOR), E_OK);
    EXPECT_EQ(ReadFake(&FakeDiskMgr::calls), 1);
    EXPECT_EQ(ReadFake(&FakeDiskMgr::lastPath), DEV_FAST);
    EXPECT_NE(ReadFake(&FakeDiskMgr::lastThread), std::this_thread::get_id());
}

/**
 * @tc.name: CreateBlockDeviceNode_CdcInvalidDevNum_001
 * @tc.desc: 车机：major 或 minor 越界在 worker 内返回 E_PARAMS_INVALID，不下发建节点。
 * @tc.type: FUNC
 * @tc.require: NA
 */
HWTEST_F(StorageDaemonProviderCdcTest, CreateBlockDeviceNode_CdcInvalidDevNum_001, TestSize.Level1)
{
    EXPECT_EQ(provider_.CreateBlockDeviceNode(DEV_FAST, NODE_MODE, INVALID_MAJOR, DISK_MINOR), E_PARAMS_INVALID);
    EXPECT_EQ(provider_.CreateBlockDeviceNode(DEV_FAST, NODE_MODE, DISK_MAJOR, INVALID_MINOR), E_PARAMS_INVALID);
    EXPECT_EQ(ReadFake(&FakeDiskMgr::calls), 0);
}

/**
 * @tc.name: CreateBlockDeviceNode_CdcTimeout_001
 * @tc.desc: 车机：建节点卡住超过 5 秒返回 E_TIMEOUT_MOUNT，worker 留在后台继续等待。
 * @tc.type: FUNC
 * @tc.require: NA
 */
HWTEST_F(StorageDaemonProviderCdcTest, CreateBlockDeviceNode_CdcTimeout_001, TestSize.Level1)
{
    HoldStuckCalls();
    EXPECT_EQ(provider_.CreateBlockDeviceNode(DEV_STUCK, NODE_MODE, DISK_MAJOR, DISK_MINOR), E_TIMEOUT_MOUNT);
    EXPECT_TRUE(WaitStuckInFlight(1));
}

/**
 * @tc.name: DestroyBlockDeviceNode_CdcResultPassThrough_001
 * @tc.desc: 车机：销毁节点在 worker 线程执行，磁盘库返回的错误码原样透传。
 * @tc.type: FUNC
 * @tc.require: NA
 */
HWTEST_F(StorageDaemonProviderCdcTest, DestroyBlockDeviceNode_CdcResultPassThrough_001, TestSize.Level1)
{
    WriteFake(&FakeDiskMgr::ret, static_cast<int32_t>(E_NON_EXIST));
    EXPECT_EQ(provider_.DestroyBlockDeviceNode(DEV_FAST), E_NON_EXIST);
    EXPECT_EQ(ReadFake(&FakeDiskMgr::lastPath), DEV_FAST);
}

/**
 * @tc.name: ReadPartitionTable_CdcSuccess_001
 * @tc.desc: 车机：读分区表在 worker 线程执行，回填分区表输出与最大卷数。
 * @tc.type: FUNC
 * @tc.require: NA
 */
HWTEST_F(StorageDaemonProviderCdcTest, ReadPartitionTable_CdcSuccess_001, TestSize.Level1)
{
    std::string output;
    int32_t maxVolume = 0;
    EXPECT_EQ(provider_.ReadPartitionTable(DEV_FAST, output, maxVolume), E_OK);
    EXPECT_EQ(output, FAKE_TABLE);
    EXPECT_EQ(maxVolume, TABLE_MAX_VOLUME);
}

/**
 * @tc.name: ReadPartitionTable_CdcTimeout_001
 * @tc.desc: 车机：读分区表卡住超过 5 秒返回 E_TIMEOUT_MOUNT；worker 之后跑完也不回写出参。
 * @tc.type: FUNC
 * @tc.require: NA
 */
HWTEST_F(StorageDaemonProviderCdcTest, ReadPartitionTable_CdcTimeout_001, TestSize.Level1)
{
    HoldStuckCalls();
    std::string output = UNTOUCHED;
    int32_t maxVolume = UNTOUCHED_MAX_VOLUME;
    EXPECT_EQ(provider_.ReadPartitionTable(DEV_STUCK, output, maxVolume), E_TIMEOUT_MOUNT);
    EXPECT_TRUE(WaitStuckInFlight(1));
    ReleaseStuckAndDrain();
    EXPECT_EQ(output, UNTOUCHED);
    EXPECT_EQ(maxVolume, UNTOUCHED_MAX_VOLUME);
}

/**
 * @tc.name: ReadMetadata_CdcSuccess_001
 * @tc.desc: 车机：读元数据在 worker 线程执行，回填 uuid、文件系统类型与卷标。
 * @tc.type: FUNC
 * @tc.require: NA
 */
HWTEST_F(StorageDaemonProviderCdcTest, ReadMetadata_CdcSuccess_001, TestSize.Level1)
{
    std::string uuid;
    std::string type;
    std::string label;
    EXPECT_EQ(provider_.ReadMetadata(DEV_FAST, uuid, type, label), E_OK);
    EXPECT_EQ(uuid, FAKE_UUID);
    EXPECT_EQ(type, FS_TYPE);
    EXPECT_EQ(label, FAKE_LABEL);
}

/**
 * @tc.name: ReadMetadata_CdcEmptyUuid_001
 * @tc.desc: 车机：worker 返回成功但 uuid 为空时沿用原逻辑返回 E_READMETADATA。
 * @tc.type: FUNC
 * @tc.require: NA
 */
HWTEST_F(StorageDaemonProviderCdcTest, ReadMetadata_CdcEmptyUuid_001, TestSize.Level1)
{
    WriteFake(&FakeDiskMgr::uuid, std::string(""));
    std::string uuid;
    std::string type;
    std::string label;
    EXPECT_EQ(provider_.ReadMetadata(DEV_FAST, uuid, type, label), E_READMETADATA);
}

/**
 * @tc.name: ReadMetadata_CdcTimeout_001
 * @tc.desc: 车机：读元数据卡住超过 5 秒返回 E_TIMEOUT_MOUNT；worker 之后跑完也不回写出参。
 * @tc.type: FUNC
 * @tc.require: NA
 */
HWTEST_F(StorageDaemonProviderCdcTest, ReadMetadata_CdcTimeout_001, TestSize.Level1)
{
    HoldStuckCalls();
    std::string uuid = UNTOUCHED;
    std::string type = UNTOUCHED;
    std::string label = UNTOUCHED;
    EXPECT_EQ(provider_.ReadMetadata(DEV_STUCK, uuid, type, label), E_TIMEOUT_MOUNT);
    EXPECT_TRUE(WaitStuckInFlight(1));
    ReleaseStuckAndDrain();
    EXPECT_EQ(uuid, UNTOUCHED);
    EXPECT_EQ(type, UNTOUCHED);
    EXPECT_EQ(label, UNTOUCHED);
}

/**
 * @tc.name: Unmount_CdcSuccess_001
 * @tc.desc: 车机：卸载在 worker 线程执行并下发到磁盘库。
 * @tc.type: FUNC
 * @tc.require: NA
 */
HWTEST_F(StorageDaemonProviderCdcTest, Unmount_CdcSuccess_001, TestSize.Level1)
{
    EXPECT_EQ(provider_.Unmount(MOUNT_DIR, FS_TYPE, false), E_OK);
    EXPECT_EQ(ReadFake(&FakeDiskMgr::calls), 1);
}

/**
 * @tc.name: Unmount_CdcEmptyFsType_001
 * @tc.desc: 车机：fsType 为空在 worker 内返回 E_PARAMS_INVALID，不下发卸载。
 * @tc.type: FUNC
 * @tc.require: NA
 */
HWTEST_F(StorageDaemonProviderCdcTest, Unmount_CdcEmptyFsType_001, TestSize.Level1)
{
    EXPECT_EQ(provider_.Unmount(MOUNT_DIR, "", false), E_PARAMS_INVALID);
    EXPECT_EQ(ReadFake(&FakeDiskMgr::calls), 0);
}

/**
 * @tc.name: Check_CdcAutoRepair_001
 * @tc.desc: 车机：检查需修复且 autoFix 为 true 时在同一 worker 内修复，修复成功返回 E_OK。
 * @tc.type: FUNC
 * @tc.require: NA
 */
HWTEST_F(StorageDaemonProviderCdcTest, Check_CdcAutoRepair_001, TestSize.Level1)
{
    WriteFake(&FakeDiskMgr::checkRet, static_cast<int32_t>(E_VOL_NEED_FIX));
    EXPECT_EQ(provider_.Check(DEV_FAST, FS_TYPE, true), E_OK);
    EXPECT_EQ(ReadFake(&FakeDiskMgr::repairCalls), 1);
}

/**
 * @tc.name: Check_CdcNeedFixWithoutAutoFix_001
 * @tc.desc: 车机：autoFix 为 false 时不修复，返回 E_VOL_NEED_FIX。
 * @tc.type: FUNC
 * @tc.require: NA
 */
HWTEST_F(StorageDaemonProviderCdcTest, Check_CdcNeedFixWithoutAutoFix_001, TestSize.Level1)
{
    WriteFake(&FakeDiskMgr::checkRet, static_cast<int32_t>(E_VOL_NEED_FIX));
    EXPECT_EQ(provider_.Check(DEV_FAST, FS_TYPE, false), E_VOL_NEED_FIX);
    EXPECT_EQ(ReadFake(&FakeDiskMgr::repairCalls), 0);
}

/**
 * @tc.name: Check_CdcRepairFailed_001
 * @tc.desc: 车机：自动修复失败时返回修复错误码。
 * @tc.type: FUNC
 * @tc.require: NA
 */
HWTEST_F(StorageDaemonProviderCdcTest, Check_CdcRepairFailed_001, TestSize.Level1)
{
    WriteFake(&FakeDiskMgr::checkRet, static_cast<int32_t>(E_VOL_NEED_FIX));
    WriteFake(&FakeDiskMgr::repairRet, static_cast<int32_t>(E_VOL_FIX_FAILED));
    EXPECT_EQ(provider_.Check(DEV_FAST, FS_TYPE, true), E_VOL_FIX_FAILED);
    EXPECT_EQ(ReadFake(&FakeDiskMgr::repairCalls), 1);
}

/**
 * @tc.name: Check_CdcEmptyFsType_001
 * @tc.desc: 车机：fsType 为空返回 E_PARAMS_INVALID，不执行检查。
 * @tc.type: FUNC
 * @tc.require: NA
 */
HWTEST_F(StorageDaemonProviderCdcTest, Check_CdcEmptyFsType_001, TestSize.Level1)
{
    EXPECT_EQ(provider_.Check(DEV_FAST, "", true), E_PARAMS_INVALID);
    EXPECT_EQ(ReadFake(&FakeDiskMgr::calls), 0);
}

/**
 * @tc.name: GetBlockInfoByType_CdcDataDisks_001
 * @tc.desc: 车机：type 为 data 时在 worker 线程查询内置盘并序列化返回。
 * @tc.type: FUNC
 * @tc.require: NA
 */
HWTEST_F(StorageDaemonProviderCdcTest, GetBlockInfoByType_CdcDataDisks_001, TestSize.Level1)
{
    std::string blockInfos;
    EXPECT_EQ(provider_.GetBlockInfoByType(DATA_TYPE, "", blockInfos), E_OK);
    EXPECT_EQ(blockInfos, BlockInfo::SerializeVector(MakeBlockInfos(DATA_TYPE)));
}

/**
 * @tc.name: GetBlockInfoByType_CdcExternalDisks_001
 * @tc.desc: 车机：其他 type 在 worker 线程查询外置盘，透传 type 与 diskId 并序列化返回。
 * @tc.type: FUNC
 * @tc.require: NA
 */
HWTEST_F(StorageDaemonProviderCdcTest, GetBlockInfoByType_CdcExternalDisks_001, TestSize.Level1)
{
    std::string blockInfos;
    EXPECT_EQ(provider_.GetBlockInfoByType(EXT_DEV_NAME, EXT_DISK_ID, blockInfos), E_OK);
    EXPECT_EQ(ReadFake(&FakeDiskMgr::lastPath), EXT_DEV_NAME);
    EXPECT_EQ(ReadFake(&FakeDiskMgr::lastDiskId), EXT_DISK_ID);
    EXPECT_EQ(blockInfos, BlockInfo::SerializeVector(MakeBlockInfos(EXT_DISK_ID)));
}

/**
 * @tc.name: GetBlockInfoByType_CdcTimeout_001
 * @tc.desc: 车机：查询外置盘卡住超过 5 秒返回 E_TIMEOUT_MOUNT；worker 之后跑完也不回写 blockInfos。
 * @tc.type: FUNC
 * @tc.require: NA
 */
HWTEST_F(StorageDaemonProviderCdcTest, GetBlockInfoByType_CdcTimeout_001, TestSize.Level1)
{
    HoldStuckCalls();
    std::string blockInfos = UNTOUCHED;
    EXPECT_EQ(provider_.GetBlockInfoByType(EXT_DEV_STUCK, EXT_DISK_ID, blockInfos), E_TIMEOUT_MOUNT);
    EXPECT_TRUE(WaitStuckInFlight(1));
    ReleaseStuckAndDrain();
    EXPECT_EQ(blockInfos, UNTOUCHED);
}

/**
 * @tc.name: ValidatePath_CdcRejectInWorker_001
 * @tc.desc: 车机：路径校验移入 worker 后仍生效，各限时接口收到非法路径返回 E_PARAMS_INVALID，不下发磁盘库。
 * @tc.type: FUNC
 * @tc.require: NA
 */
HWTEST_F(StorageDaemonProviderCdcTest, ValidatePath_CdcRejectInWorker_001, TestSize.Level1)
{
    std::string output;
    int32_t maxVolume = 0;
    std::string uuid;
    std::string type;
    std::string label;
    EXPECT_EQ(provider_.CreateBlockDeviceNode(INVALID_PATH, NODE_MODE, DISK_MAJOR, DISK_MINOR), E_PARAMS_INVALID);
    EXPECT_EQ(provider_.DestroyBlockDeviceNode(INVALID_PATH), E_PARAMS_INVALID);
    EXPECT_EQ(provider_.ReadPartitionTable(INVALID_PATH, output, maxVolume), E_PARAMS_INVALID);
    EXPECT_EQ(provider_.ReadMetadata(INVALID_PATH, uuid, type, label), E_PARAMS_INVALID);
    EXPECT_EQ(provider_.Unmount(INVALID_PATH, FS_TYPE, false), E_PARAMS_INVALID);
    EXPECT_EQ(provider_.Check(INVALID_PATH, FS_TYPE, true), E_PARAMS_INVALID);
    EXPECT_EQ(ReadFake(&FakeDiskMgr::calls), 0);
}

/**
 * @tc.name: RunWithIoTimeout_CdcThreadCapRunInline_001
 * @tc.desc: 车机：后台卡住的 worker 达到 32 个上限后，新调用在调用线程同步执行，不当作超时返回。
 * @tc.type: FUNC
 * @tc.require: NA
 */
HWTEST_F(StorageDaemonProviderCdcTest, RunWithIoTimeout_CdcThreadCapRunInline_001, TestSize.Level1)
{
    HoldStuckCalls();
    std::atomic<uint32_t> timeouts {0};
    std::vector<std::thread> callers;
    for (uint32_t i = 0; i < PROVIDER_IO_THREAD_CAP; ++i) {
        callers.emplace_back([this, &timeouts]() {
            if (provider_.DestroyBlockDeviceNode(DEV_STUCK) == E_TIMEOUT_MOUNT) {
                timeouts++;
            }
        });
    }
    for (auto &caller : callers) {
        caller.join();
    }
    EXPECT_EQ(timeouts.load(), PROVIDER_IO_THREAD_CAP);
    ASSERT_TRUE(WaitStuckInFlight(static_cast<int32_t>(PROVIDER_IO_THREAD_CAP)));
    EXPECT_EQ(provider_.DestroyBlockDeviceNode(DEV_FAST), E_OK);
    EXPECT_EQ(ReadFake(&FakeDiskMgr::lastThread), std::this_thread::get_id());
}
} // namespace StorageDaemon
} // namespace OHOS
