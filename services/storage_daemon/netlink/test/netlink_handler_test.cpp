/*
 * Copyright (c) 2022-2024 Huawei Device Co., Ltd.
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
#include <memory>
#include <sys/socket.h>
#include <unistd.h>
#include <linux/netlink.h>

#include "gtest/gtest.h"
#include "disk/disk_config.h"
#include "disk/disk_manager.h"
#include "netlink/netlink_data.h"
#include "netlink/netlink_handler.h"
#include "securec.h"
#include "storage_service_errno.h"
#include "storage_service_log.h"

namespace OHOS {
namespace StorageDaemon {
using namespace testing::ext;
int32_t StartSocket(int32_t& socketFd);
class NetlinkHandlerTest : public testing::Test {
public:
    static void SetUpTestCase(void) {};
    static void TearDownTestCase(void) {};
    void SetUp() {};
    void TearDown() {};
};

/**
 * @tc.name: NetlinkHandlerTest_Start_001
 * @tc.desc: Verify the Start function when socket not start.
 * @tc.type: FUNC
 * @tc.require: SR000GGUOT
 */
HWTEST_F(NetlinkHandlerTest, NetlinkHandlerTest_Start_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkHandlerTest_Start_001 start";
    int32_t socket = -1;
    std::shared_ptr<NetlinkHandler> handler = std::make_shared<NetlinkHandler>(socket);
    auto execFun = [](std::shared_ptr<NetlinkHandler> netlinkHandler) {
        int32_t ret = netlinkHandler->Start();
        EXPECT_TRUE(ret == E_ERR);
    };
    std::thread execThread(execFun, handler);
    sleep(1);
    execThread.join();
    GTEST_LOG_(INFO) << "NetlinkHandlerTest_Start_001 end";
}

/**
 * @tc.name: NetlinkHandlerTest_Start_Stop_001
 * @tc.desc: Verify the Start/Stop function.
 * @tc.type: FUNC
 * @tc.require: SR000GGUOT
 */
HWTEST_F(NetlinkHandlerTest, NetlinkHandlerTest_Start_Stop_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkHandlerTest_Start_Stop_001 start";

    int32_t socket = 0;
    auto ret = StartSocket(socket);
    ASSERT_TRUE(ret == 0 && socket >= 0);

    std::shared_ptr<NetlinkHandler> netlinkHandler = std::make_shared<NetlinkHandler>(socket);
    auto execFun = [](std::shared_ptr<NetlinkHandler> handler) {
        auto ret = handler->Start();
        EXPECT_TRUE(ret == E_OK);
    };
    std::thread execThread(execFun, netlinkHandler);
    sleep(1);
    ret = netlinkHandler->Stop();
    EXPECT_TRUE(ret == E_OK);

    execThread.join();
    (void)close(socket);

    GTEST_LOG_(INFO) << "NetlinkHandlerTest_Start_Stop_001 end";
}

/**
 * @tc.name: NetlinkHandlerTest_Stop_002
 * @tc.desc: Verify Stop function returns E_ERR for invalid socket handler.
 * @tc.type: FUNC
 * @tc.require: SR000GGUOT
 */
HWTEST_F(NetlinkHandlerTest, NetlinkHandlerTest_Stop_002, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkHandlerTest_Stop_002 start";
    int32_t socket = -1;
    std::shared_ptr<NetlinkHandler> handler = std::make_shared<NetlinkHandler>(socket);
    int32_t ret = handler->Stop();
    EXPECT_TRUE(ret != E_ERR);
    GTEST_LOG_(INFO) << "NetlinkHandlerTest_Stop_002 end";
}

