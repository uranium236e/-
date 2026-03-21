#pragma once
#include "types.h"
#include <string>
#include <map>
#include <vector>

class Runtime {
public:
    Runtime();

    // Set global variables from parsed globals
    void setGlobals(const std::map<std::string, std::string>& g);

    // Execute a function with given args
    int callFunction(const FuncDef& func, const std::vector<std::string>& args);

    // Variable store
    std::map<std::string, std::string> vars;

    // Execution handles (hidden layer results)
    std::map<std::string, ExecHandle> handles;

private:
    int executeNode(const ASTNode& node);
    int executeNodes(const std::vector<ASTNode>& nodes);

    // Interpolate {var} in a string
    std::string interpolate(const std::string& s) const;

    // Evaluate a condition string
    bool evalCondition(const std::string& cond) const;

    // Parse and render a print argument (handles .color(), rgb(), etc.)
    std::string renderPrintArg(const std::string& arg) const;

    // Run a shell command, return exit code
    int runCommand(const std::string& cmd, std::string& outDump, bool silent);

    // Parse color expression: name, 0xRRGGBB, rgb(r,g,b), or "expr || expr"
    Color parseColorExpr(const std::string& expr) const;
};
