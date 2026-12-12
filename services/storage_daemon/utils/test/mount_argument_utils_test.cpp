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

#include <gtest/gtest.h>

#include <cstring>
#include <string>

#include "utils/mount_argument_utils.h"

namespace OHOS {
namespace StorageDaemon {
namespace Test {
using namespace testing;
using namespace testing::ext;
using namespace OHOS::StorageDaemon::Utils;

namespace {
constexpr int USER_ID = 100;
constexpr int USER_ID_ZERO = 0;
const std::string RELATIVE_PATH = "files";
const std::string RELATIVE_PATH_DATA = "data";
} // namespace

class MountArgumentUtilsTest : public testing::Test {
public:
    static void SetUpTestCase(void) {};
    static void TearDownTestCase() {};
    void SetUp() {};
    void TearDown() {};
};

namespace {
MountArgument MakeArgument(int userId, const std::string &relativePath)
{
    MountArgument argument = {};
    argument.userId_ = userId;
    argument.relativePath_ = relativePath;
    return argument;
}
} // namespace

/**
 * @tc.name: MountArgumentUtilsTest_GetFullDst_001
 * @tc.desc: Verify GetFullDst with normal userId and relativePath.
 * @tc.type: FUNC
 * @tc.require: AR000H09L6
 */
HWTEST_F(MountArgumentUtilsTest, MountArgumentUtilsTest_GetFullDst_001, TestSize.Level1)
{
    MountArgument argument = MakeArgument(USER_ID, RELATIVE_PATH);
    EXPECT_EQ(argument.GetFullDst(), "/mnt/hmdfs/100/files");
}

/**
 * @tc.name: MountArgumentUtilsTest_GetFullDst_002
 * @tc.desc: Verify GetFullDst with default userId and empty relativePath.
 * @tc.type: FUNC
 * @tc.require: AR000H09L6
 */
HWTEST_F(MountArgumentUtilsTest, MountArgumentUtilsTest_GetFullDst_002, TestSize.Level1)
{
    MountArgument argument = MakeArgument(USER_ID_ZERO, "");
    EXPECT_EQ(argument.GetFullDst(), "/mnt/hmdfs/0/");
}

/**
 * @tc.name: MountArgumentUtilsTest_GetFullMediaCloud_001
 * @tc.desc: Verify GetFullMediaCloud path.
 * @tc.type: FUNC
 * @tc.require: AR000H09L6
 */
HWTEST_F(MountArgumentUtilsTest, MountArgumentUtilsTest_GetFullMediaCloud_001, TestSize.Level1)
{
    MountArgument argument = MakeArgument(USER_ID, RELATIVE_PATH);
    EXPECT_EQ(argument.GetFullMediaCloud(), "/mnt/data/100/cloud");
}

/**
 * @tc.name: MountArgumentUtilsTest_GetFullCloud_001
 * @tc.desc: Verify GetFullCloud path.
 * @tc.type: FUNC
 * @tc.require: AR000H09L6
 */
HWTEST_F(MountArgumentUtilsTest, MountArgumentUtilsTest_GetFullCloud_001, TestSize.Level1)
{
    MountArgument argument = MakeArgument(USER_ID, RELATIVE_PATH);
    EXPECT_EQ(argument.GetFullCloud(), "/mnt/data/100/cloud_fuse");
}

/**
 * @tc.name: MountArgumentUtilsTest_GetShareSrc_001
 * @tc.desc: Verify GetShareSrc path.
 * @tc.type: FUNC
 * @tc.require: AR000H09L6
 */
HWTEST_F(MountArgumentUtilsTest, MountArgumentUtilsTest_GetShareSrc_001, TestSize.Level1)
{
    MountArgument argument = MakeArgument(USER_ID, RELATIVE_PATH);
    EXPECT_EQ(argument.GetShareSrc(), "/data/service/el2/100/share");
}

/**
 * @tc.name: MountArgumentUtilsTest_GetShareDst_001
 * @tc.desc: Verify GetShareDst path.
 * @tc.type: FUNC
 * @tc.require: AR000H09L6
 */
HWTEST_F(MountArgumentUtilsTest, MountArgumentUtilsTest_GetShareDst_001, TestSize.Level1)
{
    MountArgument argument = MakeArgument(USER_ID, RELATIVE_PATH);
    EXPECT_EQ(argument.GetShareDst(), "/mnt/share/100");
}

/**
 * @tc.name: MountArgumentUtilsTest_GetCachePath_001
 * @tc.desc: Verify GetCachePath when cloud disk is disabled.
 * @tc.type: FUNC
 * @tc.require: AR000H09L6
 */
HWTEST_F(MountArgumentUtilsTest, MountArgumentUtilsTest_GetCachePath_001, TestSize.Level1)
{
    MountArgument argument = MakeArgument(USER_ID, RELATIVE_PATH);
    argument.enableCloudDisk_ = false;
    EXPECT_EQ(argument.GetCachePath(), "/data/service/el2/100/hmdfs/cache/files_cache/");
}

/**
 * @tc.name: MountArgumentUtilsTest_GetCachePath_002
 * @tc.desc: Verify GetCachePath when cloud disk is enabled.
 * @tc.type: FUNC
 * @tc.require: AR000H09L6
 */
HWTEST_F(MountArgumentUtilsTest, MountArgumentUtilsTest_GetCachePath_002, TestSize.Level1)
{
    MountArgument argument = MakeArgument(USER_ID, RELATIVE_PATH);
    argument.enableCloudDisk_ = true;
    EXPECT_EQ(argument.GetCachePath(), "/data/service/el2/100/hmdfs/cloud/");
}

/**
 * @tc.name: MountArgumentUtilsTest_GetCtrlPath_001
 * @tc.desc: Verify GetCtrlPath has the sysfs hmdfs prefix and cmd suffix.
 * @tc.type: FUNC
 * @tc.require: AR000H09L6
 */
HWTEST_F(MountArgumentUtilsTest, MountArgumentUtilsTest_GetCtrlPath_001, TestSize.Level1)
{
    MountArgument argument = MakeArgument(USER_ID, RELATIVE_PATH);
    std::string ctrlPath = argument.GetCtrlPath();
    EXPECT_EQ(ctrlPath.substr(0, strlen("/sys/fs/hmdfs/")), "/sys/fs/hmdfs/");
    EXPECT_EQ(ctrlPath.substr(ctrlPath.length() - strlen("/cmd")), "/cmd");
}

/**
 * @tc.name: MountArgumentUtilsTest_GetMountPointPrefix_001
 * @tc.desc: Verify GetMountPointPrefix path.
 * @tc.type: FUNC
 * @tc.require: AR000H09L6
 */
HWTEST_F(MountArgumentUtilsTest, MountArgumentUtilsTest_GetMountPointPrefix_001, TestSize.Level1)
{
    MountArgument argument = MakeArgument(USER_ID, RELATIVE_PATH);
    EXPECT_EQ(argument.GetMountPointPrefix(), "/data/service/el2/100/hmdfs");
}

/**
 * @tc.name: MountArgumentUtilsTest_GetSandboxPath_001
 * @tc.desc: Verify GetSandboxPath path.
 * @tc.type: FUNC
 * @tc.require: AR000H09L6
 */
HWTEST_F(MountArgumentUtilsTest, MountArgumentUtilsTest_GetSandboxPath_001, TestSize.Level1)
{
    MountArgument argument = MakeArgument(USER_ID, RELATIVE_PATH);
    EXPECT_EQ(argument.GetSandboxPath(), "/mnt/sandbox/100");
}

/**
 * @tc.name: MountArgumentUtilsTest_GetSharefsDocCurPath_001
 * @tc.desc: Verify GetSharefsDocCurPath path.
 * @tc.type: FUNC
 * @tc.require: AR000H09L6
 */
HWTEST_F(MountArgumentUtilsTest, MountArgumentUtilsTest_GetSharefsDocCurPath_001, TestSize.Level1)
{
    MountArgument argument = MakeArgument(USER_ID, RELATIVE_PATH);
    EXPECT_EQ(argument.GetSharefsDocCurPath(), "/mnt/user/100/sharefs/docs/currentUser");
}

/**
 * @tc.name: MountArgumentUtilsTest_GetCurOtherAppdataPath_001
 * @tc.desc: Verify GetCurOtherAppdataPath path.
 * @tc.type: FUNC
 * @tc.require: AR000H09L6
 */
HWTEST_F(MountArgumentUtilsTest, MountArgumentUtilsTest_GetCurOtherAppdataPath_001, TestSize.Level1)
{
    MountArgument argument = MakeArgument(USER_ID, RELATIVE_PATH);
    EXPECT_EQ(argument.GetCurOtherAppdataPath(), "/mnt/user/100/currentUser/other/appdata");
}

/**
 * @tc.name: MountArgumentUtilsTest_GetMntUserPath_001
 * @tc.desc: Verify GetMntUserPath path.
 * @tc.type: FUNC
 * @tc.require: AR000H09L6
 */
HWTEST_F(MountArgumentUtilsTest, MountArgumentUtilsTest_GetMntUserPath_001, TestSize.Level1)
{
    MountArgument argument = MakeArgument(USER_ID, RELATIVE_PATH);
    EXPECT_EQ(argument.GetMntUserPath(), "/mnt/user/100");
}

#ifdef STORAGE_SERVICE_MEDIA_FUSE
/**
 * @tc.name: MountArgumentUtilsTest_GetFullMediaFuse_001
 * @tc.desc: Verify GetFullMediaFuse path.
 * @tc.type: FUNC
 * @tc.require: AR000H09L6
 */
HWTEST_F(MountArgumentUtilsTest, MountArgumentUtilsTest_GetFullMediaFuse_001, TestSize.Level1)
{
    MountArgument argument = MakeArgument(USER_ID, RELATIVE_PATH);
    EXPECT_EQ(argument.GetFullMediaFuse(), "/mnt/data/100/media_fuse/Photo");
}
#endif

/**
 * @tc.name: MountArgumentUtilsTest_Alpha_001
 * @tc.desc: Verify MountArgumentDescriptors::Alpha initializes all fields as expected.
 * @tc.type: FUNC
 * @tc.require: AR000H09L6
 */
HWTEST_F(MountArgumentUtilsTest, MountArgumentUtilsTest_Alpha_001, TestSize.Level1)
{
    MountArgument argument = MountArgumentDescriptors::Alpha(USER_ID, RELATIVE_PATH);
    EXPECT_EQ(argument.userId_, USER_ID);
    EXPECT_EQ(argument.relativePath_, RELATIVE_PATH);
    EXPECT_TRUE(argument.needInitDir_);
    EXPECT_TRUE(argument.useCache_);
    EXPECT_TRUE(argument.useCloudDir_);
    EXPECT_FALSE(argument.caseSensitive_);
    EXPECT_TRUE(argument.enableMergeView_);
    EXPECT_FALSE(argument.enableCloudDisk_);
    EXPECT_FALSE(argument.enableFixupOwnerShip_);
    EXPECT_TRUE(argument.enableOfflineStash_);
    EXPECT_FALSE(argument.isSecurityMode_);
}

/**
 * @tc.name: MountArgumentUtilsTest_Alpha_002
 * @tc.desc: Verify paths derived from Alpha with normal userId.
 * @tc.type: FUNC
 * @tc.require: AR000H09L6
 */
HWTEST_F(MountArgumentUtilsTest, MountArgumentUtilsTest_Alpha_002, TestSize.Level1)
{
    MountArgument argument = MountArgumentDescriptors::Alpha(USER_ID, RELATIVE_PATH);
    EXPECT_EQ(argument.GetFullDst(), "/mnt/hmdfs/100/files");
    EXPECT_EQ(argument.GetShareSrc(), "/data/service/el2/100/share");
    EXPECT_EQ(argument.GetShareDst(), "/mnt/share/100");
    EXPECT_EQ(argument.GetCachePath(), "/data/service/el2/100/hmdfs/cache/files_cache/");
    EXPECT_EQ(argument.GetMountPointPrefix(), "/data/service/el2/100/hmdfs");
    EXPECT_EQ(argument.GetSandboxPath(), "/mnt/sandbox/100");
    EXPECT_EQ(argument.GetMntUserPath(), "/mnt/user/100");
}

/**
 * @tc.name: MountArgumentUtilsTest_Alpha_003
 * @tc.desc: Verify paths derived from Alpha with another userId and relativePath.
 * @tc.type: FUNC
 * @tc.require: AR000H09L6
 */
HWTEST_F(MountArgumentUtilsTest, MountArgumentUtilsTest_Alpha_003, TestSize.Level1)
{
    MountArgument argument = MountArgumentDescriptors::Alpha(USER_ID_ZERO, RELATIVE_PATH_DATA);
    EXPECT_EQ(argument.GetFullDst(), "/mnt/hmdfs/0/data");
    EXPECT_EQ(argument.GetShareSrc(), "/data/service/el2/0/share");
    EXPECT_EQ(argument.GetShareDst(), "/mnt/share/0");
    EXPECT_EQ(argument.GetCachePath(), "/data/service/el2/0/hmdfs/cache/data_cache/");
    EXPECT_EQ(argument.GetMountPointPrefix(), "/data/service/el2/0/hmdfs");
    EXPECT_EQ(argument.GetMntUserPath(), "/mnt/user/0");
}

/**
 * @tc.name: MountArgumentUtilsTest_DefaultArgument_001
 * @tc.desc: Verify default values of MountArgument.
 * @tc.type: FUNC
 * @tc.require: AR000H09L6
 */
HWTEST_F(MountArgumentUtilsTest, MountArgumentUtilsTest_DefaultArgument_001, TestSize.Level1)
{
    MountArgument argument = {};
    EXPECT_EQ(argument.userId_, 0);
    EXPECT_TRUE(argument.relativePath_.empty());
    EXPECT_FALSE(argument.needInitDir_);
    EXPECT_FALSE(argument.useCache_);
    EXPECT_FALSE(argument.useCloudDir_);
    EXPECT_FALSE(argument.caseSensitive_);
    EXPECT_FALSE(argument.enableMergeView_);
    EXPECT_FALSE(argument.enableCloudDisk_);
    EXPECT_FALSE(argument.enableFixupOwnerShip_);
    EXPECT_TRUE(argument.enableOfflineStash_);
    EXPECT_FALSE(argument.isSecurityMode_);
}

/**
 * @tc.name: MountArgumentUtilsTest_DifferentUsers_001
 * @tc.desc: Verify MountArgument paths are isolated by userId.
 * @tc.type: FUNC
 * @tc.require: AR000H09L6
 */
HWTEST_F(MountArgumentUtilsTest, MountArgumentUtilsTest_DifferentUsers_001, TestSize.Level1)
{
    MountArgument user100 = MakeArgument(USER_ID, RELATIVE_PATH);
    MountArgument user105 = MakeArgument(105, RELATIVE_PATH);
    EXPECT_NE(user100.GetFullDst(), user105.GetFullDst());
    EXPECT_NE(user100.GetShareSrc(), user105.GetShareSrc());
    EXPECT_NE(user100.GetCachePath(), user105.GetCachePath());
    EXPECT_NE(user100.GetMountPointPrefix(), user105.GetMountPointPrefix());
    EXPECT_NE(user100.GetSandboxPath(), user105.GetSandboxPath());
    EXPECT_EQ(user105.GetFullDst(), "/mnt/hmdfs/105/files");
    EXPECT_EQ(user105.GetCachePath(), "/data/service/el2/105/hmdfs/cache/files_cache/");
}
} // namespace Test
} // namespace StorageDaemon
} // namespace OHOS
