// SPDX-License-Identifier: MIT
// Deliberately narrow ZIP reader: extract only a bounded root score.dat from a
// single-disk archive. No filesystem extraction, ZIP64, encryption or other codecs.
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

#include "zlib.h"

namespace reprise_helper {
constexpr std::size_t MaxContainer = 32 * 1024 * 1024;
constexpr std::size_t MaxPackedScore = 4 * 1024 * 1024;
constexpr std::size_t MaxXml = 16 * 1024 * 1024;

inline void check(bool valid, const char* message)
{
    if (!valid) {
        throw std::runtime_error(message);
    }
}

using Bytes = std::span<const char>;

inline uint16_t le16(Bytes b, std::size_t at)
{
    check(at <= b.size() && b.size() - at >= 2, "truncated archive field");
    return uint16_t(uint8_t(b[at]) | (uint16_t(uint8_t(b[at + 1])) << 8));
}

inline uint32_t le32(Bytes b, std::size_t at)
{
    return uint32_t(le16(b, at)) | (uint32_t(le16(b, at + 2)) << 16);
}

inline bool fits(std::size_t offset, std::size_t length, std::size_t end)
{
    return offset <= end && length <= end - offset;
}

inline std::vector<char> inflateBounded(Bytes bytes, int format, std::size_t limit)
{
    check(!bytes.empty() && bytes.size() <= MaxContainer && bytes.size() <= (std::numeric_limits<uInt>::max)(),
          "invalid compressed length");
    z_stream z{};
    z.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(bytes.data()));
    z.avail_in = static_cast<uInt>(bytes.size());
    check(inflateInit2(&z, format) == Z_OK, "unable to initialize decompression");
    struct Cleanup {
        z_stream& stream;
        ~Cleanup() { inflateEnd(&stream); }
    } cleanup{z};

    std::vector<char> out;
    std::array<char, 8192> chunk{};
    while (true) {
        const auto before = z.avail_in;
        z.next_out = reinterpret_cast<Bytef*>(chunk.data());
        z.avail_out = static_cast<uInt>(chunk.size());
        const int result = inflate(&z, Z_NO_FLUSH);
        const std::size_t n = chunk.size() - z.avail_out;
        check(n <= limit - out.size(), "decompressed size limit exceeded");
        out.insert(out.end(), chunk.begin(), chunk.begin() + n);
        if (result == Z_STREAM_END) {
            check(z.avail_in == 0, "unexpected trailing compressed data");
            return out;
        }
        check(result == Z_OK && (n != 0 || z.avail_in != before), "invalid or truncated compressed data");
    }
}

inline std::vector<char> scoreDat(Bytes zip)
{
    check(zip.size() >= 22 && zip.size() <= MaxContainer, "invalid container length");
    constexpr uint32_t EOCD = 0x06054b50, Central = 0x02014b50, Local = 0x04034b50;
    std::size_t end = zip.size() - 22;
    const auto min = end > 65535 ? end - 65535 : 0;
    for (;;) {
        if (le32(zip, end) == EOCD && le16(zip, end + 20) == zip.size() - end - 22) {
            break;
        }
        check(end > min, "ZIP directory end not found");
        --end;
    }
    const auto count = le16(zip, end + 10);
    check(le16(zip, end + 4) == 0 && le16(zip, end + 6) == 0
          && count == le16(zip, end + 8) && count > 0 && count <= 256, "unsupported disk or member count");
    const auto centralSize = le32(zip, end + 12);
    const auto centralStart = std::size_t(le32(zip, end + 16));
    check(fits(centralStart, centralSize, end) && centralStart + centralSize == end, "invalid central directory extent");
    std::size_t cursor = centralStart;
    std::vector<char> payload;
    for (unsigned i = 0; i < count; ++i) {
        check(fits(cursor, 46, end) && le32(zip, cursor) == Central, "invalid central member");
        auto nameLen = le16(zip, cursor + 28);
        auto extraLen = le16(zip, cursor + 30);
        auto commentLen = le16(zip, cursor + 32);
        const auto extent = std::size_t(46) + nameLen + extraLen + commentLen;
        check(fits(cursor, extent, end), "truncated central member");
        const auto name = std::string_view(zip.data() + cursor + 46, nameLen);
        if (name == "score.dat") {
            check(payload.empty(), "duplicate score.dat member");
            const auto flags = le16(zip, cursor + 8);
            const auto method = le16(zip, cursor + 10);
            const auto crc = le32(zip, cursor + 16);
            const auto packed = le32(zip, cursor + 20);
            const auto size = le32(zip, cursor + 24);
            const auto local = std::size_t(le32(zip, cursor + 42));
            check((flags & ~0x080eU) == 0 && (method == 0 || method == 8) && le16(zip, cursor + 34) == 0
                  && size > 0 && size <= MaxPackedScore && packed > 0 && packed <= MaxPackedScore,
                  "unsupported score.dat encoding or size");
            check(fits(local, 30, centralStart) && le32(zip, local) == Local
                  && le16(zip, local + 6) == flags && le16(zip, local + 8) == method,
                  "invalid local score.dat header");
            const auto localNameLen = le16(zip, local + 26);
            const auto metaSize = std::size_t(30) + localNameLen + le16(zip, local + 28);
            check(fits(local, metaSize, centralStart) && localNameLen == nameLen
                  && std::string_view(zip.data() + local + 30, localNameLen) == name,
                  "local score.dat name does not match");
            const auto start = local + metaSize;
            check(fits(start, packed, centralStart), "truncated local score.dat member");
            if ((flags & 8U) == 0) {
                check(le32(zip, local + 14) == crc && le32(zip, local + 18) == packed && le32(zip, local + 22) == size,
                      "local score.dat sizes or CRC do not match");
            } else {
                const auto descriptor = start + packed;
                check(fits(descriptor, 12, centralStart), "truncated score.dat descriptor");
                const auto match = [&](std::size_t candidate) {
                    return fits(candidate, 12, centralStart) && le32(zip, candidate) == crc
                           && le32(zip, candidate + 4) == packed && le32(zip, candidate + 8) == size;
                };
                check(match(descriptor) || (le32(zip, descriptor) == 0x08074b50 && match(descriptor + 4)),
                      "score.dat descriptor does not match");
            }
            const auto data = zip.subspan(start, packed);
            if (method == 0) {
                check(packed == size, "stored score.dat size mismatch");
                payload.assign(data.begin(), data.end());
            } else {
                payload = inflateBounded(data, -MAX_WBITS, size);
            }
            check(payload.size() == size
                  && crc32(0, reinterpret_cast<const Bytef*>(payload.data()), static_cast<uInt>(payload.size())) == crc,
                  "score.dat CRC or size mismatch");
        }
        cursor += extent;
    }
    check(cursor == end && !payload.empty(), "score.dat not found or central directory size mismatch");
    return payload;
}
}
