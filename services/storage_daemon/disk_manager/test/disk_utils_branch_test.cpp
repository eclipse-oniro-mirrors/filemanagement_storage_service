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

#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <sys/xattr.h>
#include <cerrno>
#include <climits>
#include <cstring>
#include <fstream>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "disk_manager/disk/disk_utils.h"
#include "disk_manager/disk/disk_common_utils.h"
#include "mock/disk_utils_mock.h"
#include "mock/file_utils_mock.h"
#include "securec.h"
#include "storage_service_errno.h"

// ioctl override globals are defined in disk_utils_test.cpp (same test binary)
extern int g_ioctlRet;
extern int g_ioctlInfo;
extern int g_ioctlIntVal;

int g_readlinkRet = 0;
char g_readlinkBuf[PATH_MAX] = { 0 };
int g_strncpyRet = 0;

extern "C" ssize_t readlink(const char *path, char *buf, size_t bufsiz)
{
    (void)path;
    if (g_readlinkRet != 0 || buf == nullptr) {
        errno = ENOENT;
        return -1;
    }
    size_t len = strlen(g_readlinkBuf);
    if (len >= bufsiz) {
        len = bufsiz - 1;
    }
    if (len > 0 && memcpy_s(buf, bufsiz, g_readlinkBuf, len) != EOK) {
        return -1;
    }
    return static_cast<ssize_t>(len);
}

extern "C" errno_t strncpy_s(char *dest, size_t destMax, const char *src, size_t count)
{
    if (g_strncpyRet != 0) {
        return g_strncpyRet;
    }
    if (dest == nullptr || src == nullptr || destMax == 0) {
        return EINVAL;
    }
    size_t len = strnlen(src, count);
    if (len >= destMax) {
        return ERANGE;
    }
    if (len > 0 && memcpy_s(dest, destMax, src, len) != EOK) {
        return EINVAL;
    }
    dest[len] = '\0';
    return EOK;
}

