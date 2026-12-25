#ifndef COMPANION_SLOT_MANAGER_HPP
#define COMPANION_SLOT_MANAGER_HPP

#include <string>

class SlotManager {
  public:
    explicit SlotManager(std::string root);

    bool init_layout();
    std::string active_slot() const;
    std::string inactive_slot() const;
    std::string slot_path(const std::string& slot) const;
    bool switch_to(const std::string& slot);
    bool write_bootenv(const std::string& slot, const std::string& pending);

  private:
    std::string root_;
};

#endif
