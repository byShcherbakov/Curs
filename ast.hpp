#pragma once
#include <memory>
#include <string>
#include <vector>

// Positions refer to the original input, starting with 1.
struct Pos { int line = 1, col = 1; };
enum class Type { Unknown, Int, Float, Bool, String };
struct Expr;
struct Stmt;
using E = std::shared_ptr<Expr>;
using S = std::shared_ptr<Stmt>;
using Exprs = std::vector<E>;
using Block = std::vector<S>;
struct Expr {
    std::string kind, text;
    Pos pos;
    E left, right;
    Type type = Type::Unknown;
};
struct Stmt {
    std::string kind, name;
    Pos pos;
    E expr;
    Exprs args;
    Block body, other;
};
inline E expression(std::string kind, std::string text, Pos p,
                    E left = {}, E right = {}) {
    return std::make_shared<Expr>(Expr{kind, text, p, left, right});
}
inline S statement(std::string kind, Pos p) {
    auto s = std::make_shared<Stmt>();
    s->kind = kind; s->pos = p; return s;
}
extern Block program;
extern std::string source_name;
extern std::vector<std::string> source_lines;
extern int error_count;
void diagnostic(Pos p, const std::string& phase, const std::string& message);
std::string decode_string(const std::string& text, Pos p);
std::string compile_program(Block& block);
int yylex();
int yyparse();
