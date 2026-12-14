CXX ?= g++
BISON ?= bison
FLEX ?= flex
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -pedantic

all: py2cpp

parser.cpp: parser.y ast.hpp
	$(BISON) -Wall -Wcounterexamples -Werror=conflicts-sr -Werror=conflicts-rr --report=all --defines=parser.hpp -o parser.cpp parser.y

parser.hpp: parser.cpp

lexer.cpp: lexer.l parser.hpp
	$(FLEX) -o lexer.cpp lexer.l

py2cpp: main.cpp compiler.cpp ast.hpp parser.cpp lexer.cpp
	$(CXX) $(CXXFLAGS) main.cpp compiler.cpp parser.cpp lexer.cpp -o py2cpp

# Build from included generated sources without Flex/Bison.
portable:
	$(CXX) $(CXXFLAGS) -I. main.cpp compiler.cpp generated/parser.cpp generated/lexer.cpp -o py2cpp

check: py2cpp
	python3 tests/test.py

clean:
	rm -f py2cpp py2cpp.exe parser.cpp parser.hpp lexer.cpp parser.output

.PHONY: all portable check clean
