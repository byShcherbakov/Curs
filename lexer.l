%option noyywrap nounput noinput nodefault
%x BOL
%{
#include "ast.hpp"
#include "parser.hpp"
#include <deque>
#include <vector>
#define YY_DECL int raw_lex()
static int line_no=1, column=1, indent_width=0;
static std::vector<int> indents{0};
static std::deque<int> pending;
static void locate(const char* s, int n) {
    yylloc.first_line=line_no; yylloc.first_column=column;
    for(int i=0;i<n;++i) {
        if(s[i]=='\n') { ++line_no; column=1; } else ++column;
    }
    yylloc.last_line=line_no; yylloc.last_column=column;
}
#define YY_USER_ACTION locate(yytext,yyleng);
#define YY_USER_INIT BEGIN(BOL);
static int text_token(int kind) {
    yylval.text=new std::string(yytext,yyleng); return kind;
}
%}
DIGIT [0-9]
ID [A-Za-z_][A-Za-z_0-9]*
REAL ({DIGIT}+\.{DIGIT}*|\.{DIGIT}+)([eE][+-]?{DIGIT}+)?|{DIGIT}+[eE][+-]?{DIGIT}+
STR \"([^\"\\\n]|\\[^\n])*\"|\'([^\'\\\n]|\\[^\n])*\'
%%
<BOL>[ ]+ { indent_width=yyleng; }
<BOL>#[^\n]* { }
<BOL>\n { indent_width=0; }
<BOL>\t { diagnostic({line_no,column-1},"lexical","tabs are forbidden; use four spaces"); return BAD; }
<BOL>. {
    column=yylloc.first_column; yyless(0); BEGIN(INITIAL);
    int w=indent_width; indent_width=0;
    if(w%4 || w>indents.back()+4) {
        diagnostic({line_no,1},"lexical","indent must increase by four spaces");
        return BAD;
    }
    if(w>indents.back()) { indents.push_back(w); pending.push_back(INDENT); }
    else {
        while(w<indents.back()) { indents.pop_back(); pending.push_back(DEDENT); }
        if(w!=indents.back()) {
            diagnostic({line_no,1},"lexical","inconsistent dedent"); return BAD;
        }
    }
    return -1;
}
<INITIAL>[ ]+ { }
<INITIAL>#[^\n]* { }
<INITIAL>\n { BEGIN(BOL); return NEWLINE; }
"if" { return IF; }
"elif" { return ELIF; }
"else" { return ELSE; }
"while" { return WHILE; }
"for" { return FOR; }
"in" { return IN; }
"range" { return RANGE; }
"print" { return PRINT; }
"True" { return TRUE; }
"False" { return FALSE; }
"and" { return AND; }
"or" { return OR; }
"not" { return NOT; }
"break" { return BREAK; }
"continue" { return CONTINUE; }
"pass" { return PASS; }
"None"|"as"|"assert"|"async"|"await"|"class"|"def"|"del"|"except"|"finally"|"from"|"global"|"import"|"is"|"lambda"|"nonlocal"|"raise"|"return"|"try"|"with"|"yield" { diagnostic({yylloc.first_line,yylloc.first_column},"lexical","unsupported Python keyword"); return BAD; }
"==" { return EQ; }
"!=" { return NE; }
"<=" { return LE; }
">=" { return GE; }
"//" { return FLOORDIV; }
{REAL} { return text_token(REAL); }
{DIGIT}+ { return text_token(INTEGER); }
{STR} { return text_token(STRING); }
{ID} { return text_token(ID); }
[()+*/%,:=<>-] { return yytext[0]; }
. { diagnostic({yylloc.first_line,yylloc.first_column},"lexical","unsupported character or unclosed string"); return BAD; }
<BOL,INITIAL><<EOF>> { return 0; }
%%
int yylex() {
    while(true) {
        if(!pending.empty()) {
            int t=pending.front(); pending.pop_front(); return t;
        }
        int t=raw_lex();
        if(t==-1) continue;
        if(t==0 && indents.size()>1) { indents.pop_back(); return DEDENT; }
        return t;
    }
}
