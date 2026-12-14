%code requires {
#include "ast.hpp"
}
%{
#include "ast.hpp"
#include <utility>
void yyerror(const char* message);
#define P(loc) Pos{(loc).first_line, (loc).first_column}
%}
%define parse.error detailed
%locations
%expect 0
%union {
    std::string* text;
    E* expr;
    S* stmt;
    Exprs* exprs;
    Block* block;
}
%token <text> ID INTEGER REAL STRING
%token IF ELIF ELSE WHILE FOR IN RANGE PRINT TRUE FALSE
%token AND OR NOT BREAK CONTINUE PASS
%token NEWLINE INDENT DEDENT EQ NE LE GE FLOORDIV BAD
%type <expr> expr disjunction conjunction inversion comparison
%type <expr> sum product unary atom
%type <stmt> stmt simple compound
%type <block> statements suite tail
%type <exprs> arguments optional_args
%destructor { delete $$; } <text> <expr> <stmt> <exprs> <block>
%%
input: statements { program = std::move(*$1); delete $1; };
statements:
    %empty { $$ = new Block; }
  | statements stmt { $1->push_back(*$2); delete $2; $$ = $1; }
  | statements error NEWLINE { yyerrok; $$ = $1; }
;
stmt:
    simple NEWLINE { $$ = $1; }
  | compound { $$ = $1; }
;
simple:
    ID '=' expr {
        auto s = statement("assign", P(@1)); s->name = *$1;
        s->expr = *$3; delete $1; delete $3; $$ = new S(s);
    }
  | PRINT '(' optional_args ')' {
        auto s = statement("print", P(@1)); s->args = std::move(*$3);
        delete $3; $$ = new S(s);
    }
  | BREAK { $$ = new S(statement("break", P(@1))); }
  | CONTINUE { $$ = new S(statement("continue", P(@1))); }
  | PASS { $$ = new S(statement("pass", P(@1))); }
;
compound:
    IF expr ':' suite tail {
        auto s = statement("if", P(@1)); s->expr = *$2;
        s->body = std::move(*$4); s->other = std::move(*$5);
        delete $2; delete $4; delete $5; $$ = new S(s);
    }
  | WHILE expr ':' suite {
        auto s = statement("while", P(@1)); s->expr = *$2;
        s->body = std::move(*$4); delete $2; delete $4; $$ = new S(s);
    }
  | FOR ID IN RANGE '(' arguments ')' ':' suite {
        auto s = statement("for", P(@1)); s->name = *$2;
        s->args = std::move(*$6); s->body = std::move(*$9);
        delete $2; delete $6; delete $9; $$ = new S(s);
    }
;
tail:
    %empty { $$ = new Block; }
  | ELSE ':' suite { $$ = $3; }
  | ELIF expr ':' suite tail {
        auto s = statement("if", P(@1)); s->expr = *$2;
        s->body = std::move(*$4); s->other = std::move(*$5);
        delete $2; delete $4; delete $5; $$ = new Block{s};
    }
;
suite: NEWLINE INDENT statements DEDENT {
    if ($3->empty()) diagnostic(P(@3), "syntax", "empty block; use pass");
    $$ = $3;
};
optional_args: %empty { $$ = new Exprs; } | arguments { $$ = $1; };
arguments:
    expr { $$ = new Exprs{*$1}; delete $1; }
  | arguments ',' expr { $1->push_back(*$3); delete $3; $$ = $1; }
;
expr: disjunction { $$ = $1; };
disjunction:
    conjunction { $$ = $1; }
  | disjunction OR conjunction {
        $$ = new E(expression("binary", "or", P(@2), *$1, *$3));
        delete $1; delete $3;
    }
;
conjunction:
    inversion { $$ = $1; }
  | conjunction AND inversion {
        $$ = new E(expression("binary", "and", P(@2), *$1, *$3));
        delete $1; delete $3;
    }
;
inversion:
    comparison { $$ = $1; }
  | NOT inversion {
        $$ = new E(expression("unary", "not", P(@1), *$2)); delete $2;
    }
;
comparison:
    sum { $$ = $1; }
  | sum EQ sum { $$=new E(expression("binary","==",P(@2),*$1,*$3)); delete $1;delete $3; }
  | sum NE sum { $$=new E(expression("binary","!=",P(@2),*$1,*$3)); delete $1;delete $3; }
  | sum '<' sum { $$=new E(expression("binary","<",P(@2),*$1,*$3)); delete $1;delete $3; }
  | sum '>' sum { $$=new E(expression("binary",">",P(@2),*$1,*$3)); delete $1;delete $3; }
  | sum LE sum { $$=new E(expression("binary","<=",P(@2),*$1,*$3)); delete $1;delete $3; }
  | sum GE sum { $$=new E(expression("binary",">=",P(@2),*$1,*$3)); delete $1;delete $3; }
;
sum:
    product { $$ = $1; }
  | sum '+' product { $$=new E(expression("binary","+",P(@2),*$1,*$3)); delete $1;delete $3; }
  | sum '-' product { $$=new E(expression("binary","-",P(@2),*$1,*$3)); delete $1;delete $3; }
;
product:
    unary { $$ = $1; }
  | product '*' unary { $$=new E(expression("binary","*",P(@2),*$1,*$3)); delete $1;delete $3; }
  | product '/' unary { $$=new E(expression("binary","/",P(@2),*$1,*$3)); delete $1;delete $3; }
  | product FLOORDIV unary { $$=new E(expression("binary","//",P(@2),*$1,*$3)); delete $1;delete $3; }
  | product '%' unary { $$=new E(expression("binary","%",P(@2),*$1,*$3)); delete $1;delete $3; }
;
unary:
    atom { $$ = $1; }
  | '+' unary { $$=new E(expression("unary","+",P(@1),*$2)); delete $2; }
  | '-' unary { $$=new E(expression("unary","-",P(@1),*$2)); delete $2; }
;
atom:
    INTEGER { $$=new E(expression("int",*$1,P(@1))); delete $1; }
  | REAL { $$=new E(expression("float",*$1,P(@1))); delete $1; }
  | STRING { $$=new E(expression("string",decode_string(*$1,P(@1)),P(@1))); delete $1; }
  | TRUE { $$=new E(expression("bool","True",P(@1))); }
  | FALSE { $$=new E(expression("bool","False",P(@1))); }
  | ID { $$=new E(expression("name",*$1,P(@1))); delete $1; }
  | '(' expr ')' { $$=$2; }
;
%%
void yyerror(const char* message) {
    std::string text=message;
    const std::string prefix="syntax error, ";
    if(text.rfind(prefix,0)==0) text.erase(0,prefix.size());
    diagnostic(P(yylloc), "syntax", text);
}
