#pragma once
#include "types.h"
#include <string>
#include <vector>
#include <map>

class Parser {
public:
    explicit Parser(const std::string& source);
    // Returns global variable assignments and function definitions
    void parse();

    std::map<std::string, std::string> globals;   // var = "value"
    std::vector<FuncDef> functions;

private:
    std::string src;
    size_t pos;
    int line;

    void skipWhitespace();
    void skipComment();
    bool atEnd() const;
    char peek(int offset = 0) const;
    char consume();
    std::string consumeIdent();
    std::string consumeString();   // handles "..." and '...'
    std::string consumeUntilNewline();
    std::string consumeBlock(char open, char close); // balanced
    int currentIndent();

    void parseTopLevel();
    std::string parseAssignmentValue();
    FuncDef parseFuncDef();
    FuncParam parseParam(const std::string& paramStr);
    std::vector<ASTNode> parseBody(int baseIndent);
    ASTNode parseStatement(const std::string& line, int indent);
    ASTNode parseExpr(const std::string& expr);
};
