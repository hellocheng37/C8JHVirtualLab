#include "core/microcode.hpp"

#include <charconv>
#include <sstream>

namespace c8jh {
MicroWord MicroWord::decode(uint32_t bits)
{
    return {static_cast<uint8_t>((bits >> 20) & 15), bool(bits & 0x80000), bool(bits & 0x40000),
            bool(bits & 0x20000), static_cast<uint8_t>((bits >> 15) & 3),
            static_cast<uint8_t>((bits >> 12) & 7), static_cast<uint8_t>((bits >> 9) & 7),
            static_cast<uint8_t>((bits >> 6) & 7), static_cast<uint8_t>(bits & 63)};
}
uint32_t MicroWord::encode() const
{
    return (uint32_t(select & 15) << 20) | (uint32_t(logic) << 19) | (uint32_t(carryN) << 18)
         | (uint32_t(we) << 17) | (uint32_t(io & 3) << 15) | (uint32_t(a & 7) << 12)
         | (uint32_t(b & 7) << 9) | (uint32_t(c & 7) << 6) | (next & 63);
}
std::optional<uint32_t> parseNumber(std::string_view input, int base, std::size_t maxDigits)
{
    if (input.empty() || input.size() > maxDigits) return {};
    uint32_t number = 0;
    const auto result = std::from_chars(input.data(), input.data() + input.size(), number, base);
    if (result.ec != std::errc{} || result.ptr != input.data() + input.size()) return {};
    return number;
}
std::string hex(uint32_t value, int count)
{
    std::string result(count, '0');
    for (auto iter = result.rbegin(); iter != result.rend(); ++iter) {
        *iter = "0123456789ABCDEF"[value & 15];
        value >>= 4;
    }
    return result;
}
ParseResult loadMicrocode(std::string_view file)
{
    constexpr std::string_view utfMarker = "\xef\xbc\x84";
    constexpr std::string_view gbkMarker = "\xa1\xe7";
    if (file.starts_with("\xef\xbb\xbf")) file.remove_prefix(3);
    ParseResult result;
    std::istringstream input{std::string(file)};
    std::string line;
    std::size_t number = 0;
    while (std::getline(input, line)) {
        ++number;
        std::string_view row(line);
        const auto start = row.find_first_not_of(" \t\r");
        if (start == row.npos) continue;
        row.remove_prefix(start);
        if (row.starts_with(';') || row.starts_with('#') || row.starts_with("//")) continue;
        const auto marker = row.starts_with(utfMarker) ? utfMarker
            : row.starts_with(gbkMarker) ? gbkMarker
            : row.starts_with('$') ? std::string_view("$") : std::string_view{};
        if (marker.empty()) return {{}, number, "找不到 $ 或 ＄ 行首标记"};
        if (result.image.rom.empty() && result.image.ram.empty()) result.image.format = std::string(marker);
        row.remove_prefix(marker.size());
        const bool rom = row.starts_with('M') || row.starts_with('m');
        if (!rom && !row.starts_with('P') && !row.starts_with('p'))
            return {{}, number, "记录类型应为 M（微码）或 P（RAM）"};
        row.remove_prefix(1);
        row = row.substr(0, row.find_first_of(" \t\r;#/"));
        const std::size_t dataWidth = rom ? 6 : 2;
        if (row.size() != dataWidth + 2 && row.size() != dataWidth + 4)
            return {{}, number, "记录应包含两位或四位地址与固定长度的数据"};
        const auto addressWidth = row.size() - dataWidth;
        const auto address = parseNumber(row.substr(0, addressWidth), 16, addressWidth);
        const auto data = parseNumber(row.substr(addressWidth), 16, dataWidth);
        if (!address || !data || *address >= (rom ? 64u : 8192u))
            return {{}, number, "地址超出实验配置范围，或含非法十六进制字符"};
        if (addressWidth == 4) result.image.extendedAddress = true;
        const auto index = static_cast<uint16_t>(*address);
        const bool added = rom ? result.image.rom.emplace(index, *data).second
            : result.image.ram.emplace(index, static_cast<uint8_t>(*data)).second;
        if (!added) return {{}, number, "地址重复"};
    }
    if (result.image.rom.empty() && result.image.ram.empty())
        return {{}, 0, "文件中没有可导入的记录"};
    return result;
}
std::string saveMicrocode(const ProgramImage& image)
{
    std::string out;
    const int width = image.extendedAddress || (!image.ram.empty() && image.ram.rbegin()->first > 255) ? 4 : 2;
    for (const auto& [address, word] : image.ram)
        out += image.format + 'P' + hex(address, width) + hex(word, 2) + '\n';
    for (const auto& [address, word] : image.rom)
        out += image.format + 'M' + hex(address, width) + hex(word, 6) + '\n';
    return out;
}


ProgramImage manualProgram()
{
    constexpr std::array<uint32_t, 25> table{
        0x058110,0x05ed82,0x04c048,0x04e004,0x04b005,0x05a206,0x959a01,0x04e00d,
        0x041001,0x05ed83,0x05ed87,0x05ed8e,0x05ed96,0x048201,0x04e00f,0x04a015,
        0x05ed92,0x05ed94,0x04a017,0x058001,0x042018,0x070a01,0x04d181,0x070a10,
        0x068a11
    };
    ProgramImage image;
    for (uint16_t address = 0; address < table.size(); ++address) image.rom[address] = table[address];
    return image;
}

ProgramImage teachingProgram()
{
    auto image = manualProgram();
    // Page 16 requires an SRAM write at 0D, but table 6.2 has WE=0 there.
    image.rom.at(0x0d) |= 0x020000;
    const auto word = [&](uint16_t address, MicroWord value) { image.rom[address] = value.encode(); };
    // PC must already point to the address operand when starting SUB at 19H.
    word(0x19, {.carryN=true,.io=3,.a=6,.b=6,.c=6,.next=0x1a});
    word(0x1a, {.carryN=true,.io=1,.a=6,.next=0x1b});
    word(0x1b, {.carryN=true,.io=1,.a=3,.next=0x1c});
    word(0x1c, {.carryN=true,.io=3,.a=2,.b=1,.next=0x1d});
    word(0x1d, {.select=6,.io=3,.a=1,.b=5,.next=0x01});
    constexpr std::array<uint8_t,9> program{0x00,0x10,0x40,0x20,0x41,0x30,0x41,0x40,0x00};
    for (uint16_t address = 0; address < program.size(); ++address) image.ram[address] = program[address];
    image.ram[0x40] = 0x12;
    return image;
}
}
