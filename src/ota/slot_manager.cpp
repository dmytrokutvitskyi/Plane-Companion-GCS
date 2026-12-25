#include "slot_manager.hpp"
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

SlotManager::SlotManager(std::string root) : root_(std::move(root)) {}

bool SlotManager::init_layout() {
    fs::create_directories(root_ + "/slot_a");
    fs::create_directories(root_ + "/slot_b");
    fs::path current = fs::path(root_) / "current";
    if (!fs::exists(current)) {
        fs::create_directory_symlink("slot_a", current);
    }
    if (!fs::exists(fs::path(root_) / "bootenv")) {
        return write_bootenv("A", "");
    }
    return true;
}

std::string SlotManager::active_slot() const {
    fs::path current = fs::path(root_) / "current";
    if (!fs::exists(current)) {
        return "A";
    }
    fs::path target = fs::read_symlink(current);
    if (target.filename() == "slot_b") {
        return "B";
    }
    return "A";
}

std::string SlotManager::inactive_slot() const {
    return active_slot() == "A" ? "B" : "A";
}

std::string SlotManager::slot_path(const std::string& slot) const {
    return root_ + (slot == "B" ? "/slot_b" : "/slot_a");
}

bool SlotManager::switch_to(const std::string& slot) {
    fs::path current = fs::path(root_) / "current";
    fs::path tmp = fs::path(root_) / "current.tmp";
    fs::remove(tmp);
    fs::create_directory_symlink(slot == "B" ? "slot_b" : "slot_a", tmp);
    fs::rename(tmp, current);
    return write_bootenv(slot, "");
}

bool SlotManager::write_bootenv(const std::string& slot, const std::string& pending) {
    std::ofstream out(root_ + "/bootenv");
    if (!out) {
        return false;
    }
    out << "slot=" << slot << "\npending=" << pending << "\n";
    return true;
}
