# Makefile for LoRa Multi-Channel Gateway on Raspberry Pi CM4
# Compiler: g++
# Libraries: WiringPi, pthreads

CXX = g++
CXXFLAGS = -O3 -Wall -std=c++11 -Iinclude
LDFLAGS = -lwiringPi -lpthread

# ── Gateway chính (3 kênh) ──
TARGET_GW = lora_gw_3ch
SRCS_GW = src/main_gw.cpp src/sx1278_wiringpi.cpp src/http_server.cpp src/lorawan.cpp src/gw_utils.cpp src/gw_state.cpp src/gw_rf_tasks.cpp src/gw_logger.cpp src/gw_web_api.cpp
OBJS_GW = $(SRCS_GW:.cpp=.o)

# ── Chương trình test truyền thông ──
TARGET_TEST = test_comm
SRCS_TEST = src/test_comm.cpp src/sx1278_wiringpi.cpp src/lorawan.cpp src/gw_utils.cpp src/test_comm_tasks.cpp
OBJS_TEST = $(SRCS_TEST:.cpp=.o)

all: $(TARGET_GW) $(TARGET_TEST)

# Build Gateway
$(TARGET_GW): $(OBJS_GW)
	$(CXX) $(OBJS_GW) -o $(TARGET_GW) $(LDFLAGS)
	@echo "Build complete: ./$(TARGET_GW)"

# Build Communication Test
$(TARGET_TEST): $(OBJS_TEST)
	$(CXX) $(OBJS_TEST) -o $(TARGET_TEST) $(LDFLAGS)
	@echo "Build complete: ./$(TARGET_TEST)"

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Build chỉ gateway
gateway: $(TARGET_GW)

# Build chỉ test
test: $(TARGET_TEST)

clean:
	rm -f src/*.o $(TARGET_GW) $(TARGET_TEST) gateway_log_*.csv
	@echo "Cleaned build artifacts."

.PHONY: all clean gateway test
