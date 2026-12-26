/*
 * Copyright (c) 2022 Huawei Device Co., Ltd.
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

#include "netlink/netlink_data.h"
#include "storage_service_log.h"

namespace OHOS {
namespace StorageDaemon {
namespace {
    const char* ERROR_MESSAGE = "AAAAAABBBBBBCCCCCC\0param=add\0";
    const char* DEVPATH_TEST = "DEVPATH=/dev/test\0ACTION=add\0";
    const char* SUBSYSTEM_TEST = "SUBSYSTEM=ABCABC\0ACTION=add\0";
    const char* PARAM_TEST = "ParamName=test\0ACTION=add\0";
}
using namespace testing::ext;

class NetlinkDataTest : public testing::Test {
public:
    static void SetUpTestCase(void) {};
    static void TearDownTestCase(void) {};
    void SetUp() {};
    void TearDown() {};
};

/**
 * @tc.name: NetLinkDataTest_Decode_001
 * @tc.desc: Verify the Decode function when msg is incorrect.
 * @tc.type: FUNC
 */
HWTEST_F(NetlinkDataTest, NetlinkDataTest_Decode_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkDataTest_Decode_001 start";

    NetlinkData netlinkData;
    netlinkData.Decode(ERROR_MESSAGE);

    EXPECT_TRUE(netlinkData.GetSyspath().compare("") == 0) << "check the Syspath";
    EXPECT_TRUE(netlinkData.GetDevpath().compare("") == 0) << "check the Devpath";
    EXPECT_TRUE(netlinkData.GetSubsystem().compare("") == 0) << "check the Subsystem";
    EXPECT_TRUE(netlinkData.GetAction() == NetlinkData::Actions::UNKNOWN) << "check the Action";

    GTEST_LOG_(INFO) << "NetlinkDataTest_Decode_001 end";
}

/**
 * @tc.name: NetlinkDataTest_Decode_002
 * @tc.desc: Verify the Decode function of ACTION.
 * @tc.type: FUNC
 */
HWTEST_F(NetlinkDataTest, NetlinkDataTest_Decode_002, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkDataTest_Decode_002 start";

    std::map<std::string, NetlinkData::Actions> actions = {
        {"ACTION=add\0DEVPATH=/dev/test\0", NetlinkData::Actions::ADD},
        {"ACTION=remove\0DEVPATH=/dev/test\0", NetlinkData::Actions::REMOVE},
        {"ACTION=move\0DEVPATH=/dev/test\0", NetlinkData::Actions::MOVE},
        {"ACTION=change\0DEVPATH=/dev/test\0", NetlinkData::Actions::CHANGE},
        {"ACTION=online\0DEVPATH=/dev/test\0", NetlinkData::Actions::ONLINE},
        {"ACTION=offline\0DEVPATH=/dev/test\0", NetlinkData::Actions::OFFLINE},
        {"ACTION=bind\0DEVPATH=/dev/test\0", NetlinkData::Actions::BIND},
        {"ACTION=unbind\0DEVPATH=/dev/test\0", NetlinkData::Actions::UNBIND}
    };

    NetlinkData netlinkData;
    EXPECT_TRUE(actions.size() == netlinkData.actionMaps.size())
        << "confirm test action count as the same of the actual";

    for (auto action : actions) {
        netlinkData.Decode(action.first.c_str());
        EXPECT_TRUE(netlinkData.GetAction() == action.second) << "check the Action";
    }

    GTEST_LOG_(INFO) << "NetlinkDataTest_Decode_002 end";
}

/**
 * @tc.name: NetLinkDataTest_Decode_003
 * @tc.desc: Verify the Decode function of Devpath and Syspath.
 * @tc.type: FUNC
 */
HWTEST_F(NetlinkDataTest, NetlinkDataTest_Decode_003, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkDataTest_Decode_003 start";

    NetlinkData netlinkData;
    netlinkData.Decode(DEVPATH_TEST);
    EXPECT_TRUE(netlinkData.GetDevpath().compare("/dev/test") == 0) << "check the Devpath";
    EXPECT_TRUE(netlinkData.GetSyspath().compare("/sys/dev/test") == 0) << "check the Syspath";

    GTEST_LOG_(INFO) << "NetlinkDataTest_Decode_003 end";
}

/**
 * @tc.name: NetLinkDataTest_Decode_004
 * @tc.desc: Verify the Decode function of Subsystem.
 * @tc.type: FUNC
 */
HWTEST_F(NetlinkDataTest, NetlinkDataTest_Decode_004, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkDataTest_Decode_004 start";

    NetlinkData netlinkData;
    netlinkData.Decode(SUBSYSTEM_TEST);
    EXPECT_TRUE(netlinkData.GetSubsystem().compare("ABCABC") == 0) << "check the Subsystem";

    GTEST_LOG_(INFO) << "NetlinkDataTest_Decode_004 end";
}

/**
 * @tc.name: NetlinkDataTest_GetParam_001
 * @tc.desc: Verify the GetParam function when para name is incorrect.
 * @tc.type: FUNC
 */
