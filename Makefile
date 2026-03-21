CXX = g++
CXXFLAGS = -std=c++17 -Wall -O2
TARGET = build
SRCS = src/main.cpp src/parser.cpp src/runtime.cpp src/types.cpp
OBJS = $(SRCS:.cpp=.o)

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) -o $(TARGET) $(OBJS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)

install: $(TARGET)
	cp $(TARGET) /usr/local/bin/build

.PHONY: all clean install
