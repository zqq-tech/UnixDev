CXX := g++

CPPFLAGS := -Iinclude

CXXFLAGS := -std=c++17 -Wall -Wextra -g -pthread

BUILD_DIR := build/unixshare

COMMON_SRC := src/common/net.cpp

SERVER_SRC := src/server/main.cpp $(COMMON_SRC)

CLIENT_SRC := src/client/main.cpp $(COMMON_SRC)

.PHONY: all server client clean

all: server client

server: $(BUILD_DIR)/server

client: $(BUILD_DIR)/client

$(BUILD_DIR)/server: $(SERVER_SRC) include/unixshare/net.hpp
	mkdir -p $(BUILD_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(SERVER_SRC) -o $@

$(BUILD_DIR)/client: $(CLIENT_SRC) include/unixshare/net.hpp
	mkdir -p $(BUILD_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(CLIENT_SRC) -o $@

clean:
	rm -rf $(BUILD_DIR)