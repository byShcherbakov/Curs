#include "ast.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>

Block program;
std::string source_name;
std::vector<std::string> source_lines;
int error_count=0;
void diagnostic(Pos p, const std::string& phase, const std::string& message) {
    ++error_count;
    std::cerr<<source_name<<":"<<p.line<<":"<<p.col<<": "
             <<phase<<" error: "<<message<<"\n";
    if(p.line>0 && p.line<=static_cast<int>(source_lines.size())) {
        std::cerr<<source_lines[p.line-1]<<"\n"
                 <<std::string(std::max(0,p.col-1),' ')<<"^\n";
    }
}
std::string decode_string(const std::string& text, Pos p) {
    std::string out;
    for(size_t i=1;i+1<text.size();++i) {
        char c=text[i];
        if(c=='\\') {
            c=text[++i];
            switch(c) {
            case 'n': c='\n'; break;
            case 'r': c='\r'; break;
            case 't': c='\t'; break;
            case '\\': case '\'': case '"': break;
            default: diagnostic(p,"lexical","unsupported string escape");
            }
        }
        out+=c;
    }
    return out;
}
namespace {
using Assigned=std::set<std::string>;
struct Analyzer {
    std::map<std::string,Type> symbols;
    bool numeric(Type t) { return t==Type::Int || t==Type::Float; }
    void require(bool condition, Pos p, const std::string& message) {
        if(!condition) diagnostic(p,"semantic",message);
    }
    Type infer(const E& e, const Assigned& assigned) {
        Type t=Type::Unknown;
        if(e->kind=="int") {
            t=Type::Int;
            try {
                // Decimal spelling is normalized by the generator.
                if(e->text.size()>1 && e->text[0]=='0' &&
                   e->text.find_first_not_of('0')!=std::string::npos)
                    throw std::invalid_argument("leading zero");
                std::stoll(e->text);
            } catch(...) { diagnostic(e->pos,"semantic","invalid or out-of-range integer literal"); }
        } else if(e->kind=="float") {
            t=Type::Float;
            try { require(std::isfinite(std::stod(e->text)),e->pos,"non-finite float literal"); }
            catch(...) { diagnostic(e->pos,"semantic","invalid float literal"); }
        } else if(e->kind=="bool") t=Type::Bool;
        else if(e->kind=="string") t=Type::String;
        else if(e->kind=="name") {
            require(assigned.count(e->text)>0,e->pos,"variable may be unassigned: "+e->text);
            auto it=symbols.find(e->text);
            if(it!=symbols.end()) t=it->second;
        } else if(e->kind=="unary") {
            auto a=infer(e->left,assigned);
            if(e->text=="not") {
                require(a==Type::Bool,e->pos,"not requires bool"); t=Type::Bool;
            } else { require(numeric(a),e->pos,"unary sign requires a number"); t=a; }
        } else {
            auto a=infer(e->left,assigned), b=infer(e->right,assigned);
            auto op=e->text;
            if(op=="and" || op=="or") {
                require(a==Type::Bool && b==Type::Bool,e->pos,"and/or require bool operands");
                t=Type::Bool;
            } else if(op=="==" || op=="!=" || op=="<" || op==">" || op=="<=" || op==">=") {
                bool equality=op=="==" || op=="!=";
                require((numeric(a)&&numeric(b)) ||
                        (equality && a==b && a!=Type::Unknown),
                        e->pos,"incompatible comparison operands"); t=Type::Bool;
            } else if(op=="+" && a==Type::String && b==Type::String) t=Type::String;
            else if(op=="//" || op=="%") {
                require(a==Type::Int && b==Type::Int,e->pos,"// and % require int operands");
                t=Type::Int;
            } else {
                require(numeric(a)&&numeric(b),e->pos,"arithmetic requires numeric operands");
                t=(op=="/" || a==Type::Float || b==Type::Float)?Type::Float:Type::Int;
            }
        }
        e->type=t; return t;
    }
    void bind(const std::string& name,Type type,Pos p) {
        auto it=symbols.find(name);
        if(it==symbols.end()) symbols[name]=type;
        else require(it->second==type,p,"variable type cannot change: "+name);
    }
    Assigned check(const Block& block, Assigned assigned, int depth=0) {
        for(const auto& s:block) {
            if(s->kind=="assign") {
                auto t=infer(s->expr,assigned); bind(s->name,t,s->pos); assigned.insert(s->name);
            } else if(s->kind=="print") {
                for(const auto& e:s->args) infer(e,assigned);
            } else if(s->kind=="if") {
                require(infer(s->expr,assigned)==Type::Bool,s->pos,"if requires bool condition");
                auto yes=check(s->body,assigned,depth);
                auto no=check(s->other,assigned,depth);
                Assigned merged;
                std::set_intersection(yes.begin(),yes.end(),no.begin(),no.end(),
                                      std::inserter(merged,merged.begin()));
                assigned=std::move(merged);
            } else if(s->kind=="while") {
                require(infer(s->expr,assigned)==Type::Bool,s->pos,"while requires bool condition");
                check(s->body,assigned,depth+1);
            } else if(s->kind=="for") {
                require(!s->args.empty() && s->args.size()<=3,s->pos,"range requires 1 to 3 arguments");
                for(const auto& e:s->args)
                    require(infer(e,assigned)==Type::Int,e->pos,"range arguments must be int");
                bind(s->name,Type::Int,s->pos);
                auto inner=assigned; inner.insert(s->name); check(s->body,inner,depth+1);
            } else if(s->kind=="break" || s->kind=="continue") {
                require(depth>0,s->pos,"break/continue outside a loop");
            }
        }
        return assigned;
    }
};
std::string quote(const std::string& s) {
    std::ostringstream out; out<<'"';
    for(unsigned char c:s) {
        if(c=='"' || c=='\\') out<<'\\'<<c;
        else if(c=='\n') out<<"\\n";
        else if(c=='\r') out<<"\\r";
        else if(c=='\t') out<<"\\t";
        else if(c<32 || c==127) out<<'\\'<<std::oct<<std::setw(3)<<std::setfill('0')<<int(c)<<std::dec;
        else out<<c;
    }
    return out.str()+'"';
}
std::string expr(const E& e) {
    if(e->kind=="name") return "py_"+e->text;
    if(e->kind=="int") return std::to_string(std::stoll(e->text))+"LL";
    if(e->kind=="float") {
        std::ostringstream out; out<<std::setprecision(17)<<std::stod(e->text);
        auto s=out.str(); if(s.find_first_of(".eE")==std::string::npos) s+=".0"; return s;
    }
    if(e->kind=="bool") return e->text=="True"?"true":"false";
    if(e->kind=="string") return "std::string("+quote(e->text)+")";
    auto a=expr(e->left), op=e->text;
    if(e->kind=="unary") return "("+(op=="not"?"!":op)+a+")";
    auto b=expr(e->right);
    if(op=="/" || op=="//" || op=="%") {
        std::string f=op=="/"?"rt_div":op=="//"?"rt_floor":"rt_mod";
        return f+"("+a+", "+b+", "+std::to_string(e->pos.line)+")";
    }
    if(op=="and") op="&&";
    if(op=="or") op="||";
    return "("+a+" "+op+" "+b+")";
}
std::string cpp_type(Type t) {
    switch(t) {
    case Type::Int: return "long long";
    case Type::Float: return "double";
    case Type::Bool: return "bool";
    case Type::String: return "std::string";
    default: throw std::logic_error("unknown type after analysis");
    }
}
struct Generator {
    std::ostringstream out;
    int serial=0;
    void line(int n,const std::string& s) { out<<std::string(n*4,' ')<<s<<'\n'; }
    void emit(const Block& block,int n) {
        for(const auto& s:block) {
            if(s->kind=="assign") line(n,"py_"+s->name+" = "+expr(s->expr)+";");
            else if(s->kind=="print") {
                for(size_t i=0;i<s->args.size();++i) {
                    if(i) line(n,"std::cout << ' ';");
                    line(n,"rt_print("+expr(s->args[i])+");");
                }
                line(n,"std::cout << '\\n';");
            } else if(s->kind=="if" || s->kind=="while") {
                line(n,s->kind+" ("+expr(s->expr)+") {"); emit(s->body,n+1); line(n,"}");
                if(!s->other.empty()) { line(n,"else {");emit(s->other,n+1);line(n,"}"); }
            } else if(s->kind=="for") {
                auto tag="rt_r"+std::to_string(++serial);
                std::string start="0LL",stop=expr(s->args[0]),step="1LL";
                if(s->args.size()>1) {start=stop; stop=expr(s->args[1]);}
                if(s->args.size()>2) step=expr(s->args[2]);
                line(n,"{");
                line(n+1,"const auto "+tag+"_start = "+start+";");
                line(n+1,"const auto "+tag+"_stop = "+stop+";");
                line(n+1,"const auto "+tag+"_step = "+step+";");
                line(n+1,"if ("+tag+"_step == 0) rt_fail("+std::to_string(s->pos.line)+", \"zero range step\");");
                line(n+1,"for (auto "+tag+"_i = "+tag+"_start;");
                line(n+2,"("+tag+"_step > 0) ? ("+tag+"_i < "+tag+"_stop) : ("+tag+"_i > "+tag+"_stop);");
                line(n+2,""+tag+"_i = rt_next("+tag+"_i, "+tag+"_step)) {");
                line(n+2,"py_"+s->name+" = "+tag+"_i;"); emit(s->body,n+2); line(n+1,"}"); line(n,"}");
            } else if(s->kind=="pass") line(n,";");
            else line(n,s->kind+";");
        }
    }
};
}
std::string compile_program(Block& block) {
    Analyzer a; a.check(block,{});
    if(error_count) return {};
    Generator g;
    g.out<<R"CPP(// Generated by py2cpp. Target: ISO C++17.
#include <iostream>
#include <string>
#include <sstream>
#include <iomanip>
#include <limits>
#include <stdexcept>
#include <cstdlib>
[[noreturn]] void rt_fail(int line, const char* message) {
    throw std::runtime_error("input line " + std::to_string(line) + ": " + message);
}
long long rt_floor(long long a, long long b, int line) {
    if (!b) rt_fail(line, "division by zero");
    if (a == std::numeric_limits<long long>::min() && b == -1)
        rt_fail(line, "integer division overflow");
    auto q = a / b, r = a % b;
    return q - ((r != 0 && ((r < 0) != (b < 0))) ? 1 : 0);
}
long long rt_mod(long long a, long long b, int line) {
    if (!b) rt_fail(line, "division by zero");
    if (a == std::numeric_limits<long long>::min() && b == -1) return 0;
    auto r = a % b;
    return (r != 0 && ((r < 0) != (b < 0))) ? r + b : r;
}
double rt_div(double a, double b, int line) {
    if (b == 0.0) rt_fail(line, "division by zero");
    return a / b;
}
long long rt_next(long long a, long long step) {
    if ((step > 0 && a > std::numeric_limits<long long>::max() - step) ||
        (step < 0 && a < std::numeric_limits<long long>::min() - step))
        throw std::runtime_error("range counter overflow");
    return a + step;
}
void rt_print(bool x) { std::cout << (x ? "True" : "False"); }
void rt_print(long long x) { std::cout << x; }
void rt_print(const std::string& x) { std::cout << x; }
void rt_print(double x) {
    std::ostringstream s; s << std::setprecision(16) << x;
    auto text = s.str();
    if (text.find_first_of(".eE") == std::string::npos) text += ".0";
    std::cout << text;
}
int main() {
    try {
)CPP";
    for(const auto& [name,type]:a.symbols) g.line(2,cpp_type(type)+" py_"+name+"{};");
    g.emit(block,2);
    g.out<<R"CPP(        return 0;
    } catch (const std::exception& e) {
        std::cerr << "runtime error: " << e.what() << '\n';
        return 2;
    }
}
)CPP";
    return g.out.str();
}
