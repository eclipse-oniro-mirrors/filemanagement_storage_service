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

#include "accesstoken_kit.h"
#include "nativetoken_kit.h"
#include "storage_manager_connect.h"
#include "storage_service_errno.h"
#include "token_setproc.h"

static void SetNativeToken()
{
    uint64_t tokenId;
    const char *perms[] = {
        "ohos.permission.STORAGE_MANAGER"
    };
    NativeTokenInfoParams infoInstance = {
        .dcapsNum = 0,
        .permsNum = 1,
        .aclsNum = 0,
        .dcaps = nullptr,
        .perms = perms,
        .acls = nullptr,
        .aplStr = "system_basic",
    };

    infoInstance.processName = "storage_manager_connect_test";
    tokenId = GetAccessTokenId(&infoInstance);
    SetSelfTokenID(tokenId);
    OHOS::Security::AccessToken::AccessTokenKit::ReloadNativeTokenInfo();
}

namespace {
using namespace std;
using namespace testing::ext;
using namespace OHOS;
using namespace OHOS::StorageManager;
} // namespace

class StorageManagerConnectTest : public testing::Test {
public:
    static void SetUpTestCase(void) { SetNativeToken(); };
    static void TearDownTestCase() {};
    void SetUp() {};
    void TearDown() {};
};

/**
 * @tc.number: SUB_STORAGE_Connect_Convert2JsErrNum_Mapped_0000
 * @tc.name: Connect_Convert2JsErrNum_Mapped_0000
 * @tc.desc: Test Convert2JsErrNum maps every entry of the native-to-JS error code table to the
 *           documented JsErrCode value, guarding the public JS/CJ error code contract.
 * @tc.size: MEDIUM
 * @tc.type: FUNC
 * @tc.level Level 1
 * @tc.require: SR000H0372
 */
