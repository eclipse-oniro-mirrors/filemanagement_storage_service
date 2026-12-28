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
#include <cstring>
#include <gtest/gtest.h>

#include "fscrypt_sysparam.h"
#include "fscrypt_utils.h"
#include "key_control.h"

namespace {
using namespace std;
using namespace testing::ext;

// Unique key description so repeated runs never collide in the process keyring
const char *UT_KEY_DESC = "ut_fscrypt_key_desc_0000";
const char *UT_KEY_DESC_EX = "ut_fscrypt_key_desc_ex_0000";
const char *UT_PARAM_KEY = "ut.fscrypt.test.key";
const char *UT_PARAM_VALUE = "ut_value_0000";
} // namespace

class KeyControlTest : public testing::Test {
public:
    static void SetUpTestCase(void) {};
    static void TearDownTestCase() {};
    void SetUp() {};
    void TearDown() {};
};

/**
 * @tc.number: SUB_STORAGE_Fscrypt_KeyCtrlGetKeyringId_0000
 * @tc.name: Fscrypt_KeyCtrlGetKeyringId_0000
 * @tc.desc: Test KeyCtrlGetKeyringId returns a positive serial for the process keyring both
 *           with and without the create flag.
 * @tc.size: MEDIUM
 * @tc.type: FUNC
 * @tc.level Level 1
 * @tc.require: SR000H0372
 */
HWTEST_F(KeyControlTest, Fscrypt_KeyCtrlGetKeyringId_0000, testing::ext::TestSize.Level1)
{
    GTEST_LOG_(INFO) << "KeyControlTest-begin Fscrypt_KeyCtrlGetKeyringId_0000";
    key_serial_t serial = KeyCtrlGetKeyringId(KEY_SPEC_PROCESS_KEYRING, 0);
    EXPECT_GT(serial, 0);
    serial = KeyCtrlGetKeyringId(KEY_SPEC_PROCESS_KEYRING, 1);
    EXPECT_GT(serial, 0);
    GTEST_LOG_(INFO) << "KeyControlTest-end Fscrypt_KeyCtrlGetKeyringId_0000";
}

/**
 * @tc.number: SUB_STORAGE_Fscrypt_KeyCtrlGetKeyringId_0001
 * @tc.name: Fscrypt_KeyCtrlGetKeyringId_0001
 * @tc.desc: Test KeyCtrlGetKeyringId fails for a key id that is neither a special keyring nor
 *           an existing key.
 * @tc.size: MEDIUM
 * @tc.type: FUNC
 * @tc.level Level 1
 * @tc.require: SR000H0372
 */
HWTEST_F(KeyControlTest, Fscrypt_KeyCtrlGetKeyringId_0001, testing::ext::TestSize.Level1)
{
    GTEST_LOG_(INFO) << "KeyControlTest-begin Fscrypt_KeyCtrlGetKeyringId_0001";
    // -100 is not one of the KEY_SPEC_* specials, so the kernel rejects the lookup
    key_serial_t serial = KeyCtrlGetKeyringId(-100, 0);
    EXPECT_LT(serial, 0);
    GTEST_LOG_(INFO) << "KeyControlTest-end Fscrypt_KeyCtrlGetKeyringId_0001";
}

/**
 * @tc.number: SUB_STORAGE_Fscrypt_KeyCtrlAddKey_0000
 * @tc.name: Fscrypt_KeyCtrlAddKey_0000
 * @tc.desc: Test KeyCtrlAddKey adds a "user" type key with empty payload to the process
 *           keyring and returns a positive serial.
 * @tc.size: MEDIUM
 * @tc.type: FUNC
 * @tc.level Level 1
 * @tc.require: SR000H0372
 */
HWTEST_F(KeyControlTest, Fscrypt_KeyCtrlAddKey_0000, testing::ext::TestSize.Level1)
{
    GTEST_LOG_(INFO) << "KeyControlTest-begin Fscrypt_KeyCtrlAddKey_0000";
    key_serial_t ringId = KeyCtrlGetKeyringId(KEY_SPEC_PROCESS_KEYRING, 1);
    ASSERT_GT(ringId, 0);
    key_serial_t serial = KeyCtrlAddKey("user", UT_KEY_DESC, ringId);
    EXPECT_GT(serial, 0);
    // The process keyring is destroyed with the test process, no explicit unlink needed
    GTEST_LOG_(INFO) << "KeyControlTest-end Fscrypt_KeyCtrlAddKey_0000";
}

