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

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <map>
#include <vector>

#include "ipc/storage_manager_client.h"

#include "bundle_stats.h"
#include "ext_bundle_stats.h"
#include "if_system_ability_manager.h"
#include "iservice_registry.h"
#include "storage_file_raw_data.h"
#include "storage_manager_stub.h"
#include "storage_service_constants.h"
#include "storage_service_errno.h"
#include "storage_service_log.h"
#include "storage_stats.h"
#include "system_ability_definition.h"
#include "userdata_dir_info.h"

namespace OHOS {
class ISystemAbilityBase {
public:
    virtual ~ISystemAbilityBase() = default;
    virtual sptr<ISystemAbilityManager> GetSystemAbilityManager() = 0;
public:
    static inline std::shared_ptr<ISystemAbilityBase> sab = nullptr;
};

class SystemAbilityMock : public ISystemAbilityBase {
public:
    MOCK_METHOD((sptr<ISystemAbilityManager>), GetSystemAbilityManager, ());
};

sptr<ISystemAbilityManager> SystemAbilityManagerClient::GetSystemAbilityManager()
{
    return ISystemAbilityBase::sab->GetSystemAbilityManager();
}

class SystemAbilityManagerMock : public ISystemAbilityManager {
public:
    MOCK_METHOD((sptr<IRemoteObject>), AsObject, ());
    MOCK_METHOD((std::vector<std::u16string>), ListSystemAbilities, (unsigned int));
    MOCK_METHOD((sptr<IRemoteObject>), GetSystemAbility, (int32_t));
    MOCK_METHOD((sptr<IRemoteObject>), CheckSystemAbility, (int32_t));
    MOCK_METHOD(int32_t, RemoveSystemAbility, (int32_t));
    MOCK_METHOD(int32_t, SubscribeSystemAbility, (int32_t, (const sptr<ISystemAbilityStatusChange>&)));
    MOCK_METHOD(int32_t, UnSubscribeSystemAbility, (int32_t, (const sptr<ISystemAbilityStatusChange>&)));
    MOCK_METHOD((sptr<IRemoteObject>), GetSystemAbility, (int32_t, const std::string&));
    MOCK_METHOD((sptr<IRemoteObject>), CheckSystemAbility, (int32_t, const std::string&));
    MOCK_METHOD(int32_t, AddOnDemandSystemAbilityInfo, (int32_t, const std::u16string&));
    MOCK_METHOD((sptr<IRemoteObject>), CheckSystemAbility, (int32_t, bool&));
    MOCK_METHOD(int32_t, AddSystemAbility, (int32_t, (const sptr<IRemoteObject>&), const SAExtraProp&));
    MOCK_METHOD(int32_t, AddSystemProcess, (const std::u16string&, (const sptr<IRemoteObject>&)));
    MOCK_METHOD((sptr<IRemoteObject>), LoadSystemAbility, (int32_t, int32_t));
    MOCK_METHOD(int32_t, LoadSystemAbility, (int32_t, (const sptr<ISystemAbilityLoadCallback>&)));
    MOCK_METHOD(int32_t, LoadSystemAbility, (int32_t, const std::string&, (const sptr<ISystemAbilityLoadCallback>&)));
    MOCK_METHOD(int32_t, UnloadSystemAbility, (int32_t));
    MOCK_METHOD(int32_t, CancelUnloadSystemAbility, (int32_t));
    MOCK_METHOD(int32_t, UnloadAllIdleSystemAbility, ());
    MOCK_METHOD(int32_t, GetSystemProcessInfo, (int32_t, SystemProcessInfo&));
    MOCK_METHOD(int32_t, GetRunningSystemProcess, (std::list<SystemProcessInfo>&));
    MOCK_METHOD(int32_t, SubscribeSystemProcess, (const sptr<ISystemProcessStatusChange>&));
    MOCK_METHOD(int32_t, SendStrategy, (int32_t, (std::vector<int32_t>&), int32_t, std::string&));
    MOCK_METHOD(int32_t, UnSubscribeSystemProcess, (const sptr<ISystemProcessStatusChange>&));
    MOCK_METHOD(int32_t, GetOnDemandReasonExtraData, (int64_t, MessageParcel&));
    MOCK_METHOD(int32_t, GetOnDemandPolicy, (int32_t, OnDemandPolicyType, (std::vector<SystemAbilityOnDemandEvent>&)));
    MOCK_METHOD(int32_t, UpdateOnDemandPolicy, (int32_t, OnDemandPolicyType,
        (const std::vector<SystemAbilityOnDemandEvent>&)));
    MOCK_METHOD(int32_t, GetOnDemandSystemAbilityIds, (std::vector<int32_t>&));
    MOCK_METHOD(int32_t, GetExtensionSaIds, (const std::string&, std::vector<int32_t>&));
    MOCK_METHOD(int32_t, GetExtensionRunningSaList, (const std::string&, (std::vector<sptr<IRemoteObject>>&)));
    MOCK_METHOD(int32_t, GetRunningSaExtensionInfoList, (const std::string&, (std::vector<SaExtensionInfo>&)));
    MOCK_METHOD(int32_t, GetCommonEventExtraDataIdlist, (int32_t, (std::vector<int64_t>&), const std::string&));
    MOCK_METHOD((sptr<IRemoteObject>), GetLocalAbilityManagerProxy, (int32_t));
};

namespace StorageManager {
class StorageManagerStubMock : public StorageManagerStub {
public:
    MOCK_METHOD(int32_t, OnRemoteRequest,
        (uint32_t, MessageParcel &, MessageParcel &, MessageOption &), (override));
    MOCK_METHOD(int32_t, PrepareAddUser, (int32_t, uint32_t), (override));
    MOCK_METHOD(int32_t, RemoveUser, (int32_t, uint32_t));
    MOCK_METHOD(int32_t, PrepareStartUser, (int32_t));
    MOCK_METHOD(int32_t, StopUser, (int32_t));
    MOCK_METHOD(int32_t, CompleteAddUser, (int32_t));
    MOCK_METHOD(int32_t, GetFreeSizeOfVolume, (const std::string &, int64_t &));
    MOCK_METHOD(int32_t, GetTotalSizeOfVolume, (const std::string &, int64_t &));
    MOCK_METHOD(int32_t, GetBundleStats, (const std::string &, BundleStats &, int32_t, uint32_t));
    MOCK_METHOD(int32_t, GetSystemSize, (int64_t &));
    MOCK_METHOD(int32_t, GetTotalSize, (int64_t &));
    MOCK_METHOD(int32_t, GetFreeSize, (int64_t &));
    MOCK_METHOD(int32_t, GetTotalInodes, (int64_t &));
    MOCK_METHOD(int32_t, GetFreeInodes, (int64_t &));
    MOCK_METHOD(int32_t, GetCurrentBundleInodes, (int64_t &));
    MOCK_METHOD(int32_t, GetUserStorageStats, (StorageStats &));
    MOCK_METHOD(int32_t, GetUserStorageStats, (int32_t, StorageStats &));
    MOCK_METHOD(int32_t, GetCurrentBundleStats, (BundleStats &, uint32_t));
    MOCK_METHOD(int32_t, GetUserStorageStatsByType, (int32_t, StorageStats &, const std::string &));
    MOCK_METHOD(int32_t, EraseAllUserEncryptedKeys, ());
    MOCK_METHOD(int32_t, UpdateUserAuth, (uint32_t, uint64_t,
        (const std::vector<uint8_t> &), (const std::vector<uint8_t> &), (const std::vector<uint8_t> &)));
    MOCK_METHOD(int32_t, UpdateUseAuthWithRecoveryKey,
        ((const std::vector<uint8_t> &), (const std::vector<uint8_t> &), uint64_t, uint32_t,
        (const std::vector<std::vector<uint8_t>> &)));
    MOCK_METHOD(int32_t, ActiveUserKey, (uint32_t, (const std::vector<uint8_t> &), (const std::vector<uint8_t> &)));
    MOCK_METHOD(int32_t, InactiveUserKey, (uint32_t));
    MOCK_METHOD(int32_t, UpdateUserPublicDirPolicy, (uint32_t));
    MOCK_METHOD(int32_t, UpdateKeyContext, (uint32_t, bool));
    MOCK_METHOD(int32_t, LockUserScreen, (uint32_t));
    MOCK_METHOD(int32_t, UnlockUserScreen,
        (uint32_t, (const std::vector<uint8_t> &), (const std::vector<uint8_t> &)));
    MOCK_METHOD(int32_t, DecryptEl5UserKey,
        (uint32_t, (const std::vector<uint8_t> &), (const std::vector<uint8_t> &)));
    MOCK_METHOD(int32_t, SetDirEncryptionPolicy, (uint32_t, (const std::string &), uint32_t));
    MOCK_METHOD(int32_t, GetLockScreenStatus, (uint32_t, bool &));
    MOCK_METHOD(int32_t, GenerateAppkey, (uint32_t, uint32_t, std::string &, bool));
    MOCK_METHOD(int32_t, DeleteAppkey, (const std::string &));
    MOCK_METHOD(int32_t, GetFileEncryptStatus, (uint32_t, bool &, bool));
    MOCK_METHOD(int32_t, GetUserNeedActiveStatus, (uint32_t, bool &));
    MOCK_METHOD(int32_t, CreateRecoverKey,
        (uint32_t, uint32_t, (const std::vector<uint8_t> &), (const std::vector<uint8_t> &)));
    MOCK_METHOD(int32_t, SetRecoverKey, ((const std::vector<uint8_t> &), bool));
    MOCK_METHOD(int32_t, ResetSecretWithRecoveryKey, (uint32_t, uint32_t, (const std::vector<uint8_t> &)));
    MOCK_METHOD(int32_t, CreateShareFile,
        (const StorageFileRawData &, uint32_t, uint32_t, (std::vector<int32_t> &)));
    MOCK_METHOD(int32_t, DeleteShareFile, (uint32_t, const StorageFileRawData &));
    MOCK_METHOD(int32_t, SetBundleQuota, (const std::string &, int32_t, (const std::string &), int32_t));
    MOCK_METHOD(int32_t, MountDfsDocs,
        (int32_t, (const std::string &), (const std::string &), (const std::string &)));
    MOCK_METHOD(int32_t, UMountDfsDocs,
        (int32_t, (const std::string &), (const std::string &), (const std::string &)));
    MOCK_METHOD(int32_t, MountMediaFuse, (int32_t, int32_t &));
    MOCK_METHOD(int32_t, UMountMediaFuse, (int32_t));
    MOCK_METHOD(int32_t, MountFileMgrFuse, (int32_t, (const std::string &), int32_t &));
    MOCK_METHOD(int32_t, UMountFileMgrFuse, (int32_t, (const std::string &)));
    MOCK_METHOD(int32_t, MountDlpFuse, (const std::string &, int32_t &));
    MOCK_METHOD(int32_t, UMountDlpFuse, (const std::string &));
    MOCK_METHOD(int32_t, MountCloudDiskFuse, (int32_t, (const std::string &), int32_t &));
    MOCK_METHOD(int32_t, UMountCloudDiskFuse, (int32_t, (const std::string &)));
    MOCK_METHOD(int32_t, MountUdmfClipFuse, (int32_t, (const std::string &), int32_t &));
    MOCK_METHOD(int32_t, UMountUdmfClipFuse, (int32_t, (const std::string &)));
    MOCK_METHOD(int32_t, CommonFuseMount, (int32_t, (const std::string &), int32_t &));
    MOCK_METHOD(int32_t, CommonFuseUMount, (int32_t, (const std::string &)));
    MOCK_METHOD(int32_t, IsFileOccupied,
        (const std::string &, (const std::vector<std::string> &), (std::vector<std::string> &), bool &));
    MOCK_METHOD(int32_t, MountDisShareFile, (int32_t, (const std::map<std::string, std::string> &)));
    MOCK_METHOD(int32_t, UMountDisShareFile, (int32_t, (const std::string &)));
    MOCK_METHOD(int32_t, UMountDisShareFile, ((const std::vector<std::string> &)));
    MOCK_METHOD(int32_t, InactiveUserPublicDirKey, (uint32_t));
    MOCK_METHOD(int32_t, RegisterUeceActivationCallback, (const sptr<IUeceActivationCallback> &));
    MOCK_METHOD(int32_t, UnregisterUeceActivationCallback, ());
    MOCK_METHOD(int32_t, NotifyUserChangedEvent, (uint32_t, uint32_t));
    MOCK_METHOD(int32_t, SetExtBundleStats, (uint32_t, const ExtBundleStats &));
    MOCK_METHOD(int32_t, GetExtBundleStats, (uint32_t, ExtBundleStats &));
    MOCK_METHOD(int32_t, GetAllExtBundleStats, (uint32_t, (std::vector<ExtBundleStats> &)));
    MOCK_METHOD(int32_t, ListUserdataDirInfo, ((std::vector<UserdataDirInfo> &)));
    MOCK_METHOD(int32_t, NotifyCreateBundleDataDirWithEl, (uint32_t, uint8_t));
    MOCK_METHOD(int32_t, QueryActiveOsAccountIds, ((std::vector<int32_t> &)));
    MOCK_METHOD(int32_t, IsOsAccountExists, (uint32_t, bool &));
    MOCK_METHOD(int32_t, GetSystemDataSize, (int64_t &));
    MOCK_METHOD(int32_t, SetDirEncryptionPolicyWithKeyDesc, (const std::string &, uint32_t, (const std::string &)));
};
} // namespace StorageManager
} // namespace OHOS