namespace OHOS {
namespace StorageDaemon {
using namespace testing;
using namespace testing::ext;

namespace {
constexpr int64_t VERIFY_BURN_DATA_FAILED = 13600030;
}

class ExtDiskUtilsBranchTest : public testing::Test {
public:
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp();
    void TearDown();
    static inline std::shared_ptr<DiskUtilMoc> diskUtilMoc_ = nullptr;
    static inline std::shared_ptr<FileUtilMoc> fileUtilMoc_ = nullptr;
    static inline std::string testDevPath_;
};

void ExtDiskUtilsBranchTest::SetUpTestCase(void)
{
    testDevPath_ = "/dev/block/disk_utils_branch_test_" + std::to_string(getpid());
    int fd = creat(testDevPath_.c_str(), 0600);
    if (fd >= 0) {
        close(fd);
    }
}

void ExtDiskUtilsBranchTest::TearDownTestCase(void)
{
    unlink(testDevPath_.c_str());
}

void ExtDiskUtilsBranchTest::SetUp(void)
{
    diskUtilMoc_ = std::make_shared<DiskUtilMoc>();
    DiskUtilMoc::diskUtilMoc = diskUtilMoc_;

    fileUtilMoc_ = std::make_shared<FileUtilMoc>();
    FileUtilMoc::fileUtilMoc = fileUtilMoc_;

    g_ioctlRet = 0;
    g_ioctlInfo = 0;
    g_ioctlIntVal = -1;
    g_readlinkRet = 0;
    g_readlinkBuf[0] = '\0';
    g_strncpyRet = 0;
}

void ExtDiskUtilsBranchTest::TearDown(void)
{
    DiskUtilMoc::diskUtilMoc = nullptr;
    diskUtilMoc_ = nullptr;

    FileUtilMoc::fileUtilMoc = nullptr;
    fileUtilMoc_ = nullptr;
}

/**
 * @tc.name: ParseBurnOptions_EmptyOptions_001
 * @tc.desc: Verify ParseBurnOptions returns E_PARAMS_INVALID when burnOptions is empty.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, ParseBurnOptions_EmptyOptions_001, TestSize.Level1)
{
    BurnOptions options;
    EXPECT_EQ(ParseBurnOptions("", options), E_PARAMS_INVALID);
}

/**
 * @tc.name: ParseBurnOptions_MissingRequiredField_001
 * @tc.desc: Verify ParseBurnOptions returns E_PARAMS_INVALID when required fields are missing.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, ParseBurnOptions_MissingRequiredField_001, TestSize.Level1)
{
    BurnOptions options;
    EXPECT_EQ(ParseBurnOptions("diskName=utdisk", options), E_PARAMS_INVALID);
}

/**
 * @tc.name: ParseBurnOptions_EmptyValue_001
 * @tc.desc: Verify ParseBurnOptions returns E_PARAMS_INVALID when a required value is empty.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, ParseBurnOptions_EmptyValue_001, TestSize.Level1)
{
    BurnOptions options;
    EXPECT_EQ(ParseBurnOptions("diskName=utdisk\nburnPath=\nfsType=iso9660", options), E_PARAMS_INVALID);
}

/**
 * @tc.name: ParseBurnOptions_BlankValue_001
 * @tc.desc: Verify ParseBurnOptions returns E_PARAMS_INVALID when value trims to empty.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, ParseBurnOptions_BlankValue_001, TestSize.Level1)
{
    BurnOptions options;
    EXPECT_EQ(ParseBurnOptions("diskName=   \nburnPath=/data/iso\nfsType=iso9660", options), E_PARAMS_INVALID);
}

/**
 * @tc.name: ParseBurnOptions_InvalidLineSkipped_001
 * @tc.desc: Verify ParseBurnOptions ignores lines without '=' and empty lines, warns on unknown keys.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, ParseBurnOptions_InvalidLineSkipped_001, TestSize.Level1)
{
    BurnOptions options;
    const std::string burnOptions = "invalidline\n\n"
        "diskName=utdisk\nburnPath=/data/iso\nfsType=iso9660\nunknownKey=value";
    EXPECT_EQ(ParseBurnOptions(burnOptions, options), E_OK);
    EXPECT_EQ(options.diskName, "utdisk");
    EXPECT_EQ(options.burnPath, "/data/iso");
    EXPECT_EQ(options.fsType, "iso9660");
}

/**
 * @tc.name: ParseBurnOptions_AllFields_001
 * @tc.desc: Verify ParseBurnOptions parses all supported fields successfully.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, ParseBurnOptions_AllFields_001, TestSize.Level1)
{
    BurnOptions options;
    const std::string burnOptions = "diskName=utdisk\nburnPath=/data/iso\nfsType=iso9660\n"
        "isIsoImage=true\nisIncBurnSupport=1\nisVerifyBurn=0\nburnSpeed=2.4";
    EXPECT_EQ(ParseBurnOptions(burnOptions, options), E_OK);
    EXPECT_EQ(options.diskName, "utdisk");
    EXPECT_EQ(options.burnPath, "/data/iso");
    EXPECT_EQ(options.fsType, "iso9660");
    EXPECT_TRUE(options.isIsoImage);
    EXPECT_TRUE(options.isIncBurnSupport);
    EXPECT_FALSE(options.isVerifyBurn);
    EXPECT_EQ(options.burnSpeed, "2.4");
}

/**
 * @tc.name: ParseBurnOptions_InvalidBurnSpeed_001
 * @tc.desc: Verify ParseBurnOptions returns E_PARAMS_INVALID for invalid burnSpeed values.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, ParseBurnOptions_InvalidBurnSpeed_001, TestSize.Level1)
{
    BurnOptions options;
    const std::string base = "diskName=utdisk\nburnPath=/data/iso\nfsType=iso9660\n";
    EXPECT_EQ(ParseBurnOptions(base + "burnSpeed=abc", options), E_PARAMS_INVALID);
    EXPECT_EQ(ParseBurnOptions(base + "burnSpeed=2x", options), E_PARAMS_INVALID);
    EXPECT_EQ(ParseBurnOptions(base + "burnSpeed=-1", options), E_PARAMS_INVALID);
}

/**
 * @tc.name: ValidateBurnOptions_EmptyDiskName_001
 * @tc.desc: Verify ValidateBurnOptions returns E_PARAMS_INVALID when diskName is empty.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, ValidateBurnOptions_EmptyDiskName_001, TestSize.Level1)
{
    BurnOptions options;
    options.diskName = "";
    options.burnPath = testDevPath_;
    options.fsType = "iso9660";
    options.isIsoImage = true;
    EXPECT_CALL(*fileUtilMoc_, IsFilePathInvalid(_)).WillRepeatedly(Return(false));
    EXPECT_EQ(ValidateBurnOptions(options), E_PARAMS_INVALID);
}

/**
 * @tc.name: ValidateBurnOptions_EmptyBurnPath_001
 * @tc.desc: Verify ValidateBurnOptions returns E_PARAMS_INVALID when burnPath is empty.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, ValidateBurnOptions_EmptyBurnPath_001, TestSize.Level1)
{
    BurnOptions options;
    options.diskName = "utdisk";
    options.burnPath = "";
    options.fsType = "iso9660";
    options.isIsoImage = false;
    EXPECT_CALL(*fileUtilMoc_, IsFilePathInvalid(_)).WillRepeatedly(Return(false));
    EXPECT_EQ(ValidateBurnOptions(options), E_PARAMS_INVALID);
}

/**
 * @tc.name: ValidateBurnOptions_BurnPathNotExist_001
 * @tc.desc: Verify ValidateBurnOptions returns E_PARAMS_INVALID when burnPath does not exist.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, ValidateBurnOptions_BurnPathNotExist_001, TestSize.Level1)
{
    BurnOptions options;
    options.diskName = "utdisk";
    options.burnPath = "/data/local/ut_nonexistent_" + std::to_string(getpid());
    options.fsType = "iso9660";
    options.isIsoImage = false;
    EXPECT_CALL(*fileUtilMoc_, IsFilePathInvalid(_)).WillRepeatedly(Return(false));
    EXPECT_EQ(ValidateBurnOptions(options), E_PARAMS_INVALID);
}

/**
 * @tc.name: ValidateBurnOptions_IsoImageNotRegularFile_001
 * @tc.desc: Verify ValidateBurnOptions fails when isIsoImage is true but burnPath is a directory.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, ValidateBurnOptions_IsoImageNotRegularFile_001, TestSize.Level1)
{
    mkdir("/data/local", 0755);
    std::string dirPath = "/data/local/ut_valburn_dir_" + std::to_string(getpid());
    rmdir(dirPath.c_str());
    ASSERT_EQ(mkdir(dirPath.c_str(), 0755), 0);
    BurnOptions options;
    options.diskName = "utdisk";
    options.burnPath = dirPath;
    options.fsType = "iso9660";
    options.isIsoImage = true;
    EXPECT_CALL(*fileUtilMoc_, IsFilePathInvalid(_)).WillRepeatedly(Return(false));
    EXPECT_EQ(ValidateBurnOptions(options), E_PARAMS_INVALID);
    rmdir(dirPath.c_str());
}

/**
 * @tc.name: ValidateBurnOptions_NotIsoImageNotDirectory_001
 * @tc.desc: Verify ValidateBurnOptions fails when isIsoImage is false but burnPath is a regular file.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, ValidateBurnOptions_NotIsoImageNotDirectory_001, TestSize.Level1)
{
    BurnOptions options;
    options.diskName = "utdisk";
    options.burnPath = testDevPath_;
    options.fsType = "iso9660";
    options.isIsoImage = false;
    EXPECT_CALL(*fileUtilMoc_, IsFilePathInvalid(_)).WillRepeatedly(Return(false));
    EXPECT_EQ(ValidateBurnOptions(options), E_PARAMS_INVALID);
}

/**
 * @tc.name: ValidateBurnOptions_IsoImageRegularFile_001
 * @tc.desc: Verify ValidateBurnOptions succeeds when isIsoImage is true and burnPath is a regular file.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, ValidateBurnOptions_IsoImageRegularFile_001, TestSize.Level1)
{
    BurnOptions options;
    options.diskName = "utdisk";
    options.burnPath = testDevPath_;
    options.fsType = "iso9660";
    options.isIsoImage = true;
    EXPECT_CALL(*fileUtilMoc_, IsFilePathInvalid(_)).WillRepeatedly(Return(false));
    EXPECT_EQ(ValidateBurnOptions(options), E_OK);
}

/**
 * @tc.name: ValidateBurnOptions_DirectoryBurnPath_001
 * @tc.desc: Verify ValidateBurnOptions succeeds when isIsoImage is false and burnPath is a directory.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, ValidateBurnOptions_DirectoryBurnPath_001, TestSize.Level1)
{
    mkdir("/data/local", 0755);
    std::string dirPath = "/data/local/ut_valburn_dir_" + std::to_string(getpid());
    rmdir(dirPath.c_str());
    ASSERT_EQ(mkdir(dirPath.c_str(), 0755), 0);
    BurnOptions options;
    options.diskName = "utdisk";
    options.burnPath = dirPath;
    options.fsType = "iso9660";
    options.isIsoImage = false;
    EXPECT_CALL(*fileUtilMoc_, IsFilePathInvalid(_)).WillRepeatedly(Return(false));
    EXPECT_EQ(ValidateBurnOptions(options), E_OK);
    rmdir(dirPath.c_str());
}

/**
 * @tc.name: QueryCDStatus_NoCD_001
 * @tc.desc: Verify QueryCDStatus returns E_OK with status 0 when no CD exists.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, QueryCDStatus_NoCD_001, TestSize.Level1)
{
    int32_t status = -1;
    EXPECT_CALL(*diskUtilMoc_, IsExistCD(_, _))
        .WillOnce(Invoke([](const std::string &, bool &isExistCD) { isExistCD = false; return E_OK; }));
    EXPECT_EQ(DiskUtils::QueryCDStatus("/dev/block/uttestdisk", status), E_OK);
    EXPECT_EQ(status, 0);
}

/**
 * @tc.name: QueryCDStatus_BlankCD_001
 * @tc.desc: Verify QueryCDStatus returns status 3 when CD exists and is blank.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, QueryCDStatus_BlankCD_001, TestSize.Level1)
{
    int32_t status = -1;
    EXPECT_CALL(*diskUtilMoc_, IsExistCD(_, _))
        .WillOnce(Invoke([](const std::string &, bool &isExistCD) { isExistCD = true; return E_OK; }));
    EXPECT_CALL(*diskUtilMoc_, GetCDType(_)).WillOnce(Return("CD-R"));
    EXPECT_CALL(*diskUtilMoc_, ReadDiscInfo(_, _, _, _)).WillOnce(Return(E_ERR));
    EXPECT_CALL(*diskUtilMoc_, GetBlkidData(_, _)).WillOnce(Return(""));
    EXPECT_EQ(DiskUtils::QueryCDStatus("/dev/block/uttestdisk", status), E_OK);
    EXPECT_EQ(status, 3);
}

/**
 * @tc.name: QueryCDStatus_NotBlankCD_001
 * @tc.desc: Verify QueryCDStatus returns status 1 when CD exists and has a filesystem.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, QueryCDStatus_NotBlankCD_001, TestSize.Level1)
{
    int32_t status = -1;
    EXPECT_CALL(*diskUtilMoc_, IsExistCD(_, _))
        .WillOnce(Invoke([](const std::string &, bool &isExistCD) { isExistCD = true; return E_OK; }));
    EXPECT_CALL(*diskUtilMoc_, GetCDType(_)).WillOnce(Return("CD-R"));
    EXPECT_CALL(*diskUtilMoc_, ReadDiscInfo(_, _, _, _)).WillOnce(Return(E_ERR));
    EXPECT_CALL(*diskUtilMoc_, GetBlkidData(_, _)).WillOnce(Return("udf"));
    EXPECT_EQ(DiskUtils::QueryCDStatus("/dev/block/uttestdisk", status), E_OK);
    EXPECT_EQ(status, 1);
}

/**
 * @tc.name: IsCDBlank_DiscStatusZero_001
 * @tc.desc: Verify IsCDBlank returns true when disc status byte is 0 (blank).
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, IsCDBlank_DiscStatusZero_001, TestSize.Level1)
{
    EXPECT_CALL(*diskUtilMoc_, GetCDType(_)).WillOnce(Return("CD-RW"));
    EXPECT_CALL(*diskUtilMoc_, ReadDiscInfo(_, _, _, _))
        .WillOnce(Invoke([](const std::string &, int32_t, uint8_t *buf, int len) {
            EXPECT_GE(len, DISC_STATUS_BYTE_INDEX + 1);
            buf[DISC_STATUS_BYTE_INDEX] = 0x00;
            return E_OK;
        }));
    EXPECT_CALL(*diskUtilMoc_, GetBlkidData(_, _)).Times(0);
    EXPECT_TRUE(IsCDBlank("/dev/block/uttestdisk"));
}

/**
 * @tc.name: IsCDBlank_DiscStatusNonZero_001
 * @tc.desc: Verify IsCDBlank falls back to GetBlkidData when disc status is non-zero.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, IsCDBlank_DiscStatusNonZero_001, TestSize.Level1)
{
    EXPECT_CALL(*diskUtilMoc_, GetCDType(_)).WillRepeatedly(Return("CD-RW"));
    EXPECT_CALL(*diskUtilMoc_, ReadDiscInfo(_, _, _, _))
        .WillOnce(Invoke([](const std::string &, int32_t, uint8_t *buf, int) {
            buf[DISC_STATUS_BYTE_INDEX] = 0x01;
            return E_OK;
        }))
        .WillOnce(Invoke([](const std::string &, int32_t, uint8_t *buf, int) {
            buf[DISC_STATUS_BYTE_INDEX] = 0x02;
            return E_OK;
        }));
    EXPECT_CALL(*diskUtilMoc_, GetBlkidData(_, _))
        .WillOnce(Return(""))
        .WillOnce(Return("udf"));
    EXPECT_TRUE(IsCDBlank("/dev/block/uttestdisk"));
    EXPECT_FALSE(IsCDBlank("/dev/block/uttestdisk"));
}

/**
 * @tc.name: EjectCD_WithDriveNode_001
 * @tc.desc: Verify EjectCD uses Eject(driveNode) when an optical drive node is found,
 *           otherwise falls back to ForkExec; both paths return E_OK.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, EjectCD_WithDriveNode_001, TestSize.Level1)
{
    EXPECT_CALL(*fileUtilMoc_, IsFilePathInvalid(_)).WillRepeatedly(Return(false));
    EXPECT_CALL(*fileUtilMoc_, ForkExec(_, _, _)).WillRepeatedly(Return(E_OK));
    ASSERT_EQ(strcpy_s(g_readlinkBuf, sizeof(g_readlinkBuf),
        "../../../devices/pci0000:00/0000:00:1f.2/ata1/target8:0:0/8:0:0:0/block/sda"), EOK);
    EXPECT_EQ(DiskUtils::EjectCD("/dev/block/vol-8-0"), E_OK);
    g_readlinkBuf[0] = '\0';
}

/**
 * @tc.name: Erase_ForkExecFailed_001
 * @tc.desc: Verify Erase returns error when the erase command fails.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, Erase_ForkExecFailed_001, TestSize.Level1)
{
    EXPECT_CALL(*diskUtilMoc_, GetCDType(_)).WillOnce(Return("CD-RW"));
    EXPECT_CALL(*fileUtilMoc_, ForkExec(_, _, _)).WillRepeatedly(Return(E_ERR));
    EXPECT_EQ(DiskUtils::Erase("/dev/block/uttestdisk"), E_ERR);
}

/**
 * @tc.name: Erase_VerifyEraseCmd_001
 * @tc.desc: Verify Erase selects the correct erase command for each disc type.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, Erase_VerifyEraseCmd_001, TestSize.Level1)
{
    struct EraseCmdCase {
        std::string label;
        std::vector<std::string> cmd;
    };
    const std::vector<EraseCmdCase> cases = {
        {"CD-ROM", {"wodim", "dev=/dev/block/uttestdisk", "blank=fast"}},
        {"DVD+RW", {"dvd+rw-format", "-force", "/dev/block/uttestdisk"}},
        {"DVD-RW", {"dvd+rw-format", "-force=full", "/dev/block/uttestdisk"}},
        {"UNKNOWN", {"dvd+rw-format", "-blank", "/dev/block/uttestdisk"}},
    };
    for (const auto &c : cases) {
        EXPECT_CALL(*diskUtilMoc_, GetCDType(_)).WillOnce(Return(c.label));
        std::vector<std::string> eraseCmd;
        EXPECT_CALL(*fileUtilMoc_, ForkExec(_, _, _))
            .Times(3)
            .WillRepeatedly(Invoke([&eraseCmd](std::vector<std::string> &cmd,
                std::vector<std::string> *output, int *) {
                output->push_back("erase output");
                if (!cmd.empty() && cmd[0] != "rm") {
                    eraseCmd = cmd;
                }
                return E_OK;
            }));
        EXPECT_EQ(DiskUtils::Erase("/dev/block/uttestdisk"), E_OK);
        EXPECT_EQ(eraseCmd, c.cmd);
    }
}

/**
 * @tc.name: Erase_CleanTempEntryFailed_001
 * @tc.desc: Verify Erase still succeeds when the entry CleanTempDirectory fails (non-critical).
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, Erase_CleanTempEntryFailed_001, TestSize.Level1)
{
    EXPECT_CALL(*diskUtilMoc_, GetCDType(_)).WillOnce(Return("CD-RW"));
    EXPECT_CALL(*fileUtilMoc_, ForkExec(_, _, _))
        .WillOnce(Return(E_ERR))
        .WillOnce(Return(E_OK))
        .WillOnce(Return(E_OK));
    EXPECT_EQ(DiskUtils::Erase("/dev/block/uttestdisk"), E_OK);
}

/**
 * @tc.name: Erase_CleanTempExitFailed_001
 * @tc.desc: Verify Erase still succeeds when the exit CleanTempDirectory fails (non-critical).
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, Erase_CleanTempExitFailed_001, TestSize.Level1)
{
    EXPECT_CALL(*diskUtilMoc_, GetCDType(_)).WillOnce(Return("CD-RW"));
    EXPECT_CALL(*fileUtilMoc_, ForkExec(_, _, _))
        .WillOnce(Return(E_OK))
        .WillOnce(Return(E_OK))
        .WillOnce(Return(E_ERR));
    EXPECT_EQ(DiskUtils::Erase("/dev/block/uttestdisk"), E_OK);
}

/**
 * @tc.name: Eject_ReadlinkFailed_001
 * @tc.desc: Verify Eject returns E_ERR when readlink of /sys/block/<dev> fails.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, Eject_ReadlinkFailed_001, TestSize.Level1)
{
    EXPECT_CALL(*fileUtilMoc_, IsFilePathInvalid(_)).WillOnce(Return(false));
    g_readlinkRet = -1;
    EXPECT_EQ(DiskUtils::Eject("uttestdisk1"), E_ERR);
    g_readlinkRet = 0;
}

/**
 * @tc.name: Eject_LinkTargetWithoutScsiTarget_001
 * @tc.desc: Verify Eject returns E_ERR when the symlink target has no SCSI target triplet.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, Eject_LinkTargetWithoutScsiTarget_001, TestSize.Level1)
{
    EXPECT_CALL(*fileUtilMoc_, IsFilePathInvalid(_)).WillOnce(Return(false));
    ASSERT_EQ(strcpy_s(g_readlinkBuf, sizeof(g_readlinkBuf), "../devices/virtual/block/loop0"), EOK);
    EXPECT_EQ(DiskUtils::Eject("uttestdisk1"), E_ERR);
    g_readlinkBuf[0] = '\0';
}

/**
 * @tc.name: Eject_Success_001
 * @tc.desc: Verify Eject extracts the SCSI target and invokes wodim with dev=major,minor,lun.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, Eject_Success_001, TestSize.Level1)
{
    EXPECT_CALL(*fileUtilMoc_, IsFilePathInvalid(_)).WillOnce(Return(false));
    ASSERT_EQ(strcpy_s(g_readlinkBuf, sizeof(g_readlinkBuf),
        "../../../devices/pci0000:00/0000:00:1f.2/ata1/target0:0:0/0:0:0:0/block/sda"), EOK);
    std::vector<std::string> captured;
    EXPECT_CALL(*fileUtilMoc_, ForkExec(_, _, _))
        .WillOnce(Invoke([&captured](std::vector<std::string> &cmd, std::vector<std::string> *, int *) {
            captured = cmd;
            return E_OK;
        }));
    EXPECT_EQ(DiskUtils::Eject("uttestdisk1"), E_OK);
    std::vector<std::string> expect = {"wodim", "-d", "-v", "-eject", "dev=0,0,0"};
    EXPECT_EQ(captured, expect);
    g_readlinkBuf[0] = '\0';
}

/**
 * @tc.name: Eject_ForkExecFailed_001
 * @tc.desc: Verify Eject returns the ForkExec error when wodim fails.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, Eject_ForkExecFailed_001, TestSize.Level1)
{
    EXPECT_CALL(*fileUtilMoc_, IsFilePathInvalid(_)).WillOnce(Return(false));
    ASSERT_EQ(strcpy_s(g_readlinkBuf, sizeof(g_readlinkBuf),
        "../../../devices/pci0000:00/0000:00:1f.2/ata1/target0:0:0/0:0:0:0/block/sda"), EOK);
    EXPECT_CALL(*fileUtilMoc_, ForkExec(_, _, _)).WillOnce(Return(E_ERR));
    EXPECT_EQ(DiskUtils::Eject("uttestdisk1"), E_ERR);
    g_readlinkBuf[0] = '\0';
}

/**
 * @tc.name: GetLastNumberSimple_WithNewline_001
 * @tc.desc: Verify GetLastNumberSimple splits lines containing '\n' and finds the n,m pattern.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, GetLastNumberSimple_WithNewline_001, TestSize.Level1)
{
    std::vector<std::string> lines = {"wodim: overview\n", "  34,120  \n"};
    EXPECT_EQ(GetLastNumberSimple(lines), "34,120");
}

/**
 * @tc.name: GetLastNumberSimple_WithoutNewline_001
 * @tc.desc: Verify GetLastNumberSimple matches a plain line without '\n'.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, GetLastNumberSimple_WithoutNewline_001, TestSize.Level1)
{
    std::vector<std::string> lines = {"  34,120  "};
    EXPECT_EQ(GetLastNumberSimple(lines), "34,120");
}

/**
 * @tc.name: GetLastNumberSimple_NoMatch_001
 * @tc.desc: Verify GetLastNumberSimple returns empty when no line matches the pattern.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, GetLastNumberSimple_NoMatch_001, TestSize.Level1)
{
    std::vector<std::string> lines = {"no match here", "another line"};
    EXPECT_EQ(GetLastNumberSimple(lines), "");
    EXPECT_EQ(GetLastNumberSimple({}), "");
}

/**
 * @tc.name: GetIncBurnAddr_ForkExecFailed_001
 * @tc.desc: Verify GetIncBurnAddr returns the ForkExec error code.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, GetIncBurnAddr_ForkExecFailed_001, TestSize.Level1)
{
    std::string incBurnAddr;
    EXPECT_CALL(*fileUtilMoc_, ForkExec(_, _, _)).WillOnce(Return(E_ERR));
    EXPECT_EQ(GetIncBurnAddr("/dev/block/uttestdisk", incBurnAddr), E_ERR);
}

/**
 * @tc.name: GetIncBurnAddr_Success_001
 * @tc.desc: Verify GetIncBurnAddr extracts the incremental burn address from wodim -msinfo output.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, GetIncBurnAddr_Success_001, TestSize.Level1)
{
    std::string incBurnAddr;
    EXPECT_CALL(*fileUtilMoc_, ForkExec(_, _, _))
        .WillOnce(Invoke([](std::vector<std::string> &, std::vector<std::string> *output, int *) {
            output->push_back("  34,120  ");
            return E_OK;
        }));
    EXPECT_EQ(GetIncBurnAddr("/dev/block/uttestdisk", incBurnAddr), E_OK);
    EXPECT_EQ(incBurnAddr, "34,120");
}

/**
 * @tc.name: GetIncBurnAddr_NoMatch_001
 * @tc.desc: Verify GetIncBurnAddr returns E_OK with empty address when no pattern matches.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, GetIncBurnAddr_NoMatch_001, TestSize.Level1)
{
    std::string incBurnAddr;
    EXPECT_CALL(*fileUtilMoc_, ForkExec(_, _, _))
        .WillOnce(Invoke([](std::vector<std::string> &, std::vector<std::string> *output, int *) {
            output->push_back("no address in output");
            return E_OK;
        }));
    EXPECT_EQ(GetIncBurnAddr("/dev/block/uttestdisk", incBurnAddr), E_OK);
    EXPECT_TRUE(incBurnAddr.empty());
}

/**
 * @tc.name: RefreshCDRomMediaNode_NoDriveNode_001
 * @tc.desc: Verify RefreshCDRomMediaNode returns E_ERR when no optical drive node is found.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, RefreshCDRomMediaNode_NoDriveNode_001, TestSize.Level1)
{
    // volName "sr0" contains no dash, so GetOpticalDriveNode returns empty
    EXPECT_EQ(RefreshCDRomMediaNode("/dev/block/sr0"), E_ERR);
}

/**
 * @tc.name: RefreshCDRomMediaNode_WriteFailed_001
 * @tc.desc: Verify RefreshCDRomMediaNode returns E_ERR when writing force_media_change fails.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, RefreshCDRomMediaNode_WriteFailed_001, TestSize.Level1)
{
    // If a 8:0 device exists, writing /sys/block/<dev>/device/force_media_change fails;
    // otherwise GetOpticalDriveNode returns empty. Both paths return E_ERR.
    EXPECT_EQ(RefreshCDRomMediaNode("/dev/block/vol-8-0"), E_ERR);
}

/**
 * @tc.name: GetVolumeOpProcess_NonNumericContent_001
 * @tc.desc: Verify GetVolumeOpProcess returns E_NOT_SUPPORT when progress content is non-numeric.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, GetVolumeOpProcess_NonNumericContent_001, TestSize.Level1)
{
    mkdir("/data/local", 0755);
    mkdir("/data/local/vol_tmp", 0755);
    int fd = open("/data/local/vol_tmp/percent", O_WRONLY | O_CREAT | O_TRUNC, 0600);
    ASSERT_GE(fd, 0);
    ASSERT_EQ(write(fd, "abc", strlen("abc")), 3);
    close(fd);
    EXPECT_CALL(*fileUtilMoc_, IsFilePathInvalid(_)).WillOnce(Return(false));
    int32_t progressPct = 0;
    EXPECT_EQ(DiskUtils::GetVolumeOpProcess("vol123", progressPct), E_NOT_SUPPORT);
    unlink("/data/local/vol_tmp/percent");
    rmdir("/data/local/vol_tmp");
}

/**
 * @tc.name: ReadPartitionTable_StatOkGetMaxVolume_001
 * @tc.desc: Verify ReadPartitionTable calls GetMaxVolume when the device node exists and is not CD.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, ReadPartitionTable_StatOkGetMaxVolume_001, TestSize.Level1)
{
    std::string path = "/dev/block/ut_maxvol_node_" + std::to_string(getpid());
    dev_t dev = makedev(8, 1);
    ASSERT_EQ(mknod(path.c_str(), 0660 | S_IFBLK, dev), 0);
    std::string output;
    int32_t maxVolume = 0;
    EXPECT_CALL(*fileUtilMoc_, ForkExec(_, _, _))
        .WillOnce(Invoke([](std::vector<std::string> &, std::vector<std::string> *lines, int *) {
            lines->push_back("DISK gpt 8:1 100\n");
            return E_OK;
        }));
    EXPECT_CALL(*diskUtilMoc_, GetMaxVolume(_)).WillOnce(Return(7));
    EXPECT_EQ(DiskUtils::ReadPartitionTable(path, output, maxVolume), E_OK);
    EXPECT_EQ(maxVolume, 7);
    unlink(path.c_str());
}

/**
 * @tc.name: DestroyBlockDeviceNode_Success_001
 * @tc.desc: Verify DestroyBlockDeviceNode returns E_OK when the node is removed successfully.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, DestroyBlockDeviceNode_Success_001, TestSize.Level1)
{
    std::string path = "/dev/block/ut_destroy_node_" + std::to_string(getpid());
    dev_t dev = makedev(8, 201);
    ASSERT_EQ(mknod(path.c_str(), 0660 | S_IFBLK, dev), 0);
    EXPECT_EQ(DiskUtils::DestroyBlockDeviceNode(path), E_OK);
    EXPECT_EQ(access(path.c_str(), F_OK), -1);
}

/**
 * @tc.name: Partition_HmfsClearExitStatus2_001
 * @tc.desc: Verify PartitionHmfs treats sgdisk clear exitStatus=2 as success and continues.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, Partition_HmfsClearExitStatus2_001, TestSize.Level1)
{
    EXPECT_CALL(*fileUtilMoc_, ForkExec(_, _, _))
        .WillOnce(Invoke([](std::vector<std::string> &, std::vector<std::string> *, int *exitStatus) {
            *exitStatus = 2;
            return E_ERR;
        }))
        .WillOnce(Return(E_OK));
    EXPECT_EQ(DiskUtils::Partition("/dev/block/uttestdisk", "hmfs"), E_OK);
}

/**
 * @tc.name: FormatPartition_FixTypeIdentifierFailed_001
 * @tc.desc: Verify FormatPartition returns error when the fix-type-identifier command fails.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, FormatPartition_FixTypeIdentifierFailed_001, TestSize.Level1)
{
    std::vector<std::string> cmd = {"sgdisk", "--typecode=1:0c00", "/dev/block/uttestdisk"};
    EXPECT_CALL(*fileUtilMoc_, ForkExec(_, _, _))
        .WillOnce(Return(E_OK))
        .WillOnce(Return(E_ERR));
    EXPECT_EQ(DiskUtils::FormatPartition("/dev/block/uttestdisk", "ext4", "vol", cmd, true), E_ERR);
}

/**
 * @tc.name: GetDiscCapacity_DvdPlusRwSendScsiCmdFailed_001
 * @tc.desc: Verify GetDiscCapacity returns 0 when the READ CAPACITY SCSI command fails for DVD+RW.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, GetDiscCapacity_DvdPlusRwSendScsiCmdFailed_001, TestSize.Level1)
{
    EXPECT_CALL(*diskUtilMoc_, SendScsiCmd(_, _)).WillOnce(Return(-1));
    EXPECT_EQ(DiskUtils::GetDiscCapacity(0, "DVD+RW"), 0);
}

/**
 * @tc.name: GetDiscCapacity_DvdPlusRwCapacityComputed_001
 * @tc.desc: Verify GetDiscCapacity computes (lastLba+1)*blockSize for DVD+RW.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, GetDiscCapacity_DvdPlusRwCapacityComputed_001, TestSize.Level1)
{
    EXPECT_CALL(*diskUtilMoc_, SendScsiCmd(_, _))
        .WillOnce(Invoke([](int, const ScsiCmdInfo &cmdInfo) {
            // last LBA = 99, block size = 512
            cmdInfo.dxferp[0] = 0;
            cmdInfo.dxferp[1] = 0;
            cmdInfo.dxferp[2] = 0;
            cmdInfo.dxferp[3] = 99;
            cmdInfo.dxferp[4] = 0;
            cmdInfo.dxferp[5] = 0;
            cmdInfo.dxferp[6] = 2;
            cmdInfo.dxferp[7] = 0;
            return 0;
        }));
    EXPECT_EQ(DiskUtils::GetDiscCapacity(0, "DVD+RW"), 100 * 512);
}

/**
 * @tc.name: GetDiscCapacity_DvdRwFallbackCapacityComputed_001
 * @tc.desc: Verify GetDiscCapacity falls back to READ CAPACITY when GetDvdTotalCapacity fails for DVD-RW.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, GetDiscCapacity_DvdRwFallbackCapacityComputed_001, TestSize.Level1)
{
    EXPECT_CALL(*diskUtilMoc_, GetDvdTotalCapacity(_, _))
        .WillOnce(Invoke([](int, int64_t &) { return E_ERR; }));
    EXPECT_CALL(*diskUtilMoc_, SendScsiCmd(_, _))
        .WillOnce(Invoke([](int, const ScsiCmdInfo &cmdInfo) {
            cmdInfo.dxferp[0] = 0;
            cmdInfo.dxferp[1] = 0;
            cmdInfo.dxferp[2] = 0;
            cmdInfo.dxferp[3] = 99;
            cmdInfo.dxferp[4] = 0;
            cmdInfo.dxferp[5] = 0;
            cmdInfo.dxferp[6] = 2;
            cmdInfo.dxferp[7] = 0;
            return 0;
        }));
    EXPECT_EQ(DiskUtils::GetDiscCapacity(0, "DVD-RW"), 100 * 512);
}

/**
 * @tc.name: GetCapacity_UsedSizeGreaterThanTotal_001
 * @tc.desc: Verify GetCapacity clamps freeSize to 0 when usedSize is greater than totalSize.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, GetCapacity_UsedSizeGreaterThanTotal_001, TestSize.Level1)
{
    EXPECT_CALL(*diskUtilMoc_, GetCDType(_)).WillRepeatedly(Return("BD-RE"));
    EXPECT_CALL(*diskUtilMoc_, GetBdTrackCapacity(_, _, _))
        .WillOnce(Invoke([](int, int64_t &total, int64_t &used) {
            total = 100;
            used = 200;
            return E_OK;
        }));
    g_ioctlRet = -1;
    EXPECT_CALL(*diskUtilMoc_, ReadDiscInfo(_, _, _, _)).WillOnce(Return(E_ERR));
    EXPECT_CALL(*diskUtilMoc_, GetBlkidData(_, _)).WillOnce(Return("udf"));
    int64_t totalSize = 0;
    int64_t freeSize = -1;
    EXPECT_EQ(DiskUtils::GetCapacity(testDevPath_, totalSize, freeSize), E_OK);
    EXPECT_EQ(totalSize, 100);
    EXPECT_EQ(freeSize, 0);
    g_ioctlRet = 0;
}

/**
 * @tc.name: CreateBlockDeviceNode_StrncpyFailed_001
 * @tc.desc: Verify CreateBlockDeviceNode returns E_PARAMS_INVALID when strncpy_s fails.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, CreateBlockDeviceNode_StrncpyFailed_001, TestSize.Level1)
{
    g_strncpyRet = EINVAL;
    int32_t ret = DiskUtils::CreateBlockDeviceNode("/dev/block/nonexistent_node_x", 0600, 8, 1);
    EXPECT_EQ(ret, E_PARAMS_INVALID);
    g_strncpyRet = 0;
}

/**
 * @tc.name: CreateBlockDeviceNode_RealpathEscape_001
 * @tc.desc: Verify CreateBlockDeviceNode rejects a path whose realpath escapes /dev/block/.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, CreateBlockDeviceNode_RealpathEscape_001, TestSize.Level1)
{
    std::string target = "/tmp/ut_escape_target_" + std::to_string(getpid());
    std::string link = "/dev/block/ut_escape_link_" + std::to_string(getpid());
    int fd = creat(target.c_str(), 0600);
    ASSERT_GE(fd, 0);
    close(fd);
    ASSERT_EQ(symlink(target.c_str(), link.c_str()), 0);
    int32_t ret = DiskUtils::CreateBlockDeviceNode(link, 0600, 8, 1);
    EXPECT_EQ(ret, E_PARAMS_INVALID);
    unlink(link.c_str());
    unlink(target.c_str());
}

/**
 * @tc.name: CreateBlockDeviceNode_ParentSubdir_001
 * @tc.desc: Verify CreateBlockDeviceNode accepts a node whose parent resolves under /dev/block/.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, CreateBlockDeviceNode_ParentSubdir_001, TestSize.Level1)
{
    std::string dir = "/dev/block/ut_subdir_" + std::to_string(getpid());
    std::string node = dir + "/node";
    rmdir(dir.c_str());
    ASSERT_EQ(mkdir(dir.c_str(), 0755), 0);
    EXPECT_EQ(DiskUtils::CreateBlockDeviceNode(node, 0600, 8, 1), E_OK);
    unlink(node.c_str());
    rmdir(dir.c_str());
}

/**
 * @tc.name: IsMtpDeviceInUse_NonMtpPath_001
 * @tc.desc: Verify IsMtpDeviceInUse returns false for a non-MTP path.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, IsMtpDeviceInUse_NonMtpPath_001, TestSize.Level1)
{
    EXPECT_FALSE(DiskUtils::IsMtpDeviceInUse("/dev/block/sda"));
}

/**
 * @tc.name: IsMtpDeviceInUse_GetxattrFailed_001
 * @tc.desc: Verify IsMtpDeviceInUse returns false when getxattr fails on an MTP path.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, IsMtpDeviceInUse_GetxattrFailed_001, TestSize.Level1)
{
    EXPECT_FALSE(DiskUtils::IsMtpDeviceInUse("/mnt/data/external/mtp/ut_nonexistent"));
}

/**
 * @tc.name: IsMtpDeviceInUse_XattrValues_001
 * @tc.desc: Verify IsMtpDeviceInUse returns true/false according to the user.queryMtpIsInUse xattr.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, IsMtpDeviceInUse_XattrValues_001, TestSize.Level1)
{
    mkdir("/mnt/data", 0755);
    mkdir("/mnt/data/external", 0755);
    mkdir("/mnt/data/external/mtp", 0755);
    std::string mtpFile = "/mnt/data/external/mtp/ut_mtp_inuse_" + std::to_string(getpid());
    int fd = creat(mtpFile.c_str(), 0600);
    if (fd < 0) {
        GTEST_LOG_(INFO) << "skip: cannot create mtp test file";
        return;
    }
    close(fd);
    const char *key = "user.queryMtpIsInUse";
    if (setxattr(mtpFile.c_str(), key, "true", strlen("true"), 0) != 0) {
        GTEST_LOG_(INFO) << "skip: setxattr not supported";
        unlink(mtpFile.c_str());
        return;
    }
    EXPECT_TRUE(DiskUtils::IsMtpDeviceInUse(mtpFile));
    ASSERT_EQ(setxattr(mtpFile.c_str(), key, "false", strlen("false"), 0), 0);
    EXPECT_FALSE(DiskUtils::IsMtpDeviceInUse(mtpFile));
    unlink(mtpFile.c_str());
}

/**
 * @tc.name: QueryUsbIsInUse_EmptyPath_001
 * @tc.desc: Verify QueryUsbIsInUse returns E_PARAMS_NULLPTR_ERR for an empty path.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, QueryUsbIsInUse_EmptyPath_001, TestSize.Level1)
{
    bool isInUse = false;
    EXPECT_EQ(DiskUtils::QueryUsbIsInUse("", isInUse), E_PARAMS_NULLPTR_ERR);
    EXPECT_TRUE(isInUse);
}

/**
 * @tc.name: QueryUsbIsInUse_RealpathFailed_001
 * @tc.desc: Verify QueryUsbIsInUse returns E_PARAMS_INVALID when realpath fails.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, QueryUsbIsInUse_RealpathFailed_001, TestSize.Level1)
{
    bool isInUse = false;
    std::string path = "/data/local/ut_nonexistent_" + std::to_string(getpid());
    EXPECT_EQ(DiskUtils::QueryUsbIsInUse(path, isInUse), E_PARAMS_INVALID);
}

/**
 * @tc.name: QueryUsbIsInUse_PathMismatch_001
 * @tc.desc: Verify QueryUsbIsInUse returns E_PARAMS_INVALID when realpath differs from the input path.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, QueryUsbIsInUse_PathMismatch_001, TestSize.Level1)
{
    mkdir("/data/local", 0755);
    std::string base = "/data/local/ut_usb_" + std::to_string(getpid());
    std::string target = base + "_target";
    std::string link = base + "_link";
    int fd = creat(target.c_str(), 0600);
    ASSERT_GE(fd, 0);
    close(fd);
    ASSERT_EQ(symlink(target.c_str(), link.c_str()), 0);
    bool isInUse = false;
    EXPECT_EQ(DiskUtils::QueryUsbIsInUse(link, isInUse), E_PARAMS_INVALID);
    unlink(link.c_str());
    unlink(target.c_str());
}

/**
 * @tc.name: QueryUsbIsInUse_IoctlFailed_001
 * @tc.desc: Verify QueryUsbIsInUse returns E_IOCTL_FAILED when the busy-check ioctl fails.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, QueryUsbIsInUse_IoctlFailed_001, TestSize.Level1)
{
    bool isInUse = false;
    g_ioctlRet = -1;
    EXPECT_EQ(DiskUtils::QueryUsbIsInUse(testDevPath_, isInUse), E_IOCTL_FAILED);
    g_ioctlRet = 0;
}

/**
 * @tc.name: QueryUsbIsInUse_DeviceInUse_001
 * @tc.desc: Verify QueryUsbIsInUse returns E_OK with isInUse=true when the device is busy.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, QueryUsbIsInUse_DeviceInUse_001, TestSize.Level1)
{
    bool isInUse = false;
    g_ioctlRet = 0;
    g_ioctlIntVal = 1;
    EXPECT_EQ(DiskUtils::QueryUsbIsInUse(testDevPath_, isInUse), E_OK);
    EXPECT_TRUE(isInUse);
}

/**
 * @tc.name: QueryUsbIsInUse_DeviceNotInUse_001
 * @tc.desc: Verify QueryUsbIsInUse returns E_OK with isInUse=false when the device is not busy.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, QueryUsbIsInUse_DeviceNotInUse_001, TestSize.Level1)
{
    bool isInUse = true;
    g_ioctlRet = 0;
    g_ioctlIntVal = 0;
    EXPECT_EQ(DiskUtils::QueryUsbIsInUse(testDevPath_, isInUse), E_OK);
    EXPECT_FALSE(isInUse);
}

/**
 * @tc.name: SplitString_Basic_001
 * @tc.desc: Verify SplitString splits on the delimiter including empty tokens.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, SplitString_Basic_001, TestSize.Level1)
{
    EXPECT_EQ(DiskUtils::SplitString("a,b,c", ','),
        (std::vector<std::string>{"a", "b", "c"}));
    EXPECT_EQ(DiskUtils::SplitString("a", ','), (std::vector<std::string>{"a"}));
    EXPECT_EQ(DiskUtils::SplitString("", ','), (std::vector<std::string>{}));
    EXPECT_EQ(DiskUtils::SplitString("a,", ','), (std::vector<std::string>{"a"}));
    EXPECT_EQ(DiskUtils::SplitString(",a", ','), (std::vector<std::string>{"", "a"}));
}

/**
 * @tc.name: GetRelativePath_Basic_001
 * @tc.desc: Verify GetRelativePath strips the base directory when it is a prefix.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, GetRelativePath_Basic_001, TestSize.Level1)
{
    EXPECT_EQ(DiskUtils::GetRelativePath("/a/b/c", ""), "/a/b/c");
    EXPECT_EQ(DiskUtils::GetRelativePath("/a/b/c", "/a/b"), "c");
    EXPECT_EQ(DiskUtils::GetRelativePath("/a/b", "/a/b"), "");
    EXPECT_EQ(DiskUtils::GetRelativePath("/a/bc", "/a/b"), "c");
    EXPECT_EQ(DiskUtils::GetRelativePath("/x/y", "/a/b"), "/x/y");
}

/**
 * @tc.name: MergeOutputLines_MergeAndFlush_001
 * @tc.desc: Verify MergeOutputLines merges continuation lines and flushes on entry markers.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, MergeOutputLines_MergeAndFlush_001, TestSize.Level1)
{
    std::vector<std::string> input = {
        "first line",
        "second line",
        "-d file entry",
        "  [ descriptor",
        "  dir continue",
        "",
        "Directory listing of /dir",
    };
    std::vector<std::string> expect = {
        "first line second line",
        "-d file entry",
        "  [ descriptor",
        "  dir continue",
        "Directory listing of /dir",
    };
    EXPECT_EQ(DiskUtils::MergeOutputLines(input), expect);
}

/**
 * @tc.name: MergeOutputLines_EmptyInput_001
 * @tc.desc: Verify MergeOutputLines returns empty for empty or blank-only input.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, MergeOutputLines_EmptyInput_001, TestSize.Level1)
{
    EXPECT_EQ(DiskUtils::MergeOutputLines({}), (std::vector<std::string>{}));
    EXPECT_EQ(DiskUtils::MergeOutputLines({""}), (std::vector<std::string>{}));
    EXPECT_EQ(DiskUtils::MergeOutputLines({"abc"}), (std::vector<std::string>{"abc"}));
}

/**
 * @tc.name: ParseDirectoryPath_Basic_001
 * @tc.desc: Verify ParseDirectoryPath extracts the directory from a listing line.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, ParseDirectoryPath_Basic_001, TestSize.Level1)
{
    EXPECT_EQ(DiskUtils::ParseDirectoryPath("no marker line"), "");
    EXPECT_EQ(DiskUtils::ParseDirectoryPath("Directory listing of noslash"), "");
    EXPECT_EQ(DiskUtils::ParseDirectoryPath("Directory listing of /"), "");
    EXPECT_EQ(DiskUtils::ParseDirectoryPath("Directory listing of /dir/sub"), "/dir");
}

/**
 * @tc.name: IsFileEntry_Basic_001
 * @tc.desc: Verify IsFileEntry recognizes '-' and 'd' entries only.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, IsFileEntry_Basic_001, TestSize.Level1)
{
    char entryType = '\0';
    EXPECT_FALSE(DiskUtils::IsFileEntry("   ", entryType));
    EXPECT_TRUE(DiskUtils::IsFileEntry("-rw entry", entryType));
    EXPECT_EQ(entryType, '-');
    EXPECT_TRUE(DiskUtils::IsFileEntry("dr-x entry", entryType));
    EXPECT_EQ(entryType, 'd');
    EXPECT_FALSE(DiskUtils::IsFileEntry("xyz entry", entryType));
}

/**
 * @tc.name: ParseFileName_Basic_001
 * @tc.desc: Verify ParseFileName trims, strips version suffixes and rejects dot entries.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, ParseFileName_Basic_001, TestSize.Level1)
{
    EXPECT_EQ(DiskUtils::ParseFileName("no bracket"), "");
    EXPECT_EQ(DiskUtils::ParseFileName("1234]"), "");
    EXPECT_EQ(DiskUtils::ParseFileName("1234]."), "");
    EXPECT_EQ(DiskUtils::ParseFileName("1234].."), "");
    EXPECT_EQ(DiskUtils::ParseFileName("1234]  name  "), "name");
    EXPECT_EQ(DiskUtils::ParseFileName("1234]name;1"), "name");
}

/**
 * @tc.name: GenerateChecksums_ForkExecFailed_001
 * @tc.desc: Verify GenerateChecksums returns E_ERR when ForkExec fails.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, GenerateChecksums_ForkExecFailed_001, TestSize.Level1)
{
    EXPECT_CALL(*fileUtilMoc_, ForkExec(_, _, _)).WillOnce(Return(E_ERR));
    EXPECT_EQ(DiskUtils::GenerateChecksums("/data/local/ut_dir", "/data/local/ut_cs"), E_ERR);
}

/**
 * @tc.name: GenerateChecksums_WriteFailed_001
 * @tc.desc: Verify GenerateChecksums returns E_ERR when writing the checksum file fails.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, GenerateChecksums_WriteFailed_001, TestSize.Level1)
{
    EXPECT_CALL(*fileUtilMoc_, ForkExec(_, _, _))
        .WillOnce(Invoke([](std::vector<std::string> &, std::vector<std::string> *output, int *) {
            output->push_back("d41d8cd98f00b204e9800998ecf8427e  /data/local/ut/file1");
            return E_OK;
        }));
    std::string badPath = "/data/local/ut_nonexistent_dir_" + std::to_string(getpid()) + "/checksum.md5";
    EXPECT_EQ(DiskUtils::GenerateChecksums("/data/local/ut_dir", badPath), E_ERR);
}

/**
 * @tc.name: GenerateChecksums_Success_001
 * @tc.desc: Verify GenerateChecksums writes the md5sum output to the checksum file.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, GenerateChecksums_Success_001, TestSize.Level1)
{
    mkdir("/data/local", 0755);
    std::string csPath = "/data/local/ut_checksum_" + std::to_string(getpid());
    EXPECT_CALL(*fileUtilMoc_, ForkExec(_, _, _))
        .WillOnce(Invoke([](std::vector<std::string> &, std::vector<std::string> *output, int *) {
            output->push_back("d41d8cd98f00b204e9800998ecf8427e  /data/local/ut/file1");
            return E_OK;
        }));
    EXPECT_EQ(DiskUtils::GenerateChecksums("/data/local/ut_dir", csPath), E_OK);
    std::ifstream ifs(csPath);
    ASSERT_TRUE(ifs.is_open());
    std::string line;
    std::getline(ifs, line);
    ifs.close();
    EXPECT_EQ(line, "d41d8cd98f00b204e9800998ecf8427e  /data/local/ut/file1");
    unlink(csPath.c_str());
}

/**
 * @tc.name: ParseChecksumFile_Basic_001
 * @tc.desc: Verify ParseChecksumFile maps relative file paths to their md5 values.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, ParseChecksumFile_Basic_001, TestSize.Level1)
{
    const std::string content = "d41d8cd98f00b204e9800998ecf8427e  /data/local/ut/file1\n"
        "0123456789abcdef0123456789abcdef  /data/local/ut/file2\n"
        "invalidline\n"
        "\n";
    auto result = DiskUtils::ParseChecksumFile(content, "/data/local/ut");
    EXPECT_EQ(result.size(), 2u);
    EXPECT_EQ(result["file1"], "d41d8cd98f00b204e9800998ecf8427e");
    EXPECT_EQ(result["file2"], "0123456789abcdef0123456789abcdef");
}

/**
 * @tc.name: CompareChecksums_Success_001
 * @tc.desc: Verify CompareChecksums returns E_OK when all source files match the disc.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, CompareChecksums_Success_001, TestSize.Level1)
{
    std::map<std::string, std::string> src = {{"file1", "abc"}, {"file2", "def"}};
    std::map<std::string, std::string> disc = {{"file1", "abc"}, {"file2", "def"}};
    EXPECT_EQ(DiskUtils::CompareChecksums(src, disc), E_OK);
}

/**
 * @tc.name: CompareChecksums_FileMissing_001
 * @tc.desc: Verify CompareChecksums fails when a source file is missing on the disc.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, CompareChecksums_FileMissing_001, TestSize.Level1)
{
    std::map<std::string, std::string> src = {{"file1", "abc"}, {"file2", "def"}};
    std::map<std::string, std::string> disc = {{"file1", "abc"}};
    EXPECT_EQ(DiskUtils::CompareChecksums(src, disc), VERIFY_BURN_DATA_FAILED);
}

/**
 * @tc.name: CompareChecksums_Md5Mismatch_001
 * @tc.desc: Verify CompareChecksums fails when an md5 value differs.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, CompareChecksums_Md5Mismatch_001, TestSize.Level1)
{
    std::map<std::string, std::string> src = {{"file1", "abc"}};
    std::map<std::string, std::string> disc = {{"file1", "xyz"}};
    EXPECT_EQ(DiskUtils::CompareChecksums(src, disc), VERIFY_BURN_DATA_FAILED);
}

/**
 * @tc.name: CompareChecksums_EmptySource_001
 * @tc.desc: Verify CompareChecksums returns E_OK when the source map is empty.
 * @tc.type: FUNC
 */
HWTEST_F(ExtDiskUtilsBranchTest, CompareChecksums_EmptySource_001, TestSize.Level1)
{
    std::map<std::string, std::string> src = {};
    std::map<std::string, std::string> disc = {{"file1", "abc"}};
    EXPECT_EQ(DiskUtils::CompareChecksums(src, disc), E_OK);
}
} // namespace StorageDaemon
} // namespace OHOS
