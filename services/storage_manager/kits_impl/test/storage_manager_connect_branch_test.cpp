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

#include <cstdio>
#include <gtest/gtest.h>

#include <iservice_registry.h>

#include "bundle_manager_connector.h"
#include "storage_manager_connect.h"
#include "storage_manager_impl.h"
#include "storage_service_errno.h"

// Link-time stub (same pattern as the IPCSkeleton::GetCallingAppUid stub in
// storage_total_status_service_test.cpp): the test definition overrides the
// samgr_proxy symbol, so every SystemAbilityManagerClient::GetSystemAbilityManager()
// call in this binary returns nullptr and the SA-connection failure branches become
// reachable.
namespace OHOS {
sptr<ISystemAbilityManager> SystemAbilityManagerClient::GetSystemAbilityManager()
{
    return nullptr;
}
} // namespace OHOS

namespace {
using namespace std;
using namespace testing::ext;
using namespace OHOS;
using namespace OHOS::StorageManager;
using namespace OHOS::CJStorageManager;
} // namespace

class StorageManagerConnectBranchTest : public testing::Test {
public:
    static void SetUpTestCase(void) {};
    static void TearDownTestCase() {};
    void SetUp() {};
    void TearDown() {};
};

/**
 * @tc.number: SUB_STORAGE_ConnectBranch_Connect_SamgrNull_0000
 * @tc.name: ConnectBranch_Connect_SamgrNull_0000
 * @tc.desc: Test Connect returns E_SA_IS_NULLPTR when samgr is unavailable and leaves the
 *           cached proxy empty.
 * @tc.size: MEDIUM
 * @tc.type: FUNC
 * @tc.level Level 1
 * @tc.require: SR000H0372
 */
HWTEST_F(StorageManagerConnectBranchTest, ConnectBranch_Connect_SamgrNull_0000, testing::ext::TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerConnectBranchTest-begin ConnectBranch_Connect_SamgrNull_0000";
    auto &connect = StorageManagerConnect::GetInstance();
    int32_t result = connect.Connect();
    EXPECT_EQ(result, E_SA_IS_NULLPTR);
    EXPECT_EQ(connect.GetStorageManagerProxy().GetRefPtr(), nullptr);
    GTEST_LOG_(INFO) << "StorageManagerConnectBranchTest-end ConnectBranch_Connect_SamgrNull_0000";
}

/**
 * @tc.number: SUB_STORAGE_ConnectBranch_QuerySize_0000
 * @tc.name: ConnectBranch_QuerySize_0000
 * @tc.desc: Test size query forwards fail fast with the Connect error (E_SA_IS_NULLPTR) when
 *           the storage manager SA is unreachable.
 * @tc.size: MEDIUM
 * @tc.type: FUNC
 * @tc.level Level 1
 * @tc.require: SR000H0372
 */
HWTEST_F(StorageManagerConnectBranchTest, ConnectBranch_QuerySize_0000, testing::ext::TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerConnectBranchTest-begin ConnectBranch_QuerySize_0000";
    auto &connect = StorageManagerConnect::GetInstance();
    int64_t size = 0;
    EXPECT_EQ(connect.GetSystemSize(size), E_SA_IS_NULLPTR);
    EXPECT_EQ(connect.GetTotalSize(size), E_SA_IS_NULLPTR);
    EXPECT_EQ(connect.GetFreeSize(size), E_SA_IS_NULLPTR);
    EXPECT_EQ(connect.GetSystemDataSize(size), E_SA_IS_NULLPTR);
    GTEST_LOG_(INFO) << "StorageManagerConnectBranchTest-end ConnectBranch_QuerySize_0000";
}

/**
 * @tc.number: SUB_STORAGE_ConnectBranch_QueryInodes_0000
 * @tc.name: ConnectBranch_QueryInodes_0000
 * @tc.desc: Test inode query forwards fail fast with the Connect error (E_SA_IS_NULLPTR) when
 *           the storage manager SA is unreachable.
 * @tc.size: MEDIUM
 * @tc.type: FUNC
 * @tc.level Level 1
 * @tc.require: SR000H0372
 */