namespace OHOS {
namespace StorageDaemon {
using namespace std;
using namespace testing;
using namespace testing::ext;

constexpr int32_t TEST_USER_ID = 100;
constexpr uint8_t TEST_ELX = 1;
constexpr int32_t TEST_ERROR_CODE = -1;

class StorageManagerClientTest : public testing::Test {
public:
    static void SetUpTestCase(void) {};
    static void TearDownTestCase() {};
    void SetUp();
    void TearDown();
public:
    static inline shared_ptr<SystemAbilityMock> sa = nullptr;
    static inline sptr<SystemAbilityManagerMock> sam = nullptr;
    static inline sptr<StorageManager::StorageManagerStubMock> sm = nullptr;
};

void StorageManagerClientTest::SetUp()
{
    sa = make_shared<SystemAbilityMock>();
    SystemAbilityMock::sab = sa;
    sam = sptr(new SystemAbilityManagerMock());
    sm = sptr(new StorageManager::StorageManagerStubMock());
}

void StorageManagerClientTest::TearDown()
{
    sm = nullptr;
    sam = nullptr;
    SystemAbilityMock::sab = nullptr;
    sa = nullptr;
}

/**
 * @tc.number: SUB_STORAGE_StorageManagerClient_GetClient_Success_001
 * @tc.name: StorageManagerClient_GetClient_Success_001
 * @tc.desc: Test GetClient succeeds when sam and ability are valid.
 * @tc.type: FUNC
 * @tc.require: SR000H0372
 */
HWTEST_F(StorageManagerClientTest, StorageManagerClient_GetClient_Success_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerClient_GetClient_Success_001 start";

    EXPECT_CALL(*sa, GetSystemAbilityManager()).WillOnce(Return(sam));
    EXPECT_CALL(*sam, GetSystemAbility(_)).WillOnce(Return(sm));

    StorageManagerClient client;
    int32_t ret = client.NotifyCreateBundleDataDirWithEl(TEST_USER_ID, TEST_ELX);
    EXPECT_EQ(ret, E_OK);

    GTEST_LOG_(INFO) << "StorageManagerClient_GetClient_Success_001 end";
}

/**
 * @tc.number: SUB_STORAGE_StorageManagerClient_GetClient_SamNull_001
 * @tc.name: StorageManagerClient_GetClient_SamNull_001
 * @tc.desc: Test GetClient returns E_SERVICE_IS_NULLPTR when sam is null.
 * @tc.type: FUNC
 * @tc.require: SR000H0372
 */
HWTEST_F(StorageManagerClientTest, StorageManagerClient_GetClient_SamNull_001, TestSize.Level2)
{
    GTEST_LOG_(INFO) << "StorageManagerClient_GetClient_SamNull_001 start";

    EXPECT_CALL(*sa, GetSystemAbilityManager()).WillRepeatedly(Return(nullptr));

    StorageManagerClient client;
    int32_t ret = client.NotifyCreateBundleDataDirWithEl(TEST_USER_ID, TEST_ELX);
    EXPECT_EQ(ret, E_SERVICE_IS_NULLPTR);

    GTEST_LOG_(INFO) << "StorageManagerClient_GetClient_SamNull_001 end";
}

/**
 * @tc.number: SUB_STORAGE_StorageManagerClient_GetClient_AbilityNull_001
 * @tc.name: StorageManagerClient_GetClient_AbilityNull_001
 * @tc.desc: Test GetClient returns E_SERVICE_IS_NULLPTR when GetSystemAbility returns null.
 * @tc.type: FUNC
 * @tc.require: SR000H0372
 */
HWTEST_F(StorageManagerClientTest, StorageManagerClient_GetClient_AbilityNull_001, TestSize.Level2)
{
    GTEST_LOG_(INFO) << "StorageManagerClient_GetClient_AbilityNull_001 start";

    EXPECT_CALL(*sa, GetSystemAbilityManager()).WillRepeatedly(Return(sam));
    EXPECT_CALL(*sam, GetSystemAbility(_)).WillRepeatedly(Return(nullptr));

    StorageManagerClient client;
    int32_t ret = client.NotifyCreateBundleDataDirWithEl(TEST_USER_ID, TEST_ELX);
    EXPECT_EQ(ret, E_SERVICE_IS_NULLPTR);

    GTEST_LOG_(INFO) << "StorageManagerClient_GetClient_AbilityNull_001 end";
}

/**
 * @tc.number: SUB_STORAGE_StorageManagerClient_NotifyCreateBundleDataDirWithEl_Success_001
 * @tc.name: StorageManagerClient_NotifyCreateBundleDataDirWithEl_Success_001
 * @tc.desc: Test NotifyCreateBundleDataDirWithEl succeeds and returns E_OK.
 * @tc.type: FUNC
 * @tc.require: SR000H0372
 */
HWTEST_F(StorageManagerClientTest, StorageManagerClient_NotifyCreateBundleDataDirWithEl_Success_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerClient_NotifyCreateBundleDataDirWithEl_Success_001 start";

    EXPECT_CALL(*sa, GetSystemAbilityManager()).WillOnce(Return(sam));
    EXPECT_CALL(*sam, GetSystemAbility(_)).WillOnce(Return(sm));
    EXPECT_CALL(*sm, NotifyCreateBundleDataDirWithEl(TEST_USER_ID, TEST_ELX)).WillOnce(Return(E_OK));

    StorageManagerClient client;
    int32_t ret = client.NotifyCreateBundleDataDirWithEl(TEST_USER_ID, TEST_ELX);
    EXPECT_EQ(ret, E_OK);

    GTEST_LOG_(INFO) << "StorageManagerClient_NotifyCreateBundleDataDirWithEl_Success_001 end";
}

/**
 * @tc.number: SUB_STORAGE_StorageManagerClient_NotifyCreateBundleDataDirWithEl_Fail_001
 * @tc.name: StorageManagerClient_NotifyCreateBundleDataDirWithEl_Fail_001
 * @tc.desc: Test NotifyCreateBundleDataDirWithEl returns error when storageManager_ call fails.
 * @tc.type: FUNC
 * @tc.require: SR000H0372
 */
HWTEST_F(StorageManagerClientTest, StorageManagerClient_NotifyCreateBundleDataDirWithEl_Fail_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerClient_NotifyCreateBundleDataDirWithEl_Fail_001 start";

    EXPECT_CALL(*sa, GetSystemAbilityManager()).WillOnce(Return(sam));
    EXPECT_CALL(*sam, GetSystemAbility(_)).WillOnce(Return(sm));
    EXPECT_CALL(*sm, NotifyCreateBundleDataDirWithEl(TEST_USER_ID, TEST_ELX)).WillOnce(Return(TEST_ERROR_CODE));

    StorageManagerClient client;
    int32_t ret = client.NotifyCreateBundleDataDirWithEl(TEST_USER_ID, TEST_ELX);
    EXPECT_EQ(ret, TEST_ERROR_CODE);

    GTEST_LOG_(INFO) << "StorageManagerClient_NotifyCreateBundleDataDirWithEl_Fail_001 end";
}

/**
 * @tc.number: SUB_STORAGE_StorageManagerClient_NotifyCreateBundleDataDirWithEl_GetClientFail_001
 * @tc.name: StorageManagerClient_NotifyCreateBundleDataDirWithEl_GetClientFail_001
 * @tc.desc: Test NotifyCreateBundleDataDirWithEl returns E_SERVICE_IS_NULLPTR when GetClient fails.
 * @tc.type: FUNC
 * @tc.require: SR000H0372
 */
HWTEST_F(StorageManagerClientTest,
         StorageManagerClient_NotifyCreateBundleDataDirWithEl_GetClientFail_001, TestSize.Level2)
{
    GTEST_LOG_(INFO) << "StorageManagerClient_NotifyCreateBundleDataDirWithEl_GetClientFail_001 start";

    EXPECT_CALL(*sa, GetSystemAbilityManager()).WillRepeatedly(Return(nullptr));

    StorageManagerClient client;
    int32_t ret = client.NotifyCreateBundleDataDirWithEl(TEST_USER_ID, TEST_ELX);
    EXPECT_EQ(ret, E_SERVICE_IS_NULLPTR);

    GTEST_LOG_(INFO) << "StorageManagerClient_NotifyCreateBundleDataDirWithEl_GetClientFail_001 end";
}

/**
 * @tc.number: SUB_STORAGE_StorageManagerClient_QueryActiveOsAccountIds_Success_001
 * @tc.name: StorageManagerClient_QueryActiveOsAccountIds_Success_001
 * @tc.desc: Test QueryActiveOsAccountIds succeeds and returns E_OK.
 * @tc.type: FUNC
 * @tc.require: SR000H0372
 */
HWTEST_F(StorageManagerClientTest, StorageManagerClient_QueryActiveOsAccountIds_Success_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerClient_QueryActiveOsAccountIds_Success_001 start";

    EXPECT_CALL(*sa, GetSystemAbilityManager()).WillOnce(Return(sam));
    EXPECT_CALL(*sam, GetSystemAbility(_)).WillOnce(Return(sm));
    EXPECT_CALL(*sm, QueryActiveOsAccountIds(_)).WillOnce(Return(E_OK));

    StorageManagerClient client;
    std::vector<int32_t> ids;
    int32_t ret = client.QueryActiveOsAccountIds(ids);
    EXPECT_EQ(ret, E_OK);

    GTEST_LOG_(INFO) << "StorageManagerClient_QueryActiveOsAccountIds_Success_001 end";
}

/**
 * @tc.number: SUB_STORAGE_StorageManagerClient_QueryActiveOsAccountIds_Fail_001
 * @tc.name: StorageManagerClient_QueryActiveOsAccountIds_Fail_001
 * @tc.desc: Test QueryActiveOsAccountIds returns error when storageManager_ call fails.
 * @tc.type: FUNC
 * @tc.require: SR000H0372
 */
HWTEST_F(StorageManagerClientTest, StorageManagerClient_QueryActiveOsAccountIds_Fail_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerClient_QueryActiveOsAccountIds_Fail_001 start";

    EXPECT_CALL(*sa, GetSystemAbilityManager()).WillOnce(Return(sam));
    EXPECT_CALL(*sam, GetSystemAbility(_)).WillOnce(Return(sm));
    EXPECT_CALL(*sm, QueryActiveOsAccountIds(_)).WillOnce(Return(TEST_ERROR_CODE));

    StorageManagerClient client;
    std::vector<int32_t> ids;
    int32_t ret = client.QueryActiveOsAccountIds(ids);
    EXPECT_EQ(ret, TEST_ERROR_CODE);

    GTEST_LOG_(INFO) << "StorageManagerClient_QueryActiveOsAccountIds_Fail_001 end";
}

/**
 * @tc.number: SUB_STORAGE_StorageManagerClient_QueryActiveOsAccountIds_GetClientFail_001
 * @tc.name: StorageManagerClient_QueryActiveOsAccountIds_GetClientFail_001
 * @tc.desc: Test QueryActiveOsAccountIds returns E_SERVICE_IS_NULLPTR when GetClient fails.
 * @tc.type: FUNC
 * @tc.require: SR000H0372
 */
HWTEST_F(StorageManagerClientTest,
         StorageManagerClient_QueryActiveOsAccountIds_GetClientFail_001, TestSize.Level2)
{
    GTEST_LOG_(INFO) << "StorageManagerClient_QueryActiveOsAccountIds_GetClientFail_001 start";

    EXPECT_CALL(*sa, GetSystemAbilityManager()).WillRepeatedly(Return(nullptr));

    StorageManagerClient client;
    std::vector<int32_t> ids;
    int32_t ret = client.QueryActiveOsAccountIds(ids);
    EXPECT_EQ(ret, E_SERVICE_IS_NULLPTR);

    GTEST_LOG_(INFO) << "StorageManagerClient_QueryActiveOsAccountIds_GetClientFail_001 end";
}

/**
 * @tc.number: SUB_STORAGE_StorageManagerClient_IsOsAccountExists_Success_001
 * @tc.name: StorageManagerClient_IsOsAccountExists_Success_001
 * @tc.desc: Test IsOsAccountExists succeeds and returns E_OK.
 * @tc.type: FUNC
 * @tc.require: SR000H0372
 */
HWTEST_F(StorageManagerClientTest, StorageManagerClient_IsOsAccountExists_Success_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerClient_IsOsAccountExists_Success_001 start";

    EXPECT_CALL(*sa, GetSystemAbilityManager()).WillOnce(Return(sam));
    EXPECT_CALL(*sam, GetSystemAbility(_)).WillOnce(Return(sm));
    EXPECT_CALL(*sm, IsOsAccountExists(TEST_USER_ID, _)).WillOnce(Return(E_OK));

    StorageManagerClient client;
    bool exists = false;
    int32_t ret = client.IsOsAccountExists(TEST_USER_ID, exists);
    EXPECT_EQ(ret, E_OK);

    GTEST_LOG_(INFO) << "StorageManagerClient_IsOsAccountExists_Success_001 end";
}

/**
 * @tc.number: SUB_STORAGE_StorageManagerClient_IsOsAccountExists_Fail_001
 * @tc.name: StorageManagerClient_IsOsAccountExists_Fail_001
 * @tc.desc: Test IsOsAccountExists returns error when storageManager_ call fails.
 * @tc.type: FUNC
 * @tc.require: SR000H0372
 */
HWTEST_F(StorageManagerClientTest, StorageManagerClient_IsOsAccountExists_Fail_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerClient_IsOsAccountExists_Fail_001 start";

    EXPECT_CALL(*sa, GetSystemAbilityManager()).WillOnce(Return(sam));
    EXPECT_CALL(*sam, GetSystemAbility(_)).WillOnce(Return(sm));
    EXPECT_CALL(*sm, IsOsAccountExists(TEST_USER_ID, _)).WillOnce(Return(TEST_ERROR_CODE));

    StorageManagerClient client;
    bool exists = false;
    int32_t ret = client.IsOsAccountExists(TEST_USER_ID, exists);
    EXPECT_EQ(ret, TEST_ERROR_CODE);

    GTEST_LOG_(INFO) << "StorageManagerClient_IsOsAccountExists_Fail_001 end";
}

/**
 * @tc.number: SUB_STORAGE_StorageManagerClient_IsOsAccountExists_GetClientFail_001
 * @tc.name: StorageManagerClient_IsOsAccountExists_GetClientFail_001
 * @tc.desc: Test IsOsAccountExists returns E_SERVICE_IS_NULLPTR when GetClient fails.
 * @tc.type: FUNC
 * @tc.require: SR000H0372
 */
HWTEST_F(StorageManagerClientTest,
         StorageManagerClient_IsOsAccountExists_GetClientFail_001, TestSize.Level2)
{
    GTEST_LOG_(INFO) << "StorageManagerClient_IsOsAccountExists_GetClientFail_001 start";

    EXPECT_CALL(*sa, GetSystemAbilityManager()).WillRepeatedly(Return(nullptr));

    StorageManagerClient client;
    bool exists = false;
    int32_t ret = client.IsOsAccountExists(TEST_USER_ID, exists);
    EXPECT_EQ(ret, E_SERVICE_IS_NULLPTR);

    GTEST_LOG_(INFO) << "StorageManagerClient_IsOsAccountExists_GetClientFail_001 end";
}
} // namespace StorageDaemon
} // namespace OHOS
