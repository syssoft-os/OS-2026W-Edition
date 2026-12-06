CXX       ?= g++
CXXFLAGS  ?= -std=c++17 -O2 -Wall -Wextra -pthread
TSANFLAGS := -std=c++17 -O1 -g -Wall -Wextra -fsanitize=thread -pthread
HEADERS   := util.hpp timing.hpp sync.hpp
TARGETS   := ex01 ex02 ex03 ex04a ex04b
TSAN      := $(TARGETS:=-tsan)

all: $(TARGETS)

ex%: ex%.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) $< -o $@

# Race-Detektor-Build (nur für Korrektheitsprüfung, NICHT für Zeitmessungen)
tsan: $(TSAN)

ex%-tsan: ex%.cpp $(HEADERS)
	$(CXX) $(TSANFLAGS) $< -o $@

clean:
	rm -f $(TARGETS) $(TSAN)

.PHONY: all tsan clean