HWTEST_F(StorageManagerConnectBranchTest, ConnectBranch_QueryInodes_0000, testing::ext::TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerConnectBranchTest-begin ConnectBranch_QueryInodes_0000";
    auto &connect = StorageManagerConnect::GetInstance();
    int64_t inodes = 0;
    EXPECT_EQ(connect.GetTotalInodes(inodes), E_SA_IS_NULLPTR);
    EXPECT_EQ(connect.GetFreeInodes(inodes), E_SA_IS_NULLPTR);
    EXPECT_EQ(connect.GetCurrentBundleInodes(inodes), E_SA_IS_NULLPTR);
    GTEST_LOG_(INFO) << "StorageManagerConnectBranchTest-end ConnectBranch_QueryInodes_0000";
}

/**
 * @tc.number: SUB_STORAGE_ConnectBranch_Stats_0000
 * @tc.name: ConnectBranch_Stats_0000
 * @tc.desc: Test stats forwards fail fast with the Connect error (E_SA_IS_NULLPTR) when the
 *           storage manager SA is unreachable.
 * @tc.size: MEDIUM
 * @tc.type: FUNC
 * @tc.level Level 1
 * @tc.require: SR000H0372
 */
HWTEST_F(StorageManagerConnectBranchTest, ConnectBranch_Stats_0000, testing::ext::TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerConnectBranchTest-begin ConnectBranch_Stats_0000";
    auto &connect = StorageManagerConnect::GetInstance();
    StorageStats storageStats;
    BundleStats bundleStats;
    EXPECT_EQ(connect.GetUserStorageStats(storageStats), E_SA_IS_NULLPTR);
    EXPECT_EQ(connect.GetUserStorageStats(100, storageStats), E_SA_IS_NULLPTR);
    EXPECT_EQ(connect.GetCurrentBundleStats(bundleStats, 1), E_SA_IS_NULLPTR);
    EXPECT_EQ(connect.GetBundleStats("com.test.app", bundleStats, 0, 1), E_SA_IS_NULLPTR);
    GTEST_LOG_(INFO) << "StorageManagerConnectBranchTest-end ConnectBranch_Stats_0000";
}

/**
 * @tc.number: SUB_STORAGE_ConnectBranch_ExtStats_0000
 * @tc.name: ConnectBranch_ExtStats_0000
 * @tc.desc: Test ext stats and userdata dir forwards fail fast with the Connect error
 *           (E_SA_IS_NULLPTR) when the storage manager SA is unreachable.
 * @tc.size: MEDIUM
 * @tc.type: FUNC
 * @tc.level Level 1
 * @tc.require: SR000H0372
 */
HWTEST_F(StorageManagerConnectBranchTest, ConnectBranch_ExtStats_0000, testing::ext::TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerConnectBranchTest-begin ConnectBranch_ExtStats_0000";
    auto &connect = StorageManagerConnect::GetInstance();
    ExtBundleStats stats;
    stats.businessName_ = "com.test.app";
    std::vector<ExtBundleStats> statsVec;
    std::vector<UserdataDirInfo> scanDirs;
    EXPECT_EQ(connect.SetExtBundleStats(100, stats), E_SA_IS_NULLPTR);
    EXPECT_EQ(connect.GetExtBundleStats(100, stats), E_SA_IS_NULLPTR);
    EXPECT_EQ(connect.GetAllExtBundleStats(100, statsVec), E_SA_IS_NULLPTR);
    EXPECT_EQ(connect.ListUserdataDirInfo(scanDirs), E_SA_IS_NULLPTR);
    GTEST_LOG_(INFO) << "StorageManagerConnectBranchTest-end ConnectBranch_ExtStats_0000";
}

/**
 * @tc.number: SUB_STORAGE_ConnectBranch_DeactivateUserKey_0000
 * @tc.name: ConnectBranch_DeactivateUserKey_0000
 * @tc.desc: Test DeactivateUserKey fails fast with the Connect error (E_SA_IS_NULLPTR) when
 *           the storage manager SA is unreachable.
 * @tc.size: MEDIUM
 * @tc.type: FUNC
 * @tc.level Level 1
 * @tc.require: SR000H0372
 */
