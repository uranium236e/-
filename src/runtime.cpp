#include "runtime.h"
#include <iostream>
#include <sstream>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <algorithm>
#include <cctype>
#include <fstream>

Runtime::Runtime() {}

void Runtime::setGlobals(const std::map<std::string, std::string>& g) {
    for (auto& [k, v] : g) vars[k] = v;
}

// Interpolate {varname} in a string
std::string Runtime::interpolate(const std::string& s) const {
    std::string result;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '{') {
            size_t end = s.find('}', i);
            if (end != std::string::npos) {
                std::string key = s.substr(i + 1, end - i - 1);
                // trim
                while (!key.empty() && std::isspace(key.front())) key.erase(key.begin());
                while (!key.empty() && std::isspace(key.back())) key.pop_back();
                auto it = vars.find(key);
                if (it != vars.end()) result += it->second;
                else result += "{" + key + "}";
                i = end;
                continue;
            }
        }
        result += s[i];
    }
    return result;
}

bool Runtime::evalCondition(const std::string& cond) const {
    // simple: "var == value"
    size_t eq = cond.find("==");
    if (eq != std::string::npos) {
        std::string lhs = cond.substr(0, eq);
        std::string rhs = cond.substr(eq + 2);
        while (!lhs.empty() && std::isspace(lhs.back())) lhs.pop_back();
        while (!rhs.empty() && std::isspace(rhs.front())) rhs.erase(rhs.begin());
        while (!rhs.empty() && std::isspace(rhs.back())) rhs.pop_back();
        // resolve lhs from vars
        auto it = vars.find(lhs);
        std::string lval = (it != vars.end()) ? it->second : lhs;
        // strip quotes from rhs
        if (rhs.size() >= 2 && (rhs.front() == '"' || rhs.front() == '\''))
            rhs = rhs.substr(1, rhs.size() - 2);
        return lval == rhs;
    }
    // exitcode == 0
    size_t neq = cond.find("!=");
    if (neq != std::string::npos) {
        std::string lhs = cond.substr(0, neq);
        std::string rhs = cond.substr(neq + 2);
        while (!lhs.empty() && std::isspace(lhs.back())) lhs.pop_back();
        while (!rhs.empty() && std::isspace(rhs.front())) rhs.erase(rhs.begin());
        auto it = vars.find(lhs);
        std::string lval = (it != vars.end()) ? it->second : lhs;
        if (rhs.size() >= 2 && (rhs.front() == '"' || rhs.front() == '\''))
            rhs = rhs.substr(1, rhs.size() - 2);
        return lval != rhs;
    }
    // bare variable truth
    auto it = vars.find(cond);
    if (it != vars.end()) return !it->second.empty() && it->second != "0" && it->second != "false";
    return false;
}

Color Runtime::parseColorExpr(const std::string& expr) const {
    // handle "expr || expr" — try first, fallback to second
    size_t orPos = expr.find("||");
    if (orPos != std::string::npos) {
        std::string first = expr.substr(0, orPos);
        while (!first.empty() && std::isspace(first.back())) first.pop_back();
        return parseColorExpr(first); // just use first valid one
    }
    std::string e = expr;
    while (!e.empty() && std::isspace(e.front())) e.erase(e.begin());
    while (!e.empty() && std::isspace(e.back())) e.pop_back();

    if (e.substr(0, 2) == "0x" || e.substr(0, 2) == "0X") return colorFromHex(e);
    if (e[0] == '#') return colorFromHex(e);
    if (e.substr(0, 4) == "rgb(") {
        // rgb(r, g, b) or rgb(0-255, 0-255, 0-255)
        std::string inner = e.substr(4, e.rfind(')') - 4);
        std::stringstream ss(inner);
        std::string tok;
        std::vector<int> vals;
        while (std::getline(ss, tok, ',')) {
            while (!tok.empty() && std::isspace(tok.front())) tok.erase(tok.begin());
            // handle "0 - 255" range — just take first number
            size_t dash = tok.find('-');
            if (dash != std::string::npos && dash > 0) tok = tok.substr(0, dash);
            try { vals.push_back(std::stoi(tok)); } catch (...) { vals.push_back(0); }
        }
        while (vals.size() < 3) vals.push_back(0);
        return colorFromRGB(vals[0], vals[1], vals[2]);
    }
    return colorFromName(e);
}

