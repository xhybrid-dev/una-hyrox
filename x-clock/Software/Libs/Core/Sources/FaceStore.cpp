#include "FaceStore.hpp"

#include "FamilyReader.hpp"

namespace HybridClock
{

using SDK::Interface::IFileSystem;

FaceConfig loadConfig(IFileSystem& fs, char* scratch, size_t cap, bool* found)
{
    if (found != nullptr) {
        *found = false;
    }
    const FileText t = readText(fs, kConfigPath, scratch, cap);
    if (!t.ok) {
        return FaceConfig();
    }
    if (found != nullptr) {
        *found = true;
    }
    return parseFaceText(scratch, t.len);
}

bool loadHistory(IFileSystem& fs, char* scratch, size_t cap, DayHistory& h)
{
    h.clear();
    const char* const paths[2] = {kHistoryPath, kHistoryNewPath};
    for (const char* path : paths) {
        const FileText t = readText(fs, path, scratch, cap);
        if (t.ok && h.fromText(scratch, t.len)) {
            return true;
        }
    }
    h.clear();
    return false;
}

bool saveHistory(IFileSystem& fs, char* scratch, size_t cap, const DayHistory& h)
{
    const size_t n = h.toText(scratch, cap);
    if (n == 0) {
        return h.count() == 0;   // nothing to keep is a success; a buffer too small for even a line is not
    }
    auto file = fs.file(kHistoryNewPath);
    if (!file || !file->open(true, true)) {
        return false;
    }
    size_t w = 0;
    bool ok = file->write(scratch, n, w) && w == n;
    ok = file->flush() && ok;
    file->close();
    if (ok) {
        fs.remove(kHistoryPath);
        ok = fs.rename(kHistoryNewPath, kHistoryPath);
    }
    return ok;
}

} // namespace HybridClock
