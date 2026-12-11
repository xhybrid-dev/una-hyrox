/**
 ******************************************************************************
 * @file    ServiceDataIo.cpp
 * @brief   X Energy's DataIo on the watch's file system (see the header).
 ******************************************************************************
 */

#include "ServiceDataIo.hpp"

#include <cstring>

#include "SafeFile.hpp"

namespace XEnergyApp
{

namespace
{
bool writeAll(SDK::Interface::IFile& f, const void* data, size_t len, uint32_t& bytes)
{
    size_t w = 0;
    const bool ok = f.write(static_cast<const char*>(data), len, w) && w == len;
    bytes += static_cast<uint32_t>(w);
    return ok;
}

bool readFully(SDK::Interface::IFile& f, uint8_t* out, size_t len)
{
    size_t total = 0;
    while (total < len) {
        size_t got = 0;
        if (!f.read(reinterpret_cast<char*>(out + total), len - total, got) || got == 0) {
            return false;
        }
        total += got;
    }
    return true;
}
} // namespace

bool ServiceDataIo::writeAt(const char* path, uint32_t offset, const uint8_t* data, size_t len)
{
    auto file = mFs.file(path);
    if (!file || !file->open(true, false)) {
        return false;
    }
    const size_t size = file->size();
    bool ok = true;
    if (offset > size) {
        // Zeros up to the offset: a slot never holds what was on the card before.
        static const uint8_t kZeros[64] = {};
        ok = file->seek(size);
        for (size_t at = size; ok && at < offset;) {
            const size_t n = offset - at < sizeof(kZeros) ? offset - at : sizeof(kZeros);
            ok = writeAll(*file, kZeros, n, mBytes);
            at += n;
        }
    } else {
        ok = file->seek(offset);
    }
    ok = ok && writeAll(*file, data, len, mBytes);
    ok = file->flush() && ok;
    file->close();
    return ok;
}

bool ServiceDataIo::readAt(const char* path, uint32_t offset, uint8_t* data, size_t len)
{
    auto file = mFs.file(path);
    if (!file || !file->open(false, false)) {
        return false;
    }
    const bool ok = file->size() >= static_cast<size_t>(offset) + len && file->seek(offset) &&
                    readFully(*file, data, len);
    file->close();
    return ok;
}

bool ServiceDataIo::append(const char* path, const char* header, const char* text, size_t len)
{
    // Open for writing without truncating, then write at the end (as X Weigh-in's LogStore).
    auto file = mFs.file(path);
    if (!file || !file->open(true, false)) {
        return false;
    }
    const size_t size = file->size();
    bool ok = file->seek(size);
    if (ok && size == 0 && header != nullptr) {
        ok = writeAll(*file, header, std::strlen(header), mBytes);
    }
    if (ok && len > 0) {
        ok = writeAll(*file, text, len, mBytes);
    }
    ok = file->flush() && ok;
    file->close();
    return ok;
}

bool ServiceDataIo::readAll(const char* path, uint8_t* data, size_t cap, size_t& len)
{
    len = 0;
    auto file = mFs.file(path);
    if (!file || !file->open(false, false)) {
        return false;
    }
    const size_t size = file->size();
    const bool ok = size <= cap && readFully(*file, data, size);
    file->close();
    len = ok ? size : 0;
    return ok;
}

bool ServiceDataIo::replace(const char* path, const uint8_t* data, size_t len)
{
    const bool ok = SafeFile::write(mFs, path, reinterpret_cast<const char*>(data), len);
    if (ok) {
        mBytes += static_cast<uint32_t>(len);
    }
    return ok;
}

} // namespace XEnergyApp
