# Makefile for LoRa Multi-Channel Gateway (TinyML Closed-Loop ACK) on Raspberry Pi CM4
# Compiler: g++
# Libraries: WiringPi, pthreads

CXX = g++
CXXFLAGS = -O3 -Wall -std=c++11 -Iinclude
LDFLAGS = -lwiringPi -lpthread

TARGET_GW = lora_gw_tinyml
SRCS_GW = src/main_gw_tinyml.cpp src/sx1278_wiringpi.cpp src/http_server.cpp src/lorawan.cpp src/gw_utils.cpp src/gw_state.cpp src/gw_rf_tasks.cpp src/gw_logger.cpp src/gw_web_api.cpp
OBJS_GW = $(SRCS_GW:.cpp=.o)

all: $(TARGET_GW)

$(TARGET_GW): $(OBJS_GW)
	$(CXX) $(OBJS_GW) -o $(TARGET_GW) $(LDFLAGS)
	@echo "Build complete: ./$(TARGET_GW)"

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f src/*.o $(TARGET_GW) gateway_log_*.csv
	@echo "Cleaned build artifacts."

.PHONY: all clean
