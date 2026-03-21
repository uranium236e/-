#include "parser.h"
#include <stdexcept>
#include <sstream>
#include <algorithm>
#include <cctype>

Parser::Parser(const std::string& source) : src(source), pos(0), line(1) {}

bool Parser::atEnd() const { return pos >= src.size(); }
char Parser::peek(int offset) const {
    if (pos + offset >= src.size()) return '\0';
    return src[pos + offset];
}
char Parser::consume() {
    char c = src[pos++];
    if (c == '\n') line++;
    return c;
}

void Parser::skipWhitespace() {
    while (!atEnd() && (src[pos] == ' ' || src[pos] == '\t' || src[pos] == '\r'))
        pos++;
}

void Parser::skipComment() {
    // // comment
    if (peek() == '/' && peek(1) == '/') {
        while (!atEnd() && peek() != '\n') consume();
        return;
    }
    // # comment
    if (peek() == '#') {
        while (!atEnd() && peek() != '\n') consume();
        return;
    }
    // /* ... */
    if (peek() == '/' && peek(1) == '*') {
        pos += 2;
        while (!atEnd()) {
            if (peek() == '*' && peek(1) == '/') { pos += 2; return; }
            consume();
        }
    }
}

std::string Parser::consumeIdent() {
    std::string id;
    while (!atEnd() && (std::isalnum(peek()) || peek() == '_' || peek() == '.'))
        id += consume();
    return id;
}

std::string Parser::consumeString() {
    char q = consume(); // " or '
    std::string s;
    while (!atEnd() && peek() != q) {
        if (peek() == '\\') { consume(); s += consume(); }
        else s += consume();
    }
    if (!atEnd()) consume(); // closing quote
    return s;
}

std::string Parser::consumeUntilNewline() {
    std::string s;
    while (!atEnd() && peek() != '\n') s += consume();
    return s;
}

// Consume a balanced block including the open/close chars
std::string Parser::consumeBlock(char open, char close) {
    std::string s;
    s += consume(); // open
    int depth = 1;
    while (!atEnd() && depth > 0) {
        char c = consume();
        s += c;
        if (c == open) depth++;
        else if (c == close) depth--;
    }
    return s;
}

int Parser::currentIndent() {
    int i = 0;
    size_t p = pos;
    while (p < src.size() && (src[p] == ' ' || src[p] == '\t')) { i++; p++; }
    return i;
}

void Parser::parse() {
    while (!atEnd()) {
        // skip blank lines
        skipWhitespace();
        if (atEnd()) break;
        if (peek() == '\n') { consume(); continue; }
        // comments
        if ((peek() == '/' && (peek(1) == '/' || peek(1) == '*')) || peek() == '#') {
            skipComment();
            continue;
        }
        parseTopLevel();
    }
}

void Parser::parseTopLevel() {
    skipWhitespace();
    // Check for def
    if (src.substr(pos, 3) == "def") {
        functions.push_back(parseFuncDef());
        return;
    }
    // Otherwise assignment: ident = value
    std::string ident = consumeIdent();
    skipWhitespace();
    if (!atEnd() && peek() == '=') {
        consume(); // =
        skipWhitespace();
        std::string val = parseAssignmentValue();
        globals[ident] = val;
    }
    // skip rest of line
    while (!atEnd() && peek() != '\n') consume();
    if (!atEnd()) consume(); // newline
}

std::string Parser::parseAssignmentValue() {
    if (peek() == '"' || peek() == '\'') return consumeString();
    // number or bare word
    std::string val;
    while (!atEnd() && peek() != '\n' && peek() != '\r') val += consume();
    // trim
    while (!val.empty() && std::isspace(val.back())) val.pop_back();
    return val;
}

FuncDef Parser::parseFuncDef() {
    // consume "def "
    pos += 3;
    skipWhitespace();
    FuncDef fd;
    // name
    while (!atEnd() && peek() != '(') fd.name += consume();
    // params
    std::string paramBlock = consumeBlock('(', ')');
    // strip outer parens
    std::string paramInner = paramBlock.substr(1, paramBlock.size() - 2);
    // split by comma (simple, no nested parens handling needed for basic types)
    std::stringstream ss(paramInner);
    std::string token;
    while (std::getline(ss, token, ',')) {
        // trim
        while (!token.empty() && std::isspace(token.front())) token.erase(token.begin());
        while (!token.empty() && std::isspace(token.back())) token.pop_back();
        if (!token.empty()) fd.params.push_back(parseParam(token));
    }
    // consume ':'
    skipWhitespace();
    if (!atEnd() && peek() == ':') consume();
    // consume newline
    while (!atEnd() && peek() != '\n') consume();
    if (!atEnd()) consume();

    // parse body (indented block)
    fd.body = parseBody(4); // assume 4-space indent
    return fd;
}

