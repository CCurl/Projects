app := tc

CXX := clang
CXXFLAGS := -m64 -O3 -D IS_LINUX

srcfiles := $(shell find . -name "*.c")
incfiles := $(shell find . -name "*.h")
LDLIBS   := -lm

.PHONY: all clean lex-test test1 test2 bin

all: $(app)

$(app): $(srcfiles) $(incfiles)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $(app) $(srcfiles) $(LDLIBS)
	ls -l $(app)

clean:
	rm -f $(app)

lex-test:
	$(CXX) $(CXXFLAGS) -o lex lex.c $(LDLIBS)
	ls -l lex
	./lex test.tc

test1: $(app)
	cat test1.tc | ./$(app)

test2: $(app)
	cat test2.tc | ./$(app)

bin: $(app)
	cp -u -p $(app) ~/.local/bin/
