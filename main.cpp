#include "ast.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
struct yy_buffer_state;
using YY_BUFFER_STATE=yy_buffer_state*;
YY_BUFFER_STATE yy_scan_bytes(const char*,int);
void yy_delete_buffer(YY_BUFFER_STATE);
int yylex_destroy();
int main(int argc,char** argv) {
    if(argc>3) {
        std::cerr<<"Usage: py2cpp [input.txt] [output.txt]\n"; return 2;
    }
    source_name=argc>1?argv[1]:"input.txt";
    std::string destination=argc>2?argv[2]:"output.txt";
    try {
        if(std::filesystem::weakly_canonical(source_name)==
           std::filesystem::weakly_canonical(destination))
            throw std::runtime_error("input and output paths must differ");
        std::ifstream in(source_name,std::ios::binary);
        if(!in) throw std::runtime_error("cannot open input file");
        std::string raw((std::istreambuf_iterator<char>(in)),{}), text;
        if(raw.size()>1024*1024) throw std::runtime_error("input exceeds 1 MiB");
        size_t start=raw.compare(0,3,"\xef\xbb\xbf")==0?3:0;
        for(size_t i=start;i<raw.size();++i) {
            if(raw[i]=='\r') { text+='\n'; if(i+1<raw.size() && raw[i+1]=='\n') ++i; }
            else text+=raw[i];
        }
        if(text.empty() || text.back()!='\n') text+='\n';
        std::istringstream lines(text); std::string line;
        while(std::getline(lines,line)) source_lines.push_back(line);
        auto buffer=yy_scan_bytes(text.data(),static_cast<int>(text.size()));
        int status=yyparse(); yy_delete_buffer(buffer); yylex_destroy();
        if(status || error_count) return 1;
        auto result=compile_program(program);
        if(error_count) return 1;
        std::ofstream out(destination,std::ios::binary);
        if(!out) throw std::runtime_error("cannot open output file");
        out<<result; out.close();
        if(!out) throw std::runtime_error("cannot write output file");
        std::cout<<"Translation successful: "<<destination<<"\n"; return 0;
    } catch(const std::exception& e) {
        std::cerr<<"py2cpp: "<<e.what()<<"\n"; return 2;
    }
}