FuncParam Parser::parseParam(const std::string& paramStr) {
    FuncParam p;
    size_t eq = paramStr.find('=');
    if (eq == std::string::npos) {
        p.name = paramStr;
        p.typeName = "str";
        return p;
    }
    p.name = paramStr.substr(0, eq);
    while (!p.name.empty() && std::isspace(p.name.back())) p.name.pop_back();
    std::string defVal = paramStr.substr(eq + 1);
    while (!defVal.empty() && std::isspace(defVal.front())) defVal.erase(defVal.begin());
    // parse type from default: int(), str(), float(), bool()
    if (defVal.find("int()") != std::string::npos) p.typeName = "int";
    else if (defVal.find("float()") != std::string::npos) p.typeName = "float";
    else if (defVal.find("bool()") != std::string::npos) p.typeName = "bool";
    else p.typeName = "str";
    p.defaultVal = defVal;
    return p;
}

// Parse indented body lines
std::vector<ASTNode> Parser::parseBody(int baseIndent) {
    std::vector<ASTNode> nodes;
    while (!atEnd()) {
        int ind = currentIndent();
        if (ind < baseIndent) break;

        // consume indent
        for (int i = 0; i < ind; i++) if (!atEnd()) consume();

        // blank line
        if (peek() == '\n') { consume(); continue; }
        // comment
        if ((peek() == '/' && (peek(1) == '/' || peek(1) == '*')) || peek() == '#') {
            skipComment();
            while (!atEnd() && peek() != '\n') consume();
            if (!atEnd()) consume();
            continue;
        }

        // Peek at the line to decide how to read it
        // For layer.display_layer( and layer.hidden_layer( — read only the opening line
        // then let children be parsed by indent
        size_t savedPos = pos;
        std::string linePreview;
        {
            size_t p = pos;
            while (p < src.size() && src[p] != '\n') linePreview += src[p++];
        }

        bool isDisplayLayer = linePreview.find("layer.display_layer(") != std::string::npos;
        bool isHiddenLayer  = linePreview.find("layer.hidden_layer(") != std::string::npos;

        if (isDisplayLayer) {
            // consume the opening line
            while (!atEnd() && peek() != '\n') consume();
            if (!atEnd()) consume();
            ASTNode node;
            node.type = NodeType::DisplayLayer;
            node.children = parseBody(ind + 1);
            // consume closing ) line if present
            {
                int ci = currentIndent();
                if (ci == ind) {
                    size_t p = pos + ci;
                    if (p < src.size() && src[p] == ')') {
                        for (int i = 0; i < ci; i++) consume();
                        while (!atEnd() && peek() != '\n') consume();
                        if (!atEnd()) consume();
                    }
                }
            }
            nodes.push_back(node);
            continue;
        }

        if (isHiddenLayer) {
            // read the whole hidden_layer block (balanced parens) as one statement
            std::string stmtLine;
            int depth = 0;
            while (!atEnd()) {
                char c = peek();
                if (c == '(' || c == '[') depth++;
                else if (c == ')' || c == ']') { depth--; if (depth < 0) break; }
                if (c == '\n' && depth <= 0) { consume(); break; }
                stmtLine += consume();
            }
            if (!stmtLine.empty()) {
                ASTNode node = parseStatement(stmtLine, ind);
                nodes.push_back(node);
            }
            continue;
        }

        // read full logical line (handle multi-line with balanced parens for other statements)
        std::string stmtLine;
        int depth = 0;
        while (!atEnd()) {
            char c = peek();
            if (c == '(' || c == '[') depth++;
            else if (c == ')' || c == ']') depth--;
            if (c == '\n' && depth <= 0) break;
            stmtLine += consume();
        }
        if (!atEnd()) consume(); // newline

        if (stmtLine.empty()) continue;

        ASTNode node = parseStatement(stmtLine, ind);

        // if/elif/else: collect children at deeper indent
        if (node.type == NodeType::IfElse) {
            node.children = parseBody(ind + 1);
        }

        nodes.push_back(node);
    }
    return nodes;
}

