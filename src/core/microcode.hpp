#pragma once

#include "core/logic.hpp"

#include <array>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace c8jh {
struct MicroWord {
    uint8_t select{};
    bool logic{};
    bool carryN{};
    bool we{};
    uint8_t io{};
    uint8_t a{};
    uint8_t b{};
    uint8_t c{};
    uint8_t next{};
    static MicroWord decode(uint32_t bits);
    uint32_t encode() const;
};
inline constexpr std::array<std::string_view, 8> aFields{"—","LDRi","LDDR1","LDDR2","LDIR","LOAD","LDAR","保留"};
inline constexpr std::array<std::string_view, 8> bFields{"—","RS-B","RD-B","RI-B","299-B","ALU-B","PC-B","保留"};
inline constexpr std::array<std::string_view, 8> cFields{"—","P1","P2","P3","P4","AR","LDPC","保留"};

struct ProgramImage {
    std::map<uint16_t, uint8_t> ram;
    std::map<uint16_t, uint32_t> rom;
    bool extendedAddress{};
    std::string format{"\xef\xbc\x84"};
};
struct ParseResult {
    ProgramImage image;
    std::size_t errorLine{};
    std::string error;
    explicit operator bool() const { return error.empty(); }
};
std::optional<uint32_t> parseNumber(std::string_view input, int base, std::size_t maxDigits);
ParseResult loadMicrocode(std::string_view file);
std::string saveMicrocode(const ProgramImage& image);
std::string hex(uint32_t value, int digits);
ProgramImage manualProgram();
ProgramImage teachingProgram();
}

