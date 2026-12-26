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
#include "netlink_listener_mock.h"
#include "securec.h"
#include "storage_service_errno.h"
#include "storage_service_log.h"

namespace OHOS {
namespace StorageDaemon {
using namespace testing::ext;
int32_t StartSocket(int32_t& socketFd);

// internal function of netlink_listener.cpp, not exported in the header
ssize_t UeventKernelMulticastRecv(int32_t socket, char *buffer, size_t length);

constexpr int UEVENT_TEST_MSG_LEN = 1024;
constexpr uint16_t TEST_RTM_GETLINK = 18;      /* RTM_GETLINK */
constexpr uint16_t TEST_NLM_F_REQUEST = 0x1;   /* NLM_F_REQUEST */
constexpr uint16_t TEST_NLM_F_DUMP = 0x300;    /* NLM_F_DUMP */

class NetlinkListenerTest : public testing::Test {
public:
    static void SetUpTestCase(void) {};
    static void TearDownTestCase(void) {};
    void SetUp() {};
    void TearDown() {};
};

/**
 * @tc.name: NetlinkListenerTest_StartListener_001
 * @tc.desc: Verify the StartListener function when socket not start.
 * @tc.type: FUNC
 * @tc.require: SR000GGUOT
 */
HWTEST_F(NetlinkListenerTest, NetlinkListenerTest_StartListener_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkListenerTest_StartListener_001 start";
    int32_t socket = -1;
    std::shared_ptr<NetlinkListenerMock> mock = std::make_shared<NetlinkListenerMock>(socket);
    auto execFun = [](std::shared_ptr<NetlinkListenerMock> netlinkListerner) {
        int32_t ret = netlinkListerner->StartListener();
        EXPECT_TRUE(ret == E_ERR);
    };
    std::thread execThread(execFun, mock);
    sleep(1);
    execThread.join();
    GTEST_LOG_(INFO) << "NetlinkListenerTest_StartListener_001 end";
}

/**
 * @tc.name: NetlinkListenerTest_StartListener_StopListener_001
 * @tc.desc: Verify the StartListener/StopListener function.
 * @tc.type: FUNC
 * @tc.require: SR000GGUOT
 */
HWTEST_F(NetlinkListenerTest, NetlinkListenerTest_StartListener_StopListener_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkListenerTest_StartListener_StopListener_001 start";
    int32_t socket = 0;
    int32_t ret = StartSocket(socket);
    ASSERT_TRUE(ret == 0 && socket >= 0);

    std::shared_ptr<NetlinkListenerMock> mock = std::make_shared<NetlinkListenerMock>(socket);
    auto execFun = [](std::shared_ptr<NetlinkListenerMock> netlinkListerner) {
        int32_t ret = netlinkListerner->StartListener();
        EXPECT_TRUE(ret == E_OK);
    };
    std::thread execThread(execFun, mock);
    sleep(3);
    ret = mock->StopListener();
    EXPECT_TRUE(ret == E_OK);
    execThread.join();

    (void)close(socket);
    GTEST_LOG_(INFO) << "NetlinkListenerTest_StartListener_StopListener_001 end";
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
 * @tc.name: NetlinkListenerTest_UeventKernelMulticastRecv_InvalidFd_001
 * @tc.desc: Verify UeventKernelMulticastRecv returns negative when socket fd is invalid.
 * @tc.type: FUNC
 * @tc.require: SR000GGUOT
 */
HWTEST_F(NetlinkListenerTest, NetlinkListenerTest_UeventKernelMulticastRecv_InvalidFd_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkListenerTest_UeventKernelMulticastRecv_InvalidFd_001 start";
    char buffer[UEVENT_TEST_MSG_LEN] = { 0 };
    ssize_t ret = UeventKernelMulticastRecv(-1, buffer, UEVENT_TEST_MSG_LEN - 1);
    EXPECT_TRUE(ret < 0) << "recvmsg on invalid fd should fail";
    GTEST_LOG_(INFO) << "NetlinkListenerTest_UeventKernelMulticastRecv_InvalidFd_001 end";
}

/**
 * @tc.name: NetlinkListenerTest_UeventKernelMulticastRecv_KernelUnicast_001
 * @tc.desc: Verify UeventKernelMulticastRecv rejects a kernel unicast reply
 *           whose nl_groups is 0 (only multicast messages are accepted).
 * @tc.type: FUNC
 * @tc.require: SR000GGUOT
 */
HWTEST_F(NetlinkListenerTest, NetlinkListenerTest_UeventKernelMulticastRecv_KernelUnicast_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkListenerTest_UeventKernelMulticastRecv_KernelUnicast_001 start";

    // Request a link dump from the kernel on NETLINK_ROUTE: sending to the
    // kernel (nl_pid=0, nl_groups=0) needs no capability, and the unicast
    // reply carries nl_pid=0/nl_groups=0 which must fail the multicast check.
    struct sockaddr_nl addr;
    int32_t on = 1;

    (void)memset_s(&addr, sizeof(addr), 0, sizeof(addr));
    addr.nl_family = AF_NETLINK;
    addr.nl_pid = static_cast<uint32_t>(getprocpid());
    int32_t routeSock = socket(PF_NETLINK, SOCK_DGRAM | SOCK_CLOEXEC, NETLINK_ROUTE);
    ASSERT_GE(routeSock, 0);
    ASSERT_EQ(setsockopt(routeSock, SOL_SOCKET, SO_PASSCRED, &on, sizeof(on)), 0);
    ASSERT_EQ(bind(routeSock, reinterpret_cast<struct sockaddr *>(&addr), sizeof(addr)), 0);

    struct nlmsghdr nlh;
    (void)memset_s(&nlh, sizeof(nlh), 0, sizeof(nlh));
    nlh.nlmsg_len = 32; /* nlmsghdr + zeroed ifinfomsg payload */
    nlh.nlmsg_type = TEST_RTM_GETLINK;
    nlh.nlmsg_flags = TEST_NLM_F_REQUEST | TEST_NLM_F_DUMP;
    char request[32] = { 0 };
    ASSERT_EQ(memcpy_s(request, sizeof(request), &nlh, sizeof(nlh)), EOK);

    (void)memset_s(&addr, sizeof(addr), 0, sizeof(addr));
    addr.nl_family = AF_NETLINK;
    ssize_t sent = sendto(routeSock, request, sizeof(request), 0,
                          reinterpret_cast<struct sockaddr *>(&addr), sizeof(addr));
    ASSERT_GT(sent, 0);

    char buffer[UEVENT_TEST_MSG_LEN] = { 0 };
    ssize_t ret = UeventKernelMulticastRecv(routeSock, buffer, UEVENT_TEST_MSG_LEN - 1);
    EXPECT_EQ(ret, E_ERR) << "kernel unicast reply (nl_groups == 0) should be rejected";

    (void)close(routeSock);
    GTEST_LOG_(INFO) << "NetlinkListenerTest_UeventKernelMulticastRecv_KernelUnicast_001 end";
}

/**
 * @tc.name: NetlinkListenerTest_EventProcess_Null_001
 * @tc.desc: Verify EventProcess returns directly when object is nullptr.
 * @tc.type: FUNC
 * @tc.require: SR000GGUOT
 */
HWTEST_F(NetlinkListenerTest, NetlinkListenerTest_EventProcess_Null_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkListenerTest_EventProcess_Null_001 start";
    NetlinkListener::EventProcess(nullptr);
    EXPECT_TRUE(true) << "EventProcess with nullptr should not crash";
    GTEST_LOG_(INFO) << "NetlinkListenerTest_EventProcess_Null_001 end";
}

/**
 * @tc.name: NetlinkListenerTest_ReadMsg_NoEvents_001
 * @tc.desc: Verify ReadMsg skips fds whose revents is 0.
 * @tc.type: FUNC
 * @tc.require: SR000GGUOT
 */
HWTEST_F(NetlinkListenerTest, NetlinkListenerTest_ReadMsg_NoEvents_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkListenerTest_ReadMsg_NoEvents_001 start";
    int32_t socket = 0;
    std::shared_ptr<NetlinkListenerMock> mock = std::make_shared<NetlinkListenerMock>(socket);

    struct pollfd ufds[2];
    ufds[0].fd = 0;
    ufds[0].events = POLLIN;
    ufds[0].revents = 0;
    EXPECT_EQ(mock->ReadMsg(1, ufds), E_OK);
    GTEST_LOG_(INFO) << "NetlinkListenerTest_ReadMsg_NoEvents_001 end";
}

/**
 * @tc.name: NetlinkListenerTest_ReadMsg_StopMsg_001
 * @tc.desc: Verify ReadMsg returns E_ERR when the stop message is received.
 * @tc.type: FUNC
 * @tc.require: SR000GGUOT
 */
HWTEST_F(NetlinkListenerTest, NetlinkListenerTest_ReadMsg_StopMsg_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkListenerTest_ReadMsg_StopMsg_001 start";
    int32_t socket = 0;
    std::shared_ptr<NetlinkListenerMock> mock = std::make_shared<NetlinkListenerMock>(socket);

    int32_t pipeFd[2] = { -1, -1 };
    ASSERT_EQ(pipe(pipeFd), 0);
    mock->socketPipe_[0] = pipeFd[0];
    mock->socketPipe_[1] = pipeFd[1];
    char stopMsg = '\0';
    ASSERT_EQ(write(pipeFd[1], &stopMsg, 1), 1);

    struct pollfd ufds[2];
    ufds[0].fd = pipeFd[0];
    ufds[0].events = POLLIN;
    ufds[0].revents = POLLIN;
    EXPECT_EQ(mock->ReadMsg(1, ufds), E_ERR) << "stop message should stop the listener";

    (void)close(pipeFd[0]);
    (void)close(pipeFd[1]);
    GTEST_LOG_(INFO) << "NetlinkListenerTest_ReadMsg_StopMsg_001 end";
}

/**
 * @tc.name: NetlinkListenerTest_ReadMsg_NonStopMsg_001
 * @tc.desc: Verify ReadMsg continues when the pipe message is not the stop message.
 * @tc.type: FUNC
 * @tc.require: SR000GGUOT
 */
HWTEST_F(NetlinkListenerTest, NetlinkListenerTest_ReadMsg_NonStopMsg_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkListenerTest_ReadMsg_NonStopMsg_001 start";
    int32_t socket = 0;
    std::shared_ptr<NetlinkListenerMock> mock = std::make_shared<NetlinkListenerMock>(socket);

    int32_t pipeFd[2] = { -1, -1 };
    ASSERT_EQ(pipe(pipeFd), 0);
    mock->socketPipe_[0] = pipeFd[0];
    mock->socketPipe_[1] = pipeFd[1];
    char nonStopMsg = 'x';
    ASSERT_EQ(write(pipeFd[1], &nonStopMsg, 1), 1);

    struct pollfd ufds[2];
    ufds[0].fd = pipeFd[0];
    ufds[0].events = POLLIN;
    ufds[0].revents = POLLIN;
    EXPECT_EQ(mock->ReadMsg(1, ufds), E_OK) << "non-stop message should not stop the listener";

    (void)close(pipeFd[0]);
    (void)close(pipeFd[1]);
    GTEST_LOG_(INFO) << "NetlinkListenerTest_ReadMsg_NonStopMsg_001 end";
}

/**
 * @tc.name: NetlinkListenerTest_ReadMsg_PipeReadFail_001
 * @tc.desc: Verify ReadMsg returns E_ERR when reading the socket pipe fails.
 * @tc.type: FUNC
 * @tc.require: SR000GGUOT
 */
HWTEST_F(NetlinkListenerTest, NetlinkListenerTest_ReadMsg_PipeReadFail_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkListenerTest_ReadMsg_PipeReadFail_001 start";
    int32_t socket = 0;
    std::shared_ptr<NetlinkListenerMock> mock = std::make_shared<NetlinkListenerMock>(socket);
    mock->socketPipe_[0] = -1;
    mock->socketPipe_[1] = -1;

    struct pollfd ufds[2];
    ufds[0].fd = -1;
    ufds[0].events = POLLIN;
    ufds[0].revents = POLLIN;
    EXPECT_EQ(mock->ReadMsg(1, ufds), E_ERR) << "read on invalid pipe fd should fail";

    GTEST_LOG_(INFO) << "NetlinkListenerTest_ReadMsg_PipeReadFail_001 end";
}

/**
 * @tc.name: NetlinkListenerTest_ReadMsg_SocketPollErr_001
 * @tc.desc: Verify ReadMsg returns E_ERR when the socket fd reports POLLERR/POLLHUP.
 * @tc.type: FUNC
 * @tc.require: SR000GGUOT
 */
HWTEST_F(NetlinkListenerTest, NetlinkListenerTest_ReadMsg_SocketPollErr_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkListenerTest_ReadMsg_SocketPollErr_001 start";
    int32_t socket = 0;
    std::shared_ptr<NetlinkListenerMock> mock = std::make_shared<NetlinkListenerMock>(socket);
    mock->socketFd_ = 1;
    mock->socketPipe_[0] = -2;
    mock->socketPipe_[1] = -2;

    struct pollfd ufds[2];
    ufds[0].fd = 1;
    ufds[0].events = POLLIN;
    ufds[0].revents = POLLERR;
    EXPECT_EQ(mock->ReadMsg(1, ufds), E_ERR) << "POLLERR on socket should stop the listener";

    GTEST_LOG_(INFO) << "NetlinkListenerTest_ReadMsg_SocketPollErr_001 end";
}

/**
 * @tc.name: NetlinkListenerTest_ReadMsg_SocketPollin_001
 * @tc.desc: Verify ReadMsg dispatches POLLIN on the socket fd to RecvUeventMsg.
 * @tc.type: FUNC
 * @tc.require: SR000GGUOT
 */
HWTEST_F(NetlinkListenerTest, NetlinkListenerTest_ReadMsg_SocketPollin_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkListenerTest_ReadMsg_SocketPollin_001 start";
    int32_t socket = 0;
    std::shared_ptr<NetlinkListenerMock> mock = std::make_shared<NetlinkListenerMock>(socket);
    mock->socketFd_ = -1;
    mock->socketPipe_[0] = -2;
    mock->socketPipe_[1] = -2;

    struct pollfd ufds[2];
    ufds[0].fd = -1;
    ufds[0].events = POLLIN;
    ufds[0].revents = POLLIN;
    EXPECT_EQ(mock->ReadMsg(1, ufds), E_OK) << "RecvUeventMsg on invalid fd breaks and returns";

    GTEST_LOG_(INFO) << "NetlinkListenerTest_ReadMsg_SocketPollin_001 end";
}

/**
 * @tc.name: NetlinkListenerTest_RunListener_InvalidSocket_001
 * @tc.desc: Verify RunListener only polls the pipe fd when socketFd_ is invalid
 *           and exits on the stop message.
 * @tc.type: FUNC
 * @tc.require: SR000GGUOT
 */
HWTEST_F(NetlinkListenerTest, NetlinkListenerTest_RunListener_InvalidSocket_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkListenerTest_RunListener_InvalidSocket_001 start";
    int32_t socket = 0;
    std::shared_ptr<NetlinkListenerMock> mock = std::make_shared<NetlinkListenerMock>(socket);

    int32_t pipeFd[2] = { -1, -1 };
    ASSERT_EQ(pipe(pipeFd), 0);
    mock->socketPipe_[0] = pipeFd[0];
    mock->socketPipe_[1] = pipeFd[1];
    mock->socketFd_ = -1;
    char stopMsg = '\0';
    ASSERT_EQ(write(pipeFd[1], &stopMsg, 1), 1);

    mock->RunListener();
    EXPECT_TRUE(true) << "RunListener should exit on the stop message";

    (void)close(pipeFd[0]);
    (void)close(pipeFd[1]);
    GTEST_LOG_(INFO) << "NetlinkListenerTest_RunListener_InvalidSocket_001 end";
}

/**
 * @tc.name: NetlinkListenerTest_RunListener_IdleTimeout_001
 * @tc.desc: Verify RunListener continues after a poll idle timeout and exits on stop.
 * @tc.type: FUNC
 * @tc.require: SR000GGUOT
 */
HWTEST_F(NetlinkListenerTest, NetlinkListenerTest_RunListener_IdleTimeout_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkListenerTest_RunListener_IdleTimeout_001 start";
    int32_t socket = 0;
    std::shared_ptr<NetlinkListenerMock> mock = std::make_shared<NetlinkListenerMock>(socket);

    int32_t pipeFd[2] = { -1, -1 };
    ASSERT_EQ(pipe(pipeFd), 0);
    mock->socketPipe_[0] = pipeFd[0];
    mock->socketPipe_[1] = pipeFd[1];
    mock->socketFd_ = -1;

    std::thread execThread([&mock]() { mock->RunListener(); });
    sleep(2);
    char stopMsg = '\0';
    ASSERT_EQ(write(pipeFd[1], &stopMsg, 1), 1);
    execThread.join();
    EXPECT_TRUE(true) << "RunListener should continue on timeout and exit on stop";

    (void)close(pipeFd[0]);
    (void)close(pipeFd[1]);
    GTEST_LOG_(INFO) << "NetlinkListenerTest_RunListener_IdleTimeout_001 end";
}

/**
 * @tc.name: NetlinkListenerTest_StopListener_WithoutStart_001
 * @tc.desc: Verify StopListener returns E_OK when the listener thread was never started.
 * @tc.type: FUNC
 * @tc.require: SR000GGUOT
 */
HWTEST_F(NetlinkListenerTest, NetlinkListenerTest_StopListener_WithoutStart_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "NetlinkListenerTest_StopListener_WithoutStart_001 start";
    int32_t socket = -1;
    std::shared_ptr<NetlinkListenerMock> mock = std::make_shared<NetlinkListenerMock>(socket);
    EXPECT_EQ(mock->StopListener(), E_OK);
    GTEST_LOG_(INFO) << "NetlinkListenerTest_StopListener_WithoutStart_001 end";
}
} // STORAGE_DAEMON
} // OHOS
