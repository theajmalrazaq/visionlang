CXX := g++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra -Wno-missing-field-initializers

all: vision

vision: cpp/main.cpp cpp/*.hpp
	$(CXX) $(CXXFLAGS) -Icpp cpp/main.cpp -o vision

run: vision
	./vision Test/program.vis --phases --run

clean:
	rm -f vision
