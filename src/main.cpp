#include "parser.h"
#include "runtime.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <vector>
#include <map>
#include <algorithm>

namespace fs = std::filesystem;

// Read file to string
static std::string readFile(const fs::path& p) {
    std::ifstream f(p);
    if (!f) return "";
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

// Search for BuildFile recursively upward from cwd, then downward
static std::vector<fs::path> findBuildFiles() {
    std::vector<fs::path> found;
    fs::path cwd = fs::current_path();

    // Check cwd first
    if (fs::exists(cwd / "BuildFile")) {
        found.push_back(cwd / "BuildFile");
        return found;
    }

    // Search upward
    fs::path up = cwd.parent_path();
    while (up != up.parent_path()) {
        if (fs::exists(up / "BuildFile")) {
            found.push_back(up / "BuildFile");
            return found;
        }
        up = up.parent_path();
    }

    // Search downward (recursive)
    try {
        for (auto& entry : fs::recursive_directory_iterator(cwd,
            fs::directory_options::skip_permission_denied)) {
            if (entry.path().filename() == "BuildFile")
                found.push_back(entry.path());
        }
    } catch (...) {}

    return found;
}

// Parse CLI args: -FuncName arg1 arg2 -OtherFunc ...
// Returns map of funcName -> list of args
static std::map<std::string, std::vector<std::string>> parseCLIArgs(int argc, char* argv[]) {
    std::map<std::string, std::vector<std::string>> calls;
    std::string current;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        if (a.size() > 1 && a[0] == '-' && std::isupper(a[1])) {
            current = a.substr(1);
            calls[current]; // ensure entry exists
        } else if (!current.empty()) {
            calls[current].push_back(a);
        }
    }
    return calls;
}

static void printUsage(const std::vector<FuncDef>& funcs) {
    std::cout << "Usage: build [options]\n\nAvailable targets:\n";
    for (auto& f : funcs) {
        std::cout << "  -" << f.name;
        for (auto& p : f.params)
            std::cout << " <" << p.name << ":" << p.typeName << ">";
        std::cout << "\n";
    }
}

int main(int argc, char* argv[]) {
    // Find BuildFile
    auto buildFiles = findBuildFiles();

    fs::path buildFilePath;

    if (buildFiles.empty()) {
        std::cerr << "No BuildFile found.\n";
        return 1;
    } else if (buildFiles.size() == 1) {
        buildFilePath = buildFiles[0];
    } else {
        // Multiple found — let user pick
        std::cout << "Multiple BuildFiles found:\n";
        for (size_t i = 0; i < buildFiles.size(); i++)
            std::cout << "  [" << i << "] " << buildFiles[i].string() << "\n";
        std::cout << "Select [0-" << buildFiles.size() - 1 << "]: ";
        int choice = 0;
        std::cin >> choice;
        if (choice < 0 || choice >= (int)buildFiles.size()) {
            std::cerr << "Invalid choice.\n";
            return 1;
        }
        buildFilePath = buildFiles[choice];
    }

    std::string source = readFile(buildFilePath);
    if (source.empty()) {
        std::cerr << "BuildFile is empty or unreadable.\n";
        return 1;
    }

    Parser parser(source);
    try {
        parser.parse();
    } catch (const std::exception& e) {
        std::cerr << "Parse error: " << e.what() << "\n";
        return 1;
    }

    if (argc < 2) {
        printUsage(parser.functions);
        return 0;
    }

    auto calls = parseCLIArgs(argc, argv);

    if (calls.empty()) {
        printUsage(parser.functions);
        return 0;
    }

    Runtime rt;
    rt.setGlobals(parser.globals);

    int exitCode = 0;
    for (auto& [funcName, args] : calls) {
        // find function
        auto it = std::find_if(parser.functions.begin(), parser.functions.end(),
            [&](const FuncDef& f) { return f.name == funcName; });
        if (it == parser.functions.end()) {
            std::cerr << "Unknown target: " << funcName << "\n";
            exitCode = 1;
            continue;
        }
        int ret = rt.callFunction(*it, args);
        if (ret != 0) exitCode = ret;
    }

    return exitCode;
}