HWTEST_F(StorageManagerConnectBranchTest, ConnectBranch_DeactivateUserKey_0000, testing::ext::TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerConnectBranchTest-begin ConnectBranch_DeactivateUserKey_0000";
    int32_t result = StorageManagerConnect::GetInstance().DeactivateUserKey(100);
    EXPECT_EQ(result, E_SA_IS_NULLPTR);
    GTEST_LOG_(INFO) << "StorageManagerConnectBranchTest-end ConnectBranch_DeactivateUserKey_0000";
}

/**
 * @tc.number: SUB_STORAGE_ConnectBranch_CjConnect_SamgrNull_0000
 * @tc.name: ConnectBranch_CjConnect_SamgrNull_0000
 * @tc.desc: Test the CJ-side Connect returns E_SA_IS_NULLPTR when samgr is unavailable and
 *           leaves the cached proxy empty.
 * @tc.size: MEDIUM
 * @tc.type: FUNC
 * @tc.level Level 1
 * @tc.require: SR000H0372
 */
HWTEST_F(StorageManagerConnectBranchTest, ConnectBranch_CjConnect_SamgrNull_0000, testing::ext::TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerConnectBranchTest-begin ConnectBranch_CjConnect_SamgrNull_0000";
    auto &connect = CjStorageStatusService::GetInstance();
    int32_t result = connect.Connect();
    EXPECT_EQ(result, E_SA_IS_NULLPTR);
    EXPECT_EQ(connect.GetStorageManagerProxy().GetRefPtr(), nullptr);
    GTEST_LOG_(INFO) << "StorageManagerConnectBranchTest-end ConnectBranch_CjConnect_SamgrNull_0000";
}

/**
 * @tc.number: SUB_STORAGE_ConnectBranch_CjForwards_0000
 * @tc.name: ConnectBranch_CjForwards_0000
 * @tc.desc: Test CJ-side forwards fail fast with the Connect error (E_SA_IS_NULLPTR) when the
 *           storage manager SA is unreachable.
 * @tc.size: MEDIUM
 * @tc.type: FUNC
 * @tc.level Level 1
 * @tc.require: SR000H0372
 */
HWTEST_F(StorageManagerConnectBranchTest, ConnectBranch_CjForwards_0000, testing::ext::TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerConnectBranchTest-begin ConnectBranch_CjForwards_0000";
    auto &connect = CjStorageStatusService::GetInstance();
    int64_t size = 0;
    StorageManager::BundleStats bundleStats;
    EXPECT_EQ(connect.GetTotalSize(size), E_SA_IS_NULLPTR);
    EXPECT_EQ(connect.GetFreeSize(size), E_SA_IS_NULLPTR);
    EXPECT_EQ(connect.GetCurrentBundleStats(bundleStats, 1), E_SA_IS_NULLPTR);
    GTEST_LOG_(INFO) << "StorageManagerConnectBranchTest-end ConnectBranch_CjForwards_0000";
}

/**
 * @tc.number: SUB_STORAGE_ConnectBranch_Connector_SamgrNull_0000
 * @tc.name: ConnectBranch_Connector_SamgrNull_0000
 * @tc.desc: Test GetBundleMgrProxy returns nullptr when samgr is unavailable and leaves the
 *           cached proxy empty.
 * @tc.size: MEDIUM
 * @tc.type: FUNC
 * @tc.level Level 1
 * @tc.require: SR000H0372
 */
HWTEST_F(StorageManagerConnectBranchTest, ConnectBranch_Connector_SamgrNull_0000, testing::ext::TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerConnectBranchTest-begin ConnectBranch_Connector_SamgrNull_0000";
    auto &connector = BundleMgrConnector::GetInstance();
    sptr<AppExecFwk::IBundleMgr> proxy = connector.GetBundleMgrProxy();
    EXPECT_EQ(proxy.GetRefPtr(), nullptr);
    EXPECT_EQ(connector.bundleMgr_.GetRefPtr(), nullptr);
    GTEST_LOG_(INFO) << "StorageManagerConnectBranchTest-end ConnectBranch_Connector_SamgrNull_0000";
}
