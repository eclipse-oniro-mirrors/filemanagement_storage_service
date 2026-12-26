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
#include <system_ability_definition.h>

#include "accesstoken_kit.h"
#include "bundle_manager_connector.h"
#include "bundlemgr/bundle_mgr_interface.h"
#include "directory_ex.h"
#include "ext_bundle_stats.h"
#include "ipc_skeleton.h"
#include "message_parcel.h"
#include "storage_manager_provider.h"
#include "storage_service_constant.h"
#include "storage_service_constants.h"
#include "storage_service_errno.h"
#include "test/common/help_utils.h"
#include "mock/uece_activation_callback_mock.h"
#include <climits>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

int32_t g_accessTokenType = 1; // 1 == TOKEN_NATIVE
int32_t g_verifyAccessToken = 0; // 0 == PERMISSION_GRANTED
int g_nativeTokenInfoRet = 0;
std::string g_nativeTokenProcessName = "foundation";
pid_t g_testCallingAppUid = 5523; // FOUNDATION_UID
pid_t g_testUpdateServiceAppUid = 6666;
bool g_returnUpdateService = false;

namespace OHOS::Security::AccessToken {
ATokenTypeEnum AccessTokenKit::GetTokenTypeFlag(AccessTokenID tokenID)
{
    if (g_accessTokenType == -1) {
        return Security::AccessToken::TOKEN_INVALID;
    }
    if (g_accessTokenType == 0) {
        return Security::AccessToken::TOKEN_HAP;
    }
    return Security::AccessToken::TOKEN_NATIVE;
}

int AccessTokenKit::VerifyAccessToken(AccessTokenID tokenID, const std::string& permissionName)
{
    return g_verifyAccessToken;
}

int AccessTokenKit::GetNativeTokenInfo(AccessTokenID tokenID, NativeTokenInfo& nativeTokenInfoRes)
{
    nativeTokenInfoRes.processName = g_nativeTokenProcessName;
    return g_nativeTokenInfoRet;
}
}

namespace OHOS {
pid_t IPCSkeleton::GetCallingAppUid()
{
    if (g_returnUpdateService) {
        return g_testUpdateServiceAppUid;
    }
    return g_testCallingAppUid;
}

uint32_t IPCSkeleton::GetCallingTokenID()
{
    uint32_t callingTokenID = 100;
    return callingTokenID;
}
}

namespace OHOS {
namespace StorageManager {
using namespace testing;
using namespace testing::ext;

constexpr pid_t BRANCH_ACCOUNT_UID = 3058;
constexpr pid_t BRANCH_BACKUP_SA_UID = 1089;
constexpr pid_t BRANCH_DFS_UID = 1009;
constexpr pid_t BRANCH_DLP_UID = 3553;
constexpr pid_t BRANCH_SPACE_ABILITY_SERVICE_UID = 7014;
constexpr pid_t BRANCH_ROOT_UID = 0;
constexpr int32_t BRANCH_USER_ID = 100;
constexpr int32_t BRANCH_INVALID_USER_ID = -1;
const int32_t BRANCH_OVER_MAX_USER_ID = StorageService::MAX_USER_ID + 1;
constexpr uint32_t BRANCH_INVALID_LEVEL = 6;
constexpr uint32_t BRANCH_VALID_LEVEL = 2;

class BranchUidGuard {
public:
    explicit BranchUidGuard(pid_t newUid) : oldUid_(g_testCallingAppUid) { g_testCallingAppUid = newUid; }
    ~BranchUidGuard() { g_testCallingAppUid = oldUid_; }
private:
    pid_t oldUid_;
};

class BranchTokenTypeGuard {
public:
    explicit BranchTokenTypeGuard(int32_t newType) : oldType_(g_accessTokenType) { g_accessTokenType = newType; }
    ~BranchTokenTypeGuard() { g_accessTokenType = oldType_; }
private:
    int32_t oldType_;
};

class BranchPermGuard {
public:
    BranchPermGuard() : oldPerm_(g_verifyAccessToken) { g_verifyAccessToken = -1; }
    ~BranchPermGuard() { g_verifyAccessToken = oldPerm_; }
private:
    int32_t oldPerm_;
};

sptr<AppExecFwk::IBundleMgr> g_testBundleMgrProxy = nullptr;

class BranchBundleMgrGuard {
public:
    explicit BranchBundleMgrGuard(const sptr<AppExecFwk::IBundleMgr> &proxy) : oldProxy_(g_testBundleMgrProxy)
    {
        g_testBundleMgrProxy = proxy;
    }
    ~BranchBundleMgrGuard() { g_testBundleMgrProxy = oldProxy_; }
private:
    sptr<AppExecFwk::IBundleMgr> oldProxy_;
};

class BranchMockBundleMgr : public AppExecFwk::IBundleMgr {
public:
    bool GetBundleNameForUid(const int uid, std::string &bundleName) override
    {
        bundleName = bundleName_;
        return getBundleNameRet_;
    }

    ErrCode CreateBundleDataDirWithEl(int32_t userId, AppExecFwk::DataDirEl dirEl) override
    {
        return createDirRet_;
    }

    sptr<IRemoteObject> AsObject() override { return nullptr; }

    std::string bundleName_ = "com.ohos.filemanager";
    bool getBundleNameRet_ = true;
    ErrCode createDirRet_ = 0;
};

BundleMgrConnector::BundleMgrConnector() {}
BundleMgrConnector::~BundleMgrConnector() {}
#ifdef STORAGE_MANAGER_UNIT_TEST
sptr<AppExecFwk::IBundleMgr> BundleMgrConnector::GetBundleMgrProxy()
{
    return g_testBundleMgrProxy;
}
#endif

// Daemon-forwarding results tolerate samgr unavailability in host runs (same convention as
// storage_daemon_communication_test). Permission/parameter branches are asserted strictly.
static bool IsDaemonUnavailableErr(int32_t ret)
{
    return ret == E_SA_IS_NULLPTR || ret == E_SERVICE_IS_NULLPTR || ret == E_REMOTE_IS_NULLPTR;
}

static void BranchStringVecToRawData(const std::vector<std::string> &stringVec, StorageFileRawData &rawData)
{
    std::stringstream ss;
    uint32_t stringCount = stringVec.size();
    ss.write(reinterpret_cast<const char*>(&stringCount), sizeof(stringCount));
    for (uint32_t i = 0; i < stringCount; ++i) {
        uint32_t strLen = stringVec[i].length();
        ss.write(reinterpret_cast<const char*>(&strLen), sizeof(strLen));
        ss.write(stringVec[i].c_str(), strLen);
    }
    std::string result = ss.str();
    rawData.ownedData = std::move(result);
    rawData.data = rawData.ownedData.data();
    rawData.size = rawData.ownedData.size();
}

class StorageManagerProviderBranchTest : public testing::Test {
public:
    static void SetUpTestCase(void){};
    static void TearDownTestCase(void){};
    void SetUp();
    void TearDown();