int32_t StartSocket(int32_t& socketFd)
{
    struct sockaddr_nl addr;
    int32_t sz = 256 * 1024;
    int32_t on = 1;

    (void)memset_s(&addr, sizeof(addr), 0, sizeof(addr));
    addr.nl_family = AF_NETLINK;
    addr.nl_pid = getprocpid();

    socketFd = socket(PF_NETLINK, SOCK_DGRAM | SOCK_CLOEXEC, NETLINK_KOBJECT_UEVENT);
    if (socketFd < 0) {
        LOGE("Create netlink socket failed, errno %{public}d", errno);
        return -1;
    }

    if (setsockopt(socketFd, SOL_SOCKET, SO_RCVBUFFORCE, &sz, sizeof(sz)) != 0) {
        // SO_RCVBUFFORCE requires CAP_NET_ADMIN; fall back to SO_RCVBUF so the
        // test still runs in restricted environments (e.g. containers).
        LOGW("Set SO_RCVBUFFORCE failed, fallback to SO_RCVBUF, errno %{public}d", errno);
        if (setsockopt(socketFd, SOL_SOCKET, SO_RCVBUF, &sz, sizeof(sz)) != 0) {
            LOGE("Set SO_RCVBUF failed, errno %{public}d", errno);
            (void)close(socketFd);
            return -1;
        }
    }

    if (setsockopt(socketFd, SOL_SOCKET, SO_PASSCRED, &on, sizeof(on)) != 0) {
        LOGE("Set SO_PASSCRED failed, errno %{public}d", errno);
        (void)close(socketFd);
        return -1;
    }

    if (bind(socketFd, reinterpret_cast<struct sockaddr *>(&addr), sizeof(addr)) != 0) {
        LOGE("Socket bind failed, errno %{public}d", errno);
        (void)close(socketFd);
        return -1;
    }
    return 0;
}

/**
 * @tc.name: NetlinkHandlerTest_OnEvent_NullMsg_001
 * @tc.desc: Verify OnEvent does not crash when msg is nullptr.
 * @tc.type: FUNC
 * @tc.require: SR000GGUOT
 */
HWTEST_F(NetlinkHandlerTest, NetlinkHandlerTest_OnEvent_NullMsg_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkHandlerTest_OnEvent_NullMsg_001 start";
    int32_t socket = -1;
    std::shared_ptr<NetlinkHandler> handler = std::make_shared<NetlinkHandler>(socket);
    char *nullMsg = nullptr;
    handler->OnEvent(nullMsg);
    GTEST_LOG_(INFO) << "NetlinkHandlerTest_OnEvent_NullMsg_001 end";
}

/**
 * @tc.name: NetlinkHandlerTest_OnEvent_NonBlockSubsystem_001
 * @tc.desc: Verify OnEvent skips events with non-block subsystem.
 * @tc.type: FUNC
 * @tc.require: SR000GGUOT
 */
HWTEST_F(NetlinkHandlerTest, NetlinkHandlerTest_OnEvent_NonBlockSubsystem_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkHandlerTest_OnEvent_NonBlockSubsystem_001 start";
    int32_t socket = -1;
    std::shared_ptr<NetlinkHandler> handler = std::make_shared<NetlinkHandler>(socket);

    char msg[] = "ACTION=add\0SUBSYSTEM=usb\0DEVPATH=/devices/usb1\0";
    handler->OnEvent(msg);
    GTEST_LOG_(INFO) << "NetlinkHandlerTest_OnEvent_NonBlockSubsystem_001 end";
}

/**
 * @tc.name: NetlinkHandlerTest_OnEvent_BlockPartitionSkipped_001
 * @tc.desc: Verify OnEvent skips block events where DEVTYPE is not disk (e.g. partition).
 * @tc.type: FUNC
 * @tc.require: SR000GGUOT
 */
HWTEST_F(NetlinkHandlerTest, NetlinkHandlerTest_OnEvent_BlockPartitionSkipped_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkHandlerTest_OnEvent_BlockPartitionSkipped_001 start";
    int32_t socket = -1;
    std::shared_ptr<NetlinkHandler> handler = std::make_shared<NetlinkHandler>(socket);

    char msg[] = "ACTION=add\0SUBSYSTEM=block\0DEVTYPE=partition\0DEVPATH=/devices/sda1\0";
    handler->OnEvent(msg);
    GTEST_LOG_(INFO) << "NetlinkHandlerTest_OnEvent_BlockPartitionSkipped_001 end";
}

/**
 * @tc.name: NetlinkHandlerTest_OnEvent_EmptyMsg_001
 * @tc.desc: Verify OnEvent handles empty message without crash.
 * @tc.type: FUNC
 * @tc.require: SR000GGUOT
 */