ASTNode Parser::parseStatement(const std::string& stmt, int indent) {
    ASTNode node;
    std::string s = stmt;
    // trim leading whitespace
    while (!s.empty() && std::isspace(s.front())) s.erase(s.begin());

    // layer.hidden_layer(...)
    if (s.find("layer.hidden_layer(") == 0) {
        node.type = NodeType::HiddenLayer;
        size_t start = s.find('(');
        node.value = s.substr(start + 1, s.rfind(')') - start - 1);
        return node;
    }
    // layer.display_layer(...)
    if (s.find("layer.display_layer(") == 0) {
        node.type = NodeType::DisplayLayer;
        // children will be parsed by parseBody after this statement returns
        // store raw value for reference but children come from indent parsing
        node.value = "";
        return node;
    }
    // if statement
    if (s.substr(0, 3) == "if ") {
        node.type = NodeType::IfElse;
        node.value = s.substr(3);
        if (!node.value.empty() && node.value.back() == ':')
            node.value.pop_back();
        return node;
    }
    // elif
    if (s.substr(0, 5) == "elif ") {
        node.type = NodeType::IfElse;
        node.attrs["elif"] = "1";
        node.value = s.substr(5);
        if (!node.value.empty() && node.value.back() == ':')
            node.value.pop_back();
        return node;
    }
    // else
    if (s == "else:") {
        node.type = NodeType::IfElse;
        node.attrs["else"] = "1";
        return node;
    }
    // return
    if (s.substr(0, 6) == "return") {
        node.type = NodeType::Return;
        node.value = s.size() > 7 ? s.substr(7) : "";
        return node;
    }
    // print.err(...)
    if (s.find("print.err(") == 0) {
        node.type = NodeType::PrintErr;
        size_t start = s.find('(');
        node.value = s.substr(start + 1, s.rfind(')') - start - 1);
        return node;
    }
    // print(...)
    if (s.find("print(") == 0) {
        node.type = NodeType::Print;
        size_t start = s.find('(');
        node.value = s.substr(start + 1, s.rfind(')') - start - 1);
        return node;
    }
    // input.static(...)
    if (s.find("input.static(") == 0) {
        node.type = NodeType::InputStatic;
        size_t start = s.find('(');
        node.value = s.substr(start + 1, s.rfind(')') - start - 1);
        // check for -> var
        size_t arrow = s.find("->", start);
        if (arrow != std::string::npos) {
            node.attrs["assign"] = s.substr(arrow + 2);
            while (!node.attrs["assign"].empty() && std::isspace(node.attrs["assign"].front()))
                node.attrs["assign"].erase(node.attrs["assign"].begin());
            // strip "var."
            if (node.attrs["assign"].substr(0, 4) == "var.")
                node.attrs["assign"] = node.attrs["assign"].substr(4);
        }
        return node;
    }
    // file.create() || file.touch(...)
    if (s.find("file.") == 0) {
        node.type = NodeType::FileOp;
        node.value = s;
        return node;
    }
    // (name).exec() = layer.hidden_layer(...)
    if (s[0] == '(') {
        node.type = NodeType::ExecCall;
        size_t close = s.find(')');
        node.name = s.substr(1, close - 1);
        // find inner command in layer.hidden_layer(get.exitcode(...))
        size_t hl = s.find("layer.hidden_layer(");
        if (hl != std::string::npos) {
            size_t inner = s.find("get.exitcode(", hl);
            if (inner != std::string::npos) {
                size_t cs = inner + 13;
                // find matching )
                int d = 1; size_t ce = cs;
                while (ce < s.size() && d > 0) {
                    if (s[ce] == '(') d++;
                    else if (s[ce] == ')') d--;
                    ce++;
                }
                node.value = s.substr(cs, ce - cs - 1);
                node.attrs["capture_exitcode"] = "1";
            }
        }
        return node;
    }
    // assignment: var = expr or var -> something
    size_t arrow = s.find("->");
    if (arrow != std::string::npos) {
        node.type = NodeType::Assign;
        node.value = s.substr(0, arrow);
        node.name = s.substr(arrow + 2);
        while (!node.name.empty() && std::isspace(node.name.front())) node.name.erase(node.name.begin());
        if (node.name.substr(0, 4) == "var.") node.name = node.name.substr(4);
        return node;
    }

    // fallback: expression
    node.type = NodeType::Expression;
    node.value = s;
    return node;
}
