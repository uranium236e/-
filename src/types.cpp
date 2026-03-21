#include "types.h"
#include <sstream>
#include <stdexcept>
#include <iomanip>

Color colorFromName(const std::string& name) {
    if (name == "red")    return {255, 0, 0};
    if (name == "green")  return {0, 255, 0};
    if (name == "blue")   return {0, 0, 255};
    if (name == "yellow") return {255, 255, 0};
    if (name == "cyan")   return {0, 255, 255};
    if (name == "magenta")return {255, 0, 255};
    if (name == "white")  return {255, 255, 255};
    if (name == "black")  return {0, 0, 0};
    return {255, 255, 255};
}

Color colorFromHex(const std::string& hex) {
    // expects 0xRRGGBB or #RRGGBB
    std::string h = hex;
    if (h.substr(0,2) == "0x" || h.substr(0,2) == "0X") h = h.substr(2);
    else if (h[0] == '#') h = h.substr(1);
    unsigned int val = std::stoul(h, nullptr, 16);
    return { (uint8_t)((val >> 16) & 0xFF), (uint8_t)((val >> 8) & 0xFF), (uint8_t)(val & 0xFF) };
}

Color colorFromRGB(int r, int g, int b) {
    return { (uint8_t)r, (uint8_t)g, (uint8_t)b };
}

std::string applyColor(const std::string& text, const Color& c) {
    // ANSI true-color escape
    return "\033[38;2;" + std::to_string(c.r) + ";" + std::to_string(c.g) + ";" + std::to_string(c.b) + "m" + text + "\033[0m";
}

std::string valueToString(const Value& v) {
    return std::visit([](auto&& val) -> std::string {
        using T = std::decay_t<decltype(val)>;
        if constexpr (std::is_same_v<T, std::string>) return val;
        else if constexpr (std::is_same_v<T, int>) return std::to_string(val);
        else if constexpr (std::is_same_v<T, double>) return std::to_string(val);
        else if constexpr (std::is_same_v<T, bool>) return val ? "true" : "false";
        return "";
    }, v);
}
