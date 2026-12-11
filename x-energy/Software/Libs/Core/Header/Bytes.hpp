/**
 ******************************************************************************
 * @file    Bytes.hpp
 * @brief   Little-endian bytes into and out of a fixed buffer, and a CRC-32,
 *          for X Energy's files (the minute ring and the state). Writing past
 *          the end, or reading past it, sets a flag instead of overrunning.
 *
 * Pure, header-only, no heap.
 ******************************************************************************
 */

#ifndef XENERGY_BYTES_HPP
#define XENERGY_BYTES_HPP

#include <cstddef>
#include <cstdint>

namespace XEnergy
{

class ByteWriter
{
public:
    ByteWriter(uint8_t* buf, size_t cap) : mBuf(buf), mCap(buf != nullptr ? cap : 0) {}

    void u8(uint8_t v)
    {
        if (mLen < mCap) {
            mBuf[mLen++] = v;
        } else {
            mOk = false;
        }
    }
    void u16(uint16_t v)
    {
        u8(static_cast<uint8_t>(v));
        u8(static_cast<uint8_t>(v >> 8));
    }
    void u32(uint32_t v)
    {
        u16(static_cast<uint16_t>(v));
        u16(static_cast<uint16_t>(v >> 16));
    }
    void i16(int16_t v) { u16(static_cast<uint16_t>(v)); }
    void i32(int32_t v) { u32(static_cast<uint32_t>(v)); }

    size_t size() const { return mLen; }
    bool   ok() const { return mOk; }

private:
    uint8_t* mBuf;
    size_t   mCap;
    size_t   mLen = 0;
    bool     mOk  = true;
};

class ByteReader
{
public:
    ByteReader(const uint8_t* buf, size_t len) : mBuf(buf), mLen(buf != nullptr ? len : 0) {}

    uint8_t u8()
    {
        if (mPos < mLen) {
            return mBuf[mPos++];
        }
        mOk = false;
        return 0;
    }
    uint16_t u16()
    {
        const uint16_t lo = u8();
        return static_cast<uint16_t>(lo | (static_cast<uint16_t>(u8()) << 8));
    }
    uint32_t u32()
    {
        const uint32_t lo = u16();
        return lo | (static_cast<uint32_t>(u16()) << 16);
    }
    int16_t i16() { return static_cast<int16_t>(u16()); }
    int32_t i32() { return static_cast<int32_t>(u32()); }

    size_t pos() const { return mPos; }
    bool   ok() const { return mOk; }

private:
    const uint8_t* mBuf;
    size_t         mLen;
    size_t         mPos = 0;
    bool           mOk  = true;
};

/// CRC-32 (IEEE 802.3, reflected, as zlib's), bit by bit: no table, small and fast enough for
/// a few kilobytes every five minutes.
inline uint32_t crc32(const uint8_t* data, size_t len, uint32_t crc = 0)
{
    crc = ~crc;
    for (size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int k = 0; k < 8; ++k) {
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
    }
    return ~crc;
}

} // namespace XEnergy

#endif // XENERGY_BYTES_HPP
