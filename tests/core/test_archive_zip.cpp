// The shared ZIP container (REQ-CHAT-20261206-013, ADR-000337): stored entries with CRC-32,
// read back exactly, interoperable with another writer, deterministic, and refusing what it
// cannot read correctly.
#include "archive/ZipArchive.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <random>

using namespace resonant;
using namespace resonant::archive;

namespace {

// Written by Python's zipfile (ZIP_STORED): hello.txt = "Hello, LumaForge\n", dir/data.bin = 00..07.
const unsigned char kPythonZip[] = {
    0x50, 0x4b, 0x03, 0x04, 0x14, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x6c, 0x86, 0x5d, 0xac, 0x36, 0x69, 0xcc, 0x11, 0x00, 0x00,
    0x00, 0x11, 0x00, 0x00, 0x00, 0x09, 0x00, 0x00, 0x00, 0x68, 0x65, 0x6c, 0x6c, 0x6f, 0x2e, 0x74, 0x78, 0x74, 0x48, 0x65, 0x6c,
    0x6c, 0x6f, 0x2c, 0x20, 0x4c, 0x75, 0x6d, 0x61, 0x46, 0x6f, 0x72, 0x67, 0x65, 0x0a, 0x50, 0x4b, 0x03, 0x04, 0x14, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x40, 0x6c, 0x86, 0x5d, 0x9f, 0x68, 0xaa, 0x88, 0x08, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x0c, 0x00,
    0x00, 0x00, 0x64, 0x69, 0x72, 0x2f, 0x64, 0x61, 0x74, 0x61, 0x2e, 0x62, 0x69, 0x6e, 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06,
    0x07, 0x50, 0x4b, 0x01, 0x02, 0x14, 0x03, 0x14, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x6c, 0x86, 0x5d, 0xac, 0x36, 0x69, 0xcc,
    0x11, 0x00, 0x00, 0x00, 0x11, 0x00, 0x00, 0x00, 0x09, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x68, 0x65, 0x6c, 0x6c, 0x6f, 0x2e, 0x74, 0x78, 0x74, 0x50, 0x4b, 0x01, 0x02, 0x14, 0x03, 0x14,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x6c, 0x86, 0x5d, 0x9f, 0x68, 0xaa, 0x88, 0x08, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00,
    0x0c, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x01, 0x38, 0x00, 0x00, 0x00, 0x64, 0x69, 0x72,
    0x2f, 0x64, 0x61, 0x74, 0x61, 0x2e, 0x62, 0x69, 0x6e, 0x50, 0x4b, 0x05, 0x06, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x02, 0x00,
    0x71, 0x00, 0x00, 0x00, 0x6a, 0x00, 0x00, 0x00, 0x00, 0x00};

std::string binary(std::size_t n, unsigned seed)
{
    std::mt19937 generator(seed);
    std::string s(n, '\0');
    for (char& c : s)
        c = char(generator() & 0xff);
    return s;
}

}  // namespace

TEST(ZipArchive, Crc32MatchesTheStandardCheckValue)
{
    EXPECT_EQ(crc32("123456789"), 0xCBF43926u);  // the CRC-32 check value of ISO 3309 / ITU-T V.42
    EXPECT_EQ(crc32(""), 0u);
}

TEST(ZipArchive, EntriesRoundTripExactlyIncludingBinaryData)
{
    const std::vector<ZipEntry> entries = {{"lumaforge.json", "{\"format\": \"lumaforge-project\"}"},
                                           {"target/processed.f64", binary(100000, 7)},
                                           {"notes.md", ""},
                                           {"exports/optic.stl", binary(4096, 9)}};
    auto bytes = writeZip(entries);
    ASSERT_TRUE(bytes) << bytes.message();
    auto read = readZip(bytes.value());
    ASSERT_TRUE(read) << read.message();
    ASSERT_EQ(read.value().size(), entries.size());
    for (std::size_t i = 0; i < entries.size(); ++i) {
        EXPECT_EQ(read.value()[i].name, entries[i].name);
        EXPECT_EQ(read.value()[i].data, entries[i].data) << entries[i].name;
    }
}

TEST(ZipArchive, ReadsAnArchiveWrittenByAnotherImplementation)
{
    auto read = readZip(std::string_view(reinterpret_cast<const char*>(kPythonZip), sizeof(kPythonZip)));
    ASSERT_TRUE(read) << read.message();
    ASSERT_EQ(read.value().size(), 2u);
    EXPECT_EQ(read.value()[0].name, "hello.txt");
    EXPECT_EQ(read.value()[0].data, "Hello, LumaForge\n");
    EXPECT_EQ(read.value()[1].name, "dir/data.bin");
    EXPECT_EQ(read.value()[1].data, std::string("\0\1\2\3\4\5\6\7", 8));
}

