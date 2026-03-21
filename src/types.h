#pragma once
#include <string>
#include <vector>
#include <map>
#include <variant>
#include <functional>
#include <cstdint>

// Color representation
struct Color {
    uint8_t r = 0, g = 0, b = 0;
    Color() = default;
    Color(uint8_t r, uint8_t g, uint8_t b) : r(r), g(g), b(b) {}
};

Color colorFromName(const std::string& name);
Color colorFromHex(const std::string& hex);
Color colorFromRGB(int r, int g, int b);
std::string applyColor(const std::string& text, const Color& c);

// Value types in the DSL
using Value = std::variant<std::string, int, double, bool>;

std::string valueToString(const Value& v);

// A stored execution handle
struct ExecHandle {
    std::string name;
    int exitCode = 0;
    std::string stdoutDump;
    std::string stderrDump;
    std::string dump; // combined
};

// AST node types
enum class NodeType {
    Assignment,
    FuncDef,
    Block,
    HiddenLayer,
    DisplayLayer,
    ExecCall,
    GetExitCode,
    ShellCommand,
    Print,
    PrintErr,
    InputStatic,
    IfElse,
    Return,
    FileOp,
    Assign,       // -> var
    Expression,
};

struct ASTNode {
    NodeType type;
    std::string name;
    std::string value;
    std::vector<ASTNode> children;
    std::map<std::string, std::string> attrs;
};

// Function definition
struct FuncParam {
    std::string name;
    std::string typeName; // "str", "int", "float", "bool"
    std::string defaultVal;
};

struct FuncDef {
    std::string name;
    std::vector<FuncParam> params;
    std::vector<ASTNode> body;
};