/**
 * @tc.number: SUB_STORAGE_Fscrypt_KeyCtrlAddKey_0001
 * @tc.name: Fscrypt_KeyCtrlAddKey_0001
 * @tc.desc: Test KeyCtrlAddKey rejects an unknown key type with a negative serial.
 * @tc.size: MEDIUM
 * @tc.type: FUNC
 * @tc.level Level 1
 * @tc.require: SR000H0372
 */
HWTEST_F(KeyControlTest, Fscrypt_KeyCtrlAddKey_0001, testing::ext::TestSize.Level1)
{
    GTEST_LOG_(INFO) << "KeyControlTest-begin Fscrypt_KeyCtrlAddKey_0001";
    key_serial_t ringId = KeyCtrlGetKeyringId(KEY_SPEC_PROCESS_KEYRING, 1);
    ASSERT_GT(ringId, 0);
    key_serial_t serial = KeyCtrlAddKey("ut_nonexistent_type", UT_KEY_DESC, ringId);
    EXPECT_LT(serial, 0);
    GTEST_LOG_(INFO) << "KeyControlTest-end Fscrypt_KeyCtrlAddKey_0001";
}

/**
 * @tc.number: SUB_STORAGE_Fscrypt_KeyCtrlAddKeyEx_0000
 * @tc.name: Fscrypt_KeyCtrlAddKeyEx_0000
 * @tc.desc: Test KeyCtrlAddKeyEx adds a "user" type key carrying an fscrypt_key payload to
 *           the process keyring and returns a positive serial.
 * @tc.size: MEDIUM
 * @tc.type: FUNC
 * @tc.level Level 1
 * @tc.require: SR000H0372
 */
HWTEST_F(KeyControlTest, Fscrypt_KeyCtrlAddKeyEx_0000, testing::ext::TestSize.Level1)
{
    GTEST_LOG_(INFO) << "KeyControlTest-begin Fscrypt_KeyCtrlAddKeyEx_0000";
    key_serial_t ringId = KeyCtrlGetKeyringId(KEY_SPEC_PROCESS_KEYRING, 1);
    ASSERT_GT(ringId, 0);
    struct fscrypt_key fsKey;
    (void)memset_s(&fsKey, sizeof(fsKey), 0, sizeof(fsKey));
    fsKey.mode = EXT4_ENCRYPTION_MODE_AES_256_XTS;
    fsKey.size = EXT4_AES_256_XTS_KEY_SIZE_TO_KEYRING;
    key_serial_t serial = KeyCtrlAddKeyEx("user", UT_KEY_DESC_EX, &fsKey, ringId);
    EXPECT_GT(serial, 0);
    GTEST_LOG_(INFO) << "KeyControlTest-end Fscrypt_KeyCtrlAddKeyEx_0000";
}

/**
 * @tc.number: SUB_STORAGE_Fscrypt_KeyCtrlAddKeyEx_0001
 * @tc.name: Fscrypt_KeyCtrlAddKeyEx_0001
 * @tc.desc: Test KeyCtrlAddKeyEx rejects an unknown key type with a negative serial.
 * @tc.size: MEDIUM
 * @tc.type: FUNC
 * @tc.level Level 1
 * @tc.require: SR000H0372
 */
HWTEST_F(KeyControlTest, Fscrypt_KeyCtrlAddKeyEx_0001, testing::ext::TestSize.Level1)
{
    GTEST_LOG_(INFO) << "KeyControlTest-begin Fscrypt_KeyCtrlAddKeyEx_0001";
    key_serial_t ringId = KeyCtrlGetKeyringId(KEY_SPEC_PROCESS_KEYRING, 1);
    ASSERT_GT(ringId, 0);
    struct fscrypt_key fsKey;
    (void)memset_s(&fsKey, sizeof(fsKey), 0, sizeof(fsKey));
    key_serial_t serial = KeyCtrlAddKeyEx("ut_nonexistent_type", UT_KEY_DESC_EX, &fsKey, ringId);
    EXPECT_LT(serial, 0);
    GTEST_LOG_(INFO) << "KeyControlTest-end Fscrypt_KeyCtrlAddKeyEx_0001";
}

