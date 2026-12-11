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

#include <sys/stat.h>
#include <sys/types.h>
#include <fstream>
#include <string>

#include "gtest/gtest.h"
#include "common/help_utils.h"
#include "storage_service_errno.h"
#include "storage_service_log.h"
#include "zip_utils.h"

namespace OHOS {
namespace Storage {
namespace StorageDaemon {
using namespace testing::ext;
using OHOS::StorageDaemon::StorageTest::StorageTestUtils;

namespace {
    const std::string PATH_ZIP_TEST = "/data/storage_daemon_zip_test_dir";
    const std::string ZIP_LOCAL_FILE_HEADER = "PK\x03\x04";
    const std::string ZIP_EOCD_RECORD = "PK\x05\x06";
    constexpr size_t ZIP_TAIL_CHECK_LENGTH = 64;
}

static std::string ReadFileHead(const std::string &path, size_t len)
{
    std::ifstream inFile(path, std::ios::binary);
    if (!inFile.is_open()) {
        return "";
    }
    std::string buf(len, '\0');
    inFile.read(&buf[0], len);
    buf.resize(inFile.gcount());
    return buf;
}

static std::string ReadFileTail(const std::string &path, size_t len)
{
    std::ifstream inFile(path, std::ios::binary);
    if (!inFile.is_open()) {
        return "";
    }
    inFile.seekg(0, std::ios::end);
    auto size = static_cast<size_t>(inFile.tellg());
    size_t tailLen = (size < len) ? size : len;
    inFile.seekg(static_cast<std::streamoff>(size - tailLen), std::ios::beg);
    std::string buf(tailLen, '\0');
    inFile.read(&buf[0], tailLen);
    buf.resize(inFile.gcount());
    return buf;
}

class ZipUtilsTest : public testing::Test {
public:
    static void SetUpTestCase(void) {};
    static void TearDownTestCase(void) {};
    void SetUp();
    void TearDown();
};

void ZipUtilsTest::SetUp(void)
{
    StorageTestUtils::RmDirRecurse(PATH_ZIP_TEST);
}

void ZipUtilsTest::TearDown(void)
{
    StorageTestUtils::RmDirRecurse(PATH_ZIP_TEST);
}

/**
 * @tc.name: ZipUtilsTest_GetDestFilePath_001
 * @tc.desc: Verify the GetDestFilePath function when destFilePath is empty.
 * @tc.type: FUNC
 * @tc.require: AR000GK4HB
 */
HWTEST_F(ZipUtilsTest, ZipUtilsTest_GetDestFilePath_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "ZipUtilsTest_GetDestFilePath_001 start";

    EXPECT_EQ(ZipUtil::GetDestFilePath("/data/storage_daemon_zip_test_dir/src.txt", "",
        KeepStatus::KEEP_NONE_PARENT_PATH), "src.txt");
    EXPECT_EQ(ZipUtil::GetDestFilePath("/data/storage_daemon_zip_test_dir/src.txt", "",
        KeepStatus::KEEP_ONE_PARENT_PATH), "storage_daemon_zip_test_dir/src.txt");
    EXPECT_EQ(ZipUtil::GetDestFilePath("/data/a/b/c.txt", "", KeepStatus::KEEP_ONE_PARENT_PATH), "b/c.txt");
    EXPECT_EQ(ZipUtil::GetDestFilePath("/data/a/b/c.txt", "", KeepStatus::KEEP_NONE_PARENT_PATH), "c.txt");
    EXPECT_EQ(ZipUtil::GetDestFilePath("src.txt", "", KeepStatus::KEEP_NONE_PARENT_PATH), "src.txt");
    EXPECT_EQ(ZipUtil::GetDestFilePath("/src.txt", "", KeepStatus::KEEP_NONE_PARENT_PATH), "src.txt");

    GTEST_LOG_(INFO) << "ZipUtilsTest_GetDestFilePath_001 end";
}

/**
 * @tc.name: ZipUtilsTest_GetDestFilePath_002
 * @tc.desc: Verify the GetDestFilePath function when destFilePath is not empty.
 * @tc.type: FUNC
 * @tc.require: AR000GK4HB
 */
HWTEST_F(ZipUtilsTest, ZipUtilsTest_GetDestFilePath_002, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "ZipUtilsTest_GetDestFilePath_002 start";

    std::string dstFile = PATH_ZIP_TEST + "/ut_renamed_dst.txt";
    struct stat st;
    ASSERT_NE(stat(dstFile.c_str(), &st), 0);
    EXPECT_EQ(ZipUtil::GetDestFilePath("/data/storage_daemon_zip_test_dir/src.txt",
        dstFile, KeepStatus::KEEP_NONE_PARENT_PATH), dstFile);
    EXPECT_EQ(ZipUtil::GetDestFilePath("/data/storage_daemon_zip_test_dir/src.txt",
        "../ut_evil.txt", KeepStatus::KEEP_NONE_PARENT_PATH), "");

    GTEST_LOG_(INFO) << "ZipUtilsTest_GetDestFilePath_002 end";
}

/**
 * @tc.name: ZipUtilsTest_CreateZipFile_001
 * @tc.desc: Verify the CreateZipFile function with a valid path and an invalid directory.
 * @tc.type: FUNC
 * @tc.require: AR000GK4HB
 */
HWTEST_F(ZipUtilsTest, ZipUtilsTest_CreateZipFile_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "ZipUtilsTest_CreateZipFile_001 start";

    mode_t mode = 0770;
    bool bRet = StorageTestUtils::MkDir(PATH_ZIP_TEST, mode);
    ASSERT_EQ(bRet, true);

    zipFile compressZip = ZipUtil::CreateZipFile(PATH_ZIP_TEST + "/ut_create.zip");
    EXPECT_NE(compressZip, nullptr);
    ZipUtil::CloseZipFile(compressZip);

    std::string invalidZipPath = "/data/storage_daemon_zip_not_exist_dir/ut_create.zip";
    struct stat st;
    ASSERT_NE(stat(invalidZipPath.c_str(), &st), 0);
    compressZip = ZipUtil::CreateZipFile(invalidZipPath);
    EXPECT_EQ(compressZip, nullptr);

    GTEST_LOG_(INFO) << "ZipUtilsTest_CreateZipFile_001 end";
}

/**
 * @tc.name: ZipUtilsTest_CloseZipFile_001
 * @tc.desc: Verify the CloseZipFile function with nullptr does not finalize the zip, and a valid close finalizes it.
 * @tc.type: FUNC
 * @tc.require: AR000GK4HB
 */
HWTEST_F(ZipUtilsTest, ZipUtilsTest_CloseZipFile_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "ZipUtilsTest_CloseZipFile_001 start";

    mode_t mode = 0770;
    bool bRet = StorageTestUtils::MkDir(PATH_ZIP_TEST, mode);
    ASSERT_EQ(bRet, true);

    std::string srcFile = PATH_ZIP_TEST + "/ut_src.txt";
    std::string zipPath = PATH_ZIP_TEST + "/ut_close.zip";
    std::ofstream outFile(srcFile, std::ios::out | std::ios::trunc);
    ASSERT_EQ(outFile.is_open(), true);
    outFile << "hello zip close test";
    outFile.close();

    zipFile compressZip = ZipUtil::CreateZipFile(zipPath);
    ASSERT_NE(compressZip, nullptr);
    int32_t ret = ZipUtil::AddFileInZip(compressZip, srcFile, KeepStatus::KEEP_NONE_PARENT_PATH);
    EXPECT_EQ(ret, 0);
    EXPECT_EQ(ReadFileTail(zipPath, ZIP_TAIL_CHECK_LENGTH).find(ZIP_EOCD_RECORD), std::string::npos);

    zipFile nullZip = nullptr;
    ZipUtil::CloseZipFile(nullZip);
    EXPECT_EQ(ReadFileTail(zipPath, ZIP_TAIL_CHECK_LENGTH).find(ZIP_EOCD_RECORD), std::string::npos);

    ZipUtil::CloseZipFile(compressZip);
    EXPECT_NE(ReadFileTail(zipPath, ZIP_TAIL_CHECK_LENGTH).find(ZIP_EOCD_RECORD), std::string::npos);

    GTEST_LOG_(INFO) << "ZipUtilsTest_CloseZipFile_001 end";
}

/**
 * @tc.name: ZipUtilsTest_AddFileInZip_001
 * @tc.desc: Verify the AddFileInZip function with a normal source file and check the zip structure.
 * @tc.type: FUNC
 * @tc.require: AR000GK4HB
 */
HWTEST_F(ZipUtilsTest, ZipUtilsTest_AddFileInZip_001, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "ZipUtilsTest_AddFileInZip_001 start";

    mode_t mode = 0770;
    bool bRet = StorageTestUtils::MkDir(PATH_ZIP_TEST, mode);
    ASSERT_EQ(bRet, true);

    std::string srcFile = PATH_ZIP_TEST + "/ut_src.txt";
    std::string zipPath = PATH_ZIP_TEST + "/ut_dest.zip";
    std::ofstream outFile(srcFile, std::ios::out | std::ios::trunc);
    ASSERT_EQ(outFile.is_open(), true);
    outFile << "hello zip unit test";
    outFile.close();

    zipFile compressZip = ZipUtil::CreateZipFile(zipPath);
    ASSERT_NE(compressZip, nullptr);
    int32_t ret = ZipUtil::AddFileInZip(compressZip, srcFile, KeepStatus::KEEP_NONE_PARENT_PATH);
    EXPECT_EQ(ret, 0);
    ZipUtil::CloseZipFile(compressZip);

    struct stat st;
    ASSERT_EQ(stat(zipPath.c_str(), &st), 0);
    EXPECT_GT(st.st_size, 0);
    EXPECT_EQ(ReadFileHead(zipPath, ZIP_LOCAL_FILE_HEADER.size()), ZIP_LOCAL_FILE_HEADER);
    EXPECT_NE(ReadFileTail(zipPath, ZIP_TAIL_CHECK_LENGTH).find(ZIP_EOCD_RECORD), std::string::npos);

    GTEST_LOG_(INFO) << "ZipUtilsTest_AddFileInZip_001 end";
}

/**
 * @tc.name: ZipUtilsTest_AddFileInZip_002
 * @tc.desc: Verify the AddFileInZip function with a custom destFileName.
 * @tc.type: FUNC
 * @tc.require: AR000GK4HB
 */
HWTEST_F(ZipUtilsTest, ZipUtilsTest_AddFileInZip_002, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "ZipUtilsTest_AddFileInZip_002 start";

    mode_t mode = 0770;
    bool bRet = StorageTestUtils::MkDir(PATH_ZIP_TEST, mode);
    ASSERT_EQ(bRet, true);

    std::string srcFile = PATH_ZIP_TEST + "/ut_src.txt";
    std::string zipPath = PATH_ZIP_TEST + "/ut_dest.zip";
    std::ofstream outFile(srcFile, std::ios::out | std::ios::trunc);
    ASSERT_EQ(outFile.is_open(), true);
    outFile << "hello zip unit test renamed";
    outFile.close();

    zipFile compressZip = ZipUtil::CreateZipFile(zipPath);
    ASSERT_NE(compressZip, nullptr);
    int32_t ret = ZipUtil::AddFileInZip(compressZip, srcFile, KeepStatus::KEEP_NONE_PARENT_PATH,
        PATH_ZIP_TEST + "/ut_renamed_dst.txt");
    EXPECT_EQ(ret, 0);
    ZipUtil::CloseZipFile(compressZip);

    struct stat st;
    ASSERT_EQ(stat(zipPath.c_str(), &st), 0);
    EXPECT_GT(st.st_size, 0);

    GTEST_LOG_(INFO) << "ZipUtilsTest_AddFileInZip_002 end";
}

/**
 * @tc.name: ZipUtilsTest_AddFileInZip_003
 * @tc.desc: Verify the AddFileInZip function when the source file does not exist.
 * @tc.type: FUNC
 * @tc.require: AR000GK4HB
 */
HWTEST_F(ZipUtilsTest, ZipUtilsTest_AddFileInZip_003, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "ZipUtilsTest_AddFileInZip_003 start";

    mode_t mode = 0770;
    bool bRet = StorageTestUtils::MkDir(PATH_ZIP_TEST, mode);
    ASSERT_EQ(bRet, true);

    std::string srcFile = PATH_ZIP_TEST + "/ut_src_not_exist.txt";
    std::string zipPath = PATH_ZIP_TEST + "/ut_dest.zip";
    struct stat srcSt;
    ASSERT_NE(stat(srcFile.c_str(), &srcSt), 0);
    zipFile compressZip = ZipUtil::CreateZipFile(zipPath);
    ASSERT_NE(compressZip, nullptr);
    int32_t ret = ZipUtil::AddFileInZip(compressZip, srcFile, KeepStatus::KEEP_NONE_PARENT_PATH);
    EXPECT_EQ(ret, E_OPEN_FAILED);
    ZipUtil::CloseZipFile(compressZip);

    GTEST_LOG_(INFO) << "ZipUtilsTest_AddFileInZip_003 end";
}

/**
 * @tc.name: ZipUtilsTest_AddFileInZip_004
 * @tc.desc: Verify the AddFileInZip function when the destFileName contains path traversal characters.
 * @tc.type: FUNC
 * @tc.require: AR000GK4HB
 */
HWTEST_F(ZipUtilsTest, ZipUtilsTest_AddFileInZip_004, TestSize.Level1)
{
    GTEST_LOG_(INFO) << "ZipUtilsTest_AddFileInZip_004 start";

    mode_t mode = 0770;
    bool bRet = StorageTestUtils::MkDir(PATH_ZIP_TEST, mode);
    ASSERT_EQ(bRet, true);

    std::string srcFile = PATH_ZIP_TEST + "/ut_src.txt";
    std::string zipPath = PATH_ZIP_TEST + "/ut_dest.zip";
    std::ofstream outFile(srcFile, std::ios::out | std::ios::trunc);
    ASSERT_EQ(outFile.is_open(), true);
    outFile << "hello zip unit test";
    outFile.close();

    zipFile compressZip = ZipUtil::CreateZipFile(zipPath);
    ASSERT_NE(compressZip, nullptr);
    int32_t ret = ZipUtil::AddFileInZip(compressZip, srcFile, KeepStatus::KEEP_NONE_PARENT_PATH,
        "../ut_evil.txt");
    EXPECT_EQ(ret, E_FILE_PATH_INVALID);
    ZipUtil::CloseZipFile(compressZip);

    GTEST_LOG_(INFO) << "ZipUtilsTest_AddFileInZip_004 end";
}
} // namespace StorageDaemon
} // namespace Storage
} // namespace OHOS
