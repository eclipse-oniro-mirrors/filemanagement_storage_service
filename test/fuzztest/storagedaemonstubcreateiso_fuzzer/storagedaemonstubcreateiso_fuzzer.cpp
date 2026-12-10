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
#include "storagedaemonstubcreateiso_fuzzer.h"

#include <fuzzer/FuzzedDataProvider.h>
#include "ipc/storage_daemon_provider.h"
#include "system_ability_definition.h"

namespace OHOS {
using namespace std;

bool StorageDaemonCreateIsoImageFuzzTest(sptr<StorageDaemon::StorageDaemonProvider>& daemon,
    const uint8_t *data, size_t size)
{
    MessageParcel datas;
    MessageParcel reply;
    MessageOption option;

    FuzzedDataProvider provider(data, size);
    string devPathStr = provider.ConsumeRandomLengthString();
    string filePathStr = provider.ConsumeRandomLengthString();
    string fsTypeStr = provider.ConsumeRandomLengthString();
    string mountPathStr = provider.ConsumeRandomLengthString();
    u16string devPath(devPathStr.begin(), devPathStr.end());
    u16string filePath(filePathStr.begin(), filePathStr.end());
    u16string fsType(fsTypeStr.begin(), fsTypeStr.end());
    u16string mountPath(mountPathStr.begin(), mountPathStr.end());

    datas.WriteInterfaceToken(StorageDaemon::StorageDaemonStub::GetDescriptor());
    datas.WriteString16(devPath);
    datas.WriteString16(filePath);
    datas.WriteString16(fsType);
    datas.WriteString16(mountPath);
    datas.RewindRead(0);

    uint32_t code = static_cast<uint32_t>(StorageDaemon::IStorageDaemonIpcCode::COMMAND_CREATE_ISO_IMAGE);
    daemon->OnRemoteRequest(code, datas, reply, option);
    return true;
}

bool StorageDaemonBurnFuzzTest(sptr<StorageDaemon::StorageDaemonProvider>& daemon,
    const uint8_t *data, size_t size)
{
    MessageParcel datas;
    MessageParcel reply;
    MessageOption option;

    FuzzedDataProvider provider(data, size);
    string devPathStr = provider.ConsumeRandomLengthString();
    string burnOptionsStr = provider.ConsumeRandomLengthString();
    string fsTypeStr = provider.ConsumeRandomLengthString();
    u16string devPath(devPathStr.begin(), devPathStr.end());
    u16string burnOptions(burnOptionsStr.begin(), burnOptionsStr.end());
    u16string fsType(fsTypeStr.begin(), fsTypeStr.end());

    datas.WriteInterfaceToken(StorageDaemon::StorageDaemonStub::GetDescriptor());
    datas.WriteString16(devPath);
    datas.WriteString16(burnOptions);
    datas.WriteString16(fsType);
    datas.RewindRead(0);

    uint32_t code = static_cast<uint32_t>(StorageDaemon::IStorageDaemonIpcCode::COMMAND_BURN);
    daemon->OnRemoteRequest(code, datas, reply, option);
    return true;
}

bool StorageDaemonGetVolumeOpProcessFuzzTest(sptr<StorageDaemon::StorageDaemonProvider>& daemon,
    const uint8_t *data, size_t size)
{
    MessageParcel datas;
    MessageParcel reply;
    MessageOption option;

    FuzzedDataProvider provider(data, size);
    string str = provider.ConsumeRandomLengthString();
    u16string volumeId(str.begin(), str.end());

    datas.WriteInterfaceToken(StorageDaemon::StorageDaemonStub::GetDescriptor());
    datas.WriteString16(volumeId);
    datas.RewindRead(0);

    uint32_t code = static_cast<uint32_t>(StorageDaemon::IStorageDaemonIpcCode::COMMAND_GET_VOLUME_OP_PROCESS);
    daemon->OnRemoteRequest(code, datas, reply, option);
    return true;
}

bool StorageDaemonVerifyBurnDataFuzzTest(sptr<StorageDaemon::StorageDaemonProvider>& daemon,
    const uint8_t *data, size_t size)
{
    if (data == nullptr || size < sizeof(int32_t)) {
        return true;
    }

    MessageParcel datas;
    MessageParcel reply;
    MessageOption option;

    FuzzedDataProvider provider(data, size);
    string str = provider.ConsumeRandomLengthString();
    u16string devPath(str.begin(), str.end());
    int32_t verType = provider.ConsumeIntegral<int32_t>();

    datas.WriteInterfaceToken(StorageDaemon::StorageDaemonStub::GetDescriptor());
    datas.WriteString16(devPath);
    datas.WriteInt32(verType);
    datas.RewindRead(0);

    uint32_t code = static_cast<uint32_t>(StorageDaemon::IStorageDaemonIpcCode::COMMAND_VERIFY_BURN_DATA);
    daemon->OnRemoteRequest(code, datas, reply, option);
    return true;
}

void StorageDaemonStubUncovered3FuzzTest(sptr<StorageDaemon::StorageDaemonProvider>& daemon,
    const uint8_t *data, size_t size)
{
    StorageDaemonCreateIsoImageFuzzTest(daemon, data, size);
    StorageDaemonBurnFuzzTest(daemon, data, size);
    StorageDaemonGetVolumeOpProcessFuzzTest(daemon, data, size);
    StorageDaemonVerifyBurnDataFuzzTest(daemon, data, size);
}
} // namespace OHOS

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    auto daemon = OHOS::sptr(new OHOS::StorageDaemon::StorageDaemonProvider());
    if (daemon != nullptr) {
        OHOS::StorageDaemonStubUncovered3FuzzTest(daemon, data, size);
    } else {
        printf("daemon is nullptr");
    }
    return 0;
}