    StorageManagerProvider *storageManagerProviderTest_;
};

void StorageManagerProviderBranchTest::SetUp(void)
{
    g_returnUpdateService = false;
    g_accessTokenType = 1;
    g_verifyAccessToken = 0;
    g_nativeTokenInfoRet = 0;
    g_nativeTokenProcessName = "foundation";
    storageManagerProviderTest_ = new StorageManagerProvider(STORAGE_MANAGER_MANAGER_ID);
}

void StorageManagerProviderBranchTest::TearDown(void)
{
    if (storageManagerProviderTest_ != nullptr) {
        delete storageManagerProviderTest_;
        storageManagerProviderTest_ = nullptr;
    }
}

/**
 * @tc.name: StorageManagerProviderBranchTest_OnStop_001
 * @tc.desc: Verify OnStop branch.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_OnStop_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_OnStop_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    storageManagerProviderTest_->OnStop();
    ASSERT_TRUE(true);
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_OnStop_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_OnAddSystemAbility_001
 * @tc.desc: Verify OnAddSystemAbility for both common event service and unrelated id branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_OnAddSystemAbility_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_OnAddSystemAbility_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    std::string deviceId = "test";
    storageManagerProviderTest_->OnAddSystemAbility(COMMON_EVENT_SERVICE_ID, deviceId);
    storageManagerProviderTest_->OnAddSystemAbility(999999, deviceId);
    ASSERT_TRUE(true);
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_OnAddSystemAbility_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_SetPriority_001
 * @tc.desc: Verify SetPriority branch.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_SetPriority_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_SetPriority_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    storageManagerProviderTest_->SetPriority();
    ASSERT_TRUE(true);
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_SetPriority_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_CheckUserIdRange_001
 * @tc.desc: Verify CheckUserIdRange for valid, low-bound and high-bound branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_CheckUserIdRange_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_CheckUserIdRange_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    EXPECT_EQ(storageManagerProviderTest_->CheckUserIdRange(BRANCH_USER_ID), E_OK);
    EXPECT_EQ(storageManagerProviderTest_->CheckUserIdRange(BRANCH_INVALID_USER_ID), E_USERID_RANGE);
    EXPECT_EQ(storageManagerProviderTest_->CheckUserIdRange(BRANCH_OVER_MAX_USER_ID), E_USERID_RANGE);
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_CheckUserIdRange_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_PrepareAddUser_001
 * @tc.desc: Verify PrepareAddUser permission denied, userId range and account uid bypass branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_PrepareAddUser_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_PrepareAddUser_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    uint32_t flags = 3;
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->PrepareAddUser(BRANCH_USER_ID, flags), E_PERMISSION_DENIED);
    }
    EXPECT_EQ(storageManagerProviderTest_->PrepareAddUser(BRANCH_INVALID_USER_ID, flags), E_USERID_RANGE);
    EXPECT_EQ(storageManagerProviderTest_->PrepareAddUser(BRANCH_OVER_MAX_USER_ID, flags), E_USERID_RANGE);
    {
        BranchPermGuard permGuard;
        BranchUidGuard uidGuard(BRANCH_ACCOUNT_UID);
        int32_t ret = storageManagerProviderTest_->PrepareAddUser(BRANCH_USER_ID, flags);
        EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
    }
    int32_t ret = storageManagerProviderTest_->PrepareAddUser(BRANCH_USER_ID, flags);
    EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_PrepareAddUser_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_RemoveUser_001
 * @tc.desc: Verify RemoveUser permission denied, userId range and account uid bypass branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_RemoveUser_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_RemoveUser_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    uint32_t flags = 3;
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->RemoveUser(BRANCH_USER_ID, flags), E_PERMISSION_DENIED);
    }
    EXPECT_EQ(storageManagerProviderTest_->RemoveUser(BRANCH_INVALID_USER_ID, flags), E_USERID_RANGE);
    EXPECT_EQ(storageManagerProviderTest_->RemoveUser(BRANCH_OVER_MAX_USER_ID, flags), E_USERID_RANGE);
    int32_t ret = storageManagerProviderTest_->RemoveUser(BRANCH_USER_ID, flags);
    EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_RemoveUser_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_PrepareStartUser_001
 * @tc.desc: Verify PrepareStartUser permission denied, userId range and account uid bypass branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_PrepareStartUser_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_PrepareStartUser_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->PrepareStartUser(BRANCH_USER_ID), E_PERMISSION_DENIED);
    }
    EXPECT_EQ(storageManagerProviderTest_->PrepareStartUser(BRANCH_INVALID_USER_ID), E_USERID_RANGE);
    EXPECT_EQ(storageManagerProviderTest_->PrepareStartUser(BRANCH_OVER_MAX_USER_ID), E_USERID_RANGE);
    {
        BranchPermGuard permGuard;
        BranchUidGuard uidGuard(BRANCH_ACCOUNT_UID);
        int32_t ret = storageManagerProviderTest_->PrepareStartUser(BRANCH_USER_ID);
        EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
    }
    int32_t ret = storageManagerProviderTest_->PrepareStartUser(BRANCH_USER_ID);
    EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_PrepareStartUser_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_StopUser_001
 * @tc.desc: Verify StopUser permission denied, userId range and account uid bypass branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_StopUser_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_StopUser_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->StopUser(BRANCH_USER_ID), E_PERMISSION_DENIED);
    }
    EXPECT_EQ(storageManagerProviderTest_->StopUser(BRANCH_INVALID_USER_ID), E_USERID_RANGE);
    EXPECT_EQ(storageManagerProviderTest_->StopUser(BRANCH_OVER_MAX_USER_ID), E_USERID_RANGE);
    int32_t ret = storageManagerProviderTest_->StopUser(BRANCH_USER_ID);
    EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_StopUser_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_CompleteAddUser_001
 * @tc.desc: Verify CompleteAddUser permission denied, userId range and account uid bypass branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_CompleteAddUser_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_CompleteAddUser_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->CompleteAddUser(BRANCH_USER_ID), E_PERMISSION_DENIED);
    }
    EXPECT_EQ(storageManagerProviderTest_->CompleteAddUser(BRANCH_INVALID_USER_ID), E_USERID_RANGE);
    EXPECT_EQ(storageManagerProviderTest_->CompleteAddUser(BRANCH_OVER_MAX_USER_ID), E_USERID_RANGE);
    int32_t ret = storageManagerProviderTest_->CompleteAddUser(BRANCH_USER_ID);
    EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_CompleteAddUser_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_GetBundleStats_001
 * @tc.desc: Verify GetBundleStats permission denied and params invalid branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_GetBundleStats_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_GetBundleStats_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    BundleStats bundleStats;
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->GetBundleStats("com.example.app", bundleStats, 0, 0),
            E_PERMISSION_DENIED);
    }
#ifdef STORAGE_STATISTICS_MANAGER
    EXPECT_EQ(storageManagerProviderTest_->GetBundleStats("", bundleStats, 0, 0), E_PARAMS_INVALID);
    EXPECT_EQ(storageManagerProviderTest_->GetBundleStats(std::string(129, 'a'), bundleStats, 0, 0),
        E_PARAMS_INVALID);
    EXPECT_EQ(storageManagerProviderTest_->GetBundleStats("com.example.app", bundleStats, -1, 0),
        E_PARAMS_INVALID);
    int32_t ret = storageManagerProviderTest_->GetBundleStats("com.example.app", bundleStats, 0, 0);
    EXPECT_NE(ret, E_PERMISSION_DENIED);
    EXPECT_NE(ret, E_PARAMS_INVALID);
#else
    EXPECT_EQ(storageManagerProviderTest_->GetBundleStats("", bundleStats, 0, 0), E_NOT_SUPPORT);
#endif
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_GetBundleStats_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_ListUserdataDirInfo_001
 * @tc.desc: Verify ListUserdataDirInfo permission denied and forwarding branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_ListUserdataDirInfo_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_ListUserdataDirInfo_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    std::vector<UserdataDirInfo> scanDirs;
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->ListUserdataDirInfo(scanDirs), E_PERMISSION_DENIED);
    }
    int32_t ret = storageManagerProviderTest_->ListUserdataDirInfo(scanDirs);
    EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_ListUserdataDirInfo_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_SetDirEncryptionPolicy_001
 * @tc.desc: Verify SetDirEncryptionPolicy permission, path, level and userId range branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_SetDirEncryptionPolicy_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_SetDirEncryptionPolicy_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    std::string dirPath = "/data/app/el2/100/base";
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->SetDirEncryptionPolicy(BRANCH_USER_ID, dirPath,
            BRANCH_VALID_LEVEL), E_PERMISSION_DENIED);
    }
    EXPECT_EQ(storageManagerProviderTest_->SetDirEncryptionPolicy(BRANCH_USER_ID, "../evil", BRANCH_VALID_LEVEL),
        E_PARAMS_INVALID);
    EXPECT_EQ(storageManagerProviderTest_->SetDirEncryptionPolicy(BRANCH_USER_ID, dirPath, BRANCH_INVALID_LEVEL),
        E_PARAMS_INVALID);
#ifdef USER_CRYPTO_MANAGER
    EXPECT_EQ(storageManagerProviderTest_->SetDirEncryptionPolicy(BRANCH_INVALID_USER_ID, dirPath,
        BRANCH_VALID_LEVEL), E_USERID_RANGE);
    int32_t ret = storageManagerProviderTest_->SetDirEncryptionPolicy(BRANCH_USER_ID, dirPath,
        BRANCH_VALID_LEVEL);
    EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
#else
    EXPECT_EQ(storageManagerProviderTest_->SetDirEncryptionPolicy(BRANCH_USER_ID, dirPath, BRANCH_VALID_LEVEL),
        E_OK);
#endif
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_SetDirEncryptionPolicy_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_SetDirEncryptionPolicyWithKeyDesc_001
 * @tc.desc: Verify SetDirEncryptionPolicyWithKeyDesc permission, path and level branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest,
    StorageManagerProviderBranchTest_SetDirEncryptionPolicyWithKeyDesc_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_SetDirEncryptionPolicyWithKeyDesc_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    std::string dirPath = "/data/app/el2/100/base";
    std::string keyDesc = "keydesc";
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->SetDirEncryptionPolicyWithKeyDesc(dirPath, BRANCH_VALID_LEVEL,
            keyDesc), E_PERMISSION_DENIED);
    }
    EXPECT_EQ(storageManagerProviderTest_->SetDirEncryptionPolicyWithKeyDesc("../evil", BRANCH_VALID_LEVEL,
        keyDesc), E_PARAMS_INVALID);
    EXPECT_EQ(storageManagerProviderTest_->SetDirEncryptionPolicyWithKeyDesc(dirPath, BRANCH_INVALID_LEVEL,
        keyDesc), E_PARAMS_INVALID);
#ifdef USER_CRYPTO_MANAGER
    int32_t ret = storageManagerProviderTest_->SetDirEncryptionPolicyWithKeyDesc(dirPath, BRANCH_VALID_LEVEL,
        keyDesc);
    EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
#else
    EXPECT_EQ(storageManagerProviderTest_->SetDirEncryptionPolicyWithKeyDesc(dirPath, BRANCH_VALID_LEVEL, keyDesc),
        E_OK);
#endif
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_SetDirEncryptionPolicyWithKeyDesc_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_GetTotalSize_001
 * @tc.desc: Verify GetSystemSize/GetTotalSize/GetFreeSize/GetTotalInodes branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_GetTotalSize_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_GetTotalSize_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    int64_t systemSize = 0;
    int64_t totalSize = 0;
    int64_t freeSize = 0;
    int64_t totalInodes = 0;
#ifdef STORAGE_STATISTICS_MANAGER
    EXPECT_NE(storageManagerProviderTest_->GetSystemSize(systemSize), E_NOT_SUPPORT);
    EXPECT_NE(storageManagerProviderTest_->GetTotalSize(totalSize), E_NOT_SUPPORT);
    EXPECT_NE(storageManagerProviderTest_->GetFreeSize(freeSize), E_NOT_SUPPORT);
    EXPECT_NE(storageManagerProviderTest_->GetTotalInodes(totalInodes), E_NOT_SUPPORT);
#else
    EXPECT_EQ(storageManagerProviderTest_->GetSystemSize(systemSize), E_NOT_SUPPORT);
    EXPECT_EQ(storageManagerProviderTest_->GetTotalSize(totalSize), E_NOT_SUPPORT);
    EXPECT_EQ(storageManagerProviderTest_->GetFreeSize(freeSize), E_NOT_SUPPORT);
    EXPECT_EQ(storageManagerProviderTest_->GetTotalInodes(totalInodes), E_NOT_SUPPORT);
#endif
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_GetTotalSize_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_GetSystemDataSize_001
 * @tc.desc: Verify GetSystemDataSize permission denied and non-sysapp branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_GetSystemDataSize_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_GetSystemDataSize_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    int64_t systemDataSize = 0;
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->GetSystemDataSize(systemDataSize), E_PERMISSION_DENIED);
    }
    {
        BranchTokenTypeGuard tokenGuard(0); // TOKEN_HAP: IsSystemAppByFullTokenID fails in test env
        EXPECT_EQ(storageManagerProviderTest_->GetSystemDataSize(systemDataSize), E_SYS_APP_PERMISSION_DENIED);
    }
#ifdef STORAGE_STATISTICS_MANAGER
    EXPECT_NE(storageManagerProviderTest_->GetSystemDataSize(systemDataSize), E_PERMISSION_DENIED);
    EXPECT_NE(storageManagerProviderTest_->GetSystemDataSize(systemDataSize), E_SYS_APP_PERMISSION_DENIED);
#else
    EXPECT_EQ(storageManagerProviderTest_->GetSystemDataSize(systemDataSize), E_NOT_SUPPORT);
#endif
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_GetSystemDataSize_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_GetUserStorageStats_001
 * @tc.desc: Verify GetUserStorageStats permission denied branch (no userId overload).
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_GetUserStorageStats_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_GetUserStorageStats_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    StorageStats storageStats;
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->GetUserStorageStats(storageStats), E_PERMISSION_DENIED);
    }
#ifdef STORAGE_STATISTICS_MANAGER
    EXPECT_NE(storageManagerProviderTest_->GetUserStorageStats(storageStats), E_PERMISSION_DENIED);
#else
    EXPECT_EQ(storageManagerProviderTest_->GetUserStorageStats(storageStats), E_NOT_SUPPORT);
#endif
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_GetUserStorageStats_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_GetUserStorageStatsByUserId_001
 * @tc.desc: Verify GetUserStorageStats (userId overload) permission and userId range branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_GetUserStorageStatsByUserId_001,
    TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_GetUserStorageStatsByUserId_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    StorageStats storageStats;
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->GetUserStorageStats(BRANCH_USER_ID, storageStats),
            E_PERMISSION_DENIED);
    }
#ifdef STORAGE_STATISTICS_MANAGER
    EXPECT_EQ(storageManagerProviderTest_->GetUserStorageStats(BRANCH_INVALID_USER_ID, storageStats),
        E_USERID_RANGE);
    EXPECT_NE(storageManagerProviderTest_->GetUserStorageStats(BRANCH_USER_ID, storageStats), E_PERMISSION_DENIED);
#else
    EXPECT_EQ(storageManagerProviderTest_->GetUserStorageStats(BRANCH_USER_ID, storageStats), E_NOT_SUPPORT);
#endif
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_GetUserStorageStatsByUserId_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_GetCurrentBundleStats_001
 * @tc.desc: Verify GetCurrentBundleStats forwarding branch.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_GetCurrentBundleStats_001,
    TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_GetCurrentBundleStats_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    BundleStats bundleStats;
#ifdef STORAGE_STATISTICS_MANAGER
    EXPECT_NE(storageManagerProviderTest_->GetCurrentBundleStats(bundleStats, 0), E_NOT_SUPPORT);
#else
    EXPECT_EQ(storageManagerProviderTest_->GetCurrentBundleStats(bundleStats, 0), E_NOT_SUPPORT);
#endif
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_GetCurrentBundleStats_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_EraseAllUserEncryptedKeys_001
 * @tc.desc: Verify EraseAllUserEncryptedKeys permission and update service uid branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_EraseAllUserEncryptedKeys_001,
    TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_EraseAllUserEncryptedKeys_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->EraseAllUserEncryptedKeys(), E_PERMISSION_DENIED);
    }
    EXPECT_EQ(storageManagerProviderTest_->EraseAllUserEncryptedKeys(), E_PERMISSION_DENIED);
    g_returnUpdateService = true;
    int32_t ret = storageManagerProviderTest_->EraseAllUserEncryptedKeys();
#ifdef USER_CRYPTO_MANAGER
    EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
#else
    EXPECT_EQ(ret, E_OK);
#endif
    g_returnUpdateService = false;
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_EraseAllUserEncryptedKeys_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_UpdateUserAuth_001
 * @tc.desc: Verify UpdateUserAuth permission and userId range branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_UpdateUserAuth_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_UpdateUserAuth_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->UpdateUserAuth(BRANCH_USER_ID, 0, {}, {}, {}), E_PERMISSION_DENIED);
    }
#ifdef USER_CRYPTO_MANAGER
    EXPECT_EQ(storageManagerProviderTest_->UpdateUserAuth(BRANCH_INVALID_USER_ID, 0, {}, {}, {}), E_USERID_RANGE);
    int32_t ret = storageManagerProviderTest_->UpdateUserAuth(BRANCH_USER_ID, 0, {}, {}, {});
    EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
#else
    EXPECT_EQ(storageManagerProviderTest_->UpdateUserAuth(BRANCH_USER_ID, 0, {}, {}, {}), E_OK);
#endif
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_UpdateUserAuth_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_ActiveUserKey_001
 * @tc.desc: Verify ActiveUserKey permission, userId range and account uid bypass branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_ActiveUserKey_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_ActiveUserKey_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->ActiveUserKey(BRANCH_USER_ID, {}, {}), E_PERMISSION_DENIED);
    }
    {
        BranchPermGuard permGuard;
        BranchUidGuard uidGuard(BRANCH_ACCOUNT_UID);
#ifdef USER_CRYPTO_MANAGER
        EXPECT_EQ(storageManagerProviderTest_->ActiveUserKey(BRANCH_INVALID_USER_ID, {}, {}), E_USERID_RANGE);
        int32_t ret = storageManagerProviderTest_->ActiveUserKey(BRANCH_USER_ID, {}, {});
        EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
#else
        EXPECT_EQ(storageManagerProviderTest_->ActiveUserKey(BRANCH_USER_ID, {}, {}), E_OK);
#endif
    }
#ifdef USER_CRYPTO_MANAGER
    EXPECT_EQ(storageManagerProviderTest_->ActiveUserKey(BRANCH_INVALID_USER_ID, {}, {}), E_USERID_RANGE);
    int32_t ret = storageManagerProviderTest_->ActiveUserKey(BRANCH_USER_ID, {}, {});
    EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
#else
    EXPECT_EQ(storageManagerProviderTest_->ActiveUserKey(BRANCH_USER_ID, {}, {}), E_OK);
#endif
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_ActiveUserKey_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_InactiveUserKey_001
 * @tc.desc: Verify InactiveUserKey permission and userId range branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_InactiveUserKey_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_InactiveUserKey_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->InactiveUserKey(BRANCH_USER_ID), E_PERMISSION_DENIED);
    }
#ifdef USER_CRYPTO_MANAGER
    EXPECT_EQ(storageManagerProviderTest_->InactiveUserKey(BRANCH_INVALID_USER_ID), E_USERID_RANGE);
    int32_t ret = storageManagerProviderTest_->InactiveUserKey(BRANCH_USER_ID);
    EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
#else
    EXPECT_EQ(storageManagerProviderTest_->InactiveUserKey(BRANCH_USER_ID), E_OK);
#endif
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_InactiveUserKey_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_LockUserScreen_001
 * @tc.desc: Verify LockUserScreen bundle manager and permission branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_LockUserScreen_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_LockUserScreen_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    {
        BranchBundleMgrGuard mgrGuard(nullptr);
        EXPECT_EQ(storageManagerProviderTest_->LockUserScreen(BRANCH_USER_ID), E_SERVICE_IS_NULLPTR);
    }
    {
        sptr<BranchMockBundleMgr> mgr = new BranchMockBundleMgr();
        mgr->getBundleNameRet_ = false;
        BranchBundleMgrGuard mgrGuard(mgr);
        EXPECT_EQ(storageManagerProviderTest_->LockUserScreen(BRANCH_USER_ID), E_BUNDLEMGR_ERROR);
    }
    {
        sptr<BranchMockBundleMgr> mgr = new BranchMockBundleMgr(); // com.ohos.filemanager
        BranchBundleMgrGuard mgrGuard(mgr);
        EXPECT_EQ(storageManagerProviderTest_->LockUserScreen(BRANCH_USER_ID), E_PERMISSION_DENIED);
    }
    {
        sptr<BranchMockBundleMgr> mgr = new BranchMockBundleMgr();
        mgr->bundleName_ = "com.ohos.sceneboard";
        BranchBundleMgrGuard mgrGuard(mgr);
        {
            BranchPermGuard permGuard;
            EXPECT_EQ(storageManagerProviderTest_->LockUserScreen(BRANCH_USER_ID), E_PERMISSION_DENIED);
        }
#ifdef USER_CRYPTO_MANAGER
        EXPECT_EQ(storageManagerProviderTest_->LockUserScreen(BRANCH_INVALID_USER_ID), E_USERID_RANGE);
        int32_t ret = storageManagerProviderTest_->LockUserScreen(BRANCH_USER_ID);
        EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
#else
        EXPECT_EQ(storageManagerProviderTest_->LockUserScreen(BRANCH_USER_ID), E_OK);
#endif
    }
    {
        sptr<BranchMockBundleMgr> mgr = new BranchMockBundleMgr();
        mgr->bundleName_ = "com.ohos.systemui";
        BranchBundleMgrGuard mgrGuard(mgr);
#ifdef USER_CRYPTO_MANAGER
        EXPECT_EQ(storageManagerProviderTest_->LockUserScreen(BRANCH_INVALID_USER_ID), E_USERID_RANGE);
        int32_t ret = storageManagerProviderTest_->LockUserScreen(BRANCH_USER_ID);
        EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
#else
        EXPECT_EQ(storageManagerProviderTest_->LockUserScreen(BRANCH_USER_ID), E_OK);
#endif
    }
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_LockUserScreen_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_GetFileEncryptStatus_001
 * @tc.desc: Verify GetFileEncryptStatus permission and userId range branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_GetFileEncryptStatus_001,
    TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_GetFileEncryptStatus_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    bool isEncrypted = false;
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->GetFileEncryptStatus(BRANCH_USER_ID, isEncrypted),
            E_PERMISSION_DENIED);
    }
#ifdef USER_CRYPTO_MANAGER
    EXPECT_EQ(storageManagerProviderTest_->GetFileEncryptStatus(BRANCH_INVALID_USER_ID, isEncrypted),
        E_USERID_RANGE);
    int32_t ret = storageManagerProviderTest_->GetFileEncryptStatus(BRANCH_USER_ID, isEncrypted);
    EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
#else
    EXPECT_EQ(storageManagerProviderTest_->GetFileEncryptStatus(BRANCH_USER_ID, isEncrypted), E_OK);
#endif
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_GetFileEncryptStatus_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_GetUserNeedActiveStatus_001
 * @tc.desc: Verify GetUserNeedActiveStatus permission and userId range branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_GetUserNeedActiveStatus_001,
    TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_GetUserNeedActiveStatus_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    bool needActive = false;
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->GetUserNeedActiveStatus(BRANCH_USER_ID, needActive),
            E_PERMISSION_DENIED);
    }
#ifdef USER_CRYPTO_MANAGER
    EXPECT_EQ(storageManagerProviderTest_->GetUserNeedActiveStatus(BRANCH_INVALID_USER_ID, needActive),
        E_USERID_RANGE);
    int32_t ret = storageManagerProviderTest_->GetUserNeedActiveStatus(BRANCH_USER_ID, needActive);
    EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
#else
    EXPECT_EQ(storageManagerProviderTest_->GetUserNeedActiveStatus(BRANCH_USER_ID, needActive), E_OK);
#endif
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_GetUserNeedActiveStatus_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_UnlockUserScreen_001
 * @tc.desc: Verify UnlockUserScreen permission and userId range branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_UnlockUserScreen_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_UnlockUserScreen_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->UnlockUserScreen(BRANCH_USER_ID, {}, {}), E_PERMISSION_DENIED);
    }
#ifdef USER_CRYPTO_MANAGER
    EXPECT_EQ(storageManagerProviderTest_->UnlockUserScreen(BRANCH_INVALID_USER_ID, {}, {}), E_USERID_RANGE);
    int32_t ret = storageManagerProviderTest_->UnlockUserScreen(BRANCH_USER_ID, {}, {});
    EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
#else
    EXPECT_EQ(storageManagerProviderTest_->UnlockUserScreen(BRANCH_USER_ID, {}, {}), E_OK);
#endif
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_UnlockUserScreen_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_GetLockScreenStatus_001
 * @tc.desc: Verify GetLockScreenStatus permission and userId range branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_GetLockScreenStatus_001,
    TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_GetLockScreenStatus_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    bool lockScreenStatus = false;
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->GetLockScreenStatus(BRANCH_USER_ID, lockScreenStatus),
            E_PERMISSION_DENIED);
    }
#ifdef USER_CRYPTO_MANAGER
    EXPECT_EQ(storageManagerProviderTest_->GetLockScreenStatus(BRANCH_INVALID_USER_ID, lockScreenStatus),
        E_USERID_RANGE);
    int32_t ret = storageManagerProviderTest_->GetLockScreenStatus(BRANCH_USER_ID, lockScreenStatus);
    EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
#else
    EXPECT_EQ(storageManagerProviderTest_->GetLockScreenStatus(BRANCH_USER_ID, lockScreenStatus), E_OK);
#endif
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_GetLockScreenStatus_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_GenerateAppkey_001
 * @tc.desc: Verify GenerateAppkey permission and userId range branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_GenerateAppkey_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_GenerateAppkey_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    uint32_t hashId = 12345;
    std::string keyId = "keys";
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->GenerateAppkey(hashId, BRANCH_USER_ID, keyId), E_PERMISSION_DENIED);
    }
#ifdef USER_CRYPTO_MANAGER
    EXPECT_EQ(storageManagerProviderTest_->GenerateAppkey(hashId, BRANCH_INVALID_USER_ID, keyId), E_USERID_RANGE);
    int32_t ret = storageManagerProviderTest_->GenerateAppkey(hashId, BRANCH_USER_ID, keyId);
    EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
#else
    EXPECT_EQ(storageManagerProviderTest_->GenerateAppkey(hashId, BRANCH_USER_ID, keyId), E_OK);
#endif
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_GenerateAppkey_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_DeleteAppkey_001
 * @tc.desc: Verify DeleteAppkey permission and empty keyId branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_DeleteAppkey_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_DeleteAppkey_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->DeleteAppkey("keys"), E_PERMISSION_DENIED);
    }
    EXPECT_EQ(storageManagerProviderTest_->DeleteAppkey(""), E_PARAMS_INVALID);
#ifdef USER_CRYPTO_MANAGER
    // QueryActiveOsAccountIds depends on the real os account service; only assert it is forwarded.
    EXPECT_NE(storageManagerProviderTest_->DeleteAppkey("keys"), E_PERMISSION_DENIED);
    EXPECT_NE(storageManagerProviderTest_->DeleteAppkey("keys"), E_PARAMS_INVALID);
#else
    EXPECT_EQ(storageManagerProviderTest_->DeleteAppkey("keys"), E_OK);
#endif
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_DeleteAppkey_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_CreateRecoverKey_001
 * @tc.desc: Verify CreateRecoverKey permission branch.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_CreateRecoverKey_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_CreateRecoverKey_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->CreateRecoverKey(BRANCH_USER_ID, 10, {}, {}),
            E_PERMISSION_DENIED);
    }
#if defined(USER_CRYPTO_MANAGER) && defined(PC_USER_MANAGER)
    EXPECT_EQ(storageManagerProviderTest_->CreateRecoverKey(BRANCH_INVALID_USER_ID, 10, {}, {}), E_USERID_RANGE);
    int32_t ret = storageManagerProviderTest_->CreateRecoverKey(BRANCH_USER_ID, 10, {}, {});
    EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
#else
    EXPECT_EQ(storageManagerProviderTest_->CreateRecoverKey(BRANCH_USER_ID, 10, {}, {}), E_OK);
#endif
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_CreateRecoverKey_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_SetRecoverKey_001
 * @tc.desc: Verify SetRecoverKey permission branch.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_SetRecoverKey_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_SetRecoverKey_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->SetRecoverKey({}, false), E_PERMISSION_DENIED);
    }
#if defined(USER_CRYPTO_MANAGER) && defined(PC_USER_MANAGER)
    int32_t ret = storageManagerProviderTest_->SetRecoverKey({}, false);
    EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
#else
    EXPECT_EQ(storageManagerProviderTest_->SetRecoverKey({}, false), E_OK);
#endif
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_SetRecoverKey_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_UpdateKeyContext_001
 * @tc.desc: Verify UpdateKeyContext permission and userId range branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_UpdateKeyContext_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_UpdateKeyContext_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->UpdateKeyContext(BRANCH_USER_ID), E_PERMISSION_DENIED);
    }
#ifdef USER_CRYPTO_MANAGER
    EXPECT_EQ(storageManagerProviderTest_->UpdateKeyContext(BRANCH_INVALID_USER_ID), E_USERID_RANGE);
    int32_t ret = storageManagerProviderTest_->UpdateKeyContext(BRANCH_USER_ID);
    EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
#else
    EXPECT_EQ(storageManagerProviderTest_->UpdateKeyContext(BRANCH_USER_ID), E_OK);
#endif
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_UpdateKeyContext_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_CreateShareFile_001
 * @tc.desc: Verify CreateShareFile foundation process name/uid branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_CreateShareFile_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_CreateShareFile_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    std::vector<std::string> uriStrVec = {"file1"};
    StorageFileRawData rawData;
    BranchStringVecToRawData(uriStrVec, rawData);
    StorageFileRawData fileRawData;
    fileRawData.size = rawData.size;
    fileRawData.RawDataCpy(rawData.data);
    uint32_t tokenId = 12345;
    uint32_t flag = 1;
    std::vector<int32_t> funcResult;
    {
        BranchUidGuard uidGuard(9999); // not FOUNDATION_UID
        EXPECT_EQ(storageManagerProviderTest_->CreateShareFile(fileRawData, tokenId, flag, funcResult),
            E_PERMISSION_DENIED);
    }
    {
        g_nativeTokenInfoRet = -1;
        EXPECT_EQ(storageManagerProviderTest_->CreateShareFile(fileRawData, tokenId, flag, funcResult),
            E_PERMISSION_DENIED);
        g_nativeTokenInfoRet = 0;
    }
    {
        g_nativeTokenProcessName = "not_foundation";
        EXPECT_EQ(storageManagerProviderTest_->CreateShareFile(fileRawData, tokenId, flag, funcResult),
            E_PERMISSION_DENIED);
        g_nativeTokenProcessName = "foundation";
    }
    EXPECT_EQ(storageManagerProviderTest_->CreateShareFile(fileRawData, tokenId, flag, funcResult), E_OK);
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_CreateShareFile_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_DeleteShareFile_001
 * @tc.desc: Verify DeleteShareFile foundation process name/uid branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_DeleteShareFile_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_DeleteShareFile_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    std::vector<std::string> uriStrVec = {"file1"};
    StorageFileRawData rawData;
    BranchStringVecToRawData(uriStrVec, rawData);
    StorageFileRawData fileRawData;
    fileRawData.size = rawData.size;
    fileRawData.RawDataCpy(rawData.data);
    uint32_t tokenId = 12345;
    {
        BranchUidGuard uidGuard(9999);
        EXPECT_EQ(storageManagerProviderTest_->DeleteShareFile(tokenId, fileRawData), E_PERMISSION_DENIED);
    }
    {
        g_nativeTokenInfoRet = -1;
        EXPECT_EQ(storageManagerProviderTest_->DeleteShareFile(tokenId, fileRawData), E_PERMISSION_DENIED);
        g_nativeTokenInfoRet = 0;
    }
    {
        g_nativeTokenProcessName = "not_foundation";
        EXPECT_EQ(storageManagerProviderTest_->DeleteShareFile(tokenId, fileRawData), E_PERMISSION_DENIED);
        g_nativeTokenProcessName = "foundation";
    }
    int32_t ret = storageManagerProviderTest_->DeleteShareFile(tokenId, fileRawData);
    EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_DeleteShareFile_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_SetBundleQuota_001
 * @tc.desc: Verify SetBundleQuota permission and params invalid branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_SetBundleQuota_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_SetBundleQuota_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    std::string bundleName = "com.example.app";
    std::string bundleDataDirPath = "/data/app/el2/100/base/com.example.app";
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->SetBundleQuota(bundleName, 1001, bundleDataDirPath, 1024),
            E_PERMISSION_DENIED);
    }
    EXPECT_EQ(storageManagerProviderTest_->SetBundleQuota("", 1001, bundleDataDirPath, 1024),
        E_PARAMS_INVALID);
    EXPECT_EQ(storageManagerProviderTest_->SetBundleQuota(bundleName, 1001, "../evil", 1024),
        E_PARAMS_INVALID);
    int32_t ret = storageManagerProviderTest_->SetBundleQuota(bundleName, 1001, bundleDataDirPath, 1024);
    EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_SetBundleQuota_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_GetUserStorageStatsByType_001
 * @tc.desc: Verify GetUserStorageStatsByType backup uid and userId range branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_GetUserStorageStatsByType_001,
    TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_GetUserStorageStatsByType_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    StorageStats storageStats;
    std::string type = "exampleType";
    EXPECT_EQ(storageManagerProviderTest_->GetUserStorageStatsByType(BRANCH_USER_ID, storageStats, type),
        E_PERMISSION_DENIED);
    {
        BranchUidGuard uidGuard(BRANCH_BACKUP_SA_UID);
#ifdef STORAGE_STATISTICS_MANAGER
        EXPECT_EQ(storageManagerProviderTest_->GetUserStorageStatsByType(BRANCH_INVALID_USER_ID, storageStats,
            type), E_USERID_RANGE);
        EXPECT_NE(storageManagerProviderTest_->GetUserStorageStatsByType(BRANCH_USER_ID, storageStats, type),
            E_PERMISSION_DENIED);
#else
        EXPECT_EQ(storageManagerProviderTest_->GetUserStorageStatsByType(BRANCH_USER_ID, storageStats, type),
            E_OK);
#endif
    }
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_GetUserStorageStatsByType_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_MountDfsDocs_001
 * @tc.desc: Verify MountDfsDocs userId range, path, id and dfs uid branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_MountDfsDocs_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_MountDfsDocs_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    std::string relativePath = "/relative/path";
    std::string networkId = "network123";
    std::string deviceId = "device123";
    EXPECT_EQ(storageManagerProviderTest_->MountDfsDocs(BRANCH_INVALID_USER_ID, relativePath, networkId,
        deviceId), E_USERID_RANGE);
    EXPECT_EQ(storageManagerProviderTest_->MountDfsDocs(BRANCH_USER_ID, "../evil", networkId, deviceId),
        E_PARAMS_INVALID);
    EXPECT_EQ(storageManagerProviderTest_->MountDfsDocs(BRANCH_USER_ID, relativePath, "", deviceId),
        E_PARAMS_INVALID);
    EXPECT_EQ(storageManagerProviderTest_->MountDfsDocs(BRANCH_USER_ID, relativePath, networkId, ""),
        E_PARAMS_INVALID);
    EXPECT_EQ(storageManagerProviderTest_->MountDfsDocs(BRANCH_USER_ID, relativePath, networkId, deviceId),
        E_PERMISSION_DENIED);
    {
        BranchUidGuard uidGuard(BRANCH_DFS_UID);
        int32_t ret = storageManagerProviderTest_->MountDfsDocs(BRANCH_USER_ID, relativePath, networkId,
            deviceId);
        EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
    }
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_MountDfsDocs_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_UMountDfsDocs_001
 * @tc.desc: Verify UMountDfsDocs userId range, path, id and dfs uid branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_UMountDfsDocs_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_UMountDfsDocs_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    std::string relativePath = "/relative/path";
    std::string networkId = "network123";
    std::string deviceId = "device123";
    EXPECT_EQ(storageManagerProviderTest_->UMountDfsDocs(BRANCH_INVALID_USER_ID, relativePath, networkId,
        deviceId), E_USERID_RANGE);
    EXPECT_EQ(storageManagerProviderTest_->UMountDfsDocs(BRANCH_USER_ID, "../evil", networkId, deviceId),
        E_PARAMS_INVALID);
    EXPECT_EQ(storageManagerProviderTest_->UMountDfsDocs(BRANCH_USER_ID, relativePath, "", deviceId),
        E_PARAMS_INVALID);
    EXPECT_EQ(storageManagerProviderTest_->UMountDfsDocs(BRANCH_USER_ID, relativePath, networkId, ""),
        E_PARAMS_INVALID);
    EXPECT_EQ(storageManagerProviderTest_->UMountDfsDocs(BRANCH_USER_ID, relativePath, networkId, deviceId),
        E_PERMISSION_DENIED);
    {
        BranchUidGuard uidGuard(BRANCH_DFS_UID);
        int32_t ret = storageManagerProviderTest_->UMountDfsDocs(BRANCH_USER_ID, relativePath, networkId,
            deviceId);
        EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
    }
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_UMountDfsDocs_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_MountMediaFuse_001
 * @tc.desc: Verify MountMediaFuse userId range and bundle manager branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_MountMediaFuse_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_MountMediaFuse_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    int32_t devFd = -1;
    EXPECT_EQ(storageManagerProviderTest_->MountMediaFuse(BRANCH_INVALID_USER_ID, devFd), E_USERID_RANGE);
#ifdef STORAGE_SERVICE_MEDIA_FUSE
    {
        BranchBundleMgrGuard mgrGuard(nullptr);
        EXPECT_EQ(storageManagerProviderTest_->MountMediaFuse(BRANCH_USER_ID, devFd), E_SERVICE_IS_NULLPTR);
    }
    {
        sptr<BranchMockBundleMgr> mgr = new BranchMockBundleMgr();
        mgr->getBundleNameRet_ = false;
        BranchBundleMgrGuard mgrGuard(mgr);
        EXPECT_EQ(storageManagerProviderTest_->MountMediaFuse(BRANCH_USER_ID, devFd), E_BUNDLEMGR_ERROR);
    }
    {
        sptr<BranchMockBundleMgr> mgr = new BranchMockBundleMgr(); // com.ohos.filemanager
        BranchBundleMgrGuard mgrGuard(mgr);
        EXPECT_EQ(storageManagerProviderTest_->MountMediaFuse(BRANCH_USER_ID, devFd), E_PERMISSION_DENIED);
    }
    {
        sptr<BranchMockBundleMgr> mgr = new BranchMockBundleMgr();
        mgr->bundleName_ = "com.ohos.medialibrary.medialibrarydata";
        BranchBundleMgrGuard mgrGuard(mgr);
        int32_t ret = storageManagerProviderTest_->MountMediaFuse(BRANCH_USER_ID, devFd);
        EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
        EXPECT_EQ(devFd, -1);
    }
#else
    EXPECT_EQ(storageManagerProviderTest_->MountMediaFuse(BRANCH_USER_ID, devFd), E_OK);
#endif
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_MountMediaFuse_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_UMountMediaFuse_001
 * @tc.desc: Verify UMountMediaFuse userId range and bundle manager branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_UMountMediaFuse_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_UMountMediaFuse_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    EXPECT_EQ(storageManagerProviderTest_->UMountMediaFuse(BRANCH_INVALID_USER_ID), E_USERID_RANGE);
#ifdef STORAGE_SERVICE_MEDIA_FUSE
    {
        BranchBundleMgrGuard mgrGuard(nullptr);
        EXPECT_EQ(storageManagerProviderTest_->UMountMediaFuse(BRANCH_USER_ID), E_SERVICE_IS_NULLPTR);
    }
    {
        sptr<BranchMockBundleMgr> mgr = new BranchMockBundleMgr();
        mgr->getBundleNameRet_ = false;
        BranchBundleMgrGuard mgrGuard(mgr);
        EXPECT_EQ(storageManagerProviderTest_->UMountMediaFuse(BRANCH_USER_ID), E_BUNDLEMGR_ERROR);
    }
    {
        sptr<BranchMockBundleMgr> mgr = new BranchMockBundleMgr(); // com.ohos.filemanager
        BranchBundleMgrGuard mgrGuard(mgr);
        EXPECT_EQ(storageManagerProviderTest_->UMountMediaFuse(BRANCH_USER_ID), E_PERMISSION_DENIED);
    }
    {
        sptr<BranchMockBundleMgr> mgr = new BranchMockBundleMgr();
        mgr->bundleName_ = "com.ohos.medialibrary.medialibrarydata";
        BranchBundleMgrGuard mgrGuard(mgr);
        int32_t ret = storageManagerProviderTest_->UMountMediaFuse(BRANCH_USER_ID);
        EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
    }
#else
    EXPECT_EQ(storageManagerProviderTest_->UMountMediaFuse(BRANCH_USER_ID), E_OK);
#endif
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_UMountMediaFuse_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_MountFileMgrFuse_001
 * @tc.desc: Verify MountFileMgrFuse permission, bundle manager and valid path branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_MountFileMgrFuse_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_MountFileMgrFuse_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    std::string path = "/mnt/data/100/userExternal/110";
    int32_t fuseFd = -1;
    EXPECT_EQ(storageManagerProviderTest_->MountFileMgrFuse(BRANCH_INVALID_USER_ID, path, fuseFd), E_USERID_RANGE);
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->MountFileMgrFuse(BRANCH_USER_ID, path, fuseFd),
            E_PERMISSION_DENIED);
    }
    {
        BranchUidGuard uidGuard(BRANCH_ACCOUNT_UID); // CheckClientPermission native auto granted
        BranchBundleMgrGuard mgrGuard(nullptr);
        EXPECT_EQ(storageManagerProviderTest_->MountFileMgrFuse(BRANCH_USER_ID, path, fuseFd),
            E_PERMISSION_DENIED);
    }
    {
        BranchUidGuard uidGuard(BRANCH_ACCOUNT_UID);
        sptr<BranchMockBundleMgr> mgr = new BranchMockBundleMgr();
        mgr->getBundleNameRet_ = false;
        BranchBundleMgrGuard mgrGuard(mgr);
        EXPECT_EQ(storageManagerProviderTest_->MountFileMgrFuse(BRANCH_USER_ID, path, fuseFd),
            E_PERMISSION_DENIED);
    }
    {
        BranchUidGuard uidGuard(BRANCH_ACCOUNT_UID);
        sptr<BranchMockBundleMgr> mgr = new BranchMockBundleMgr(); // com.ohos.filemanager
        BranchBundleMgrGuard mgrGuard(mgr);
        EXPECT_TRUE(OHOS::ForceCreateDirectory(path));
        int32_t ret = storageManagerProviderTest_->MountFileMgrFuse(BRANCH_USER_ID, path, fuseFd);
        EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
        EXPECT_EQ(fuseFd, -1);
        OHOS::ForceRemoveDirectory(path);
    }
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_MountFileMgrFuse_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_UMountFileMgrFuse_001
 * @tc.desc: Verify UMountFileMgrFuse permission, bundle manager and valid path branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_UMountFileMgrFuse_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_UMountFileMgrFuse_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    std::string path = "/mnt/data/100/userExternal/110";
    EXPECT_EQ(storageManagerProviderTest_->UMountFileMgrFuse(BRANCH_INVALID_USER_ID, path), E_USERID_RANGE);
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->UMountFileMgrFuse(BRANCH_USER_ID, path), E_PERMISSION_DENIED);
    }
    {
        BranchUidGuard uidGuard(BRANCH_ACCOUNT_UID);
        BranchBundleMgrGuard mgrGuard(nullptr);
        EXPECT_EQ(storageManagerProviderTest_->UMountFileMgrFuse(BRANCH_USER_ID, path), E_PERMISSION_DENIED);
    }
    {
        BranchUidGuard uidGuard(BRANCH_ACCOUNT_UID);
        sptr<BranchMockBundleMgr> mgr = new BranchMockBundleMgr();
        mgr->getBundleNameRet_ = false;
        BranchBundleMgrGuard mgrGuard(mgr);
        EXPECT_EQ(storageManagerProviderTest_->UMountFileMgrFuse(BRANCH_USER_ID, path), E_PERMISSION_DENIED);
    }
    {
        BranchUidGuard uidGuard(BRANCH_ACCOUNT_UID);
        sptr<BranchMockBundleMgr> mgr = new BranchMockBundleMgr(); // com.ohos.filemanager
        BranchBundleMgrGuard mgrGuard(mgr);
        EXPECT_TRUE(OHOS::ForceCreateDirectory(path));
        int32_t ret = storageManagerProviderTest_->UMountFileMgrFuse(BRANCH_USER_ID, path);
        EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
        OHOS::ForceRemoveDirectory(path);
    }
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_UMountFileMgrFuse_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_MountDlpFuse_001
 * @tc.desc: Verify MountDlpFuse path, permission and dlp uid branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_MountDlpFuse_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_MountDlpFuse_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    std::string dstPath = "/data/service/el1/public/dlp_credential_service/sandbox";
    int32_t fuseFd = -1;
    EXPECT_EQ(storageManagerProviderTest_->MountDlpFuse("../evil", fuseFd), E_PARAMS_INVALID);
    EXPECT_EQ(storageManagerProviderTest_->MountDlpFuse("/data/service/el1/public/other_dir/file", fuseFd),
        E_PARAMS_INVALID);
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->MountDlpFuse(dstPath, fuseFd), E_PERMISSION_DENIED);
    }
    EXPECT_EQ(storageManagerProviderTest_->MountDlpFuse(dstPath, fuseFd), E_PERMISSION_DENIED);
    {
        BranchUidGuard uidGuard(BRANCH_DLP_UID);
#ifdef PC_USER_MANAGER
        int32_t ret = storageManagerProviderTest_->MountDlpFuse(dstPath, fuseFd);
        EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
        EXPECT_EQ(fuseFd, -1);
#else
        EXPECT_EQ(storageManagerProviderTest_->MountDlpFuse(dstPath, fuseFd), E_NOT_SUPPORT);
#endif
    }
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_MountDlpFuse_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_UMountDlpFuse_001
 * @tc.desc: Verify UMountDlpFuse path, permission and dlp uid branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_UMountDlpFuse_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_UMountDlpFuse_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    std::string dstPath = "/data/service/el1/public/dlp_credential_service/sandbox";
    EXPECT_EQ(storageManagerProviderTest_->UMountDlpFuse("../evil"), E_PARAMS_INVALID);
    EXPECT_EQ(storageManagerProviderTest_->UMountDlpFuse("/data/service/el1/public/other_dir/file"),
        E_PARAMS_INVALID);
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->UMountDlpFuse(dstPath), E_PERMISSION_DENIED);
    }
    EXPECT_EQ(storageManagerProviderTest_->UMountDlpFuse(dstPath), E_PERMISSION_DENIED);
    {
        BranchUidGuard uidGuard(BRANCH_DLP_UID);
#ifdef PC_USER_MANAGER
        int32_t ret = storageManagerProviderTest_->UMountDlpFuse(dstPath);
        EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
#else
        EXPECT_EQ(storageManagerProviderTest_->UMountDlpFuse(dstPath), E_NOT_SUPPORT);
#endif
    }
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_UMountDlpFuse_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_IsFileOccupied_001
 * @tc.desc: Verify IsFileOccupied permission, path and input list branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_IsFileOccupied_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_IsFileOccupied_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    std::string path = "/data/app/el2/100/base";
    std::vector<std::string> inputList = {"file1"};
    std::vector<std::string> outputList;
    bool isOccupy = false;
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->IsFileOccupied(path, inputList, outputList, isOccupy),
            E_PERMISSION_DENIED);
    }
    EXPECT_EQ(storageManagerProviderTest_->IsFileOccupied("../evil", inputList, outputList, isOccupy),
        E_PARAMS_INVALID);
    EXPECT_EQ(storageManagerProviderTest_->IsFileOccupied(path, {}, outputList, isOccupy), E_PARAMS_INVALID);
    int32_t ret = storageManagerProviderTest_->IsFileOccupied(path, inputList, outputList, isOccupy);
    EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_IsFileOccupied_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_MountDisShareFile_001
 * @tc.desc: Verify MountDisShareFile uid, userId range, empty map and invalid path branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_MountDisShareFile_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_MountDisShareFile_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    std::map<std::string, std::string> shareFiles = {{"/data/share1", "/data/share2"}};
    EXPECT_EQ(storageManagerProviderTest_->MountDisShareFile(BRANCH_USER_ID, shareFiles), E_PERMISSION_DENIED);
    {
        BranchUidGuard uidGuard(BRANCH_DFS_UID);
        EXPECT_EQ(storageManagerProviderTest_->MountDisShareFile(BRANCH_INVALID_USER_ID, shareFiles),
            E_USERID_RANGE);
        EXPECT_EQ(storageManagerProviderTest_->MountDisShareFile(BRANCH_USER_ID, {}), E_PARAMS_INVALID);
        std::map<std::string, std::string> invalidShareFiles = {{"../evil", "/data/share2"}};
        EXPECT_EQ(storageManagerProviderTest_->MountDisShareFile(BRANCH_USER_ID, invalidShareFiles),
            E_PARAMS_INVALID);
        int32_t ret = storageManagerProviderTest_->MountDisShareFile(BRANCH_USER_ID, shareFiles);
        EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
    }
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_MountDisShareFile_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_UMountDisShareFileByNetworkId_001
 * @tc.desc: Verify UMountDisShareFile(networkId) uid, userId range and networkId branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_UMountDisShareFileByNetworkId_001,
    TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_UMountDisShareFileByNetworkId_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    std::string networkId = "network123";
    EXPECT_EQ(storageManagerProviderTest_->UMountDisShareFile(BRANCH_USER_ID, networkId), E_PERMISSION_DENIED);
    {
        BranchUidGuard uidGuard(BRANCH_DFS_UID);
        EXPECT_EQ(storageManagerProviderTest_->UMountDisShareFile(BRANCH_INVALID_USER_ID, networkId),
            E_USERID_RANGE);
        EXPECT_EQ(storageManagerProviderTest_->UMountDisShareFile(BRANCH_USER_ID, ""), E_PARAMS_INVALID);
        EXPECT_EQ(storageManagerProviderTest_->UMountDisShareFile(BRANCH_USER_ID, "network_123!"),
            E_PARAMS_INVALID);
        int32_t ret = storageManagerProviderTest_->UMountDisShareFile(BRANCH_USER_ID, networkId);
        EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
    }
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_UMountDisShareFileByNetworkId_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_UMountDisShareFileByDirs_001
 * @tc.desc: Verify UMountDisShareFile(distributeDirs) uid, empty, invalid and valid dirs branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_UMountDisShareFileByDirs_001,
    TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_UMountDisShareFileByDirs_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    std::string validDir = "/data/service/el2/100/hmdfs/account/data/local/.remote_share/network123/sub";
    std::vector<std::string> distributeDirs = {validDir};
    EXPECT_EQ(storageManagerProviderTest_->UMountDisShareFile(distributeDirs), E_PERMISSION_DENIED);
    {
        BranchUidGuard uidGuard(BRANCH_DFS_UID);
        EXPECT_EQ(storageManagerProviderTest_->UMountDisShareFile({}), E_PARAMS_INVALID);
        std::vector<std::string> invalidDirs = {"/data/service/el2/100/hmdfs/not_match"};
        EXPECT_EQ(storageManagerProviderTest_->UMountDisShareFile(invalidDirs), E_PARAMS_INVALID);
        int32_t ret = storageManagerProviderTest_->UMountDisShareFile(distributeDirs);
        EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
    }
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_UMountDisShareFileByDirs_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_InactiveUserPublicDirKey_001
 * @tc.desc: Verify InactiveUserPublicDirKey permission and space ability uid branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_InactiveUserPublicDirKey_001,
    TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_InactiveUserPublicDirKey_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->InactiveUserPublicDirKey(BRANCH_USER_ID), E_PERMISSION_DENIED);
    }
    EXPECT_EQ(storageManagerProviderTest_->InactiveUserPublicDirKey(BRANCH_USER_ID), E_PERMISSION_DENIED);
    {
        BranchUidGuard uidGuard(BRANCH_SPACE_ABILITY_SERVICE_UID);
#if defined(USER_CRYPTO_MANAGER) && defined(PC_USER_MANAGER)
        EXPECT_EQ(storageManagerProviderTest_->InactiveUserPublicDirKey(BRANCH_INVALID_USER_ID),
            E_USERID_RANGE);
        int32_t ret = storageManagerProviderTest_->InactiveUserPublicDirKey(BRANCH_USER_ID);
        EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
#else
        EXPECT_EQ(storageManagerProviderTest_->InactiveUserPublicDirKey(BRANCH_USER_ID), E_OK);
#endif
    }
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_InactiveUserPublicDirKey_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_UpdateUserPublicDirPolicy_001
 * @tc.desc: Verify UpdateUserPublicDirPolicy permission and space ability uid branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_UpdateUserPublicDirPolicy_001,
    TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_UpdateUserPublicDirPolicy_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->UpdateUserPublicDirPolicy(BRANCH_USER_ID), E_PERMISSION_DENIED);
    }
    EXPECT_EQ(storageManagerProviderTest_->UpdateUserPublicDirPolicy(BRANCH_USER_ID), E_PERMISSION_DENIED);
    {
        BranchUidGuard uidGuard(BRANCH_SPACE_ABILITY_SERVICE_UID);
#if defined(USER_CRYPTO_MANAGER) && defined(PC_USER_MANAGER)
        EXPECT_EQ(storageManagerProviderTest_->UpdateUserPublicDirPolicy(BRANCH_INVALID_USER_ID),
            E_USERID_RANGE);
        int32_t ret = storageManagerProviderTest_->UpdateUserPublicDirPolicy(BRANCH_USER_ID);
        EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
#else
        EXPECT_EQ(storageManagerProviderTest_->UpdateUserPublicDirPolicy(BRANCH_USER_ID), E_OK);
#endif
    }
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_UpdateUserPublicDirPolicy_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_RegisterUeceActivationCallback_001
 * @tc.desc: Verify RegisterUeceActivationCallback permission and nullptr callback branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_RegisterUeceActivationCallback_001,
    TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_RegisterUeceActivationCallback_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    sptr<IUeceActivationCallback> ueceCallback(new (std::nothrow) UeceActivationCallbackMock());
    EXPECT_NE(ueceCallback, nullptr);
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->RegisterUeceActivationCallback(ueceCallback),
            E_PERMISSION_DENIED);
    }
    EXPECT_EQ(storageManagerProviderTest_->RegisterUeceActivationCallback(nullptr), E_PARAMS_NULLPTR_ERR);
    int32_t ret = storageManagerProviderTest_->RegisterUeceActivationCallback(ueceCallback);
    EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_RegisterUeceActivationCallback_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_UnregisterUeceActivationCallback_001
 * @tc.desc: Verify UnregisterUeceActivationCallback permission branch.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_UnregisterUeceActivationCallback_001,
    TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_UnregisterUeceActivationCallback_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->UnregisterUeceActivationCallback(), E_PERMISSION_DENIED);
    }
    int32_t ret = storageManagerProviderTest_->UnregisterUeceActivationCallback();
    EXPECT_TRUE(ret == E_OK || IsDaemonUnavailableErr(ret));
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_UnregisterUeceActivationCallback_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_NotifyUserChangedEvent_001
 * @tc.desc: Verify NotifyUserChangedEvent permission, event type and userId range branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_NotifyUserChangedEvent_001,
    TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_NotifyUserChangedEvent_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    uint32_t invalidType = 4;
    uint32_t unlockedType = static_cast<uint32_t>(StorageService::UserChangedEventType::EVENT_USER_UNLOCKED);
    uint32_t switchedType = static_cast<uint32_t>(StorageService::UserChangedEventType::EVENT_USER_SWITCHED);
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->NotifyUserChangedEvent(BRANCH_USER_ID, unlockedType),
            E_PERMISSION_DENIED);
    }
    {
        BranchUidGuard uidGuard(BRANCH_ACCOUNT_UID);
        EXPECT_EQ(storageManagerProviderTest_->NotifyUserChangedEvent(BRANCH_USER_ID, invalidType),
            E_PARAMS_INVALID);
    }
#ifdef STORAGE_STATISTICS_MANAGER
    EXPECT_EQ(storageManagerProviderTest_->NotifyUserChangedEvent(BRANCH_INVALID_USER_ID, unlockedType),
        E_USERID_RANGE);
#endif
    EXPECT_EQ(storageManagerProviderTest_->NotifyUserChangedEvent(BRANCH_USER_ID, unlockedType), E_OK);
    EXPECT_EQ(storageManagerProviderTest_->NotifyUserChangedEvent(BRANCH_USER_ID, switchedType), E_OK);
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_NotifyUserChangedEvent_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_SetExtBundleStats_001
 * @tc.desc: Verify SetExtBundleStats permission and non-sysapp branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_SetExtBundleStats_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_SetExtBundleStats_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    ExtBundleStats stats;
    stats.businessName_ = "test";
    stats.businessSize_ = 1;
    stats.showFlag_ = true;
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->SetExtBundleStats(BRANCH_USER_ID, stats), E_PERMISSION_DENIED);
    }
    {
        BranchTokenTypeGuard tokenGuard(0); // TOKEN_HAP: IsSystemAppByFullTokenID fails in test env
        EXPECT_EQ(storageManagerProviderTest_->SetExtBundleStats(BRANCH_USER_ID, stats),
            E_SYS_APP_PERMISSION_DENIED);
    }
    EXPECT_EQ(storageManagerProviderTest_->SetExtBundleStats(BRANCH_INVALID_USER_ID, stats), E_PARAMS_INVALID);
#ifdef STORAGE_STATISTICS_MANAGER
    int32_t ret = storageManagerProviderTest_->SetExtBundleStats(BRANCH_USER_ID, stats);
    EXPECT_TRUE(ret == E_OK || ret == E_SET_EXT_BUNDLE_STATS_ERROR);
#else
    EXPECT_EQ(storageManagerProviderTest_->SetExtBundleStats(BRANCH_USER_ID, stats), E_OK);
#endif
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_SetExtBundleStats_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_GetExtBundleStats_001
 * @tc.desc: Verify GetExtBundleStats permission, userId range and empty name branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_GetExtBundleStats_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_GetExtBundleStats_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    ExtBundleStats stats;
    stats.businessName_ = "test";
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->GetExtBundleStats(BRANCH_USER_ID, stats), E_PERMISSION_DENIED);
    }
    {
        BranchTokenTypeGuard tokenGuard(0);
        EXPECT_EQ(storageManagerProviderTest_->GetExtBundleStats(BRANCH_USER_ID, stats),
            E_SYS_APP_PERMISSION_DENIED);
    }
    EXPECT_EQ(storageManagerProviderTest_->GetExtBundleStats(BRANCH_INVALID_USER_ID, stats), E_PARAMS_INVALID);
    stats.businessName_ = "";
    EXPECT_EQ(storageManagerProviderTest_->GetExtBundleStats(BRANCH_USER_ID, stats), E_PARAMS_INVALID);
    stats.businessName_ = "test";
#ifdef STORAGE_STATISTICS_MANAGER
    int32_t ret = storageManagerProviderTest_->GetExtBundleStats(BRANCH_USER_ID, stats);
    EXPECT_NE(ret, E_PERMISSION_DENIED);
    EXPECT_NE(ret, E_PARAMS_INVALID);
#else
    EXPECT_EQ(storageManagerProviderTest_->GetExtBundleStats(BRANCH_USER_ID, stats), E_OK);
#endif
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_GetExtBundleStats_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_GetAllExtBundleStats_001
 * @tc.desc: Verify GetAllExtBundleStats permission and userId range branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_GetAllExtBundleStats_001,
    TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_GetAllExtBundleStats_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    std::vector<ExtBundleStats> statsVec;
    {
        BranchPermGuard permGuard;
        EXPECT_EQ(storageManagerProviderTest_->GetAllExtBundleStats(BRANCH_USER_ID, statsVec),
            E_PERMISSION_DENIED);
    }
    {
        BranchTokenTypeGuard tokenGuard(0);
        EXPECT_EQ(storageManagerProviderTest_->GetAllExtBundleStats(BRANCH_USER_ID, statsVec),
            E_SYS_APP_PERMISSION_DENIED);
    }
    EXPECT_EQ(storageManagerProviderTest_->GetAllExtBundleStats(BRANCH_INVALID_USER_ID, statsVec),
        E_PARAMS_INVALID);
#ifdef STORAGE_STATISTICS_MANAGER
    int32_t ret = storageManagerProviderTest_->GetAllExtBundleStats(BRANCH_USER_ID, statsVec);
    EXPECT_NE(ret, E_PERMISSION_DENIED);
    EXPECT_NE(ret, E_PARAMS_INVALID);
#else
    EXPECT_EQ(storageManagerProviderTest_->GetAllExtBundleStats(BRANCH_USER_ID, statsVec), E_OK);
#endif
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_GetAllExtBundleStats_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_NotifyCreateBundleDataDirWithEl_001
 * @tc.desc: Verify NotifyCreateBundleDataDirWithEl permission, root uid, el1 and bundle mgr branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_NotifyCreateBundleDataDirWithEl_001,
    TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_NotifyCreateBundleDataDirWithEl_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    uint8_t el2 = 2;
    EXPECT_EQ(storageManagerProviderTest_->NotifyCreateBundleDataDirWithEl(BRANCH_USER_ID, el2),
        E_PERMISSION_DENIED);
    {
        BranchUidGuard uidGuard(BRANCH_ROOT_UID);
        EXPECT_EQ(storageManagerProviderTest_->NotifyCreateBundleDataDirWithEl(BRANCH_INVALID_USER_ID, el2),
            E_USERID_RANGE);
        EXPECT_EQ(storageManagerProviderTest_->NotifyCreateBundleDataDirWithEl(BRANCH_USER_ID,
            StorageDaemon::EL1_KEY), E_ERR);
        {
            BranchBundleMgrGuard mgrGuard(nullptr);
            EXPECT_EQ(storageManagerProviderTest_->NotifyCreateBundleDataDirWithEl(BRANCH_USER_ID, el2),
                E_PERMISSION_DENIED);
        }
        {
            sptr<BranchMockBundleMgr> mgr = new BranchMockBundleMgr();
            mgr->createDirRet_ = 0; // ERR_OK
            BranchBundleMgrGuard mgrGuard(mgr);
            EXPECT_EQ(storageManagerProviderTest_->NotifyCreateBundleDataDirWithEl(BRANCH_USER_ID, el2), E_OK);
        }
    }
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_NotifyCreateBundleDataDirWithEl_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_QueryActiveOsAccountIds_001
 * @tc.desc: Verify QueryActiveOsAccountIds permission and root uid branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_QueryActiveOsAccountIds_001,
    TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_QueryActiveOsAccountIds_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    std::vector<int32_t> ids;
    EXPECT_EQ(storageManagerProviderTest_->QueryActiveOsAccountIds(ids), E_PERMISSION_DENIED);
    {
        BranchUidGuard uidGuard(BRANCH_ROOT_UID);
        EXPECT_NE(storageManagerProviderTest_->QueryActiveOsAccountIds(ids), E_PERMISSION_DENIED);
    }
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_QueryActiveOsAccountIds_001 end";
}

/**
 * @tc.name: StorageManagerProviderBranchTest_IsOsAccountExists_001
 * @tc.desc: Verify IsOsAccountExists permission, userId range and root uid branches.
 * @tc.type: FUNC
 */
HWTEST_F(StorageManagerProviderBranchTest, StorageManagerProviderBranchTest_IsOsAccountExists_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_IsOsAccountExists_001 start";
    ASSERT_TRUE(storageManagerProviderTest_ != nullptr);
    bool isOsAccountExists = false;
    EXPECT_EQ(storageManagerProviderTest_->IsOsAccountExists(BRANCH_USER_ID, isOsAccountExists),
        E_PERMISSION_DENIED);
    {
        BranchUidGuard uidGuard(BRANCH_ROOT_UID);
        EXPECT_EQ(storageManagerProviderTest_->IsOsAccountExists(BRANCH_INVALID_USER_ID, isOsAccountExists),
            E_USERID_RANGE);
        EXPECT_NE(storageManagerProviderTest_->IsOsAccountExists(BRANCH_USER_ID, isOsAccountExists),
            E_PERMISSION_DENIED);
    }
    GTEST_LOG_(INFO) << "StorageManagerProviderBranchTest_IsOsAccountExists_001 end";
}
} // namespace StorageManager
} // namespace OHOS