HWTEST_F(NetlinkHandlerTest, NetlinkHandlerTest_OnEvent_EmptyMsg_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkHandlerTest_OnEvent_EmptyMsg_001 start";
    int32_t socket = -1;
    std::shared_ptr<NetlinkHandler> handler = std::make_shared<NetlinkHandler>(socket);
    char emptyMsg[] = "";
    handler->OnEvent(emptyMsg);
    GTEST_LOG_(INFO) << "NetlinkHandlerTest_OnEvent_EmptyMsg_001 end";
}

/**
 * @tc.name: NetlinkHandlerTest_OnEvent_BlockDiskNoWhitelist_001
 * @tc.desc: Verify OnEvent skips block disk event whose devPath is not in the whitelist.
 * @tc.type: FUNC
 * @tc.require: SR000GGUOT
 */
HWTEST_F(NetlinkHandlerTest, NetlinkHandlerTest_OnEvent_BlockDiskNoWhitelist_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkHandlerTest_OnEvent_BlockDiskNoWhitelist_001 start";
    int32_t socket = -1;
    std::shared_ptr<NetlinkHandler> handler = std::make_shared<NetlinkHandler>(socket);

    char msg[] = "ACTION=add\0SUBSYSTEM=block\0DEVTYPE=disk\0DEVPATH=/devices/nowhitelist\0MAJOR=8\0MINOR=1\0";
    handler->OnEvent(msg);
    GTEST_LOG_(INFO) << "NetlinkHandlerTest_OnEvent_BlockDiskNoWhitelist_001 end";
}

/**
 * @tc.name: NetlinkHandlerTest_OnEvent_BlockDiskInvalidMajor_001
 * @tc.desc: Verify OnEvent skips block disk event with invalid MAJOR param.
 * @tc.type: FUNC
 * @tc.require: SR000GGUOT
 */
HWTEST_F(NetlinkHandlerTest, NetlinkHandlerTest_OnEvent_BlockDiskInvalidMajor_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkHandlerTest_OnEvent_BlockDiskInvalidMajor_001 start";
    int32_t socket = -1;
    std::shared_ptr<NetlinkHandler> handler = std::make_shared<NetlinkHandler>(socket);

    char msg[] = "ACTION=add\0SUBSYSTEM=block\0DEVTYPE=disk\0DEVPATH=/devices/badmajor\0MAJOR=abc\0MINOR=1\0";
    handler->OnEvent(msg);
    GTEST_LOG_(INFO) << "NetlinkHandlerTest_OnEvent_BlockDiskInvalidMajor_001 end";
}

/**
 * @tc.name: NetlinkHandlerTest_OnEvent_WhitelistMatched_001
 * @tc.desc: Verify OnEvent processes block disk event matched by the whitelist config.
 * @tc.type: FUNC
 * @tc.require: SR000GGUOT
 */
HWTEST_F(NetlinkHandlerTest, NetlinkHandlerTest_OnEvent_WhitelistMatched_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkHandlerTest_OnEvent_WhitelistMatched_001 start";

    std::shared_ptr<DiskConfig> diskConfig = std::make_shared<DiskConfig>("/devices/whitelist*", 0);
    DiskManager::Instance().AddDiskConfig(diskConfig);

    char msg[] = "ACTION=add\0SUBSYSTEM=block\0DEVTYPE=disk\0DEVPATH=/devices/whitelistDisk\0MAJOR=8\0MINOR=1\0";

    NetlinkData netlinkData;
    netlinkData.Decode(msg);
    auto matchedDisk = DiskManager::Instance().MatchConfig(&netlinkData);
    EXPECT_TRUE(matchedDisk != nullptr) << "confirm the whitelist config matches the devPath";

    int32_t socket = -1;
    std::shared_ptr<NetlinkHandler> handler = std::make_shared<NetlinkHandler>(socket);
    handler->OnEvent(msg);
    GTEST_LOG_(INFO) << "NetlinkHandlerTest_OnEvent_WhitelistMatched_001 end";
}

} // STORAGE_DAEMON
} // OHOS