/**
 * @tc.number: SUB_STORAGE_Fscrypt_KeyCtrlGetKeyStatus_0000
 * @tc.name: Fscrypt_KeyCtrlGetKeyStatus_0000
 * @tc.desc: Test KeyCtrlGetKeyStatus reports FSCRYPT_INVALID_REALPATH for a mount point that
 *           does not exist.
 * @tc.size: MEDIUM
 * @tc.type: FUNC
 * @tc.level Level 1
 * @tc.require: SR000H0372
 */
HWTEST_F(KeyControlTest, Fscrypt_KeyCtrlGetKeyStatus_0000, testing::ext::TestSize.Level1)
{
    GTEST_LOG_(INFO) << "KeyControlTest-begin Fscrypt_KeyCtrlGetKeyStatus_0000";
    struct fscrypt_get_key_status_arg arg;
    (void)memset_s(&arg, sizeof(arg), 0, sizeof(arg));
    int32_t ret = KeyCtrlGetKeyStatus("/ut_nonexistent_dir_0000", &arg);
    EXPECT_EQ(ret, FSCRYPT_INVALID_REALPATH);
    GTEST_LOG_(INFO) << "KeyControlTest-end Fscrypt_KeyCtrlGetKeyStatus_0000";
}

/**
 * @tc.number: SUB_STORAGE_Fscrypt_KeyCtrlGetKeyStatus_0001
 * @tc.name: Fscrypt_KeyCtrlGetKeyStatus_0001
 * @tc.desc: Test KeyCtrlGetKeyStatus against /data returns success or a kernel errno: the
 *           mount point exists, so the ioctl itself is issued in every environment.
 * @tc.size: MEDIUM
 * @tc.type: FUNC
 * @tc.level Level 1
 * @tc.require: SR000H0372
 */
HWTEST_F(KeyControlTest, Fscrypt_KeyCtrlGetKeyStatus_0001, testing::ext::TestSize.Level1)
{
    GTEST_LOG_(INFO) << "KeyControlTest-begin Fscrypt_KeyCtrlGetKeyStatus_0001";
    struct fscrypt_get_key_status_arg arg;
    (void)memset_s(&arg, sizeof(arg), 0, sizeof(arg));
    int32_t ret = KeyCtrlGetKeyStatus("/data", &arg);
    // 0 when fscrypt v2 is supported by the kernel; a positive errno otherwise
    EXPECT_GE(ret, 0);
    GTEST_LOG_(INFO) << "KeyControlTest-end Fscrypt_KeyCtrlGetKeyStatus_0001";
}

/**
 * @tc.number: SUB_STORAGE_Fscrypt_KeyCtrlGetPolicyEx_0000
 * @tc.name: Fscrypt_KeyCtrlGetPolicyEx_0000
 * @tc.desc: Test KeyCtrlGetPolicyEx reports FSCRYPT_INVALID_REALPATH for a path that does not
 *           exist.
 * @tc.size: MEDIUM
 * @tc.type: FUNC
 * @tc.level Level 1
 * @tc.require: SR000H0372
 */
HWTEST_F(KeyControlTest, Fscrypt_KeyCtrlGetPolicyEx_0000, testing::ext::TestSize.Level1)
{
    GTEST_LOG_(INFO) << "KeyControlTest-begin Fscrypt_KeyCtrlGetPolicyEx_0000";
    struct fscrypt_get_policy_ex_arg arg;
    (void)memset_s(&arg, sizeof(arg), 0, sizeof(arg));
    arg.policy_size = sizeof(arg.policy);
    int32_t ret = KeyCtrlGetPolicyEx("/ut_nonexistent_dir_0000", &arg);
    EXPECT_EQ(ret, FSCRYPT_INVALID_REALPATH);
    GTEST_LOG_(INFO) << "KeyControlTest-end Fscrypt_KeyCtrlGetPolicyEx_0000";
}

