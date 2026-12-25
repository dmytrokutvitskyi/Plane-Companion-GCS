#include "boot_slot.hpp"
#include <cstring>

const char* boot_slot_resolve(const char* env_slot, const char* cmdline) {
    const char* key = "companion.slot=";
    const char* found = nullptr;
    if (env_slot != nullptr &&
        (std::strcmp(env_slot, "A") == 0 || std::strcmp(env_slot, "B") == 0)) {
        return env_slot;
    }
    if (cmdline == nullptr) {
        return "A";
    }
    found = std::strstr(cmdline, key);
    if (found == nullptr) {
        return "A";
    }
    found += std::strlen(key);
    if (found[0] == 'B' && (found[1] == '\0' || found[1] == ' ')) {
        return "B";
    }
    return "A";
}
