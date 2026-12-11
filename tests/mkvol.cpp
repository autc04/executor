/* The HFS volume mkvol's format_disk writes, read byte by byte against the
 * on-disk layout in Inside Macintosh: Files (2-60 to 2-79): every field is
 * big-endian, whatever the host. */

#include "gtest/gtest.h"

#include <mkvol/mkvol.h>

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace
{
std::vector<uint8_t> image;

size_t collect(int, const void *bytes, size_t length)
{
    auto p = static_cast<const uint8_t *>(bytes);
    image.insert(image.end(), p, p + length);
    return length;
}

uint16_t u16(size_t at) { return uint16_t(image.at(at) << 8 | image.at(at + 1)); }
uint32_t u32(size_t at) { return uint32_t(u16(at)) << 16 | u16(at + 2); }

constexpr size_t MDB = 1024;  // the master directory block, sector 2
constexpr int SECTORS = 1600;  // an 800K floppy

class Mkvol : public testing::Test
{
protected:
    void SetUp() override
    {
        image.clear();
        Executor::GUEST<uint32_t> created = 0xB0000000;
        ASSERT_EQ(0, format_disk(created, "Wasmac Test", SECTORS, collect, 0));
        ASSERT_EQ(size_t(SECTORS) * 512, image.size());
    }

    // The byte where the catalog file's B*-tree node `node` starts.
    size_t catalogNode(uint32_t node)
    {
        uint32_t blockSize = u32(MDB + 20);  // drAlBlkSiz
        uint16_t firstBlock = u16(MDB + 28);  // drAlBlSt, in sectors
        uint16_t start = u16(MDB + 150);  // drCTExtRec[0].xdrStABN
        return size_t(firstBlock) * 512 + size_t(start) * blockSize + size_t(node) * 512;
    }
};
}

TEST_F(Mkvol, masterDirectoryBlockIsBigEndian)
{
    EXPECT_EQ(0x4244, u16(MDB)) << "drSigWord, 'BD'";
    EXPECT_EQ(0xB0000000u, u32(MDB + 2)) << "drCrDate";
    EXPECT_EQ(0u, u32(MDB + 20) % 512) << "drAlBlkSiz";
    uint32_t blocks = u16(MDB + 18);  // drNmAlBlks
    EXPECT_GT(blocks, 0u);
    EXPECT_LE(u16(MDB + 28) * 512u + blocks * u32(MDB + 20), image.size());
    EXPECT_LE(u16(MDB + 34), blocks) << "drFreeBks";
    EXPECT_GE(u32(MDB + 30), 16u) << "drNxtCNID: IDs below 16 are reserved";
    EXPECT_EQ(std::string("Wasmac Test"),
              std::string(reinterpret_cast<const char *>(&image[MDB + 37]), image[MDB + 36]))
        << "drVN";
}

TEST_F(Mkvol, catalogHeaderNodeIsBigEndian)
{
    size_t node = catalogNode(0);
    EXPECT_EQ(1, image[node + 8]) << "ndType: the header node";
    EXPECT_EQ(3, u16(node + 10)) << "ndNRecs: header, user data and map records";
    EXPECT_EQ(512, u16(node + 14 + 18)) << "bthNodeSize";
    EXPECT_EQ(37, u16(node + 14 + 20)) << "bthKeyLen: the catalog's maximum key";
    EXPECT_EQ(14, u16(node + 510)) << "the first record's offset, at the node's end";
}

TEST_F(Mkvol, catalogRootHoldsTheRootFolder)
{
    uint32_t root = u32(catalogNode(0) + 14 + 2);  // bthRoot
    ASSERT_GT(root, 0u);
    size_t node = catalogNode(root);
    EXPECT_EQ(0xFF, image[node + 8]) << "ndType: a leaf node";
    ASSERT_GE(u16(node + 10), 2) << "ndNRecs: the root folder and its thread";
    size_t record = node + u16(node + 510);
    EXPECT_EQ(1u, u32(record + 2)) << "ckrParID: the root folder's parent";
    EXPECT_EQ(std::string("Wasmac Test"),
              std::string(reinterpret_cast<const char *>(&image[record + 7]), image[record + 6]))
        << "ckrCName";
}