HWTEST_F(NetlinkDataTest, NetlinkDataTest_GetParam_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetLinkDataTest_GetParam_001 start";

    NetlinkData netlinkData;
    netlinkData.Decode(PARAM_TEST);
    std::string param = netlinkData.GetParam("IncorrectParamName");
    EXPECT_TRUE(param.compare("") == 0) << "get \"\" when para name is incorrect";

    GTEST_LOG_(INFO) << "NetlinkDataTest_GetParam_001 end";
}

/**
 * @tc.name: NetLinkDataTest_GetParam_002
 * @tc.desc: Verify the GetParam function when para name is correct.
 * @tc.type: FUNC
 */
HWTEST_F(NetlinkDataTest, NetlinkDataTest_GetParam_002, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkDataTest_GetParam_002 start";

    NetlinkData netlinkData;
    netlinkData.Decode(PARAM_TEST);
    std::string param = netlinkData.GetParam("ParamName");
    EXPECT_TRUE(param.compare("test") == 0) << "check GetParam when para name is correct";

    GTEST_LOG_(INFO) << "NetlinkDataTest_GetParam_002 end";
}

/**
 * @tc.name: NetlinkDataTest_Decode_DiskName_0000
 * @tc.desc: Verify the Decode function of Devname and GetDiskName.
 * @tc.type: FUNC
 */
HWTEST_F(NetlinkDataTest, NetlinkDataTest_Decode_DiskName_0000, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkDataTest_Decode_DiskName_0000 start";

    const char* kDevnameTest = "DEVNAME=sda\0ACTION=add\0";
    NetlinkData netlinkData;
    netlinkData.Decode(kDevnameTest);
    std::string diskName = netlinkData.GetDiskName();
    EXPECT_TRUE(diskName.compare("sda") == 0) << "check the DiskName";

    GTEST_LOG_(INFO) << "NetlinkDataTest_Decode_DiskName_0000 end";
}

/**
 * @tc.name: NetlinkDataTest_Decode_EjectRequest_0001
 * @tc.desc: Verify the Decode function of DISK_EJECT_REQUEST and GetEjectRequest.
 * @tc.type: FUNC
 */
HWTEST_F(NetlinkDataTest, NetlinkDataTest_Decode_EjectRequest_0001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkDataTest_Decode_EjectRequest_0001 start";

    const char* kEjectRequestTest = "DISK_EJECT_REQUEST=1\0ACTION=change\0";
    NetlinkData netlinkData;
    netlinkData.Decode(kEjectRequestTest);
    EXPECT_TRUE(netlinkData.GetEjectRequest().compare("1") == 0) << "check the EjectRequest";
    EXPECT_TRUE(netlinkData.GetAction() == NetlinkData::Actions::CHANGE) << "check the Action";

    GTEST_LOG_(INFO) << "NetlinkDataTest_Decode_EjectRequest_0001 end";
}

/**
 * @tc.name: NetlinkDataTest_Decode_UnknownAction_0001
 * @tc.desc: Verify the Decode function when ACTION value is not in actionMaps.
 * @tc.type: FUNC
 */
HWTEST_F(NetlinkDataTest, NetlinkDataTest_Decode_UnknownAction_0001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkDataTest_Decode_UnknownAction_0001 start";

    const char* kUnknownActionTest = "ACTION=unknowntype\0DEVPATH=/dev/test\0";
    NetlinkData netlinkData;
    netlinkData.Decode(kUnknownActionTest);
    EXPECT_TRUE(netlinkData.GetAction() == NetlinkData::Actions::UNKNOWN) << "check the Action";
    EXPECT_TRUE(netlinkData.GetDevpath().compare("/dev/test") == 0) << "check the Devpath";

    GTEST_LOG_(INFO) << "NetlinkDataTest_Decode_UnknownAction_0001 end";
}

/**
 * @tc.name: NetlinkDataTest_Decode_EmptyMsg_0001
 * @tc.desc: Verify the Decode function when msg is empty.
 * @tc.type: FUNC
 */
HWTEST_F(NetlinkDataTest, NetlinkDataTest_Decode_EmptyMsg_0001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkDataTest_Decode_EmptyMsg_0001 start";

    NetlinkData netlinkData;
    netlinkData.Decode("");
    EXPECT_TRUE(netlinkData.GetSyspath().compare("") == 0) << "check the Syspath";
    EXPECT_TRUE(netlinkData.GetDevpath().compare("") == 0) << "check the Devpath";
    EXPECT_TRUE(netlinkData.GetSubsystem().compare("") == 0) << "check the Subsystem";
    EXPECT_TRUE(netlinkData.GetDiskName().compare("") == 0) << "check the DiskName";
    EXPECT_TRUE(netlinkData.GetEjectRequest().compare("") == 0) << "check the EjectRequest";
    EXPECT_TRUE(netlinkData.GetAction() == NetlinkData::Actions::UNKNOWN) << "check the Action";

    GTEST_LOG_(INFO) << "NetlinkDataTest_Decode_EmptyMsg_0001 end";
}

