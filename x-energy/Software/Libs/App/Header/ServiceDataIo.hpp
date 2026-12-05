/**
 ******************************************************************************
 * @file    ServiceDataIo.hpp
 * @brief   X Energy's DataIo (Recorder.hpp) on the watch's file system.
 *
 * Every call opens, does its work and closes, as the family's apps do: a reset
 * at any moment leaves the files closed. The ring is patched in place (open for
 * writing without truncating, seek, write: Docs, IFileSystem); a write past the
 * end first fills the gap with zeros, so no slot is ever left as whatever FatFs
 * found on the card. state.bin goes through SafeFile (tmp, bak, then the file).
 ******************************************************************************
 */

#ifndef XENERGY_SERVICE_DATA_IO_HPP
#define XENERGY_SERVICE_DATA_IO_HPP

#include <cstddef>
#include <cstdint>

#include "Recorder.hpp"

#include "SDK/Interfaces/IFileSystem.hpp"

namespace XEnergyApp
{

class ServiceDataIo : public XEnergy::DataIo
{
public:
    explicit ServiceDataIo(SDK::Interface::IFileSystem& fs) : mFs(fs) {}

    bool writeAt(const char* path, uint32_t offset, const uint8_t* data, size_t len) override;
    bool readAt(const char* path, uint32_t offset, uint8_t* data, size_t len) override;
    bool append(const char* path, const char* header, const char* text, size_t len) override;
    bool readAll(const char* path, uint8_t* data, size_t cap, size_t& len) override;
    bool replace(const char* path, const uint8_t* data, size_t len) override;

    /// Bytes written since the service started (the About screen and events.csv).
    uint32_t bytesWritten() const { return mBytes; }

private:
    SDK::Interface::IFileSystem& mFs;
    uint32_t mBytes = 0;
};

} // namespace XEnergyApp

#endif // XENERGY_SERVICE_DATA_IO_HPP