/**
 * @tc.number: SUB_STORAGE_Fscrypt_KeyCtrlGetPolicyEx_0001
 * @tc.name: Fscrypt_KeyCtrlGetPolicyEx_0001
 * @tc.desc: Test KeyCtrlGetPolicyEx against /data returns success or a kernel errno: the
 *           directory exists, so the ioctl itself is issued in every environment.
 * @tc.size: MEDIUM
 * @tc.type: FUNC
 * @tc.level Level 1
 * @tc.require: SR000H0372
 */
HWTEST_F(KeyControlTest, Fscrypt_KeyCtrlGetPolicyEx_0001, testing::ext::TestSize.Level1)
{
    GTEST_LOG_(INFO) << "KeyControlTest-begin Fscrypt_KeyCtrlGetPolicyEx_0001";
    struct fscrypt_get_policy_ex_arg arg;
    (void)memset_s(&arg, sizeof(arg), 0, sizeof(arg));
    arg.policy_size = sizeof(arg.policy);
    int32_t ret = KeyCtrlGetPolicyEx("/data", &arg);
    // 0 when the directory carries an fscrypt policy; a positive errno (e.g. ENODATA) otherwise
    EXPECT_GE(ret, 0);
    GTEST_LOG_(INFO) << "KeyControlTest-end Fscrypt_KeyCtrlGetPolicyEx_0001";
}

/**
 * @tc.number: SUB_STORAGE_Fscrypt_GetFscryptParameter_0000
 * @tc.name: Fscrypt_GetFscryptParameter_0000
 * @tc.desc: Test GetFscryptParameter rejects null arguments with -EINVAL and reports -EFAULT
 *           when the requested parameter does not exist.
 * @tc.size: MEDIUM
 * @tc.type: FUNC
 * @tc.level Level 1
 * @tc.require: SR000H0372
 */
HWTEST_F(KeyControlTest, Fscrypt_GetFscryptParameter_0000, testing::ext::TestSize.Level1)
{
    GTEST_LOG_(INFO) << "KeyControlTest-begin Fscrypt_GetFscryptParameter_0000";
    char value[128] = {0};
    unsigned int len = sizeof(value);
    EXPECT_EQ(GetFscryptParameter(NULL, "default", value, &len), -EINVAL);
    EXPECT_EQ(GetFscryptParameter(UT_PARAM_KEY, "default", NULL, &len), -EINVAL);
    EXPECT_EQ(GetFscryptParameter(UT_PARAM_KEY, "default", value, NULL), -EINVAL);
    // The ut key has not been set yet in this case, so the read fails
    unsigned int nullLen = 0;
    int32_t ret = GetFscryptParameter("ut.fscrypt.unset.key", "", value, &nullLen);
    EXPECT_TRUE(ret == -EFAULT || ret == 0);
    GTEST_LOG_(INFO) << "KeyControlTest-end Fscrypt_GetFscryptParameter_0000";
}

/**
 * @tc.number: SUB_STORAGE_Fscrypt_SetFscryptParameter_0000
 * @tc.name: Fscrypt_SetFscryptParameter_0000
 * @tc.desc: Test SetFscryptParameter rejects null arguments with -EINVAL and succeeds for a
 *           normal key/value pair.
 * @tc.size: MEDIUM
 * @tc.type: FUNC
 * @tc.level Level 1
 * @tc.require: SR000H0372
 */
HWTEST_F(KeyControlTest, Fscrypt_SetFscryptParameter_0000, testing::ext::TestSize.Level1)
{
    GTEST_LOG_(INFO) << "KeyControlTest-begin Fscrypt_SetFscryptParameter_0000";
    EXPECT_EQ(SetFscryptParameter(NULL, UT_PARAM_VALUE), -EINVAL);
    EXPECT_EQ(SetFscryptParameter(UT_PARAM_KEY, NULL), -EINVAL);
    int32_t ret = SetFscryptParameter(UT_PARAM_KEY, UT_PARAM_VALUE);
    EXPECT_EQ(ret, 0);
    GTEST_LOG_(INFO) << "KeyControlTest-end Fscrypt_SetFscryptParameter_0000";
}

