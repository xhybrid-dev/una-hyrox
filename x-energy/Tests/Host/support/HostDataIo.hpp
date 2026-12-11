/**
 ******************************************************************************
 * @file    HostDataIo.hpp
 * @brief   Host only: X Energy's DataIo in memory (the tests) and on a folder
 *          (make_watch, energy_replay --data), so the host writes and reads the
 *          very bytes the app does.
 ******************************************************************************
 */

#ifndef XENERGY_HOST_DATA_IO_HPP
#define XENERGY_HOST_DATA_IO_HPP

#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <string>
#include <sys/stat.h>
#include <vector>

#include "Recorder.hpp"

namespace XEnergyHost
{

class MemDataIo : public XEnergy::DataIo
{
public:
    std::map<std::string, std::vector<uint8_t>> files;
    bool failWrites = false;

    bool writeAt(const char* path, uint32_t offset, const uint8_t* data, size_t len) override
    {
        if (failWrites) {
            return false;
        }
        std::vector<uint8_t>& f = files[path];
        if (f.size() < offset + len) {
            f.resize(offset + len, 0);
        }
        std::memcpy(f.data() + offset, data, len);
        return true;
    }
    bool readAt(const char* path, uint32_t offset, uint8_t* data, size_t len) override
    {
        const auto it = files.find(path);
        if (it == files.end() || it->second.size() < offset + len) {
            return false;
        }
        std::memcpy(data, it->second.data() + offset, len);
        return true;
    }
    bool append(const char* path, const char* header, const char* text, size_t len) override
    {
        if (failWrites) {
            return false;
        }
        std::vector<uint8_t>& f = files[path];
        if (f.empty() && header != nullptr) {
            f.insert(f.end(), header, header + std::strlen(header));
        }
        f.insert(f.end(), text, text + len);
        return true;
    }
    bool readAll(const char* path, uint8_t* data, size_t cap, size_t& len) override
    {
        const auto it = files.find(path);
        if (it == files.end() || it->second.size() > cap) {
            return false;
        }
        std::memcpy(data, it->second.data(), it->second.size());
        len = it->second.size();
        return true;
    }
    bool replace(const char* path, const uint8_t* data, size_t len) override
    {
        if (failWrites) {
            return false;
        }
        files[path].assign(data, data + len);
        return true;
    }
    std::string text(const char* path) const
    {
        const auto it = files.find(path);
        return it == files.end() ? std::string() : std::string(it->second.begin(), it->second.end());
    }
};

/// Files under a root folder (the app's folder: the paths start "Data/").
class DirDataIo : public XEnergy::DataIo
{
public:
    explicit DirDataIo(std::string root) : mRoot(std::move(root)) {}

    bool writeAt(const char* path, uint32_t offset, const uint8_t* data, size_t len) override
    {
        const std::string p = full(path);
        makeDirs(p);
        FILE* f = std::fopen(p.c_str(), "r+b");
        if (f == nullptr) {
            f = std::fopen(p.c_str(), "w+b");
        }
        if (f == nullptr) {
            return false;
        }
        const bool ok = std::fseek(f, static_cast<long>(offset), SEEK_SET) == 0 && std::fwrite(data, 1, len, f) == len;
        std::fclose(f);
        return ok;
    }
    bool readAt(const char* path, uint32_t offset, uint8_t* data, size_t len) override
    {
        FILE* f = std::fopen(full(path).c_str(), "rb");
        if (f == nullptr) {
            return false;
        }
        const bool ok = std::fseek(f, static_cast<long>(offset), SEEK_SET) == 0 && std::fread(data, 1, len, f) == len;
        std::fclose(f);
        return ok;
    }
    bool append(const char* path, const char* header, const char* text, size_t len) override
    {
        const std::string p = full(path);
        makeDirs(p);
        struct stat st {};
        const bool fresh = stat(p.c_str(), &st) != 0 || st.st_size == 0;
        FILE* f = std::fopen(p.c_str(), "ab");
        if (f == nullptr) {
            return false;
        }
        bool ok = true;
        if (fresh && header != nullptr) {
            ok = std::fputs(header, f) >= 0;
        }
        ok = ok && std::fwrite(text, 1, len, f) == len;
        std::fclose(f);
        return ok;
    }
    bool readAll(const char* path, uint8_t* data, size_t cap, size_t& len) override
    {
        FILE* f = std::fopen(full(path).c_str(), "rb");
        if (f == nullptr) {
            return false;
        }
        len = std::fread(data, 1, cap, f);
        const bool more = std::fgetc(f) != EOF;
        std::fclose(f);
        return !more;
    }
    bool replace(const char* path, const uint8_t* data, size_t len) override
    {
        const std::string p = full(path);
        makeDirs(p);
        const std::string tmp = p + ".tmp";
        FILE* f = std::fopen(tmp.c_str(), "wb");
        if (f == nullptr) {
            return false;
        }
        const bool ok = std::fwrite(data, 1, len, f) == len;
        std::fclose(f);
        return ok && std::rename(tmp.c_str(), p.c_str()) == 0;
    }

private:
    std::string full(const char* path) const { return mRoot + "/" + path; }
    static void makeDirs(const std::string& file)
    {
        for (size_t i = 1; i < file.size(); ++i) {
            if (file[i] == '/') {
                mkdir(file.substr(0, i).c_str(), 0755);
            }
        }
    }
    std::string mRoot;
};

} // namespace XEnergyHost

#endif // XENERGY_HOST_DATA_IO_HPP