// Parse a print argument that may have .color(...) chained
std::string Runtime::renderPrintArg(const std::string& arg) const {
    std::string a = arg;
    // trim
    while (!a.empty() && std::isspace(a.front())) a.erase(a.begin());
    while (!a.empty() && std::isspace(a.back())) a.pop_back();

    // check for .color(...)
    size_t colorPos = a.find(".color(");
    if (colorPos != std::string::npos) {
        std::string text = a.substr(0, colorPos);
        size_t cs = colorPos + 7;
        size_t ce = a.find(')', cs);
        std::string colorExpr = a.substr(cs, ce - cs);
        Color c = parseColorExpr(colorExpr);
        // render text part
        std::string rendered = renderPrintArg(text);
        return applyColor(rendered, c);
    }

    // string literal
    if (a.size() >= 2 && (a.front() == '"' || a.front() == '\''))
        return interpolate(a.substr(1, a.size() - 2));

    // handle.Dump
    size_t dot = a.find(".Dump");
    if (dot != std::string::npos) {
        std::string hname = a.substr(0, dot);
        auto it = handles.find(hname);
        if (it != handles.end()) return it->second.dump;
        return "";
    }

    // variable
    auto it = vars.find(a);
    if (it != vars.end()) return it->second;

    return a;
}

int Runtime::runCommand(const std::string& cmd, std::string& outDump, bool silent) {
    std::string fullCmd = cmd;
    if (silent) fullCmd += " 2>&1";
    else fullCmd += " 2>&1";

    FILE* pipe = popen(fullCmd.c_str(), "r");
    if (!pipe) return -1;
    char buf[256];
    while (fgets(buf, sizeof(buf), pipe)) {
        outDump += buf;
        if (!silent) std::cout << buf;
    }
    return pclose(pipe) >> 8;
}

int Runtime::callFunction(const FuncDef& func, const std::vector<std::string>& args) {
    // bind params to vars
    for (size_t i = 0; i < func.params.size(); i++) {
        if (i < args.size()) vars[func.params[i].name] = args[i];
        else vars[func.params[i].name] = func.params[i].defaultVal;
    }
    return executeNodes(func.body);
}

int Runtime::executeNodes(const std::vector<ASTNode>& nodes) {
    for (size_t i = 0; i < nodes.size(); i++) {
        const ASTNode& node = nodes[i];

        if (node.type == NodeType::IfElse) {
            bool isElse = node.attrs.count("else") > 0;
            bool isElif = node.attrs.count("elif") > 0;
            bool cond = isElse ? true : evalCondition(interpolate(node.value));
            if (cond) {
                // collect body: next nodes with deeper indent (we store them as children if parser supports it)
                // For now, children are stored inline — execute node.children
                executeNodes(node.children);
                // skip elif/else siblings
                while (i + 1 < nodes.size()) {
                    auto& next = nodes[i + 1];
                    if (next.type == NodeType::IfElse &&
                        (next.attrs.count("elif") || next.attrs.count("else")))
                        i++;
                    else break;
                }
            }
            continue;
        }

        int ret = executeNode(node);
        if (ret != 0 && node.type == NodeType::Return) return ret;
    }
    return 0;
}