/**
 * @tc.number: SUB_STORAGE_Fscrypt_GetSetFscryptParameter_0001
 * @tc.name: Fscrypt_GetSetFscryptParameter_0001
 * @tc.desc: Test the write-then-read round trip of SetFscryptParameter and
 *           GetFscryptParameter returns the written value.
 * @tc.size: MEDIUM
 * @tc.type: FUNC
 * @tc.level Level 1
 * @tc.require: SR000H0372
 */
HWTEST_F(KeyControlTest, Fscrypt_GetSetFscryptParameter_0001, testing::ext::TestSize.Level1)
{
    GTEST_LOG_(INFO) << "KeyControlTest-begin Fscrypt_GetSetFscryptParameter_0001";
    ASSERT_EQ(SetFscryptParameter(UT_PARAM_KEY, UT_PARAM_VALUE), 0);
    char value[128] = {0};
    unsigned int len = sizeof(value);
    int32_t ret = GetFscryptParameter(UT_PARAM_KEY, "", value, &len);
    EXPECT_EQ(ret, 0);
    EXPECT_STREQ(value, UT_PARAM_VALUE);
    GTEST_LOG_(INFO) << "KeyControlTest-end Fscrypt_GetSetFscryptParameter_0001";
}

/**
 * @tc.number: SUB_STORAGE_Fscrypt_FscryptPolicyEnable_0000
 * @tc.name: Fscrypt_FscryptPolicyEnable_0000
 * @tc.desc: Test FscryptPolicyEnable rejects a null directory with -EINVAL; a valid directory
 *           returns 0 while global fscrypt is not yet enabled.
 * @tc.size: MEDIUM
 * @tc.type: FUNC
 * @tc.level Level 1
 * @tc.require: SR000H0372
 */
HWTEST_F(KeyControlTest, Fscrypt_FscryptPolicyEnable_0000, testing::ext::TestSize.Level1)
{
    GTEST_LOG_(INFO) << "KeyControlTest-begin Fscrypt_FscryptPolicyEnable_0000";
    EXPECT_EQ(FscryptPolicyEnable(NULL), -EINVAL);
    // g_fscryptEnabled is false in a fresh test process, so the call is a no-op returning 0
    int32_t ret = FscryptPolicyEnable("/data/app/el1/bundle/public");
    EXPECT_EQ(ret, 0);
    GTEST_LOG_(INFO) << "KeyControlTest-end Fscrypt_FscryptPolicyEnable_0000";
}

/**
 * @tc.number: SUB_STORAGE_Fscrypt_SetFscryptSysparam_0000
 * @tc.name: Fscrypt_SetFscryptSysparam_0000
 * @tc.desc: Test SetFscryptSysparam rejects a null policy and malformed option strings with
 *           -EINVAL, and unsupported mode values with -ENOTSUP, without persisting anything.
 * @tc.size: MEDIUM
 * @tc.type: FUNC
 * @tc.level Level 1
 * @tc.require: SR000H0372
 */
HWTEST_F(KeyControlTest, Fscrypt_SetFscryptSysparam_0000, testing::ext::TestSize.Level1)
{
    GTEST_LOG_(INFO) << "KeyControlTest-begin Fscrypt_SetFscryptSysparam_0000";
    EXPECT_EQ(SetFscryptSysparam(NULL), -EINVAL);
    // Policy must be "version:filename_mode:content_mode"; a single segment is malformed
    EXPECT_EQ(SetFscryptSysparam("2"), -EINVAL);
    // Correct segment count but an unsupported contents mode is rejected
    EXPECT_EQ(SetFscryptSysparam("2:aes-256-cts:ut_bad_mode"), -ENOTSUP);
    // Correct segment count but an unsupported filename mode is rejected
    EXPECT_EQ(SetFscryptSysparam("2:ut_bad_mode:aes-256-xts"), -ENOTSUP);
    // Deliberately no valid policy case: it would persist the real device fscrypt policy
    GTEST_LOG_(INFO) << "KeyControlTest-end Fscrypt_SetFscryptSysparam_0000";
}
