// Test stand-in for shadps4/common/elf_info.h: a settable game serial, no Core::Emulator.
#pragma once
#include <string>
#include <string_view>

namespace Common {

class ElfInfo {
public:
    static ElfInfo& Instance() {
        static ElfInfo e;
        return e;
    }
    std::string game_serial{"TEST00001"};
    [[nodiscard]] std::string_view GameSerial() const {
        return game_serial;
    }
};

} // namespace Common