/**
 * @tc.name: NetlinkDataTest_Decode_AllFields_0001
 * @tc.desc: Verify the Decode function with all supported fields in one message.
 * @tc.type: FUNC
 */
HWTEST_F(NetlinkDataTest, NetlinkDataTest_Decode_AllFields_0001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkDataTest_Decode_AllFields_0001 start";

    const char* kAllFieldsTest = "ACTION=add\0DEVPATH=/devices/sda\0SUBSYSTEM=block\0DEVNAME=sda\0"
                                 "DISK_EJECT_REQUEST=0\0MAJOR=8\0MINOR=1\0DEVTYPE=disk\0";
    NetlinkData netlinkData;
    netlinkData.Decode(kAllFieldsTest);
    EXPECT_TRUE(netlinkData.GetAction() == NetlinkData::Actions::ADD) << "check the Action";
    EXPECT_TRUE(netlinkData.GetDevpath().compare("/devices/sda") == 0) << "check the Devpath";
    EXPECT_TRUE(netlinkData.GetSyspath().compare("/sys/devices/sda") == 0) << "check the Syspath";
    EXPECT_TRUE(netlinkData.GetSubsystem().compare("block") == 0) << "check the Subsystem";
    EXPECT_TRUE(netlinkData.GetDiskName().compare("sda") == 0) << "check the DiskName";
    EXPECT_TRUE(netlinkData.GetEjectRequest().compare("0") == 0) << "check the EjectRequest";
    EXPECT_TRUE(netlinkData.GetParam("MAJOR").compare("8") == 0) << "check param MAJOR";
    EXPECT_TRUE(netlinkData.GetParam("MINOR").compare("1") == 0) << "check param MINOR";
    EXPECT_TRUE(netlinkData.GetParam("DEVTYPE").compare("disk") == 0) << "check param DEVTYPE";

    GTEST_LOG_(INFO) << "NetlinkDataTest_Decode_AllFields_0001 end";
}

/**
 * @tc.name: NetlinkDataTest_GetParam_PrefixNoEqual_0001
 * @tc.desc: Verify GetParam when param name is a prefix of a stored param but not followed by '='.
 * @tc.type: FUNC
 */
HWTEST_F(NetlinkDataTest, NetlinkDataTest_GetParam_PrefixNoEqual_0001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkDataTest_GetParam_PrefixNoEqual_0001 start";

    const char* kPrefixNoEqualTest = "ParamNameX=value\0ACTION=add\0";
    NetlinkData netlinkData;
    netlinkData.Decode(kPrefixNoEqualTest);
    EXPECT_TRUE(netlinkData.GetParam("ParamName").compare("") == 0) << "prefix without '=' matches nothing";

    GTEST_LOG_(INFO) << "NetlinkDataTest_GetParam_PrefixNoEqual_0001 end";
}

/**
 * @tc.name: NetlinkDataTest_GetParam_LaterElement_0001
 * @tc.desc: Verify GetParam finds the param stored after a non-matching element.
 * @tc.type: FUNC
 */
HWTEST_F(NetlinkDataTest, NetlinkDataTest_GetParam_LaterElement_0001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkDataTest_GetParam_LaterElement_0001 start";

    const char* kLaterElementTest = "First=one\0Second=two\0";
    NetlinkData netlinkData;
    netlinkData.Decode(kLaterElementTest);
    EXPECT_TRUE(netlinkData.GetParam("Second").compare("two") == 0) << "check param on later element";
    EXPECT_TRUE(netlinkData.GetParam("First").compare("one") == 0) << "check param on first element";

    GTEST_LOG_(INFO) << "NetlinkDataTest_GetParam_LaterElement_0001 end";
}

/**
 * @tc.name: NetlinkDataTest_Decode_ParamsOverflow_0001
 * @tc.desc: Verify Decode stores at most NL_PARAMS_MAX params.
 * @tc.type: FUNC
 */
HWTEST_F(NetlinkDataTest, NetlinkDataTest_Decode_ParamsOverflow_0001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkDataTest_Decode_ParamsOverflow_0001 start";

    constexpr int totalParams = 130;
    std::string msg;
    for (int i = 0; i < totalParams; i++) {
        msg += "P" + std::to_string(i) + "=x";
        msg += '\0';
    }
    msg += '\0';
    NetlinkData netlinkData;
    netlinkData.Decode(msg.c_str());
    EXPECT_TRUE(netlinkData.GetParam("P127").compare("x") == 0) << "the 128th param is stored";
    EXPECT_TRUE(netlinkData.GetParam("P128").compare("") == 0) << "params beyond limit are dropped";
    EXPECT_TRUE(netlinkData.GetParam("P129").compare("") == 0) << "params beyond limit are dropped";

    GTEST_LOG_(INFO) << "NetlinkDataTest_Decode_ParamsOverflow_0001 end";
}
} // STORAGE_DAEMON
} // OHOS
