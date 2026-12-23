CXXFLAGS ?= -std=c++17 -Wall -Wextra -Wpedantic
FRONTEND = src/lexer.cpp src/parser.cpp src/semantic.cpp src/tac.cpp src/bytecode.cpp src/vm.cpp src/optimizer.cpp
HEADERS = $(wildcard include/*.hpp)
.PHONY: test
OBJECTS = $(patsubst src/%.cpp,build/%.o,$(FRONTEND))
build/minic: src/main.cpp $(OBJECTS) $(HEADERS) | build
	$(CXX) $(CXXFLAGS) -Iinclude $< $(OBJECTS) -o $@
build/%.o: src/%.cpp $(HEADERS) | build
	$(CXX) $(CXXFLAGS) -Iinclude -c $< -o $@
build/%_tests: tests/%_tests.cpp $(OBJECTS) $(HEADERS) | build
	$(CXX) $(CXXFLAGS) -Iinclude $< $(OBJECTS) -o $@
build:
	mkdir -p build
test: build/minic build/lexer_tests build/parser_tests build/semantic_tests build/tac_tests build/vm_tests build/optimizer_tests
	build/lexer_tests
	build/parser_tests
	build/semantic_tests
	build/tac_tests
	build/vm_tests
	build/optimizer_tests
	build/minic --tokens examples/sum.mc > build/sum.tokens
	grep -q 'integer 20' build/sum.tokens
	build/minic --ast examples/control.mc > build/control.ast
	grep -q 'Call factorial' build/control.ast
	build/minic --check examples/control.mc
	build/minic --symbols examples/scopes.mc > build/scopes.symbols
	grep -q 'local bool x' build/scopes.symbols
	build/minic --tac examples/short_circuit.mc > build/short.tac
	grep -q 'call noisy' build/short.tac
	build/minic --quads examples/control.mc > build/control.quads
	grep -q 'goto' build/control.quads

.PHONY: integration
integration: test
	python3 tests/examples.py build/minic
	python3 tests/arithmetic.py build/minic
	python3 tests/depth.py build/minic