HWTEST_F(StorageManagerConnectTest, Connect_Convert2JsErrNum_Mapped_0000, testing::ext::TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerConnectTest-begin Connect_Convert2JsErrNum_Mapped_0000";
    EXPECT_EQ(Convert2JsErrNum(E_PERMISSION_DENIED), E_PERMISSION);
    EXPECT_EQ(Convert2JsErrNum(E_WRITE_DESCRIPTOR_ERR), E_IPCSS);
    EXPECT_EQ(Convert2JsErrNum(E_NON_EXIST), E_NOOBJECT);
    EXPECT_EQ(Convert2JsErrNum(E_PREPARE_DIR), E_PREPARE_DIR);
    EXPECT_EQ(Convert2JsErrNum(E_DESTROY_DIR), E_DESTROY_DIR);
    EXPECT_EQ(Convert2JsErrNum(E_VOL_MOUNT_ERR), E_MOUNT_ERR);
    EXPECT_EQ(Convert2JsErrNum(E_VOL_UMOUNT_ERR), E_UNMOUNT);
    EXPECT_EQ(Convert2JsErrNum(E_SET_POLICY), E_SET_POLICY);
    EXPECT_EQ(Convert2JsErrNum(E_USERID_RANGE), E_OUTOFRANGE);
    EXPECT_EQ(Convert2JsErrNum(E_VOL_STATE), E_VOLUMESTATE);
    EXPECT_EQ(Convert2JsErrNum(E_UMOUNT_BUSY), E_VOLUMESTATE);
    EXPECT_EQ(Convert2JsErrNum(E_NOT_SUPPORT), E_SUPPORTEDFS);
    EXPECT_EQ(Convert2JsErrNum(E_SYS_KERNEL_ERR), E_UNMOUNT);
    EXPECT_EQ(Convert2JsErrNum(E_NO_CHILD), E_NO_CHILD);
    EXPECT_EQ(Convert2JsErrNum(E_WRITE_PARCEL_ERR), E_IPCSS);
    EXPECT_EQ(Convert2JsErrNum(E_WRITE_REPLY_ERR), E_IPCSS);
    EXPECT_EQ(Convert2JsErrNum(E_SA_IS_NULLPTR), E_IPCSS);
    EXPECT_EQ(Convert2JsErrNum(E_REMOTE_IS_NULLPTR), E_IPCSS);
    EXPECT_EQ(Convert2JsErrNum(E_SERVICE_IS_NULLPTR), E_IPCSS);
    EXPECT_EQ(Convert2JsErrNum(E_BUNDLEMGR_ERROR), E_IPCSS);
    EXPECT_EQ(Convert2JsErrNum(E_MEDIALIBRARY_ERROR), E_IPCSS);
    EXPECT_EQ(Convert2JsErrNum(E_DEATH_RECIPIENT_IS_NULLPTR), E_IPCSS);
    EXPECT_EQ(Convert2JsErrNum(E_PARAMS_INVALID), E_JS_PARAMS_INVALID);
    EXPECT_EQ(Convert2JsErrNum(E_SYS_APP_PERMISSION_DENIED), E_PERMISSION_SYS);
    EXPECT_EQ(Convert2JsErrNum(E_SET_EXT_BUNDLE_STATS_ERROR), E_JS_SET_EXT_BUNDLE_STATS_ERROR);
    EXPECT_EQ(Convert2JsErrNum(E_GET_EXT_BUNDLE_STATS_ERROR), E_JS_GET_EXT_BUNDLE_STATS_ERROR);
    EXPECT_EQ(Convert2JsErrNum(E_GET_ALL_EXT_BUNDLE_STATS_ERROR), E_JS_GET_ALL_EXT_BUNDLE_STATS_ERROR);
    EXPECT_EQ(Convert2JsErrNum(E_GET_SYSTEM_DATA_SIZE_ERROR), E_JS_GET_SYSTEM_DATA_SIZE_ERROR);
    EXPECT_EQ(Convert2JsErrNum(E_GET_INODE_ERROR), E_JS_GET_INODE_ERROR);
    EXPECT_EQ(Convert2JsErrNum(E_GET_BUNDLE_INODES_ERROR), E_JS_GET_BUNDLE_INODES_ERROR);
    EXPECT_EQ(Convert2JsErrNum(E_GET_PARTITION_ERROR), E_JS_GET_PARTITION_ERROR);
    EXPECT_EQ(Convert2JsErrNum(E_CREATE_PARTITION_ERROR), E_JS_CREATE_PARTITION_ERROR);
    EXPECT_EQ(Convert2JsErrNum(E_DELETE_PARTITION_ERROR), E_JS_DELETE_PARTITION_ERROR);
    EXPECT_EQ(Convert2JsErrNum(E_FORMAT_PARTITION_ERROR), E_JS_FORMAT_PARTITION_ERROR);
    EXPECT_EQ(Convert2JsErrNum(E_FORMAT_PARTITION_NOT_SUPPORT), E_SUPPORTEDFS);
    EXPECT_EQ(Convert2JsErrNum(E_CREATE_PARTITION_NOT_SUPPORT), E_SUPPORTEDFS);
    GTEST_LOG_(INFO) << "StorageManagerConnectTest-end Connect_Convert2JsErrNum_Mapped_0000";
}

/**
 * @tc.number: SUB_STORAGE_Connect_Convert2JsErrNum_Passthrough_0000
 * @tc.name: Connect_Convert2JsErrNum_Passthrough_0000
 * @tc.desc: Test Convert2JsErrNum passes through errors not present in the mapping table
 *           unchanged (identity semantics), including success code 0.
 * @tc.size: MEDIUM
 * @tc.type: FUNC
 * @tc.level Level 1
 * @tc.require: SR000H0372
 */
HWTEST_F(StorageManagerConnectTest, Connect_Convert2JsErrNum_Passthrough_0000, testing::ext::TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerConnectTest-begin Connect_Convert2JsErrNum_Passthrough_0000";
    EXPECT_EQ(Convert2JsErrNum(E_OK), E_OK);
    constexpr int32_t UNMAPPED_ERR = STORAGE_SERVICE_SYS_CAP_TAG + 100;
    EXPECT_EQ(Convert2JsErrNum(UNMAPPED_ERR), UNMAPPED_ERR);
    GTEST_LOG_(INFO) << "StorageManagerConnectTest-end Connect_Convert2JsErrNum_Passthrough_0000";
}

/**
 * @tc.number: SUB_STORAGE_Connect_IsSystemApp_0000
 * @tc.name: Connect_IsSystemApp_0000
 * @tc.desc: Test IsSystemApp returns false for the native token of the test process; a native
 *           token never carries the system-app flag regardless of environment.
 * @tc.size: MEDIUM
 * @tc.type: FUNC
 * @tc.level Level 1
 * @tc.require: SR000H0372
 */
