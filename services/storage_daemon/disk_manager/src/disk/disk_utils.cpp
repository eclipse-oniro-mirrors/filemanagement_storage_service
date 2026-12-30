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

#include <algorithm>
#include <charconv>
#include <climits>
#include <cinttypes>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fstream>
#include <future>
#include <libgen.h>
#include <regex>
#include <thread>
#include <sstream>

#include "disk_manager/disk/disk_utils.h"

#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <sys/xattr.h>
#include <scsi/sg.h>
#include <unistd.h>
#include <linux/cdrom.h>
#include "storage_service_errno.h"
#include "securec.h"
#include "storage_service_log.h"
#include "disk_manager/disk/disk_common_utils.h"
#include "utils/file_utils.h"
#include "utils/storage_radar.h"
#include "utils/string_utils.h"
#include "utils/volume_op_diag.h"

namespace OHOS {
namespace StorageDaemon {


constexpr int32_t MTP_QUERY_RESULT_LEN = 10;
constexpr const char *MTP_PATH_PREFIX = "/mnt/data/external/mtp";
#define STORAGE_MANAGER_IOC_CHK_BUSY _IOR(0xAC, 77, int)

constexpr const char *BLOCK_DEVICE_PREFIX = "/dev/block/";
constexpr const char *SGDISK_PATH = "/system/bin/sgdisk";
constexpr const char *SGDISK_DUMP_CMD = "--ohos-dump";
constexpr int32_t PATH_MAX_LEN = 4096;
constexpr int32_t DEVICE_MAJOR_MIN = 0;
constexpr int32_t DEVICE_MAJOR_MAX = 4095;
constexpr int32_t DEVICE_MINOR_MIN = 0;
constexpr int32_t DEVICE_MINOR_MAX = 1048575;
constexpr int32_t WAIT_THREAD_TIMEOUT_S = 60;
constexpr int32_t CDB_ALLOCATION_LENGTH_HIGH = 7;
constexpr int32_t CDB_ALLOCATION_LENGTH_LOW = 8;
constexpr int32_t READ_DISC_INFO_OPCODE = 0x51;
constexpr uint8_t DISC_STATUS_RESTRICTED_OVERWRITE = 3;
constexpr uint8_t DISC_STATUS_COMPLETE = 2;
constexpr int32_t E_INCREMENTAL_BURN_NOT_SUPPORTED = 13601833;
constexpr uint8_t GET_CAPACITY_CMD_BUF_LEN = 16;
constexpr uint8_t GET_CAPACITY_DATA_BUF_LEN = 48;
constexpr uint8_t GET_DVD_USED_CAPACITY_CMD_LEN = 10;
constexpr uint8_t GET_DVD_USED_CAPACITY_DATA_LEN = 8;
constexpr uint8_t BYTE_SHIFT_24 = 24;
constexpr uint8_t BYTE_SHIFT_16 = 16;
constexpr uint8_t BYTE_SHIFT_8 = 8;
constexpr uint8_t BYTE_MASK = 0xff;
constexpr uint8_t LAST_LBA_BYTE_0 = 0;
constexpr uint8_t LAST_LBA_BYTE_1 = 1;
constexpr uint8_t LAST_LBA_BYTE_2 = 2;
constexpr uint8_t LAST_LBA_BYTE_3 = 3;
constexpr uint8_t BLOCK_SIZE_BYTE_0 = 4;
constexpr uint8_t BLOCK_SIZE_BYTE_1 = 5;
constexpr uint8_t BLOCK_SIZE_BYTE_2 = 6;
constexpr uint8_t BLOCK_SIZE_BYTE_3 = 7;
constexpr int32_t FORMAT_PARTITION_TIMEOUT_S = 5 * 60;
constexpr int32_t PARTITION_HMFS_VALID = 2;
constexpr int32_t E_DISC_TYPE_NOT_SUPPORTED = 13601831;
constexpr int32_t E_DISC_CLOSE_NOT_SUPPORTED = 13601832;
constexpr int32_t E_FILE_TOO_LARGE = 13601807;
constexpr int64_t ISO9660_MAX_FILE_SIZE = 4LL * 1024 * 1024 * 1024;
constexpr size_t UDF_VERSION_PREFIX_LEN = 3;
constexpr int32_t UDF_VERSION_PART_INVALID = -1;
constexpr int32_t UDF_VERSION_PART_MAX = 1000;
constexpr int32_t UDF_VERSION_DECIMAL_BASE = 10;
constexpr int32_t UDF_SUPPORTED_MAJOR_VERSION = 1;
constexpr int32_t UDF_SUPPORTED_MAX_MINOR_VERSION = 2;
constexpr const char *VOL_TMP_PERCENT_PATH = "/data/local/vol_tmp/percent";
#define FDSAN_TAG 1
const uint64_t NEW_TAG = static_cast<uint64_t>(0xD004301) << 32 | FDSAN_TAG;

const std::map<std::string, std::string> formatTypeMap_ = {
    {"exfat", "mkfs.exfat"},
    {"vfat", "newfs_msdos"},
    {"ext4", "mke2fs"},
};

static const std::vector<SealCapableEntry> SEAL_CAPABLE_TABLE = {
    {"CD-R", false, false},
    {"CD-RW", false, false},
    {"DVD-R", true, false},
    {"DVD+R", true, false},
    {"DVD-RW", false, true},
};

static std::string TrimString(const std::string &str)
{
    size_t start = str.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) {
        return "";
    }
    size_t end = str.find_last_not_of(" \t\r\n");
    return str.substr(start, end - start + 1);
}

static bool ParseKeyValuePair(const std::string &key, const std::string &value, BurnOptions &options)
{
    if (value.empty()) {
        LOGE("[L3:DiskUtils] ParseBurnOptions: %{public}s is empty.", key.c_str());
        return false;
    }
    if (key == "diskName") {
        options.diskName = value;
        return true;
    }
    if (key == "burnPath") {
        options.burnPath = value;
        return true;
    }
    if (key == "fsType") {
        options.fsType = value;
        return true;
    }
    if (key == "isIsoImage") {
        options.isIsoImage = (value == "true" || value == "1");
        return true;
    }
    if (key == "isIncBurnSupport") {
        options.isIncBurnSupport = (value == "true" || value == "1");
        return true;
    }
    if (key == "isCloseDisc") {
        options.isCloseDisc = (value == "true" || value == "1");
        return true;
    }
    if (key == "isVerifyBurn") {
        options.isVerifyBurn = (value == "true" || value == "1");
        return true;
    }
    if (key == "burnSpeed") {
        char *endPtr = nullptr;
        errno = 0;
        double speed = strtod(value.c_str(), &endPtr);
        if (errno != 0 || endPtr == nullptr || endPtr == value.c_str() || *endPtr != '\0' || speed < 0) {
            LOGE("[L3:DiskUtils] ParseBurnOptions: invalid burnSpeed: %{public}s", value.c_str());
            return false;
        }
        options.burnSpeed = value;
        return true;
    }
    LOGW("[L3:DiskUtils] ParseBurnOptions: unknown key ignored: %{public}s", key.c_str());
    return true;
}

int32_t ParseBurnOptions(const std::string &burnOptions, BurnOptions &parsedOptions)
{
    LOGI("[L3:DiskUtils] ParseBurnOptions: >>> ENTER <<<");

    if (burnOptions.empty()) {
        LOGE("[L3:DiskUtils] ParseBurnOptions: burnOptions is empty");
        return E_PARAMS_INVALID;
    }
    parsedOptions = BurnOptions();
    std::istringstream stream(burnOptions);
    std::string line;
    while (std::getline(stream, line)) {
        if (line.empty()) {
            continue;
        }
        size_t equalPos = line.find('=');
        if (equalPos == std::string::npos) {
            LOGW("[L3:DiskUtils] ParseBurnOptions: invalid line format: %{public}s", line.c_str());
            continue;
        }
        std::string key = TrimString(line.substr(0, equalPos));
        std::string value = TrimString(line.substr(equalPos + 1));
        if (!ParseKeyValuePair(key, value, parsedOptions)) {
            return E_PARAMS_INVALID;
        }
    }
    if (parsedOptions.diskName.empty() || parsedOptions.burnPath.empty() ||
        parsedOptions.fsType.empty()) {
        LOGE("[L3:DiskUtils] ParseBurnOptions: missing required fields - "
             "diskName=%{public}s, burnPath=%{public}s, fsType=%{public}s",
             parsedOptions.diskName.empty() ? "<missing>" : "<present>",
             parsedOptions.burnPath.empty() ? "<missing>" : "<present>",
             parsedOptions.fsType.empty() ? "<missing>" : "<present>");
        return E_PARAMS_INVALID;
    }
    LOGI("[L3:DiskUtils] ParseBurnOptions: <<< EXIT SUCCESS <<< diskName=%{public}s, burnPath=%{public}s, "
         "fsType=%{public}s, burnSpeed=%{public}s, isIsoImage=%{public}d, isIncBurnSupport=%{public}d, "
         "isVerifyBurn=%{public}d",
         parsedOptions.diskName.c_str(), parsedOptions.burnPath.c_str(), parsedOptions.fsType.c_str(),
         parsedOptions.burnSpeed.c_str(), parsedOptions.isIsoImage, parsedOptions.isIncBurnSupport,
         parsedOptions.isVerifyBurn);
    return E_OK;
}

static bool IsValidBlockDevicePath(const std::string& devPath)
{
    if (devPath.empty() || devPath.length() >= PATH_MAX_LEN) {
        LOGE("Invalid device path: empty or too long");
        return false;
    }
    if (devPath.find(BLOCK_DEVICE_PREFIX) != 0) {
        LOGE("Invalid device path: must start with /dev/block/");
        return false;
    }

    char realPath[PATH_MAX] = {0};
    if (realpath(devPath.c_str(), realPath) == nullptr) {
        char pathBuf[PATH_MAX] = {0};
        if (strncpy_s(pathBuf, PATH_MAX, devPath.c_str(), PATH_MAX - 1) != EOK) {
            LOGE("Invalid device path: strncpy_s failed");
            return false;
        }
        std::string dirPath = dirname(pathBuf);
        if (realpath(dirPath.c_str(), realPath) == nullptr) {
            LOGE("Invalid device path: parent directory doesn't exist");
            return false;
        }
        std::string resolvedParent(realPath);
        if (resolvedParent != "/dev/block" && resolvedParent.find(BLOCK_DEVICE_PREFIX) != 0) {
            LOGE("Invalid device path: resolved parent escapes /dev/block/");
            return false;
        }
    } else {
        std::string resolvedPath(realPath);
        if (resolvedPath.find(BLOCK_DEVICE_PREFIX) != 0) {
            LOGE("Invalid device path: resolved path escapes /dev/block/");
            return false;
        }
        struct stat st;
        if (stat(devPath.c_str(), &st) == 0 && !S_ISBLK(st.st_mode)) {
            LOGE("Invalid device path: not a block device");
            return false;
        }
    }
    return true;
}

int32_t DiskUtils::CreateBlockDeviceNode(const std::string& devPath,
                                         uint32_t mode,
                                         int32_t major,
                                         int32_t minor)
{
    if (!IsValidBlockDevicePath(devPath)) {
        LOGE("DiskUtils::CreateBlockDeviceNode invalid devPath");
        return E_PARAMS_INVALID;
    }
    if (major < DEVICE_MAJOR_MIN || major > DEVICE_MAJOR_MAX) {
        LOGE("DiskUtils::CreateBlockDeviceNode invalid major=%{public}d, valid range [%{public}d, %{public}d]",
             major, DEVICE_MAJOR_MIN, DEVICE_MAJOR_MAX);
        return E_PARAMS_INVALID;
    }
    if (minor < DEVICE_MINOR_MIN || minor > DEVICE_MINOR_MAX) {
        LOGE("DiskUtils::CreateBlockDeviceNode invalid minor=%{public}d, valid range [%{public}d, %{public}d]",
             minor, DEVICE_MINOR_MIN, DEVICE_MINOR_MAX);
        return E_PARAMS_INVALID;
    }

    dev_t dev = makedev(static_cast<unsigned int>(major), static_cast<unsigned int>(minor));
    if (mknod(devPath.c_str(), mode | S_IFBLK, dev) < 0) {
        if (errno == EEXIST) {
            LOGW("DiskUtils::CreateBlockDeviceNode node already exists, path=%{public}s", devPath.c_str());
            return E_OK;
        }
        LOGE("DiskUtils::CreateBlockDeviceNode mknod failed, path=%{public}s, errno=%{public}d",
             devPath.c_str(), errno);
        return E_ERR;
    }
    return E_OK;
}

int32_t DiskUtils::DestroyBlockDeviceNode(const std::string& devPath)
{
    if (!IsValidBlockDevicePath(devPath)) {
        LOGE("DiskUtils::DestroyBlockDeviceNode invalid devPath");
        return E_PARAMS_INVALID;
    }

    if (TEMP_FAILURE_RETRY(unlink(devPath.c_str())) < 0) {
        if (errno == ENOENT) {
            LOGI("DiskUtils::DestroyBlockDeviceNode node does not exist, path=%{public}s", devPath.c_str());
            return E_OK;
        }
        LOGE("DiskUtils::DestroyBlockDeviceNode unlink failed, errno=%{public}d", errno);
        return E_ERR;
    }
    return E_OK;
}

int32_t DiskUtils::ReadPartitionTable(const std::string& devPath,
                                      std::string& output,
                                      int32_t& maxVolume)
{
    if (!IsValidBlockDevicePath(devPath)) {
        LOGE("DiskUtils::ReadPartitionTable invalid devPath");
        return E_PARAMS_INVALID;
    }
    struct stat st;
    bool statOk = (stat(devPath.c_str(), &st) == 0);
    if (statOk && major(st.st_rdev) == DISK_CD_MAJOR) {
        LOGW("DiskUtils::ReadPartitionTable skip CD/DVD/BD device, devPath=%{public}s", devPath.c_str());
        return E_NOT_SUPPORT;
    }
    output.clear();
    maxVolume = 0;
    std::vector<std::string> cmd = {
        SGDISK_PATH,
        SGDISK_DUMP_CMD,
        devPath
    };
    std::vector<std::string> lines;
    int32_t res = ForkExec(cmd, &lines);
    if (res != E_OK) {
        LOGE("DiskUtils::ReadPartitionTable ForkExec failed, err=%{public}d", res);
        return res;
    }

    std::string fullContent;
    for (const auto &line : lines) {
        fullContent += line;
    }
    std::istringstream iss(fullContent);
    std::string oneLine;
    while (std::getline(iss, oneLine)) {
        output += oneLine;
        output += "\n";
    }
    if (statOk) {
        maxVolume = GetMaxVolume(st.st_rdev);
    } else {
        maxVolume = MAX_SCSI_VOLUMES;
    }

    LOGI("DiskUtils::ReadPartitionTable success, outputLen=%{public}zu, maxVolume=%{public}d",
         output.size(), maxVolume);
    return E_OK;
}

int32_t DiskUtils::Partition(const std::string& diskPath,
                             const std::string& partitionType)
{
    if (!IsValidBlockDevicePath(diskPath)) {
        LOGE("DiskUtils::Partition invalid diskPath");
        return E_PARAMS_INVALID;
    }
    if (partitionType == "hmfs") {
        return PartitionHmfs(diskPath);
    }

    constexpr const char *SGDISK_ZAP_CMD = "--zap-all";
    constexpr const char *SGDISK_PART_CMD = "--new=0:0:-0 --typecode=0:0c00 --gpttombr=1";
    std::vector<std::string> zapCmd = {
        SGDISK_PATH,
        SGDISK_ZAP_CMD,
        diskPath
    };
    std::vector<std::string> output;
    int32_t ret = ForkExec(zapCmd, &output);
    for (auto &str : output) {
        LOGI("DiskUtils::Partition zap: %{public}s", str.c_str());
    }
    if (ret != E_OK) {
        LOGE("DiskUtils::Partition sgdisk zap failed, ret=%{public}d", ret);
        return ret;
    }

    output.clear();
    std::vector<std::string> partCmd = {
        SGDISK_PATH,
        SGDISK_PART_CMD,
        diskPath
    };
    ret = ForkExec(partCmd, &output);
    for (auto &str : output) {
        LOGI("DiskUtils::Partition new: %{public}s", str.c_str());
    }
    if (ret != E_OK) {
        LOGE("DiskUtils::Partition sgdisk partition failed, ret=%{public}d", ret);
        return ret;
    }

    return E_OK;
}

int32_t DiskUtils::GetPartitionTableInfo(const std::string &devPath, std::string &execRet)
{
    if (!IsValidBlockDevicePath(devPath)) {
        LOGE("DiskUtils::GetPartitionTableInfo invalid devPath");
        return E_PARAMS_INVALID;
    }
    std::vector<std::string> lines;
    int32_t ret = ExecAsyncGetPartitionTableInfo(devPath, lines);
    if (ret != E_OK) {
        return ret;
    }
    std::string fullContent;
    for (const auto &line : lines) {
        fullContent += line;
    }
    std::istringstream iss(fullContent);
    std::string oneLine;
    while (std::getline(iss, oneLine)) {
        execRet += oneLine;
        execRet += "\n";
        LOGI("partition line: %{public}s", oneLine.c_str());
    }
    return E_OK;
}

int32_t DiskUtils::CreatePartition(const std::string &devPath, int32_t partitionNum, int64_t startSector,
                                   int64_t endSector, const std::string &typeCode)
{
    if (!IsValidBlockDevicePath(devPath)) {
        LOGE("DiskUtils::CreatePartition invalid devPath");
        return E_PARAMS_INVALID;
    }
    std::promise<int32_t> promise;
    std::future<int32_t> future = promise.get_future();
    const VolumeOpDiagContext diagCtx = VolumeOpDiagCaptureContext();
    std::thread partitionThread([devPath, partitionNum, startSector, endSector, typeCode, diagCtx,
                                 p = std::move(promise)]() mutable {
        VolumeOpDiagAttachContext(diagCtx);
        LOGI("[L3:DiskUtils] exec create partition");
        std::string partNum = std::to_string(partitionNum);
        std::string sector = partNum + ":" + std::to_string(startSector) + ":" + std::to_string(endSector);
        std::string code = partNum + ":" + typeCode;
        std::vector<std::string> cmd = {SGDISK_PATH, "-n", sector, "-t", code, "-W", "always", devPath};
        std::vector<std::string> output;
        int32_t ret = ForkExec(cmd, &output);
        for (auto str : output) {
            LOGI("create partition output: %{public}s", str.c_str());
        }
        p.set_value(ret);
    });
    if (future.wait_for(std::chrono::seconds(WAIT_THREAD_TIMEOUT_S)) == std::future_status::timeout) {
        LOGE("[L3:DiskUtils] exec create partition: <<< EXIT FAILED <<< timed out");
        partitionThread.detach();
        return E_CREATE_PARTITION_TIMEOUT;
    }
    int32_t ret = future.get();
    partitionThread.join();
    if (ret != E_OK) {
        LOGE("[L3:DiskUtils] CreatePartitionInfo: <<< EXIT FAILED <<< create partition failed, err=%{public}d", ret);
        return E_CREATE_PARTITION_ERROR;
    }
    LOGI("[L3:DiskUtils] CreatePartitionInfo: <<< EXIT SUCCESS <<<");
    return E_OK;
}

int32_t DiskUtils::DeletePartitionInfo(const std::string &devPath, const std::string &diskId, int32_t partitionNum)
{
    if (!IsValidBlockDevicePath(devPath)) {
        LOGE("DiskUtils::DeletePartitionInfo invalid devPath");
        return E_PARAMS_INVALID;
    }
    if (!IsValidBlockDevicePath(std::string(BLOCK_DEVICE_PREFIX) + diskId)) {
        LOGE("DiskUtils::DeletePartitionInfo invalid diskId");
        return E_PARAMS_INVALID;
    }
    LOGI("damage partition start");
    ExecAsyncDamagePartition(devPath, partitionNum);
    LOGI("damage partition end, delete partition start");
    std::promise<int32_t> promise;
    std::future<int32_t> future = promise.get_future();
    const VolumeOpDiagContext diagCtx = VolumeOpDiagCaptureContext();
    std::thread partitionThread([diskId, partitionNum, diagCtx, p = std::move(promise)]() mutable {
        VolumeOpDiagAttachContext(diagCtx);
        LOGI("[L3:DiskUtils] exec delete partition");
        std::vector<std::string> cmd = {SGDISK_PATH, "-d", std::to_string(partitionNum), "/dev/block/" + diskId};
        std::vector<std::string> output;
        int32_t ret = ForkExec(cmd, &output);
        for (auto str : output) {
            LOGI("delete partition output: %{public}s", str.c_str());
        }
        p.set_value(ret);
    });
    if (future.wait_for(std::chrono::seconds(WAIT_THREAD_TIMEOUT_S)) == std::future_status::timeout) {
        LOGE("[L3:DiskUtils] exec delete partition: <<< EXIT FAILED <<< timed out");
        partitionThread.detach();
        return E_DELETE_PARTITION_TIMEOUT;
    }
    int32_t ret = future.get();
    partitionThread.join();
    if (ret != E_OK) {
        LOGE("[L3:DiskUtils] DeletePartitionInfo: <<< EXIT FAILED <<< delete partition failed, err=%{public}d", ret);
        return E_DELETE_PARTITION_ERROR;
    }
    LOGI("[L3:DiskUtils] DeletePartitionInfo: <<< EXIT SUCCESS <<<");
    return E_OK;
}

int32_t DiskUtils::ExecAsyncDamagePartition(const std::string &devPath, int32_t partitionNum)
{
    std::promise<int32_t> promise;
    std::future<int32_t> future = promise.get_future();
    const VolumeOpDiagContext diagCtx = VolumeOpDiagCaptureContext();
    std::thread partitionThread([devPath, partitionNum, diagCtx, p = std::move(promise)]() mutable {
        VolumeOpDiagAttachContext(diagCtx);
        LOGI("[L3:DiskUtils] exec damage partition");
        std::string of = "of=" + devPath + std::to_string(partitionNum);
        std::vector<std::string> cmd = {"dd", "if=/dev/zero", of, "bs=1M", "count=1"};
        std::vector<std::string> output;
        int32_t ret = ForkExec(cmd, &output);
        for (auto str : output) {
            LOGI("damage partition output: %{public}s", str.c_str());
        }
        p.set_value(ret);
    });
    if (future.wait_for(std::chrono::seconds(WAIT_THREAD_TIMEOUT_S)) == std::future_status::timeout) {
        LOGE("[L3:DiskInfo] exec damage partition: <<< EXIT FAILED <<< timed out");
        partitionThread.detach();
        return E_DELETE_PARTITION_TIMEOUT;
    }
    int32_t ret = future.get();
    partitionThread.join();
    if (ret != E_OK) {
        LOGE("[L3:DiskUtils] ExecAsyncDamagePartition: <<< EXIT FAILED <<< damage failed,err=%{public}d", ret);
        return E_DELETE_PARTITION_ERROR;
    }
    LOGI("[L3:DiskUtils] ExecAsyncDamagePartition: <<< EXIT SUCCESS <<<");
    return E_OK;
}

int32_t DiskUtils::ExecAsyncGetPartitionTableInfo(const std::string &devPath, std::vector<std::string> &lines)
{
    std::promise<std::pair<int32_t, std::vector<std::string>>> promise;
    std::future<std::pair<int32_t, std::vector<std::string>>> future = promise.get_future();
    const VolumeOpDiagContext diagCtx = VolumeOpDiagCaptureContext();
    std::thread partitionThread([devPath, diagCtx, p = std::move(promise)]() mutable {
        VolumeOpDiagAttachContext(diagCtx);
        LOGI("[L3:DiskUtils] exec get partition");
        std::vector<std::string> temp;
        std::vector<std::string> cmd = {"sgdisk", "-p", devPath};
        int32_t res = ForkExec(cmd, &temp);
        std::string errorMsg;
        for (const auto& str : temp) {
            if (str.find("ERROR") != std::string::npos) {
                errorMsg += str;
            }
            LOGI("get partition output: %{public}s", str.c_str());
        }
        if (!errorMsg.empty()) {
            StorageService::StorageRadar::ReportUserManager("GetPartition", 0, E_GET_PARTITION_ERROR, errorMsg);
        }
        p.set_value({res, std::move(temp)});
    });
    if (future.wait_for(std::chrono::seconds(WAIT_THREAD_TIMEOUT_S)) == std::future_status::timeout) {
        LOGE("[L3:DiskInfo] exec get partition: <<< EXIT FAILED <<< time out");
        partitionThread.detach();
        return E_GET_PARTITION_TIMEOUT;
    }
    auto result = future.get();
    partitionThread.join();
    if (result.first != E_OK) {
        LOGE("[L3:DiskUtils] ExecAsyncGetPartitionTableInfo: <<< EXIT FAILED <<< exec failed, err=%{public}d",
             result.first);
        return E_GET_PARTITION_ERROR;
    }
    lines = std::move(result.second);
    LOGI("[L3:DiskUtils] ExecAsyncGetPartitionTableInfo: <<< EXIT SUCCESS <<<");
    return E_OK;
}

namespace {
struct FormatPartitionThreadResult {
    int32_t ret = 0;
    std::vector<VolumeOpDiagToolEntry> toolEntries;
};
} // namespace

int32_t DiskUtils::FormatPartition(const std::string &devPath,
                                   const std::string &fsType,
                                   const std::string &volumeName,
                                   const std::vector<std::string> &cmd,
                                   bool quickFormat)
{
    if (!IsValidBlockDevicePath(devPath)) {
        LOGE("DiskUtils::FormatPartitionInfo invalid devPath");
        return E_PARAMS_INVALID;
    }
    if (formatTypeMap_.find(fsType) == formatTypeMap_.end()) {
        LOGE("DiskUtils::FormatPartitionInfo unsupported fsType=%{public}s", fsType.c_str());
        return E_FORMAT_PARTITION_NOT_SUPPORT;
    }
    std::promise<FormatPartitionThreadResult> promise;
    std::future<FormatPartitionThreadResult> future = promise.get_future();
    const VolumeOpDiagContext diagCtx = VolumeOpDiagCaptureContext();
    std::thread formatThread([devPath, fsType, volumeName, diagCtx, p = std::move(promise)]() mutable {
        VolumeOpDiagAttachContext(diagCtx);
        FormatPartitionThreadResult result;
        LOGI("[L3:DiskUtils] exec format partition");
        std::vector<std::string> formatCmd = DiskUtils::GetFormatCMD(fsType, devPath, volumeName);
        if (!formatCmd.empty()) {
            std::vector<std::string> output;
            result.ret = ForkExec(formatCmd, &output);
            for (auto str : output) {
                LOGI("format partition output: %{public}s", str.c_str());
            }
        } else {
            result.ret = E_FORMAT_PARTITION_ERROR;
        }
        result.toolEntries = VolumeOpDiagTakeToolEntries();
        p.set_value(std::move(result));
    });
    if (future.wait_for(std::chrono::seconds(FORMAT_PARTITION_TIMEOUT_S)) == std::future_status::timeout) {
        LOGE("[L3:DiskUtils] exec format partition: <<< EXIT FAILED <<< timed out");
        formatThread.detach();
        return E_FORMAT_PARTITION_TIMEOUT;
    }
    FormatPartitionThreadResult formatResult = future.get();
    formatThread.join();
    VolumeOpDiagMergeToolEntries(formatResult.toolEntries);
    int32_t ret = formatResult.ret;
    if (ret != E_OK) {
        LOGE("[L3:DiskUtils] FormatPartitionInfo: <<< EXIT FAILED <<< format partition failed, err=%{public}d.", ret);
        return E_FORMAT_PARTITION_ERROR;
    }
    std::vector<std::string> output;
    std::vector<std::string> cmdArgs = cmd;
    ret = ForkExec(cmdArgs, &output);
    for (const auto str : output) {
        LOGI("[L3:DiskUtils] FormatPartition FixTypeIdentifier output: %{public}s", str.c_str());
    }
    if (ret != E_OK) {
        LOGE("[L3:DiskUtils] FormatPartition: <<< EXIT FAILED <<< FixTypeIdentifier failed, ret=%{public}d.", ret);
        return ret;
    }
    LOGI("[L3:DiskUtils] FormatPartitionInfo: <<< EXIT SUCCESS <<<");
    return E_OK;
}

std::vector<std::string> DiskUtils::GetFormatCMD(const std::string &fsType, const std::string &devPath,
                                                 const std::string &volName)
{
    std::vector<std::string> cmd;
    if (fsType == "vfat") {
        if (volName.empty()) {
            cmd = {formatTypeMap_.find(fsType)->second, "-A", devPath};
        } else {
            cmd = {formatTypeMap_.find(fsType)->second, "-L", volName, "-A", devPath};
        }
    } else if (fsType == "ext4") {
        if (volName.empty()) {
            cmd = {formatTypeMap_.find(fsType)->second, "-t", "ext4", devPath};
        } else {
            cmd = {formatTypeMap_.find(fsType)->second, "-L", volName, "-t", "ext4", devPath};
        }
    } else if (fsType == "exfat") {
        if (volName.empty()) {
            cmd = {formatTypeMap_.find(fsType)->second, devPath};
        } else {
            cmd = {formatTypeMap_.find(fsType)->second, "-L", volName, devPath};
        }
    }
    return cmd;
}

bool IsCDBlank(const std::string &diskPath)
{
    uint8_t buf[MAX_BUF];
    std::string diskType = GetCDType(diskPath);
    if (ReadDiscInfo(diskPath, READ_DISC_INFO_OPCODE, buf, sizeof(buf)) != E_OK) {
        LOGE("IsCDBlank: Unable to read disc information.");
        std::string fsType = GetBlkidData(diskPath, "TYPE");
        LOGI("IsCDBlank: %{public}s has filesystem=%{public}s", diskType.c_str(), fsType.c_str());
        return fsType.empty();
    }
    uint8_t discStatus = buf[DISC_STATUS_BYTE_INDEX] & DISC_STATUS_MASK;
    bool isBlank = false;
    if (discStatus == 0) {
        isBlank = true;
    } else {
        std::string fsType = GetBlkidData(diskPath, "TYPE");
        isBlank = fsType.empty();
        LOGI("IsCDBlank: %{public}s has filesystem=%{public}s", diskType.c_str(), fsType.c_str());
    }
    LOGI("IsCDBlank: <<< EXIT SUCCESS <<< isBlank=%{public}d", isBlank);
    return isBlank;
}

static bool IsDiscSealCapable(const std::string &diskPath)
{
    LOGI("IsDiscSealCapable: >>> ENTER <<< diskPath=%{public}s", diskPath.c_str());
    bool isExistCD = false;
    int existRet = IsExistCD(diskPath, isExistCD);
    if (existRet != E_OK || !isExistCD) {
        LOGE("IsDiscSealCapable: disc not exist, ret=%{public}d, isExistCD=%{public}d", existRet, isExistCD);
        return false;
    }
    bool isDiskEmpty = IsCDBlank(diskPath);
    std::string diskType = GetCDType(diskPath);
    LOGW("IsDiscSealCapable: diskType=%{public}s, isDiskEmpty=%{public}d", diskType.c_str(), isDiskEmpty);
    for (const auto &entry : SEAL_CAPABLE_TABLE) {
        if (diskType != entry.discType) {
            continue;
        }
        if (entry.requireEmpty && !isDiskEmpty) {
            LOGW("IsDiscSealCapable: disc is not empty, seal not supported, diskType=%{public}s",
                diskType.c_str());
            return false;
        }
        if (entry.checkRestrictedOverwrite) {
            uint8_t buf[MAX_BUF] = {0};
            if (ReadDiscInfo(diskPath, READ_DISC_INFO_OPCODE, buf, sizeof(buf)) != E_OK) {
                LOGE("IsDiscSealCapable: ReadDiscInfo failed, diskType=%{public}s", diskType.c_str());
                return false;
            }
            uint8_t discStatus = buf[DISC_STATUS_BYTE_INDEX] & DISC_STATUS_MASK;
            LOGW("IsDiscSealCapable: DVD-RW mode=%{public}s, discStatus=%{public}u",
                discStatus == DISC_STATUS_RESTRICTED_OVERWRITE ? "restricted overwrite" : "sequential",
                discStatus);
            if (discStatus == DISC_STATUS_RESTRICTED_OVERWRITE) {
                LOGW("IsDiscSealCapable: restricted overwrite not support seal, diskType=%{public}s",
                    diskType.c_str());
                return false;
            }
        }
        LOGI("IsDiscSealCapable: <<< EXIT SUCCESS <<< diskType=%{public}s", diskType.c_str());
        return true;
    }
    LOGW("IsDiscSealCapable: disc type not support seal, diskType=%{public}s", diskType.c_str());
    return false;
}

int32_t DiskUtils::QueryCDStatus(const std::string &devPath, int32_t &status)
{
    LOGI("QueryCDStatus: >>> ENTER <<< devPath=%{public}s", devPath.c_str());

    bool isCDExist = false;

    int existRet = IsExistCD(devPath, isCDExist);
    if (existRet != E_OK) {
        LOGE("QueryCDStatus: IsExistCD failed, ret=%{public}d", existRet);
        return E_ERR;
    }

    if (!isCDExist) {
        status = 0;
        LOGI("QueryCDStatus: No CD found, status = %{public}d", status);
        return E_OK;
    }

    bool isCDBlank = IsCDBlank(devPath);

    status = (isCDExist ? 1 : 0) | ((isCDBlank ? 1 : 0) << 1);
    LOGI("QueryCDStatus: <<< EXIT SUCCESS <<< status = %{public}d", status);
    return E_OK;
}

int32_t DiskUtils::EjectCD(const std::string &devPath)
{
    LOGI("EjectCD: >>> ENTER <<< devPath=%{public}s", devPath.c_str());
    std::string driveNode = GetOpticalDriveNode(devPath);
    if (!driveNode.empty()) {
        return Eject(driveNode);
    }
    std::vector<std::string> output;
    std::vector<std::string> cmd = {
        "eject",
        "-s",
        devPath
    };
    int res = ForkExec(cmd, &output);
    for (auto str : output) {
        LOGI("EjectCD output: %{public}s", str.c_str());
    }
    if (res != E_OK) {
        LOGE("EjectCD: <<< EXIT FAILED <<< ForkExec eject failed, err=%{public}d", res);
        return res;
    }
    LOGI("EjectCD: <<< EXIT SUCCESS <<<");
    return E_OK;
}

int32_t DiskUtils::PartitionHmfs(const std::string& diskPath)
{
    std::vector<std::string> clearCmd = {
        SGDISK_PATH,
        "-zog",
        diskPath
    };
    std::vector<std::string> output;
    int exitStatus = 0;
    int32_t ret = ForkExec(clearCmd, &output, &exitStatus);
    for (auto &str : output) {
        LOGI("DiskUtils::PartitionHmfs clear: %{public}s", str.c_str());
    }
    if (ret != E_OK) {
        if (exitStatus == PARTITION_HMFS_VALID) {
            LOGI("DiskUtils::PartitionHmfs sgdisk clear exitStatus=2, treat as success");
        } else {
            LOGE("DiskUtils::PartitionHmfs sgdisk clear failed, ret=%{public}d, errno=%{public}d,"
                 "exitStatus=%{public}d", ret, errno, exitStatus);
            return ret;
        }
    }

    output.clear();
    std::vector<std::string> partCmd = {
        SGDISK_PATH,
        "--new=0:0:-0",
        "--typecode=0:8300",
        diskPath
    };
    ret = ForkExec(partCmd, &output);
    for (auto &str : output) {
        LOGI("DiskUtils::PartitionHmfs new: %{public}s", str.c_str());
    }
    if (ret != E_OK) {
        LOGE("DiskUtils::PartitionHmfs sgdisk partition failed, ret=%{public}d", ret);
        return ret;
    }

    return E_OK;
}

bool DiskUtils::IsUdfVersionSupported(const std::string &udfRev)
{
    std::string version = udfRev;
    if (version.size() >= UDF_VERSION_PREFIX_LEN &&
        (version.rfind("udf", 0) == 0 || version.rfind("UDF", 0) == 0)) {
        version = version.substr(UDF_VERSION_PREFIX_LEN);
    }
    size_t dotPos = version.find('.');
    if (dotPos == std::string::npos || dotPos == 0 || dotPos + 1 >= version.size()) {
        return false;
    }
    auto parsePart = [](const std::string &part) -> int {
        if (part.empty()) {
            return UDF_VERSION_PART_INVALID;
        }
        int value = 0;
        for (char c : part) {
            if (c < '0' || c > '9') {
                return UDF_VERSION_PART_INVALID;
            }
            value = value * UDF_VERSION_DECIMAL_BASE + (c - '0');
            if (value > UDF_VERSION_PART_MAX) {
                return UDF_VERSION_PART_INVALID;
            }
        }
        return value;
    };
    int major = parsePart(version.substr(0, dotPos));
    int minor = parsePart(version.substr(dotPos + 1));
    if (major < 0 || minor < 0) {
        return false;
    }
    return major == UDF_SUPPORTED_MAJOR_VERSION && minor <= UDF_SUPPORTED_MAX_MINOR_VERSION;
}

static bool IsIncrementalDiscType(const std::string &diskType)
{
    return diskType == "CD-R" || diskType == "CD-RW" || diskType == "DVD-R" || diskType == "DVD+R" ||
           diskType == "DVD-RW";
}

static bool IsDiscSealed(const std::string &diskPath)
{
    LOGI("IsDiscSealed: >>> ENTER <<< diskPath=%{public}s", diskPath.c_str());
    bool isExistCD = false;
    int existRet = IsExistCD(diskPath, isExistCD);
    if (existRet != E_OK || !isExistCD) {
        LOGW("IsDiscSealed: disc not exist, ret=%{public}d, isExistCD=%{public}d", existRet, isExistCD);
        return false;
    }
    std::string diskType = GetCDType(diskPath);
    if (!IsIncrementalDiscType(diskType)) {
        LOGW("IsDiscSealed: discType=%{public}s does not support incremental burn, skip sealed check",
            diskType.c_str());
        return false;
    }
    uint8_t buf[MAX_BUF] = {0};
    if (ReadDiscInfo(diskPath, READ_DISC_INFO_OPCODE, buf, sizeof(buf)) != E_OK) {
        LOGW("IsDiscSealed: ReadDiscInfo failed, treat as not sealed");
        return false;
    }
    uint8_t discStatus = buf[DISC_STATUS_BYTE_INDEX] & DISC_STATUS_MASK;
    if (discStatus == DISC_STATUS_RESTRICTED_OVERWRITE) {
        LOGW("IsDiscSealed: DVD-RW restricted overwrite mode does not support seal, treat as not sealed");
        return false;
    }
    bool sealed = (discStatus == DISC_STATUS_COMPLETE);
    LOGI("IsDiscSealed: <<< EXIT SUCCESS <<< diskType=%{public}s, discStatus=%{public}d, sealed=%{public}d",
        diskType.c_str(), discStatus, sealed);
    return sealed;
}

int32_t DiskUtils::CheckBurnSealAndSpace(const std::string &devPath, const BurnOptions &burnOptions,
    const std::vector<std::string> &burnFileList)
{
    if (IsDiscSealed(devPath)) {
        LOGE("disc is sealed, incremental burn not supported.");
        return E_INCREMENTAL_BURN_NOT_SUPPORTED;
    }
    if (burnOptions.isCloseDisc && !IsDiscSealCapable(devPath)) {
        LOGE("seal disc not supported, devPath=%{public}s", devPath.c_str());
        return E_DISC_CLOSE_NOT_SUPPORTED;
    }
    if (burnOptions.fsType == "udf") {
        std::string udfPath = burnOptions.isIsoImage ? burnOptions.burnPath : devPath;
        std::string udfRev = GetUdfRev(udfPath);
        if (!udfRev.empty() && !IsUdfVersionSupported(udfRev)) {
            LOGE("unsupported udf version=%{public}s, path=%{public}s", udfRev.c_str(), udfPath.c_str());
            return E_NOT_SUPPORT;
        }
    }
    std::vector<std::string> fileList;
    if (burnOptions.isIsoImage) {
        fileList.push_back(burnOptions.burnPath);
    } else {
        fileList = burnFileList;
    }
    int64_t burnFileSize = 0;
    for (const auto &file : fileList) {
        struct stat st;
        if (stat(file.c_str(), &st) != 0) {
            continue;
        }
        burnFileSize += st.st_size;
        if (burnOptions.fsType == "iso9660" && st.st_size > ISO9660_MAX_FILE_SIZE) {
            LOGE("ISO9660 file too large, file=%{public}s size=%{public}" PRId64,
                file.c_str(), static_cast<int64_t>(st.st_size));
            return E_FILE_TOO_LARGE;
        }
    }
    int64_t discTotalSize = 0;
    int64_t discFreeSize = 0;
    int32_t ret = GetCapacity(devPath, discTotalSize, discFreeSize);
    if (ret != E_OK) {
        LOGW("GetCapacity failed, skip space check");
        return E_OK;
    }
    if (burnFileSize > discFreeSize) {
        LOGE("insufficient space, burnSize=%{public}" PRId64 " freeSize=%{public}" PRId64, burnFileSize, discFreeSize);
        return E_BURN_NOSPC;
    }
    return E_OK;
}

int32_t DiskUtils::Erase(const std::string &devPath)
{
    LOGI("Erase: >>> ENTER <<< devPath=%{public}s", devPath.c_str());
    std::string oddLabel = GetCDType(devPath);
    if (oddLabel.find("RW") == std::string::npos) {
        LOGE("Erase: media not rewritable, discType=%{public}s", oddLabel.c_str());
        return E_DISC_TYPE_NOT_SUPPORTED;
    }
    int32_t res = CleanTempDirectory();
    if (res != E_OK) {
        LOGE("Erase: CleanTempDirectory entry failed, non-critical, res=%{public}d", res);
    }
    std::vector<std::string> output;
    std::vector<std::string> cmd = {};
    if (oddLabel.find("CD") != std::string::npos) {
        std::string wodimPath = "dev=" + devPath;
        cmd = {"wodim", wodimPath, "blank=fast"};
    } else if (oddLabel == "DVD+RW") {
        cmd = {"dvd+rw-format", "-force", devPath};
    } else if (oddLabel == "DVD-RW") {
        cmd = {"dvd+rw-format", "-force=full", devPath};
    } else {
        cmd = {"dvd+rw-format", "-blank", devPath};
    }
    int err = ForkExec(cmd, &output);
    for (auto str : output) {
        LOGI("Erase output: %{public}s", str.c_str());
    }
    if (err != E_OK) {
        LOGE("Erase: <<< EXIT FAILED <<< ForkExec erase failed, err=%{public}d", err);
        return err;
    }
    res = CleanTempDirectory();
    if (res != E_OK) {
        LOGE("Erase: CleanTempDirectory exit failed, non-critical, res=%{public}d", res);
    }
    LOGI("Erase: <<< EXIT SUCCESS <<<");
    return E_OK;
}

int32_t DiskUtils::Eject(const std::string &devName)
{
    LOGI("Eject: >>> ENTER <<< devName=%{public}s", devName.c_str());
    if (devName.empty() || IsFilePathInvalid(devName)) {
        LOGE("Eject: Invalid devName, contains path traversal or empty");
        return E_PARAMS_INVALID;
    }
    std::string deviceLinkPath = "/sys/block/" + devName;

    char linkTarget[PATH_MAX] = {0};
    ssize_t len = readlink(deviceLinkPath.c_str(), linkTarget, sizeof(linkTarget) - 1);
    if (len <= 0) {
        LOGE("Eject: Failed to read symlink %{public}s, errno=%{public}d", deviceLinkPath.c_str(), errno);
        return E_ERR;
    }
    linkTarget[len] = '\0';
    std::string linkStr(linkTarget);
    std::regex targetRegex(R"(target(\d+:\d+:\d+))");
    std::smatch match;
    if (!std::regex_search(linkStr, match, targetRegex) || match.size() <= 1) {
        LOGE("Eject: Failed to extract SCSI device from path: %{public}s", linkStr.c_str());
        return E_ERR;
    }
    std::string scsiDev = match[1].str();
    std::replace(scsiDev.begin(), scsiDev.end(), ':', ',');
    LOGI("Eject: Extracted SCSI device: %{public}s", scsiDev.c_str());
    std::vector<std::string> output;
    std::vector<std::string> cmd = {
        "wodim",
        "-d",
        "-v",
        "-eject",
        "dev=" + scsiDev
    };
    int res = ForkExec(cmd, &output);
    for (const auto &str : output) {
        LOGI("Eject output: %{public}s", str.c_str());
    }
    if (res != E_OK) {
        LOGE("Eject: <<< EXIT FAILED <<< ForkExec failed, err=%{public}d", res);
        return res;
    }
    LOGI("Eject: <<< EXIT SUCCESS <<<");
    return E_OK;
}

int32_t ValidateBurnOptions(const BurnOptions &options)
{
    LOGI("[L3:DiskUtils] ValidateBurnOptions: >>> ENTER <<< "
         "diskName=%{public}s, burnPath=%{public}s, fsType=%{public}s",
         options.diskName.c_str(), options.burnPath.c_str(), options.fsType.c_str());
    if (options.diskName.empty()) {
        LOGE("[L3:DiskUtils] ValidateBurnOptions: diskName is empty");
        return E_PARAMS_INVALID;
    }
    if (options.burnPath.empty() || IsFilePathInvalid(options.burnPath)) {
        LOGE("[L3:DiskUtils] ValidateBurnOptions: invalid burnPath");
        return E_PARAMS_INVALID;
    }
    struct stat st;
    if (stat(options.burnPath.c_str(), &st) != 0) {
        LOGE("[L3:DiskUtils] ValidateBurnOptions: burnPath does not exist: %{public}s, errno=%{public}d",
             options.burnPath.c_str(), errno);
        return E_PARAMS_INVALID;
    }
    if (options.isIsoImage) {
        if (!S_ISREG(st.st_mode)) {
            LOGE("[L3:DiskUtils] ValidateBurnOptions: isIsoImage=true but burnPath is not a regular file: %{public}s",
                 options.burnPath.c_str());
            return E_PARAMS_INVALID;
        }
    } else {
        if (!S_ISDIR(st.st_mode)) {
            LOGE("[L3:DiskUtils] ValidateBurnOptions: isIsoImage=false but burnPath is not a directory: %{public}s",
                 options.burnPath.c_str());
            return E_PARAMS_INVALID;
        }
    }
    LOGI("[L3:DiskUtils] ValidateBurnOptions: <<< EXIT SUCCESS <<<");
    return E_OK;
}

std::string GetLastNumberSimple(const std::vector<std::string>& lines)
{
    LOGI("GetLastNumberSimple: >>> ENTER <<<");
    std::vector<std::string> allLines;
    for (const auto& item : lines) {
        if (item.find('\n') != std::string::npos) {
            std::istringstream iss(item);
            std::string line;
            while (std::getline(iss, line)) {
                allLines.push_back(line);
            }
        } else {
            allLines.push_back(item);
        }
    }

    std::regex pattern(R"(^\s*\d+,\d+\s*$)");
    for (const auto& line : allLines) {
        if (std::regex_match(line, pattern)) {
            auto start = line.find_first_not_of(" \t\r\n");
            if (start == std::string::npos) return "";
            auto end = line.find_last_not_of(" \t\r\n");
            return line.substr(start, end - start + 1);
        }
    }

    return "";
}
int32_t GetIncBurnAddr(const std::string &devPath, std::string &incBurnAddr)
{
    LOGI("BurnGetIncBurnAddr: >>> ENTER <<< devPath=%{public}s", devPath.c_str());

    int32_t err = 0;
    std::vector<std::string> cmd;
    std::vector<std::string> output;

    cmd = {"wodim", devPath, "-msinfo"};
    err = ForkExec(cmd, &output);
    if (err != E_OK) {
        for (const auto& s : output) {
            LOGI("BurnGetIncBurnAddr:s=%{public}s", s.c_str());
        }
        LOGE("BurnGetIncBurnAddr:<<< EXIT FAILED <<< failed for devPath: %{public}s",
            devPath.c_str());
        return err;
    }
    incBurnAddr = GetLastNumberSimple(output);
    LOGI("BurnGetIncBurnAddr:<<< EXIT SUCCESS <<<"
         "devPath=%{public}s, incBurnAddr=%{public}s",
         devPath.c_str(), incBurnAddr.c_str());
    return err;
}

int32_t RefreshCDRomMediaNode(const std::string &devPath)
{
    LOGI("RefreshCDRomMediaNode: >>> ENTER <<< devPath=%{public}s", devPath.c_str());
    std::string blockDev = GetOpticalDriveNode(devPath);
    if (blockDev.empty()) {
        LOGE("RefreshCDRomMediaNode: get block device name failed for devPath: %{public}s", devPath.c_str());
        return E_ERR;
    }

    std::string sysPath = "/sys/block/" + blockDev + "/device/force_media_change";
    std::string errMsg;
    const uint8_t data[] = {'1'};
    if (!WriteFileSync(sysPath.c_str(), data, sizeof(data), errMsg)) {
        LOGE("RefreshCDRomMedia: write %{public}s failed, errMsg=%{public}s, errno=%{public}d",
            sysPath.c_str(), errMsg.c_str(), errno);
        return E_ERR;
    }
    LOGI("RefreshCDRomMediaNode: <<< EXIT SUCCESS <<<");
    return E_OK;
}

std::string GetOpticalDriveNode(const std::string &devPath)
{
    LOGI("GetOpticalDriveNode: >>> ENTER <<< devPath=%{public}s", devPath.c_str());
    size_t slashPos = devPath.find_last_of('/');
    if (slashPos == std::string::npos || slashPos + 1 >= devPath.size()) {
        LOGE("GetOpticalDriveNode: invalid devPath=%{public}s (no slash or empty name)", devPath.c_str());
        return "";
    }
    std::string volName = devPath.substr(slashPos + 1);
    size_t dashPos = volName.find('-');
    if (dashPos == std::string::npos || dashPos + 1 >= volName.size()) {
        LOGI("GetOpticalDriveNode: no dash in volName=%{public}s, return empty", volName.c_str());
        return "";
    }
    std::string majorMinor = volName.substr(dashPos + 1);
    std::replace(majorMinor.begin(), majorMinor.end(), '-', ':');
    LOGI("GetOpticalDriveNode: devPath=%{public}s, majorMinor=%{public}s", devPath.c_str(), majorMinor.c_str());

    std::string result;
    DIR *dir = opendir("/sys/block");
    if (dir == nullptr) {
        LOGE("GetOpticalDriveNode: opendir /sys/block failed, errno=%{public}d", errno);
        return result;
    }
    struct dirent *entry = nullptr;
    while ((entry = readdir(dir)) != nullptr) {
        if (entry->d_name[0] == '.') {
            continue;
        }
        std::string devFile = std::string("/sys/block/") + entry->d_name + "/dev";
        std::ifstream ifs(devFile);
        if (!ifs.is_open()) {
            continue;
        }
        std::string content;
        std::getline(ifs, content);
        ifs.close();
        content.erase(std::remove_if(content.begin(), content.end(),
            [](char c) { return std::isspace(static_cast<unsigned char>(c)); }), content.end());
        if (content == majorMinor) {
            result = entry->d_name;
            break;
        }
    }
    closedir(dir);
    LOGI("GetOpticalDriveNode: blockDev=%{public}s", result.c_str());
    return result;
}

static int32_t GetLatestProgressFromFile(const char* filePath, int32_t &progress)
{
    progress = 0;
    std::ifstream file(filePath);
    if (!file.is_open()) {
        LOGE("GetLatestProgressFromFile:<<< EXIT FAILED <<< open failed");
        return E_NOT_SUPPORT;
    }
    std::string content;
    std::getline(file, content);
    if (file.fail() && !file.eof()) {
        LOGE("GetLatestProgressFromFile:<<< EXIT FAILED <<< getline failed");
        return E_NOT_SUPPORT;
    }
    if (content.empty()) {
        LOGE("GetLatestProgressFromFile:<<< EXIT FAILED <<< empty content");
        return E_NOT_SUPPORT;
    }
    LOGI("GetLatestProgressFromFile content = %{public}s", content.c_str());
    std::istringstream iss(content);
    int32_t tempProgress = 0;
    iss >> tempProgress;
    if (iss.fail()) {
        LOGE("GetLatestProgressFromFile:<<< EXIT FAILED <<< iss failed");
        return E_NOT_SUPPORT;
    }
    progress = tempProgress;
    return E_OK;
}

int32_t DiskUtils::GetVolumeOpProcess(const std::string &volId, int32_t &progressPct)
{
    LOGD("GetVolumeOpProcess: >>> ENTER <<< volId=%{public}s", volId.c_str());
    int32_t err = 0;

    std::string filePath;
    if (!GetRealPath(VOL_TMP_PERCENT_PATH, filePath)) {
        LOGE("GetVolumeOpProcess:<<< EXIT FAILED <<< volId: %{public}s",
            volId.c_str());
        return E_PARAMS_INVALID;
    }
    if (IsFilePathInvalid(filePath)) {
        LOGE("GetVolumeOpProcess:<<< EXIT FAILED <<<filePath: %{public}s",
            filePath.c_str());
        return E_PARAMS_INVALID;
    }
    LOGD("GetVolumeOpProcess filePath = %{public}s", filePath.c_str());

    err = GetLatestProgressFromFile(filePath.c_str(), progressPct);
    if (err != E_OK) {
        LOGE("GetVolumeOpProcess:<<< EXIT FAILED <<< volId: %{public}s",
            volId.c_str());
        return err;
    }
    LOGD("GetVolumeOpProcess:<<< EXIT SUCCESS <<< volId=%{public}s, progressPct=%{public}d",
        volId.c_str(), progressPct);
    return err;
}

int32_t DiskUtils::WriteBurnProgress(int32_t progress)
{
    LOGI("WriteBurnProgress: >>> ENTER <<< progress=%{public}d", progress);
    std::string errMsg;
    std::string data = std::to_string(progress);
    if (!SaveStringToFileSync(VOL_TMP_PERCENT_PATH, data, errMsg)) {
        LOGE("WriteBurnProgress: <<< EXIT FAILED <<< write %{public}s failed, errMsg=%{public}s",
            VOL_TMP_PERCENT_PATH, errMsg.c_str());
        return E_ERR;
    }
    LOGI("WriteBurnProgress: <<< EXIT SUCCESS <<< progress=%{public}d", progress);
    return E_OK;
}

static int32_t GetDvdPlusRwTotalCapacity(int fd, int64_t &dvdTotalCapacity)
{
    unsigned char cmdBuf[GET_CAPACITY_CMD_BUF_LEN] = {0};
    int cmdLen = GET_DVD_USED_CAPACITY_CMD_LEN;
    unsigned char dataBuf[GET_CAPACITY_DATA_BUF_LEN] = {0};
    unsigned int dataLen = GET_DVD_USED_CAPACITY_DATA_LEN;
    int ret = 0;
    unsigned int blkCnt = 0;
    unsigned int blkSize = 0;
    /*
     * 使用 SCSI READ CAPACITY 指令 (0x25) 获取DVD+RW光盘容量信息。
     * 字段详解:
     * cmdBuf[0]: 操作码 0x25 (GPCMD_READ_CDVD_CAPACITY)。
     *             用于请求光盘的最后逻辑块地址 (Last LBA) 和块大小 (Block Length)。
     * cmdBuf[7-8]: 分配长度 (Allocation Length)。
     *               告知驱动器返回数据的最大长度（通常为 8 字节）。
     *               高 8 位填入 cmdBuf[7]，低 8 位填入 cmdBuf[8]。
     * 返回数据:
     * dataBuf[0-3]: 最后逻辑块地址 (Last LBA)。
     * dataBuf[4-7]: 块大小 (Block Length)。
     * 注意：此指令返回的 LBA 需加 1 才是总扇区数。
     */
    cmdBuf[0] = GPCMD_READ_CDVD_CAPACITY;
    cmdBuf[CDB_ALLOCATION_LENGTH_HIGH] = (dataLen >> BYTE_SHIFT_8) & BYTE_MASK;
    cmdBuf[CDB_ALLOCATION_LENGTH_LOW] = dataLen & BYTE_MASK;
    ScsiCmdInfo cmdInfo = { cmdBuf, cmdLen, dataBuf, dataLen };
    ret = SendScsiCmd(fd, cmdInfo);
    if (ret != 0) {
        LOGE("GetDvdPlusRwTotalCapacity SendScsiCmd failed, ret val is %{public}d", ret);
        return E_ERR;
    }

    blkCnt = (static_cast<unsigned int>(dataBuf[LAST_LBA_BYTE_0]) << BYTE_SHIFT_24) |
             (static_cast<unsigned int>(dataBuf[LAST_LBA_BYTE_1]) << BYTE_SHIFT_16) |
             (static_cast<unsigned int>(dataBuf[LAST_LBA_BYTE_2]) << BYTE_SHIFT_8) |
             dataBuf[LAST_LBA_BYTE_3];
    blkSize = (static_cast<unsigned int>(dataBuf[BLOCK_SIZE_BYTE_0]) << BYTE_SHIFT_24) |
              (static_cast<unsigned int>(dataBuf[BLOCK_SIZE_BYTE_1]) << BYTE_SHIFT_16) |
              (static_cast<unsigned int>(dataBuf[BLOCK_SIZE_BYTE_2]) << BYTE_SHIFT_8) |
              dataBuf[BLOCK_SIZE_BYTE_3];
    dvdTotalCapacity = (static_cast<int64_t>(blkCnt) + 1) * static_cast<int64_t>(blkSize);
    LOGI("GetDvdPlusRwTotalCapacity used_capacity: %{public}u * %{public}u = %{public}" PRIu64,
        blkCnt + 1, blkSize, dvdTotalCapacity);
    return E_OK;
}

int64_t DiskUtils::GetDiscCapacity(int cmdFd, const std::string& discType)
{
    int64_t totalSize = 0;
    int ret = E_OK;
    if (discType == "DVD-ROM" || discType == "DVD-R" || discType == "DVD+R") {
        ret = GetDvdTotalCapacity(cmdFd, totalSize);
    } else if (discType == "DVD-RW") {
        ret = GetDvdTotalCapacity(cmdFd, totalSize);
        if (ret != E_OK || totalSize <= 0) {
            LOGW("DVD-RW: GetDvdTotalCapacity failed, fallback to READ CAPACITY");
            ret = GetDvdPlusRwTotalCapacity(cmdFd, totalSize);
        }
    } else if (discType == "DVD+RW") {
        ret = GetDvdPlusRwTotalCapacity(cmdFd, totalSize);
    } else if (discType.find("CD") == 0) {
        ret = GetCdTotalCapacity(cmdFd, totalSize);
    } else if (discType == "BD-ROM") {
        // 压制只读盘没有开放轨道，READ CAPACITY 即真实容量
        ret = GetReadCapacitySize(cmdFd, totalSize);
    }
    if (ret != E_OK) {
        LOGE("GetDiscCapacity failed, ret=%{public}d", ret);
        return 0;
    }
    return totalSize;
}

void DiskUtils::AdjustBlankDiscCapacity(const std::string& devPath, const std::string& discType,
                                        int64_t &totalSize, int64_t &usedSize)
{
    if (!IsCDBlank(devPath)) {
        return;
    }

    usedSize = 0;
    if (discType.find("DVD") != 0 && discType.find("BD") != 0) {
        return;
    }

    std::vector<std::string> cmd = {"dvd+rw-mediainfo", devPath};
    std::vector<std::string> output;
    int32_t ret = ForkExec(cmd, &output);
    if (ret != E_OK) {
        LOGE("AdjustBlankDiscCapacity: ForkExec failed, ret=%{public}d", ret);
        return;
    }

    std::regex pattern(R"(\bunformatted:\s+\d+\*2048=(\d+))");
    for (const auto& line : output) {
        std::smatch match;
        if (std::regex_search(line, match, pattern)) {
            std::string subStr = match[1].str();
            const char *ptr = subStr.c_str();
            const char *end = ptr + subStr.size();
            int64_t mediaInfoCapacity = 0;
            auto result = std::from_chars(ptr, end, mediaInfoCapacity);
            if (result.ec == std::errc() && result.ptr == end && mediaInfoCapacity > 0) {
                totalSize = mediaInfoCapacity;
                LOGI("AdjustBlankDiscCapacity: DVD+RW capacity from mediainfo=%{public}" PRId64, totalSize);
            }
            return;
        }
    }
}

int64_t DiskUtils::GetUsedSizeFromSysfs(const std::string &devPath)
{
    std::string driveNode = GetOpticalDriveNode(devPath);
    if (driveNode.empty()) {
        LOGE("GetUsedSizeFromSysfs: GetOpticalDriveNode failed for devPath=%{public}s", devPath.c_str());
        return -1;
    }
    std::string sizePath = "/sys/block/" + driveNode + "/size";
    std::ifstream ifs(sizePath);
    if (!ifs.is_open()) {
        LOGE("GetUsedSizeFromSysfs: open %{public}s failed, errno=%{public}d", sizePath.c_str(), errno);
        return -1;
    }
    int64_t sectorCount = 0;
    ifs >> sectorCount;
    ifs.close();
    int64_t usedSize = sectorCount * 512;
    LOGI("GetUsedSizeFromSysfs: sizePath=%{public}s, sectorCount=%{public}" PRId64
         ", usedSize=%{public}" PRId64, sizePath.c_str(), sectorCount, usedSize);
    return usedSize;
}

int32_t DiskUtils::GetCapacity(const std::string& devPath, int64_t &totalSize, int64_t &freeSize)
{
    LOGI("GetCapacity: >>> ENTER <<< devPath=%{public}s", devPath.c_str());
    int cmdFd = open(devPath.c_str(), O_RDONLY | O_NONBLOCK);
    if (cmdFd < 0) {
        LOGE("GetCapacity:<<< EXIT FAILED <<< open failed");
        return E_ERR;
    }
    fdsan_exchange_owner_tag(cmdFd, 0, NEW_TAG);
    std::string discType = GetCDType(devPath);
    LOGI("label is %{public}s", discType.c_str());
    int64_t usedSize = -1;
    // BD-ROM 是压制只读盘，READ CAPACITY 即真实容量，无需查询开放轨道
    if (discType.find("BD") == 0 && discType != "BD-ROM") {
        // BD 的总容量与已用容量由同一次 READ TRACK INFORMATION 计算，避免重复 SCSI 命令
        int64_t bdTotalCapacity = 0;
        int64_t bdUsedCapacity = -1;
        if (GetBdTrackCapacity(cmdFd, bdTotalCapacity, bdUsedCapacity) == E_OK && bdTotalCapacity > 0) {
            totalSize = bdTotalCapacity;
            usedSize = bdUsedCapacity;
        } else {
            LOGE("GetCapacity: GetBdTrackCapacity failed, fallback to sysfs used size");
            totalSize = 0;
        }
    } else {
        totalSize = GetDiscCapacity(cmdFd, discType);
        if (discType.find("CD") == 0 || discType.find("DVD") == 0) {
            int ret = GetDiscUsedCapacity(cmdFd, totalSize, usedSize);
            if (ret != E_OK) {
                LOGE("GetCapacity: GetDiscUsedCapacity failed, ret=%{public}d", ret);
                usedSize = -1;
            }
        }
    }
    fdsan_close_with_tag(cmdFd, NEW_TAG);
    if (usedSize < 0) {
        usedSize = GetUsedSizeFromSysfs(devPath);
    }
    if (usedSize < 0) {
        usedSize = totalSize;
    }
    AdjustBlankDiscCapacity(devPath, discType, totalSize, usedSize);
    LOGI("GetCapacity totalsize is %{public}" PRId64 ", usedsize is %{public}" PRId64, totalSize, usedSize);
    freeSize = (usedSize > totalSize) ? 0 : totalSize - usedSize;
    return E_OK;
}

bool DiskUtils::IsMtpDeviceInUse(const std::string &diskPath)
{
    if (diskPath.rfind(MTP_PATH_PREFIX, 0) != 0) {
        return false;
    }

    std::string key = "user.queryMtpIsInUse";
    char value[MTP_QUERY_RESULT_LEN] = { 0 };
    int32_t len = getxattr(diskPath.c_str(), key.c_str(), value, MTP_QUERY_RESULT_LEN);
    if (len < 0) {
        LOGE("[L3:DiskUtils] IsMtpDeviceInUse: Failed to getxattr for diskPath = %{public}s", diskPath.c_str());
        return false;
    }

    if ("true" == std::string(value)) {
        LOGI("[L3:DiskUtils] IsMtpDeviceInUse: MTP device in use for diskPath=%{public}s", diskPath.c_str());
        return true;
    }
    return false;
}

int32_t DiskUtils::QueryUsbIsInUse(const std::string &diskPath, bool &isInUse)
{
    LOGW("[L3:DiskUtils] QueryUsbIsInUse: >>> ENTER <<< diskPath=%{public}s", diskPath.c_str());

    isInUse = true;
    if (diskPath.empty()) {
        LOGE("[L3:DiskUtils] QueryUsbIsInUse: <<< EXIT FAILED <<< diskPath is empty");
        return E_PARAMS_NULLPTR_ERR;
    }
    char realPath[PATH_MAX] = { 0 };
    if (realpath(diskPath.c_str(), realPath) == nullptr) {
        LOGE("[L3:DiskUtils] QueryUsbIsInUse: <<< EXIT FAILED <<< realpath failed, errno=%{public}d", errno);
        return E_PARAMS_INVALID;
    }
    if (strncmp(realPath, diskPath.c_str(), diskPath.size()) != 0) {
        LOGE("[L3:DiskUtils] QueryUsbIsInUse: <<< EXIT FAILED <<< path mismatch");
        return E_PARAMS_INVALID;
    }
    if (IsMtpDeviceInUse(diskPath)) {
        isInUse = true;
        LOGW("[L3:DiskUtils] QueryUsbIsInUse: <<< EXIT SUCCESS <<< isInUse=%{public}d (MTP device in use)",
             isInUse);
        return E_OK;
    }
    int fd = open(realPath, O_RDONLY);
    if (fd < 0) {
        LOGE("[L3:DiskUtils] QueryUsbIsInUse: <<< EXIT FAILED <<< open failed, errno=%{public}d", errno);
        return E_OPEN_FAILED;
    }
    fdsan_exchange_owner_tag(fd, 0, NEW_TAG);
    int inUse = -1;
    if (ioctl(fd, STORAGE_MANAGER_IOC_CHK_BUSY, &inUse) < 0) {
        LOGE("[L3:DiskUtils] QueryUsbIsInUse: <<< EXIT FAILED <<< ioctl failed, errno=%{public}d", errno);
        fdsan_close_with_tag(fd, NEW_TAG);
        return E_IOCTL_FAILED;
    }

    if (inUse) {
        fdsan_close_with_tag(fd, NEW_TAG);
        isInUse = true;
        LOGW("[L3:DiskUtils] QueryUsbIsInUse: <<< EXIT SUCCESS <<< inUse=%{public}d", inUse);
        return E_OK;
    }
    fdsan_close_with_tag(fd, NEW_TAG);
    isInUse = false;
    LOGW("[L3:DiskUtils] QueryUsbIsInUse: <<< EXIT SUCCESS <<< inUse=%{public}d", inUse);
    return E_OK;
}

int32_t DiskUtils::CleanTempDirectory()
{
    LOGI("CleanTempDirectory: >>> ENTER <<<");
    std::vector<std::string> cmd = {"rm", "-rf", VOL_TMP_PERCENT_PATH};
    std::vector<std::string> output;
    int32_t err = ForkExec(cmd, &output);
    if (err != E_OK) {
        for (const auto& s : output) {
            LOGI("CleanTempDirectory: output=%{public}s", s.c_str());
        }
        LOGE("CleanTempDirectory: <<< EXIT FAILED <<< rm -rf %{public}s failed, err=%{public}d",
            VOL_TMP_PERCENT_PATH, err);
        return err;
    }
    LOGI("CleanTempDirectory: <<< EXIT SUCCESS <<<");
    return E_OK;
}

std::vector<std::string> DiskUtils::SplitString(const std::string& str, char delimiter)
{
    std::vector<std::string> tokens;
    std::string token;
    std::istringstream iss(str);
    while (std::getline(iss, token, delimiter)) {
        tokens.push_back(token);
    }
    return tokens;
}

std::string DiskUtils::GetRelativePath(const std::string& fullPath, const std::string& baseDir)
{
    if (baseDir.empty()) {
        return fullPath;
    }
    size_t pos = fullPath.find(baseDir);
    if (pos == 0) {
        std::string relative = fullPath.substr(baseDir.size());
        if (!relative.empty() && relative[0] == '/') {
            return relative.substr(1);
        }
        return relative;
    }
    return fullPath;
}

std::vector<std::string> DiskUtils::MergeOutputLines(const std::vector<std::string>& output)
{
    std::vector<std::string> mergedLines;
    std::string accumulatedLine;
    for (const auto& line : output) {
        if (line.empty()) {
            if (!accumulatedLine.empty()) {
                mergedLines.push_back(accumulatedLine);
                accumulatedLine.clear();
            }
            continue;
        }
        size_t firstNonSpace = line.find_first_not_of(' ');
        char firstChar = (firstNonSpace != std::string::npos) ? line[firstNonSpace] : ' ';
        bool isContinuation = (firstChar != '-' && firstChar != 'd' &&
            line.find("Directory listing of") == std::string::npos &&
            line.find('[') == std::string::npos);
        if (isContinuation) {
            accumulatedLine = accumulatedLine.empty() ? line : accumulatedLine + " " + line;
        } else {
            if (!accumulatedLine.empty()) {
                mergedLines.push_back(accumulatedLine);
            }
            accumulatedLine = line;
        }
    }
    if (!accumulatedLine.empty()) {
        mergedLines.push_back(accumulatedLine);
    }
    return mergedLines;
}

std::string DiskUtils::ParseDirectoryPath(const std::string& line)
{
    size_t start = line.find("Directory listing of");
    if (start == std::string::npos) {
        return "";
    }
    size_t pathStart = line.find('/', start);
    if (pathStart == std::string::npos) {
        return "";
    }
    size_t pathEnd = line.find_last_of('/');
    if (pathEnd <= pathStart) {
        return "";
    }
    return line.substr(pathStart, pathEnd - pathStart);
}

bool DiskUtils::IsFileEntry(const std::string& line, char& entryType)
{
    size_t firstNonSpace = line.find_first_not_of(' ');
    if (firstNonSpace == std::string::npos) {
        return false;
    }
    std::string trimmedLine = line.substr(firstNonSpace);
    entryType = trimmedLine[0];
    return (entryType == '-' || entryType == 'd');
}

std::string DiskUtils::ParseFileName(const std::string& trimmedLine)
{
    size_t bracketEnd = trimmedLine.rfind(']');
    if (bracketEnd == std::string::npos) {
        return "";
    }
    std::string name = trimmedLine.substr(bracketEnd + 1);
    size_t nameStart = name.find_first_not_of(' ');
    if (nameStart != std::string::npos) {
        name = name.substr(nameStart);
    }
    size_t nameEnd = name.find_last_not_of(' ');
    if (nameEnd != std::string::npos) {
        name = name.substr(0, nameEnd + 1);
    }
    if (name.empty() || name == "." || name == "..") {
        return "";
    }
    size_t semicolonPos = name.find(';');
    if (semicolonPos != std::string::npos) {
        name = name.substr(0, semicolonPos);
    }
    return name;
}

int32_t DiskUtils::GenerateChecksums(const std::string& dirPath, const std::string& checksumFilePath)
{
    LOGI("GenerateChecksums: generating MD5 for %{public}s", dirPath.c_str());
    std::vector<std::string> cmd = {"find", dirPath, "-type", "f", "-exec", "md5sum", "{}", ";"};
    std::vector<std::string> output;
    int32_t err = ForkExec(cmd, &output);
    if (err != E_OK) {
        LOGE("GenerateChecksums: find/md5sum failed for %{public}s", dirPath.c_str());
        return E_ERR;
    }
    std::string checksumContent;
    for (const auto& s : output) {
        checksumContent += s + "\n";
    }
    std::string errMsg;
    if (!WriteFileSync(checksumFilePath.c_str(),
                       reinterpret_cast<const uint8_t*>(checksumContent.c_str()),
                       checksumContent.size(), errMsg)) {
        LOGE("GenerateChecksums: write checksum failed: %{public}s", errMsg.c_str());
        return E_ERR;
    }
    return E_OK;
}

std::map<std::string, std::string> DiskUtils::ParseChecksumFile(
    const std::string& checksumContent, const std::string& basePath)
{
    std::map<std::string, std::string> checksumMap;
    std::vector<std::string> lines = SplitString(checksumContent, '\n');
    for (const auto& line : lines) {
        if (line.empty()) {
            continue;
        }
        size_t pos = line.find("  ");
        if (pos != std::string::npos) {
            std::string md5 = line.substr(0, pos);
            std::string filePath = line.substr(pos + 2);
            std::string relativePath = GetRelativePath(filePath, basePath);
            checksumMap[relativePath] = md5;
        }
    }
    return checksumMap;
}

int32_t DiskUtils::CompareChecksums(
    const std::map<std::string, std::string>& sourceMap,
    const std::map<std::string, std::string>& discMap)
{
    constexpr int32_t E_VERIFY_BURN_DATA_FAILED = 13600030;
    LOGI("CompareChecksums: comparing, sourceFiles=%{public}zu, discFiles=%{public}zu",
         sourceMap.size(), discMap.size());
    for (const auto& pair : sourceMap) {
        const std::string& filename = pair.first;
        const std::string& sourceMd5 = pair.second;
        auto it = discMap.find(filename);
        if (it == discMap.end()) {
            LOGE("CompareChecksums: file not found on disc: %{public}s", filename.c_str());
            return E_VERIFY_BURN_DATA_FAILED;
        }
        if (sourceMd5 != it->second) {
            LOGE("CompareChecksums: MD5 mismatch for file: %{public}s", filename.c_str());
            return E_VERIFY_BURN_DATA_FAILED;
        }
    }
    LOGI("CompareChecksums: checksum comparison passed");
    return E_OK;
}
} // namespace StorageDaemon
} // namespace OHOS