int Runtime::executeNode(const ASTNode& node) {
    switch (node.type) {

    case NodeType::ExecCall: {
        std::string raw = node.value;
        // trim whitespace/newlines
        while (!raw.empty() && std::isspace((unsigned char)raw.front())) raw.erase(raw.begin());
        while (!raw.empty() && std::isspace((unsigned char)raw.back())) raw.pop_back();
        std::string cmd = interpolate(raw);
        ExecHandle h;
        h.name = node.name;
        h.exitCode = runCommand(cmd, h.dump, true);
        h.stdoutDump = h.dump;
        handles[node.name] = h;
        vars["exitcode"] = std::to_string(h.exitCode);
        return 0;
    }

    case NodeType::HiddenLayer: {
        // node.value may be "get.exitcode( cmd )" or raw cmd
        std::string raw = node.value;
        std::string cmd;
        size_t ge = raw.find("get.exitcode(");
        if (ge != std::string::npos) {
            size_t cs = ge + 13;
            size_t ce = raw.rfind(')');
            if (ce != std::string::npos && ce > cs)
                cmd = raw.substr(cs, ce - cs);
            else
                cmd = raw.substr(cs);
        } else {
            cmd = raw;
        }
        // trim whitespace/newlines
        while (!cmd.empty() && std::isspace((unsigned char)cmd.front())) cmd.erase(cmd.begin());
        while (!cmd.empty() && std::isspace((unsigned char)cmd.back())) cmd.pop_back();
        cmd = interpolate(cmd);
        std::string dump;
        int ec = runCommand(cmd, dump, true);
        vars["exitcode"] = std::to_string(ec);
        return 0;
    }

    case NodeType::DisplayLayer: {
        // execute children nodes
        return executeNodes(node.children);
    }

    case NodeType::Print: {
        // split args by comma (simple)
        std::string out;
        std::stringstream ss(node.value);
        std::string tok;
        // naive comma split respecting parens
        int depth = 0;
        std::string cur;
        for (char c : node.value) {
            if (c == '(' || c == '[') { depth++; cur += c; }
            else if (c == ')' || c == ']') { depth--; cur += c; }
            else if (c == ',' && depth == 0) {
                out += renderPrintArg(cur) + " ";
                cur.clear();
            } else cur += c;
        }
        if (!cur.empty()) out += renderPrintArg(cur);
        std::cout << out << "\n";
        return 0;
    }

    case NodeType::PrintErr: {
        std::string out;
        int depth = 0;
        std::string cur;
        for (char c : node.value) {
            if (c == '(' || c == '[') { depth++; cur += c; }
            else if (c == ')' || c == ']') { depth--; cur += c; }
            else if (c == ',' && depth == 0) {
                out += renderPrintArg(cur) + " ";
                cur.clear();
            } else cur += c;
        }
        if (!cur.empty()) out += renderPrintArg(cur);
        std::cerr << out << "\n";
        return 0;
    }

    case NodeType::InputStatic: {
        // render prompt
        std::string prompt = renderPrintArg(node.value);
        std::cout << "\r" << prompt << std::flush;
        std::string input;
        std::getline(std::cin, input);
        if (node.attrs.count("assign"))
            vars[node.attrs.at("assign")] = input;
        return 0;
    }

    case NodeType::Return: {
        std::string val = interpolate(node.value);
        try { return std::stoi(val); } catch (...) { return 0; }
    }

    case NodeType::Assign: {
        // expr -> var
        std::string val = interpolate(node.value);
        vars[node.name] = val;
        return 0;
    }

    case NodeType::FileOp: {
        std::string s = node.value;
        // file.create() || file.touch(content) > filename
        size_t gt = s.rfind('>');
        std::string filename = "Output";
        if (gt != std::string::npos) {
            filename = s.substr(gt + 1);
            while (!filename.empty() && std::isspace(filename.front())) filename.erase(filename.begin());
            while (!filename.empty() && std::isspace(filename.back())) filename.pop_back();
        }
        // find content in print(...)
        std::string content;
        size_t pp = s.find("print(");
        if (pp != std::string::npos) {
            size_t cs = pp + 6;
            size_t ce = s.find(')', cs);
            std::string inner = s.substr(cs, ce - cs);
            // check for handle.Dump
            size_t dot = inner.find(".Dump");
            if (dot != std::string::npos) {
                std::string hname = inner.substr(0, dot);
                auto it = handles.find(hname);
                if (it != handles.end()) content = it->second.dump;
            } else {
                content = renderPrintArg(inner);
            }
        }
        std::ofstream f(filename);
        if (f) f << content;
        return 0;
    }

    case NodeType::Expression:
    default:
        return 0;
    }
}