TEST(ZipArchive, OutputIsDeterministicAndStructurallyStandard)
{
    const std::vector<ZipEntry> entries = {{"a.txt", "alpha"}, {"b/c.txt", "gamma"}};
    auto first = writeZip(entries);
    auto second = writeZip(entries);
    ASSERT_TRUE(first && second);
    EXPECT_EQ(first.value(), second.value());
    const std::string& z = first.value();
    // Local header, stored, UTF-8 flag; the end record names two entries.
    EXPECT_EQ(z.substr(0, 4), std::string("PK\3\4", 4));
    EXPECT_EQ(std::uint8_t(z[8]), 0u);   // method 0 (stored)
    EXPECT_EQ(std::uint8_t(z[7]), 0x08u);  // general purpose flag bit 11 (UTF-8 names)
    const std::size_t end = z.size() - 22;
    EXPECT_EQ(z.substr(end, 4), std::string("PK\5\6", 4));
    EXPECT_EQ(std::uint8_t(z[end + 10]), 2u);
}

TEST(ZipArchive, UnsafeOrRepeatedNamesAreRefused)
{
    for (const char* name : {"", "/etc/passwd", "../outside", "a/../../b", "a\\b", "C:/x", "a//b", "./a", "a/."}) {
        std::string why;
        EXPECT_FALSE(validEntryName(name, &why)) << name;
        EXPECT_FALSE(why.empty()) << name;
        EXPECT_FALSE(writeZip({{name, "x"}})) << name;
    }
    EXPECT_TRUE(validEntryName("target/original.png"));
    EXPECT_TRUE(validEntryName("folder/"));
    auto repeated = writeZip({{"a.txt", "1"}, {"a.txt", "2"}});
    ASSERT_FALSE(repeated);
    EXPECT_NE(repeated.message().find("twice"), std::string::npos);
}

TEST(ZipArchive, CompressedCorruptOrTruncatedArchivesAreRefusedNotMisread)
{
    auto bytes = writeZip({{"data.bin", binary(256, 3)}});
    ASSERT_TRUE(bytes);
    // Another tool's deflated entry: method 8 in both headers.
    std::string deflated = bytes.value();
    deflated[8] = 8;
    const std::size_t central = deflated.find(std::string("PK\1\2", 4));
    ASSERT_NE(central, std::string::npos);
    deflated[central + 10] = 8;
    auto compressed = readZip(deflated);
    ASSERT_FALSE(compressed);
    EXPECT_NE(compressed.message().find("compressed"), std::string::npos) << compressed.message();
    // A flipped data byte fails the CRC.
    std::string corrupt = bytes.value();
    corrupt[40] = char(corrupt[40] ^ 0x55);
    auto damaged = readZip(corrupt);
    ASSERT_FALSE(damaged);
    EXPECT_NE(damaged.message().find("CRC"), std::string::npos) << damaged.message();
    // Truncated: the end record is gone.
    EXPECT_FALSE(readZip(std::string_view(bytes.value()).substr(0, bytes.value().size() - 5)));
    EXPECT_FALSE(readZip("not a zip at all, but long enough to look for an end record"));
}

TEST(ZipArchive, FilesAreWrittenAtomicallyAndReadBack)
{
    const auto folder = std::filesystem::temp_directory_path() / ("resonant-zip-test-" + std::to_string(std::random_device()()));
    std::filesystem::create_directories(folder);
    const auto file = folder / "package.zip";
    ASSERT_TRUE(writeZipFile(file, {{"x.txt", "first"}}));
    ASSERT_TRUE(writeZipFile(file, {{"x.txt", "second"}, {"y.txt", "more"}}));
    auto read = readZipFile(file);
    ASSERT_TRUE(read) << read.message();
    ASSERT_EQ(read.value().size(), 2u);
    EXPECT_EQ(read.value()[0].data, "second");
    // No temporary file is left beside it.
    int files = 0;
    for ([[maybe_unused]] const auto& entry : std::filesystem::directory_iterator(folder))
        ++files;
    EXPECT_EQ(files, 1);
    EXPECT_FALSE(readZipFile(folder / "missing.zip"));
    std::filesystem::remove_all(folder);
}
