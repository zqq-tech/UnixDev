CXX := g++

CPPFLAGS := -Iinclude

CXXFLAGS := -std=c++17 -Wall -Wextra -g -pthread

BUILD_DIR := build/unixshare

COMMON_SRC := src/common/net.cpp \
              src/common/file_manager.cpp

SERVER_SRC := src/server/main.cpp \
              src/server/thread_pool.cpp \
              $(COMMON_SRC)

CLIENT_SRC := src/client/main.cpp \
              $(COMMON_SRC)

HEADERS := $(wildcard include/unixshare/*.hpp)

.PHONY: all server client clean

all: server client

server: $(BUILD_DIR)/server

client: $(BUILD_DIR)/client

$(BUILD_DIR)/server: $(SERVER_SRC) $(HEADERS)
	mkdir -p $(BUILD_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(SERVER_SRC) -o $@

$(BUILD_DIR)/client: $(CLIENT_SRC) $(HEADERS)
	mkdir -p $(BUILD_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(CLIENT_SRC) -o $@

clean:
	rm -rf $(BUILD_DIR)