HWTEST_F(StorageManagerConnectTest, Connect_IsSystemApp_0000, testing::ext::TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerConnectTest-begin Connect_IsSystemApp_0000";
    EXPECT_FALSE(IsSystemApp());
    GTEST_LOG_(INFO) << "StorageManagerConnectTest-end Connect_IsSystemApp_0000";
}

/**
 * @tc.number: SUB_STORAGE_Connect_Connect_0000
 * @tc.name: Connect_Connect_0000
 * @tc.desc: Test function of Connect interface for SUCCESS: the storage manager SA (5003) is
 *           reachable and the proxy is cached afterwards.
 * @tc.size: MEDIUM
 * @tc.type: FUNC
 * @tc.level Level 1
 * @tc.require: SR000H0372
 */
HWTEST_F(StorageManagerConnectTest, Connect_Connect_0000, testing::ext::TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerConnectTest-begin Connect_Connect_0000";
    auto &connect = StorageManagerConnect::GetInstance();
    int32_t result = connect.Connect();
    EXPECT_EQ(result, E_OK);
    EXPECT_NE(connect.GetStorageManagerProxy().GetRefPtr(), nullptr);
    GTEST_LOG_(INFO) << "StorageManagerConnectTest-end Connect_Connect_0000";
}

/**
 * @tc.number: SUB_STORAGE_Connect_ResetProxy_0000
 * @tc.name: Connect_ResetProxy_0000
 * @tc.desc: Test ResetProxy clears the cached proxy so GetStorageManagerProxy returns nullptr,
 *           and a following Connect rebuilds the connection.
 * @tc.size: MEDIUM
 * @tc.type: FUNC
 * @tc.level Level 1
 * @tc.require: SR000H0372
 */
HWTEST_F(StorageManagerConnectTest, Connect_ResetProxy_0000, testing::ext::TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerConnectTest-begin Connect_ResetProxy_0000";
    auto &connect = StorageManagerConnect::GetInstance();
    ASSERT_EQ(connect.Connect(), E_OK);
    ASSERT_NE(connect.GetStorageManagerProxy().GetRefPtr(), nullptr);
    EXPECT_EQ(connect.ResetProxy(), E_OK);
    EXPECT_EQ(connect.GetStorageManagerProxy().GetRefPtr(), nullptr);
    EXPECT_EQ(connect.Connect(), E_OK);
    EXPECT_NE(connect.GetStorageManagerProxy().GetRefPtr(), nullptr);
    GTEST_LOG_(INFO) << "StorageManagerConnectTest-end Connect_ResetProxy_0000";
}

/**
 * @tc.number: SUB_STORAGE_Connect_OnRemoteDied_0000
 * @tc.name: Connect_OnRemoteDied_0000
 * @tc.desc: Test SmDeathRecipient::OnRemoteDied resets the cached proxy of the singleton so the
 *           next Connect re-establishes the connection (SA death recovery path).
 * @tc.size: MEDIUM
 * @tc.type: FUNC
 * @tc.level Level 1
 * @tc.require: SR000H0372
 */
HWTEST_F(StorageManagerConnectTest, Connect_OnRemoteDied_0000, testing::ext::TestSize.Level1)
{
    GTEST_LOG_(INFO) << "StorageManagerConnectTest-begin Connect_OnRemoteDied_0000";
    auto &connect = StorageManagerConnect::GetInstance();
    ASSERT_EQ(connect.Connect(), E_OK);
    ASSERT_NE(connect.GetStorageManagerProxy().GetRefPtr(), nullptr);
    sptr<SmDeathRecipient> recipient = new SmDeathRecipient();
    ASSERT_NE(recipient.GetRefPtr(), nullptr);
    recipient->OnRemoteDied(wptr<IRemoteObject>());
    EXPECT_EQ(connect.GetStorageManagerProxy().GetRefPtr(), nullptr);
    EXPECT_EQ(connect.Connect(), E_OK);
    EXPECT_NE(connect.GetStorageManagerProxy().GetRefPtr(), nullptr);
    GTEST_LOG_(INFO) << "StorageManagerConnectTest-end Connect_OnRemoteDied_0000";
}
